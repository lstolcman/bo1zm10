@echo off
rem Passes expected players = 8 to Host.bat; %1 can override the map.
call "%~dp0Host.bat" 8 %*
