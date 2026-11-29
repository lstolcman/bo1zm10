@echo off
setlocal
rem Join 192.168.1.21:3074 as Player 10.
set "HOSTIP=192.168.1.21"
set "PORT=3074"
set "PNAME=Player 10"
call "%~dp0Join.bat"
endlocal
