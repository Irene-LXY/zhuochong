"""Compile actual firmware drivers against mock Arduino/Wire/LVGL/LovyanGFX."""
import json
import os
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[2]
FW=ROOT.parent/'Chappie-Core/5.Firmware/SourceCode/ChappieCore'
BUILD=ROOT/'build/drivers'
BUILD.mkdir(parents=True,exist_ok=True)
(ROOT/'evidence').mkdir(exist_ok=True)
msvc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
base=FW/'src/ChappieCore'
cmd=BUILD/'compile.cmd'
lines=['@echo off',f'call "{msvc}" >nul','if errorlevel 1 exit /b 1',f'cd /d "{BUILD}"']
for mode,macro in [('psram',1),('internal',0)]:
    files=[ROOT/'sim/drivers/driver_tests.cpp',base/'HARDWARE-PORT/I2C_PORT/I2C_PORT.cpp',base/'HARDWARE-PORT/GPIO_PORT/GPIO_PORT.cpp',base/'lv_porting/lv_port_disp.cpp']
    args=['cl','/nologo','/EHsc','/MT','/std:c++17','/W4','/utf-8','/DARDUINO=10800',f'/DCHAPPIE_CORE_LVGL_USE_PSRAM={macro}',
          f'/I{ROOT/"sim/drivers/mocks"}',f'/I{FW/"include"}',f'/I{base}',
          *map(str,files),f'/Fe{BUILD/("drivers_"+mode+".exe")}']
    lines += [subprocess.list2cmdline(args),'if errorlevel 1 exit /b 1']
cmd.write_text('\n'.join(lines)+'\n',encoding='utf-8')
result=subprocess.run(['cmd','/c',str(cmd)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,encoding='utf-8',errors='replace')
(ROOT/'evidence/driver_compile.log').write_text(result.stdout,encoding='utf-8')
if result.returncode:
    print(result.stdout);raise SystemExit(result.returncode)
runs=[]
for mode,args in [('psram',[]),('psram',['--display','normal']),('psram',['--display','missing']),('psram',['--display','partial']),('internal',['--display','internal'])]:
    completed=subprocess.run([str(BUILD/f'drivers_{mode}.exe'),*args],capture_output=True,text=True,encoding='utf-8')
    print(f'\nCASE {mode} {args}\n{completed.stdout}',flush=True)
    runs.append({'mode':mode,'args':args,'exit_code':completed.returncode,'stdout':completed.stdout,'stderr':completed.stderr})
(ROOT/'evidence/driver_test_results.json').write_text(json.dumps(runs,indent=2,ensure_ascii=False),encoding='utf-8')
raise SystemExit(1 if any(r['exit_code'] for r in runs) else 0)
