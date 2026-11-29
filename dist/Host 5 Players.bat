@echo off
rem Passes expected players = 5 to Host.bat; %1 can override the map.
call "%~dp0Host.bat" 5 %*
