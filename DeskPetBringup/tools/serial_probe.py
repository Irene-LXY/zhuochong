import argparse
from pathlib import Path
import time
import serial

parser=argparse.ArgumentParser()
parser.add_argument('--port',required=True)
parser.add_argument('--command',choices=['info','ap_info','scan','provision'],default='info')
parser.add_argument('--seconds',type=float,default=5)
parser.add_argument('--save')
args=parser.parse_args()
lines=[]
device=serial.Serial(port=None,baudrate=115200,timeout=.2)
# Configure control lines before opening native USB to avoid reset sequences.
device.dtr=False
device.rts=False
device.port=args.port
with device:
    time.sleep(.3)
    device.write((args.command+'\n').encode())
    device.flush()
    deadline=time.monotonic()+args.seconds
    while time.monotonic()<deadline:
        line=device.readline().decode('utf-8',errors='replace').rstrip()
        if line: print(line,flush=True);lines.append(line)
if args.save:Path(args.save).write_text('\n'.join(lines)+'\n',encoding='utf-8')
