@echo off
cd /d "%~dp0"
if not exist build\network_sim.exe call sim\build_sim.cmd
if errorlevel 1 exit /b 1
echo Open http://127.0.0.1:8765 in your browser. Ctrl+C stops the preview.
python -X utf8 sim\portal_sim.py
pause
