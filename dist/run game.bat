@echo off
setlocal
rem Runs the staged game in dist\game from this folder.
rem No full paths are written here: %~dp0 is this script's folder and the asset path is
rem relative (..\pluto_t5_full_game), so the whole dist folder can be copied or moved.
rem Same run as Run game.hta without the panel: the original front end, then Zombies > Solo.
rem The window is fixed to borderless windowed here; the HTA has the window / quality / resolution panels.
rem No server target: no +connect, no +devmap, and no bo1_pureclient (a solo run needs its local listen server).
set "HERE=%~dp0"
set "GAME=%HERE%game"
set "EXE=%GAME%\BO1Zombies.exe"
set "ASSETS=%HERE%pluto_t5_full_game"

if not exist "%EXE%" (
  echo Game not found: %EXE%
  echo Run setup.ps1 or one of the _COMPILE_*.bat scripts first.
  pause
  exit /b 1
)
if not exist "%ASSETS%" (
  echo Assets folder not found: %ASSETS%
  pause
  exit /b 1
)

rem Config, logs and saves: Documents\BO1Zombies, the same folder the HTA launchers use.
rem Falls back to the game folder when Documents is not writable.
set "HOME=%USERPROFILE%\Documents\BO1Zombies"
if not exist "%HOME%" md "%HOME%" 2>nul
if not exist "%HOME%" set "HOME=%GAME%"

pushd "%GAME%"
start "" "%EXE%" +set bo1_zombies 1 +set name "%USERNAME%" +set logfile 2 +set bo1_assert_nonfatal 1 +set fs_basepath "%GAME%" +set fs_homepath "%HOME%" +set fs_cdpath "..\pluto_t5_full_game" +set fs_mods kbcoop,task8shots +set sv_maxclients 10 +set com_maxclients 10 +set r_fullscreen 0 +set r_borderless 1 +set vid_xpos 0 +set vid_ypos 0
popd
endlocal
