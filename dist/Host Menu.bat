@echo off
setlocal
rem Core host launcher. Run directly for the menu; %1 = expected players (1-10),
rem %2 = optional trailing commands (Host.bat passes "+devmap <map>" here).
rem Edit the variable blocks below, not the launch line at the bottom.

rem --- Paths and identity ---
set "ROOT=%~dp0"
set "GAME=%ROOT%..\build-koledzy\Release"
for %%G in ("%GAME%") do set "GAME=%%~fG"
set "EXE=%GAME%\BO1Zombies.exe"
set "ASSETS=%ROOT%..\..\pluto_t5_full_game"
for %%G in ("%ASSETS%") do set "ASSETS=%%~fG"
set "MODS=kbcoop task8shots"
rem task10lobby is not needed here: clients join with +connect, not the LAN lobby.

rem --- Player count: %1 from the command line, default 1 ---
set "EXPECTED=%~1"
if "%EXPECTED%"=="" set "EXPECTED=1"
set /a "N=%EXPECTED%" 2>nul
if errorlevel 1 goto badcount
if %N% LSS 1 goto badcount
if %N% GTR 10 goto badcount
set "EXPECTED=%N%"

rem --- Optional trailing commands from another launcher, e.g. "+devmap zombie_cod5_prototype" ---
set "EXTRA=%~2"

rem --- Launch arguments, one group per feature ---
set "A_BOOT=+set bo1_zombies 1 +set logfile 2"
set "A_PATHS=+set fs_b "%GAME%" +set fs_h "%GAME%" +set fs_cdpath "%ASSETS%" +set fs_mods "%MODS%""
set "A_NET=+set net_ip 0.0.0.0 +set net_port 3074 +set sv_maxclients 10 +set com_maxclients 10 +set bo1_expectedplayers %EXPECTED%"
set "A_WINDOW=+set r_fullscreen 0 +set r_borderless 0 +set r_customMode "640x480" +set vid_xpos 0 +set vid_ypos 0"
set "A_GFX=+set r_aaSamples 1 +set r_vsync 0 +set com_maxfps 30 +set r_picmip_manual 1 +set r_picmip 3 +set r_lodBiasRigid 4 +set r_lodBiasSkinned 4 +set r_normalMap Flat"
set "A_EFFECTS=+set r_distortion 0 +set r_dof_enable 0 +set fx_draw 0 +set r_fog 0 +set r_fog_disable 1 +set r_enableDlights 0 +set r_heroLighting 0"
set "A_SHADOWS=+set r_bloomExpansionSource 0 +set r_motionblur_enable 0 +set r_filmTweakEnable 0 +set r_flashLightShadows 0 +set r_spotLightShadows 0 +set r_enablePlayerShadow 0 +set sm_enable 0"

if not exist "%EXE%" (
  echo Game not found: %EXE%
  exit /b 1
)
pushd "%GAME%"
"%EXE%" %A_BOOT% %A_PATHS% %A_NET% %A_WINDOW% %A_GFX% %A_EFFECTS% %A_SHADOWS% %EXTRA%
popd
endlocal
exit /b 0

:badcount
echo Expected players must be a number from 1 to 10.
exit /b 1
