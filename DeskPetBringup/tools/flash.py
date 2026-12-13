"""Print a verified flash command; actual writing requires explicit --write and --port."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--env',choices=['bringup','no_psram','network_only','board_sim','catmate_n16r2'],default='network_only')
parser.add_argument('--port')
parser.add_argument('--write',action='store_true')
args=parser.parse_args()
folder=ROOT/'build'/args.env
plan=json.loads((folder/'flash_plan.json').read_text(encoding='utf-8'))
pio=Path(os.environ.get('USERPROFILE',str(Path.home())))/'.platformio'
command=[str(pio/'penv/Scripts/python.exe'),str(pio/'packages/tool-esptoolpy/esptool.py'),
         '--chip',plan['chip'],'--port',args.port or 'COMx','--baud','115200',
         '--before','default_reset','--after','hard_reset','write_flash','-z',
         '--flash_mode',plan['flash_mode'],'--flash_freq',plan['flash_freq'],'--flash_size',plan['flash_size']]
previous_end=0
for item in sorted(plan['images'],key=lambda i:int(i['address'],0)):
    image=folder/item['file']; data=image.read_bytes(); address=int(item['address'],0)
    assert address>=previous_end and address+len(data)<=16*1024*1024,'overlap/overflow'
    assert not (address<0xe000 and address+len(data)>0x9000),'image overlaps NVS'
    assert len(data)==item['size'],'unexpected image length'
    previous_end=address+len(data)
    print(item['address'],item['file'],len(data),'bytes SHA256',hashlib.sha256(data).hexdigest())
    command += [item['address'],str(image)]
print(subprocess.list2cmdline(command))
if args.write:
    if not args.port:raise SystemExit('--write requires --port COMx')
    raise SystemExit(subprocess.call(command))
print('DRY RUN ONLY. Image layout validated; no device opened and nothing flashed.')
