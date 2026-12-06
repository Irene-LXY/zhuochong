@echo off
setlocal
cd /d "%~dp0.."
if not exist build mkdir build
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++14 /W4 /utf-8 /Iinclude sim\network_sim.cpp /Febuild\network_sim.exe /Fobuild\network_sim.obj
if errorlevel 1 exit /b 1
build\network_sim.exe --test
