@echo off
setlocal EnableDelayedExpansion
rem One-click cleanup of the build output that dist\_COMPILE_RELEASE.bat and
rem dist\_COMPILE_DEBUG.bat create. It lists each folder with its size, asks once,
rem then deletes it. Nothing outside this repository is ever touched.
rem
rem   _CLEAN.bat        ask, then remove build-dist\ and dist\game\
rem   _CLEAN.bat -y     same, without the question and without the final pause
rem   _CLEAN.bat -n     dry run: list what would be removed, delete nothing
rem
rem build\ is NOT removed on purpose: Play.bat starts build\Release\BO1Zombies.exe.
rem Removing build-dist\ also removes the LTCG cache (BO1Zombies.iobj/.ipdb), so the
rem next _COMPILE_*.bat run is a full one - that is what a clean is for.
pushd "%~dp0.."
if errorlevel 1 goto nofolder

rem Anchor: if these are missing this is not the repository root, and the relative
rem paths below would delete something else. Refuse instead.
if not exist "CMakeLists.txt" goto wrongfolder
if not exist "src\qcommon\common.cpp" goto wrongfolder
set "ROOT=%CD%"

set "DRYRUN="
set "ASSUME_YES="
:args
if /i "%~1"=="-n"        goto arg_dry
if /i "%~1"=="--dry-run" goto arg_dry
if /i "%~1"=="-y"        goto arg_yes
if /i "%~1"=="--yes"     goto arg_yes
goto args_done
:arg_dry
set "DRYRUN=1"
shift
goto args
:arg_yes
set "ASSUME_YES=1"
shift
goto args
:args_done

rem The two folders the compile scripts create.
set "MAIN=build-dist dist\game"
rem Leftovers from older build trees and staging folders. Offered only when they exist.
set "OLD="
if exist "build-t4" set "OLD=%OLD% build-t4"
if exist "dist\gamer" set "OLD=%OLD% dist\gamer"
if exist "dist\gamed" set "OLD=%OLD% dist\gamed"
if exist "dist\pluto_t5_full_game" set "OLD=%OLD% dist\pluto_t5_full_game"

echo.
echo Build cleanup in %ROOT%
echo.
call :sizes %MAIN%
if defined OLD (
  echo.
  echo Also present, from older builds:
  call :sizes %OLD%
)
echo.
echo build\ is kept: Play.bat runs build\Release\BO1Zombies.exe.
echo.

if defined DRYRUN goto after_confirm
if defined ASSUME_YES goto after_confirm
set "ans="
set /p "ans=Delete the folders above? [y/N] "
if /i not "!ans!"=="y" goto cancelled

:after_confirm
set "FAILED="
for %%t in (%MAIN%) do call :wipe "%%t"

if defined OLD if not defined DRYRUN if not defined ASSUME_YES (
  set "ans="
  set /p "ans=Also delete the older folders listed above? [y/N] "
  if /i "!ans!"=="y" for %%t in (%OLD%) do call :wipe "%%t"
)
if defined OLD if defined DRYRUN for %%t in (%OLD%) do call :wipe "%%t"
if defined OLD if defined ASSUME_YES for %%t in (%OLD%) do call :wipe "%%t"

echo.
if defined FAILED (
  echo Cleanup finished with errors - see the messages above.
  popd
  if not defined ASSUME_YES pause
  exit /b 1
)
if defined DRYRUN (
  echo Dry run: nothing was deleted.
) else (
  echo Cleanup finished.
)
popd
if not defined ASSUME_YES pause
exit /b 0

:cancelled
echo.
echo Cancelled - nothing was deleted.
popd
if not defined ASSUME_YES pause
exit /b 1

:nofolder
echo Cannot enter the repository root from "%~dp0". Nothing was deleted.
pause
exit /b 1

:wrongfolder
echo Refusing to continue: "%CD%" does not look like the bo1zm10 repository root.
echo CMakeLists.txt or src\qcommon\common.cpp is missing. Nothing was deleted.
popd
pause
exit /b 1

rem --- helpers: one line per folder with its file count and size -------------------------
:sizes
rem PowerShell joins the text after -Command into the command, so the list is passed as
rem one semicolon-separated string instead of as separate arguments.
set "list="
for %%a in (%*) do set "list=!list!%%a;"
powershell -NoProfile -Command "$p='!list!'.Split(';'); foreach($x in $p){ if($x -and (Test-Path -LiteralPath $x)){ $f=Get-ChildItem -LiteralPath $x -Recurse -File -Force -ErrorAction SilentlyContinue; $mb=($f|Measure-Object Length -Sum).Sum/1MB; if($mb -ge 1024){ '{0,-28} {1,7} files {2,8:N2} GB' -f $x,$f.Count,($mb/1024) } else { '{0,-28} {1,7} files {2,9:N1} MB' -f $x,$f.Count,$mb } } }"
exit /b 0

rem --- helpers: delete one folder, but only a known build-output path --------------------
:wipe
set "target=%~f1"
if not exist "%target%" (
  echo   not present: %target%
  exit /b 0
)
rem Whitelist: a resolved path that is not one of these is never removed, so a wrong
rem working directory or a changed list cannot turn this into a broad delete.
if /i "%target%"=="%ROOT%\build-dist" goto wipe_ok
if /i "%target%"=="%ROOT%\dist\game" goto wipe_ok
if /i "%target%"=="%ROOT%\build-t4" goto wipe_ok
if /i "%target%"=="%ROOT%\dist\gamer" goto wipe_ok
if /i "%target%"=="%ROOT%\dist\gamed" goto wipe_ok
if /i "%target%"=="%ROOT%\dist\pluto_t5_full_game" goto wipe_ok
echo   refused, not a known build folder: %target%
set "FAILED=1"
exit /b 1
:wipe_ok
rem A junction or symlink is never followed: rmdir /s on one can empty the folder it
rem points at. Detect it and stop instead.
fsutil reparsepoint query "%target%" >nul 2>&1
if not errorlevel 1 (
  echo   refused: %target% is a junction or symlink - remove that link by hand.
  set "FAILED=1"
  exit /b 1
)
if defined DRYRUN (
  echo   would remove %target%
  exit /b 0
)
echo   removing %target% ...
rmdir /s /q "%target%"
if exist "%target%" (
  echo   FAILED: %target% is still there - close the game, Visual Studio or a debugger using it.
  set "FAILED=1"
) else (
  echo   removed.
)
exit /b 0
