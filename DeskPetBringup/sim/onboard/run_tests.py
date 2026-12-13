"""Host checks for the exact on-board isolated driver adapter and time models."""
from pathlib import Path
import subprocess,json
root=Path(__file__).resolve().parents[2]
fw=root.parent/'Chappie-Core/5.Firmware/SourceCode/ChappieCore'
out=root/'build/onboard_native';out.mkdir(parents=True,exist_ok=True)
vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
args=['cl','/nologo','/EHsc','/MT','/std:c++17','/W4','/utf-8','/DARDUINO=10800','/DDESKPET_SIM_NATIVE=1',f'/I{fw/"include/board_sim/mocks"}',f'/I{fw/"include"}',f'/I{fw/"src"}',str(root/'sim/onboard/engine_tests.cpp'),str(fw/'src/board_sim_drivers.cpp'),f'/Fe{out/"engine_tests.exe"}']
cmd=out/'compile.cmd';cmd.write_text('@echo off\ncall "'+str(vc)+'" >nul\nif errorlevel 1 exit /b 1\ncd /d "'+str(out)+'"\n'+subprocess.list2cmdline(args)+'\n',encoding='utf-8')
p=subprocess.run(['cmd','/c',str(cmd)],capture_output=True,text=True,encoding='utf-8',errors='replace')
(root/'evidence').mkdir(exist_ok=True);(root/'evidence/onboard_native_compile.log').write_text(p.stdout+p.stderr,encoding='utf-8')
if p.returncode:print(p.stdout+p.stderr);raise SystemExit(p.returncode)
p=subprocess.run([str(out/'engine_tests.exe')],capture_output=True,text=True,encoding='utf-8')
print(p.stdout);(root/'evidence/onboard_native_results.json').write_text(json.dumps({'mode':'host_native','board_run':False,'exit_code':p.returncode,'stdout':p.stdout},indent=2),encoding='utf-8');raise SystemExit(p.returncode)
