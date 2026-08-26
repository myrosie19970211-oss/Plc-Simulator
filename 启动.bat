@echo off
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
start "" "%ROOT%\release\上下位机模拟软件.exe"
