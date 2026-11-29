@echo off
setlocal
rem Join the Ryzen host: IP, port and player name live here. %1 can override the name.
set "HOSTIP=192.168.1.21"
set "PORT=3074"
set "PNAME=Player 2"
if not "%~1"=="" set "PNAME=%~1"
call "%~dp0Join.bat"
endlocal
