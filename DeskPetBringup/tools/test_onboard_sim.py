"""Run board_sim protocol tests on a real connected ESP32. Does not flash or change network settings."""
import argparse,json,time
from pathlib import Path
import serial
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--port',required=True);p.add_argument('--out');args=p.parse_args()
root=Path(__file__).resolve().parents[1];report={'kind':'board_sim_real_execution','port':args.port,'physical_peripherals_tested':False,'checks':[],'events':[]}
d=serial.Serial(port=None,baudrate=115200,timeout=.05,write_timeout=2);d.dtr=False;d.rts=False;d.port=args.port

def receive(event,timeout=5):
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline:
        line=d.readline().decode('utf-8',errors='replace').strip()
        if not line.startswith('[SIM_JSON] '):continue
        obj=json.loads(line[len('[SIM_JSON] '):]);report['events'].append(obj)
        if obj.get('mode')!='simulation' or obj.get('physical_peripherals_driven') is not False:raise AssertionError('Unrecognized response mode')
        if obj.get('event')==event:return obj
    raise TimeoutError(f'No {event} response; board_sim may not be installed, port may be wrong, or another app owns it')

def command(text,event,timeout=5):
    d.write((text+'\n').encode('utf-8'));d.flush();return receive(event,timeout)

def check(name,ok):
    report['checks'].append({'name':name,'passed':bool(ok)})
    print(('PASS ' if ok else 'FAIL ')+name,flush=True)
    if not ok:raise AssertionError(name)

try:
    with d:
        time.sleep(.3);d.reset_input_buffer()
        r=command('sim status','status');check('Simulation firmware responds',r['event']=='status')
        command('sim reset','reset')
        r=command('sim test','test_summary',10);check('Device driver selftest',r['failed']==0 and r['passed']==19)
        cases=[e for e in report['events'] if e.get('event')=='check'];check('Device selftest details match summary',len(cases)==19 and all(e.get('passed') for e in cases))
        r=command('sim power ok','power');check('PMU normal register algorithm',r['ok'] and r['reg28']==197 and r['reg12']==133 and r['writes']==2)
        r=command('sim power nack','power');check('PMU NACK writes nothing',not r['ok'] and r['writes']==0 and not r['display_allowed'])
        r=command('sim power short','power');check('PMU short read writes nothing',not r['ok'] and r['writes']==0)
        r=command('sim power mismatch','power');check('PMU readback mismatch blocks enable',not r['ok'] and r['writes']==1)
        for mode,full,n in [('full',True,67200),('missing',False,5760),('partial',False,5760)]:
            r=command('sim display '+mode,'display');check('Display '+mode,r['full_refresh']==full and r['buffer_pixels']==n and r['rectangle_pixels']==12 and r['flush_acks']==2 and r['paused_no_pixels'])
        r=command('sim touch 120 200 down','touch');check('Touch starts illustrative button',r['pressed'] and r['demo_start_clicked'])
        r=command('sim touch 120 200 down','touch');check('Held touch does not repeat click',not r['demo_start_clicked'])
        r=command('sim touch 120 200 up','touch');check('Touch release',not r['pressed'])
        r=command('sim touch 240 200 down','touch');check('Touch outside rejected',not r['pressed'])
        r=command('sim touch 120 200 missing','touch');check('Missing touch uses virtual timeout',not r['pressed'] and r['virtual_wait_ms']==3000)
        r=command('sim touch 120 200 short','touch');check('Short touch data rejected',not r['pressed'])
        r=command('sim brightness 50','brightness');check('Brightness conversion',r['duty']==127)
        command('sim brightness 101','error');check('Brightness range rejected',True)
        command('sim time 2028-02-28 23:59:59','virtual_time_set');command('sim advance 1','virtual_time_advanced');r=command('sim status','status');check('Leap day rollover',r['virtual_time'].startswith('2028-02-29'))
        command('sim time 2026-02-29 12:00:00','error');check('Invalid calendar date rejected',True)
        command('sim time reset','clock_waiting_for_sync');r=command('sim status','status');check('Clock waits after simulated cold boot',not r['clock_valid'])
        command('sim weather {"weather":"Sunny","temperature":25}','weather_updated');r=command('sim status','status');check('Weather JSON parsed',r['weather_valid'] and r['weather']=='Sunny' and r['temperature']==25)
        command('sim weather {"weather":"Rain"}','error');check('Missing weather field rejected',True)
        command('sim weather fail','weather_failed');r=command('sim status','status');check('Weather failure retains labeled cached data',r['weather_valid'] and r['weather_cached'] and bool(r['weather_error']))
        command('sim reset','reset');command('sim sound off','sound_set');command('sim pomo start 2','pomo_started');command('sim pomo pause','pomo_paused');r=command('sim status','status');remaining=r['remaining_ms'];time.sleep(.3);r=command('sim status','status');check('Paused timer remains unchanged',r['pomo_state']=='paused' and r['remaining_ms']==remaining)
        command('sim pomo resume','pomo_resumed');receive('pomodoro_done',5);receive('beep_muted');r=command('sim status','status');check('Completion while muted has visual state',r['pomo_state']=='done' and r['pet']=='celebrate' and not r['beep_active'])
        command('sim sound on','sound_set');command('sim beep','beep_requested_100ms');receive('beep_stopped',2);r=command('sim status','status');check('Beep stops without blocking',not r['beep_active'])
        command('sim reset','reset')
        d.write(b'x'*1100+b'\nsim status\n');d.flush();r=receive('status');check('Oversized line discarded; next command works',r['event']=='status')
    report['success']=True
except (serial.SerialException,AssertionError,TimeoutError,ValueError,KeyError) as e:
    report['success']=False;report['error']=str(e);print('TEST FAILED:',e,flush=True)
finally:
    d.close();out=Path(args.out) if args.out else root/'evidence/onboard_device_results.json';out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');print('Report:',out)
raise SystemExit(0 if report.get('success') else 1)
