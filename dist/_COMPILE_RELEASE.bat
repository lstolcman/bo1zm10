@echo off
setlocal
rem One-shot RELEASE rebuild. Runs from the repository root even when started from dist\.
rem The Release build lands in build-dist\Release; the exe, its PDB and the engine DLLs are then placed in
rem dist\game, so a launcher can point its game folder at dist\game and run the release build with symbols.
pushd "%~dp0.."

set "CFG=Release"
set "OUTDIR=dist\game"
set "GAMEDIR=C:\dev\projects\github\pluto_t5_full_game"
set "CLEAN="

rem --- arguments, in any order:
rem   clean             delete build-dist\%CFG% first, e.g. after a toolchain change
rem   -GameDir <path>   game install passed through to setup.ps1 (default above)
:parse_args
if "%~1"=="" goto args_done
if /i "%~1"=="clean" goto arg_clean
if /i "%~1"=="-GameDir" goto arg_gamedir
if /i "%~1"=="--GameDir" goto arg_gamedir
echo Unknown argument: %~1
echo Usage: %~nx0 [clean] [-GameDir ^<path^>]
goto failed
:arg_clean
set "CLEAN=1"
shift
goto parse_args
:arg_gamedir
if "%~2"=="" goto missing_gamedir
set "GAMEDIR=%~2"
shift
shift
goto parse_args
:missing_gamedir
echo -GameDir needs a path, e.g. -GameDir "C:\Games\Call of Duty Black Ops"
goto failed
:args_done

rem --- build-dist\%CFG% survives a rerun on purpose: it holds BO1Zombies.iobj and .ipdb, the previous
rem link's LTCG state. With them the link only regenerates the functions that changed ("N of 30266
rem functions were compiled, the rest were copied"); without them every run falls back to a full
rem "Generating code" pass ("Previous IPDB not found, fall back to full compilation").
if defined CLEAN if exist "build-dist\%CFG%" rmdir /s /q "build-dist\%CFG%"

set UseEnv=true
cmake -S . -B build-dist -G "Visual Studio 17 2022" -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"
if errorlevel 1 goto failed

cmake --build build-dist --config %CFG%
if errorlevel 1 goto failed

rem --- small updater.exe (Win32 C++ + libs/7zip C decoder, static CRT, ~200 KB) staged into dist\updater.exe ---
powershell -NoProfile -ExecutionPolicy Bypass -File "updater\build.ps1" -Arch x86 -Config Release -BuildDir "build-updater"
if errorlevel 1 goto failed
if not exist "build-updater\Release\updater.exe" goto failed
copy /y "build-updater\Release\updater.exe" "dist\updater.exe" >nul
if errorlevel 1 goto failed

rem --- dist\game from scratch: setup.ps1 copies the DLLs, localization.txt and the runtimes the exe needs ---
if exist "%OUTDIR%" (
  rmdir /s /q "%OUTDIR%"
  if exist "%OUTDIR%" (
    echo Cannot remove "%OUTDIR%" - close the game or a debugger that is still using it, then run again.
    goto failed
  )
)
if not exist "%OUTDIR%" md "%OUTDIR%"
if not exist "%OUTDIR%" (
  echo Cannot create "%OUTDIR%" - check the path and the permissions.
  goto failed
)
powershell -NoProfile -ExecutionPolicy Bypass -File setup.ps1 -GameDir "%GAMEDIR%" -OutDir "%OUTDIR%"
if errorlevel 1 goto failed

rem --- mods\ and data\main\ must sit next to the exe like CMake's copy_mods/copy_base_data targets put them next to
rem the build exe; without mods\ the launcher's fs_mods kbcoop,task8shots finds nothing and the round logic is gone ---
xcopy /e /i /y /q "mods" "%OUTDIR%\mods" >nul
if errorlevel 1 goto failed
xcopy /e /i /y /q "data\main" "%OUTDIR%\main" >nul
if errorlevel 1 goto failed

rem --- the Release exe and its symbols, next to those DLLs ---
copy /y "build-dist\%CFG%\BO1Zombies.exe" "%OUTDIR%\BO1Zombies.exe" >nul
if errorlevel 1 goto failed
if exist "build-dist\%CFG%\BO1Zombies.pdb" copy /y "build-dist\%CFG%\BO1Zombies.pdb" "%OUTDIR%\BO1Zombies.pdb" >nul
if exist "build-dist\%CFG%\BO1Zombies_profile.exe" copy /y "build-dist\%CFG%\BO1Zombies_profile.exe" "%OUTDIR%\BO1Zombies_profile.exe" >nul

rem --- version.txt records what this game folder was built from: UTC timestamp,
rem the full commit hash (with -dirty when the working tree had changes), and the build type ---
powershell -NoProfile -ExecutionPolicy Bypass -Command "$h = (git rev-parse HEAD); if ($LASTEXITCODE -eq 0) { if ((git status --porcelain | Out-String).Trim()) { $h += '-dirty' } } else { $h = 'unknown' }; $d = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ss.f') + '+00:00'; Set-Content -LiteralPath '%OUTDIR%\version.txt' -Value @(('build date: ' + $d), ('build hash: ' + $h), 'build type: release') -Encoding ASCII"
if errorlevel 1 goto failed

echo.
echo RELEASE build ready: %CD%\%OUTDIR%\BO1Zombies.exe
echo Updater: %CD%\dist\updater.exe
popd
endlocal
exit /b 0

:failed
echo.
echo Build failed - see the messages above.
popd
endlocal
exit /b 1
