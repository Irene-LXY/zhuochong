"""Build in an ASCII-only temporary path; keep source in the shared workspace."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--env',choices=['bringup','no_psram','network_only','esp32s3box','board_sim','catmate_n16r2'],default='network_only')
    parser.add_argument('--pio',default=str(Path(os.environ.get('USERPROFILE',str(Path.home()))) / '.platformio/penv/Scripts/platformio.exe'))
    args=parser.parse_args()
    original=args.env in ['network_only','esp32s3box','board_sim','catmate_n16r2']
    source_root=ROOT.parent/'Chappie-Core/5.Firmware/SourceCode/ChappieCore' if original else ROOT
    stage=Path(tempfile.gettempdir())/('DeskPetOriginalBuild' if original else 'DeskPetBringupBuild')
    if args.env == 'catmate_n16r2':
        # Preserve the relative path used by PlatformIO. Stage tracked build inputs only.
        scratch = tempfile.TemporaryDirectory(prefix='CatMate-')
        base = Path(scratch.name)
        stage = base / source_root.relative_to(ROOT.parent)
        app = ROOT.parent / 'CatMate'
        for pattern in ('src/*.hpp', 'src/ui.cpp', 'assets/*.c', 'vendor/lvgl-8.3.1.tgz',
                        'bench/unpack_lvgl.py'):
            for file in app.glob(pattern):
                dest = base / 'CatMate' / file.relative_to(app)
                dest.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(file, dest)
    stage.mkdir(parents=True,exist_ok=True)
    if not str(stage).isascii(): raise SystemExit('TEMP must be an ASCII path for the ESP32 toolchain.')
    # Fresh source subdirectories avoid silently compiling stale copied files.
    for folder in ['src','include','tools']:
        target=stage/folder
        if target.exists():
            if target.is_symlink() or target.resolve().parent != stage.resolve():
                raise SystemExit('Refusing to replace an unexpected staging path')
            shutil.rmtree(target)
        shutil.copytree(source_root/folder,target)
    for filename in ['platformio.ini','partitions.csv']:
        shutil.copy2(source_root/filename,stage/filename)
    out=ROOT/'build'/args.env
    out.mkdir(parents=True,exist_ok=True)
    command=[args.pio,'run','--project-dir',str(stage),'-e',args.env]
    with (out/'build.log').open('w',encoding='utf-8') as log:
        process=subprocess.Popen(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,encoding='utf-8',errors='replace')
        for line in process.stdout:
            print(line,end='',flush=True);log.write(line);log.flush()
        code=process.wait()
    if code: raise SystemExit(code)
    binary_dir=stage/'.pio/build'/args.env
    for filename in ['firmware.bin','firmware.elf','bootloader.bin','partitions.bin']:
        shutil.copy2(binary_dir/filename,out/filename)
    if not (binary_dir/'flash_plan.json').exists():
        print('ARTIFACTS:',out)
        print('BUILD PASSED; hardware flashing NOT tested.')
        return
    plan=json.loads((binary_dir/'flash_plan.json').read_text(encoding='utf-8'))
    for item in plan['images']:
        source=Path(item.pop('source'))
        if not source.is_absolute():source=stage/source
        shutil.copy2(source,out/source.name)
        item['file']=source.name
        item['size']=source.stat().st_size
    (out/'flash_plan.json').write_text(json.dumps(plan,indent=2),encoding='utf-8')
    (out/'build_manifest.json').write_text(json.dumps({'environment':args.env,'staging':str(stage),'command':command,'hardware_tested':False},indent=2),encoding='utf-8')
    print('ARTIFACTS:',out)
    print('BUILD PASSED; hardware flashing NOT tested.')

if __name__=='__main__': main()
