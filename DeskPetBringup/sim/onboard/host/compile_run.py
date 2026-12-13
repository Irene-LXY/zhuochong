"""Run actual board CLI and drivers on host adapters; never claim device execution."""
from pathlib import Path
import json,os,subprocess,tempfile
root=Path(__file__).resolve().parents[3];fw=root.parent/'Chappie-Core/5.Firmware/SourceCode/ChappieCore'
jsonroot=Path(tempfile.gettempdir())/'DeskPetOriginalBuild/.pio/libdeps/board_sim/ArduinoJson/src'
if not jsonroot.exists():raise SystemExit('Build board_sim first to obtain pinned ArduinoJson')
out=root/'build/onboard_cli_native';out.mkdir(parents=True,exist_ok=True);host=Path(__file__).resolve().parent
args=['cl','/nologo','/EHsc','/MT','/std:c++17','/utf-8','/DARDUINO=10800','/DDESKPET_SIM_NATIVE=1','/DDESKPET_SIM_CLI_HOST=1','/DARDUINOJSON_ENABLE_ARDUINO_STRING=0','/DARDUINOJSON_ENABLE_ARDUINO_STREAM=0','/DARDUINOJSON_ENABLE_ARDUINO_PRINT=0','/DARDUINOJSON_ENABLE_PROGMEM=0',f'/I{host}',f'/I{fw/"include/board_sim/mocks"}',f'/I{fw/"include"}',f'/I{fw/"src"}',f'/I{jsonroot}',str(host/'main.cpp'),str(fw/'src/board_sim_drivers.cpp'),str(fw/'src/board_sim_cli.cpp'),f'/Fe{out/"cli_tests.exe"}']
vc='C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat'
cmd=out/'compile.cmd';cmd.write_text('@echo off\ncall "'+vc+'" >nul\nif errorlevel 1 exit /b 1\ncd /d "'+str(out)+'"\n'+subprocess.list2cmdline(args)+'\n',encoding='utf-8')
p=subprocess.run(['cmd','/c',str(cmd)],capture_output=True,text=True,encoding='utf-8',errors='replace');(root/'evidence/onboard_cli_compile.log').write_text(p.stdout+p.stderr,encoding='utf-8')
if p.returncode:print(p.stdout+p.stderr);raise SystemExit(p.returncode)
commands=['sim reset','sim test','sim power ok','sim power nack','sim touch 120 200 down','sim touch 120 200 down','sim touch 120 200 up','sim touch 240 200 down','sim brightness 50','sim brightness 101','sim time 2028-02-28 23:59:59','sim advance 1','sim status','sim time 2026-02-29 12:00:00','sim weather {"weather":"Sunny","temperature":25}','sim weather {"weather":"Rain"}','sim weather fail','sim status','sim pomo reset','sim sound off','sim pomo start 2','@tick 500','sim pomo pause','@tick 5000','sim status','sim pomo resume','@tick 1500','sim status','sim sound on','sim beep','@tick 100','sim status','sim brightness 50garbage','sim touch -1 0 down','sim pomo start 0','sim time reset','sim status']
p=subprocess.run([str(out/'cli_tests.exe')],input='\n'.join(commands)+'\n',capture_output=True,text=True,encoding='utf-8')
if p.returncode:raise SystemExit(p.stdout+p.stderr)
events=[json.loads(line[len('[SIM_JSON] '):]) for line in p.stdout.splitlines() if line.startswith('[SIM_JSON] ')];checks=[]
def check(name,ok):
    checks.append({'name':name,'passed':bool(ok)});print(('PASS ' if ok else 'FAIL ')+name)
check('Every output labeled mock-only',bool(events) and all(e.get('mode')=='simulation' and e.get('physical_peripherals_driven') is False for e in events))
summary=next(e for e in events if e['event']=='test_summary');check('19 on-board selftest checks pass on host',summary['passed']==19 and summary['failed']==0)
check('All selftest details pass',len([e for e in events if e['event']=='check'])==19 and all(e['passed'] for e in events if e['event']=='check'))
touch=[e for e in events if e['event']=='touch'];check('Touch button edge and bounds',[e['demo_start_clicked'] for e in touch]==[True,False,False,False])
check('Power failures stop writes',next(e for e in events if e['event']=='power' and not e['ok'])['writes']==0)
status=[e for e in events if e['event']=='status'];check('Leap date rendered',status[0]['virtual_time']=='2028-02-29 00:00:00');check('Weather cache marked stale after failure',status[1]['weather_valid'] and status[1]['weather_cached'] and status[1]['weather']=='Sunny')
check('Pause preserves remaining time',status[2]['pomo_state']=='paused' and status[2]['remaining_ms']==1500)
check('Timer completes, shows pet and muted output',status[3]['pomo_state']=='done' and status[3]['pet']=='celebrate' and not status[3]['beep_active'] and any(e['event']=='beep_muted' for e in events))
check('Timed beep stops',not status[4]['beep_active'] and any(e['event']=='beep_stopped' for e in events))
check('Reset clock waits for sync',not status[-1]['clock_valid']);check('Malformed parameters rejected',len([e for e in events if e['event']=='error'])==6)
report={'mode':'host_cli','board_run':False,'checks':checks,'events':events,'success':all(c['passed'] for c in checks)};(root/'evidence/onboard_cli_results.json').write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf-8');print('RESULT',sum(c['passed'] for c in checks),'passed;',len(checks),'checks; NOT a device run');raise SystemExit(0 if report['success'] else 1)
