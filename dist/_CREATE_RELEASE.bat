@echo off
setlocal EnableExtensions
rem One-shot RELEASE archive of dist\ (7z, Normal compression = -mx=5).
rem
rem Output: <short hash>-release.7z, holding one top-level folder of the same name:
rem   <short hash>-release\game\      dist\game without *.pdb
rem   <short hash>-release\maps\      the map list and pictures
rem   <short hash>-release\updater.exe  the small self-contained update app
rem   <short hash>-release\*.hta      every launcher except "Join server DEBUG.hta"
rem                                   and "Server Host.hta"
rem
rem Sources are relative to this script's folder (dist\), so it runs from anywhere.
rem Optional first argument overrides the archive path; the inner folder is then
rem named after that file, e.g.
rem   CREATE_RELEASE.BAT "%TEMP%\opencode\release-test.7z"
rem
rem Files are staged under %TEMP%\opencode\ first: that staging folder is what
rem gives the archive its single root folder. The stage is guarded by a marker
rem file and removed after packing.

pushd "%~dp0"
if errorlevel 1 goto noscript

rem Anchor: refuse to pack from a folder that is not this repository's dist\.
if not exist "game\BO1Zombies.exe" goto wrongfolder
if not exist "maps\maps.json" goto wrongfolder
if not exist "updater.exe" goto wrongfolder

rem Git's short hash (7 chars here, the form used in docs and handoff.md).
rem "unknown" when git is unavailable; a missing hash must not stop packing.
set "HASH="
for /f "delims=" %%H in ('git rev-parse --short HEAD 2^>nul') do set "HASH=%%H"
if not defined HASH set "HASH=unknown"

set "OUT=%~1"
if not defined OUT set "OUT=%HASH%-release.7z"
if /i not "%OUT:~-3%"==".7z" goto badout
for %%A in ("%OUT%") do (
  set "ROOTNAME=%%~nA"
  set "OUTABS=%%~fA"
)
if not defined ROOTNAME goto badout

call :find7z
if not defined SEVENZIP goto no7z

set "STAGE=%TEMP%\opencode\%ROOTNAME%"
set "MARK=%TEMP%\opencode\%ROOTNAME%.stage"
if not exist "%TEMP%\opencode" md "%TEMP%\opencode" 2>nul
if not exist "%TEMP%\opencode" goto nostage

rem Only a staging folder this script marked may be replaced. Never remove an
rem unrelated folder that happens to have the same name.
if exist "%STAGE%" if not exist "%MARK%" goto stagebusy
if exist "%MARK%" if exist "%STAGE%" rmdir /s /q "%STAGE%"
if exist "%STAGE%" goto stagebusy
type nul > "%MARK%"
if not exist "%MARK%" goto nostage
if not exist "%STAGE%" md "%STAGE%"
if not exist "%STAGE%" goto nostage

echo Staging release files in "%STAGE%"
xcopy /e /i /y /q /h "game" "%STAGE%\game" >nul
if errorlevel 1 goto copyfailed
xcopy /e /i /y /q /h "maps" "%STAGE%\maps" >nul
if errorlevel 1 goto copyfailed
copy /y "updater.exe" "%STAGE%\updater.exe" >nul
if errorlevel 1 goto copyfailed
for %%H in (*.hta) do call :copyhta "%%~nxH"
if defined COPYFAIL goto copyfailed

rem Release only: symbols stay out of the distributed archive.
del /s /q "%STAGE%\game\*.pdb" >nul 2>&1

if exist "%OUTABS%" del /q "%OUTABS%"
if exist "%OUTABS%" goto failed

echo Packing "%ROOTNAME%\" into "%OUTABS%"
pushd "%TEMP%\opencode"
if errorlevel 1 goto nostage
"%SEVENZIP%" a -t7z -mx=5 -y "%OUTABS%" "%ROOTNAME%"
set "RC=%ERRORLEVEL%"
popd
if not "%RC%"=="0" goto failed

call :clearstage
echo.
echo Done: %OUTABS%   (7z, Normal compression, root folder "%ROOTNAME%\")
endlocal
exit /b 0

rem --- helpers ---------------------------------------------------------------------------
:copyhta
if /i "%~1"=="Join server DEBUG.hta" exit /b 0
if /i "%~1"=="Server Host.hta" exit /b 0
copy /y "%~1" "%STAGE%\%~1" >nul
if errorlevel 1 set "COPYFAIL=1"
exit /b 0

:clearstage
if exist "%MARK%" (
  if exist "%STAGE%" rmdir /s /q "%STAGE%"
  del /q "%MARK%"
)
exit /b 0

:find7z
set "SEVENZIP="
for %%P in (7z.exe) do if exist "%%~$PATH:P" set "SEVENZIP=%%~$PATH:P"
if not defined SEVENZIP if exist "%ProgramFiles%\7-Zip\7z.exe" set "SEVENZIP=%ProgramFiles%\7-Zip\7z.exe"
if not defined SEVENZIP if exist "%ProgramFiles(x86)%\7-Zip\7z.exe" set "SEVENZIP=%ProgramFiles(x86)%\7-Zip\7z.exe"
exit /b 0

:noscript
echo Cannot enter this script's folder "%~dp0". Nothing was packed.
endlocal
exit /b 1

:wrongfolder
echo Refusing to pack: "%CD%" does not look like the bo1zm10 dist\ folder.
echo game\BO1Zombies.exe, maps\maps.json or updater.exe is missing - run _COMPILE_RELEASE.bat first.
popd
endlocal
exit /b 1

:badout
echo Refusing to write "%OUT%": the output archive must have a .7z file name.
popd
endlocal
exit /b 1

:no7z
echo 7-Zip not found. Put 7z.exe on PATH or install 7-Zip into Program Files.
popd
endlocal
exit /b 1

:nostage
echo Cannot use "%TEMP%\opencode" as a staging folder.
call :clearstage
popd
endlocal
exit /b 1

:stagebusy
echo Staging folder "%STAGE%" already exists and was not created by this script.
echo Remove it by hand, then run again; nothing was packed or deleted.
popd
endlocal
exit /b 1

:copyfailed
echo Copying the release files into the staging folder failed.
call :clearstage
popd
endlocal
exit /b 1

:failed
echo.
echo Packing failed - see the 7-Zip messages above.
call :clearstage
popd
endlocal
exit /b 1
