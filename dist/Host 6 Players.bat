@echo off
rem Passes expected players = 6 to Host.bat; %1 can override the map.
call "%~dp0Host.bat" 6 %*
