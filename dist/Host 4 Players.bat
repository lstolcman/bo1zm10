@echo off
rem Passes expected players = 4 to Host.bat; %1 can override the map.
call "%~dp0Host.bat" 4 %*
