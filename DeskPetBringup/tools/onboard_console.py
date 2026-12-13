"""Interactive USB console for board_sim. Requires pySerial (available in PlatformIO Python)."""
import argparse,sys,threading,time
import serial
from serial.tools import list_ports
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--port');p.add_argument('--list',action='store_true');args=p.parse_args()
if args.list:
    for d in list_ports.comports():print(d.device,d.description,d.hwid)
    raise SystemExit(0)
if not args.port:p.error('Specify --port COMx; use --list first')
d=serial.Serial(port=None,baudrate=115200,timeout=.15,write_timeout=2);d.dtr=False;d.rts=False;d.port=args.port
try:d.open()
except serial.SerialException as e:raise SystemExit(f'Cannot open {args.port}: {e}. Close PlatformIO monitor or another serial tool.')
stop=threading.Event()
def read():
    while not stop.is_set():
        try:
            line=d.readline().decode('utf-8',errors='replace').rstrip()
            if line:print(line,flush=True)
        except serial.SerialException as e:
            if not stop.is_set():print('Serial disconnected:',e,flush=True)
            stop.set();break
thread=threading.Thread(target=read,daemon=True);thread.start()
print('board_sim console; enter sim help. Enter exit to close. Wi-Fi password belongs only in the phone webpage.')
try:
    while not stop.is_set():
        cmd=input()
        if cmd.strip() in ('exit','quit'):break
        data=(cmd+'\n').encode('utf-8')
        if len(data)>1025:print('Command exceeds 1024 bytes');continue
        d.write(data);d.flush()
except (KeyboardInterrupt,EOFError,serial.SerialException):pass
finally:stop.set();thread.join(timeout=1);d.close()
