"""Read-only backup using a one-packet window for native USB stability.
esptool 4.5 defaults to a 64-packet read window. No flash or eFuse writes.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import sys

ROOT=Path(__file__).resolve().parents[1]
pio=Path(os.environ.get('USERPROFILE',str(Path.home())))/'.platformio'
sys.path.insert(0,str(pio/'packages/tool-esptoolpy'))
import esptool

parser=argparse.ArgumentParser()
parser.add_argument('--port',required=True)
parser.add_argument('--size',type=lambda s:int(s,0),default=0x100000)
args=parser.parse_args()
output=ROOT/'backups/borrowed_before_test_first_1MiB.bin'
if output.exists():raise SystemExit('Verified backup exists; refusing to overwrite.')
esp=esptool.detect_chip(args.port,115200)
if esp.CHIP_NAME!='ESP32-S3':raise SystemExit('Expected ESP32-S3; aborting read.')
esp=esp.run_stub()
esp.flash_set_parameters(16*1024*1024)
block=1024
esp.check_command('read flash',esp.ESP_READ_FLASH,struct.pack('<IIII',0,args.size,block,1))
data=bytearray()
while len(data)<args.size:
    packet=esp.read()
    expected=min(block,args.size-len(data))
    if len(packet)!=expected:raise RuntimeError(f'Invalid read packet length {len(packet)} != {expected}; no backup accepted')
    data.extend(packet)
    esp.write(struct.pack('<I',len(data)))
    if len(data)%0x10000==0:print(f'Backup {len(data)//1024} / {args.size//1024} KiB',flush=True)
digest=esp.read()
if digest!=hashlib.md5(data).digest():raise RuntimeError('Transfer MD5 mismatch')
if esp.flash_md5sum(0,args.size).lower()!=hashlib.md5(data).hexdigest():raise RuntimeError('Flash MD5 mismatch')
output.parent.mkdir(exist_ok=True)
output.write_bytes(data)
info={'offset':0,'size':len(data),'md5':hashlib.md5(data).hexdigest(),
      'sha256':hashlib.sha256(data).hexdigest(),'flash_md5_verified':True,
      'scope':'First 1 MiB; includes every region modified by network_only and its NVS. Remaining 15 MiB untouched.'}
output.with_suffix('.json').write_text(json.dumps(info,indent=2),encoding='utf-8')
print('VERIFIED BACKUP:',output)
esp.hard_reset()
esp._port.close()
