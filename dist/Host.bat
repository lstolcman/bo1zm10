@echo off
rem Host that starts a map from the command line. Reuses Host Menu.bat; only the +devmap chunk is added here.
rem %1 = expected players (1-10), %2 = map (default zombie_cod5_prototype).
set "EXPECTED=%~1"
set "MAP=%~2"
if "%MAP%"=="" set "MAP=zombie_cod5_prototype"
call "%~dp0Host Menu.bat" %EXPECTED% "+devmap %MAP%"
