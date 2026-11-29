# BO1 Zombies — 640x480 windowed, ultra minimal launchers

These files launch the local build at `build-koledzy\Release` with a 640x480 window and the verified low-spec settings. Game assets are read from the relative path `..\..\pluto_t5_full_game` (one level above the repo folder). Clients join with `+connect`, so the `task10lobby` mod is not loaded.

The batch files use `%~dp0`, so they work from any current directory. Nothing is copied or installed; they only change to the build folder and run `BO1Zombies.exe`. To rebuild the game first, see [COMPILING.md](COMPILING.md).

## Files

| File | What it does |
|---|---|
| `Host.bat` | Thin wrapper that passes `+devmap` to `Host Menu.bat`, so the map starts immediately. `%1` = expected players (1-10), `%2` = map. |
| `Host Auto Map.bat` | Host that starts a map from the command line (default: 1 player, `zombie_cod5_prototype`). Optional `%1` = expected players, `%2` = map. |
| `Host 1 Player.bat` … `Host 10 Players.bat` | Ten wrappers that pass their player count to `Host.bat` as a command-line variable. Pass a map name as `%1` to override the default map. |
| `Host Menu.bat` | Single core host launcher. Run it directly for the menu; `%1` = expected players, `%2` = optional trailing commands (used by `Host.bat` for `+devmap`). |
| `Join.bat` | Core client launcher using `+connect`. It requires `HOSTIP`, `PORT` and `PNAME` from the wrapper; it has no defaults of its own. |
| `Join Ryzen.bat` | Wrapper that sets the Ryzen IP (`192.168.1.21`), port (`3074`) and player name, then calls `Join.bat`, the same way `Host 1 Player.bat` calls `Host.bat`. `%1` overrides the name. |
| `Join Player 1.bat` … `Join Player 10.bat` | Ten fixed wrappers for `192.168.1.21:3074`; each name matches its player number. Pair them with `Host 1 Player.bat` … `Host 10 Players.bat`. |

## Editing the batch files

`Host Menu.bat` is the single host core: `Host.bat` only supplies `+devmap %MAP%` as its optional `%2` argument, and the ten `Host * Player.bat` wrappers call `Host.bat`. `Join.bat` has its own copy of the groups because it needs client-only flags. Change a variable, not the launch command.

| Variable | Contains |
|---|---|
| `ROOT`, `GAME`, `EXE`, `ASSETS`, `MODS` | Paths and mod list |
| `EXPECTED`, `MAP`, `EXTRA` | Host player count, auto-start map, optional trailing commands |
| `HOSTIP`, `PORT`, `PNAME` | Client host address, port and player name (set by the wrapper) |
| `A_BOOT` | Game mode, name, logging, client flags |
| `A_PATHS` | `fs_b`, `fs_h`, `fs_cdpath`, `fs_mods` |
| `A_NET` | `net_ip`, `net_port`, client limits, `bo1_expectedplayers` |
| `A_WINDOW` | `r_fullscreen`, `r_borderless`, `r_customMode`, window position |
| `A_GFX` | AA, vsync, fps cap, picmip, LOD, normal maps |
| `A_EFFECTS` | Distortion, DOF, particles, fog, dynamic lights |
| `A_SHADOWS` | Bloom, motion blur, film tweak, shadows, `sm_enable` |
| `A_MAP` / `A_JOIN` | Final `+devmap` or `+connect` command |

## Examples

```bat
Host Auto Map.bat
Host Auto Map.bat 4 zombie_pentagon
Host 10 Players.bat
Host 10 Players.bat zombie_theater
Host Menu.bat
Join Ryzen.bat
Join Ryzen.bat "Player 3"
Join Player 1.bat
Join Player 10.bat
```

Quote the player name if it contains a space; otherwise cmd.exe treats `Player` and `3` as two arguments. To join another host, copy `Join Ryzen.bat` and change its `HOSTIP`, `PORT` and `PNAME` values.

## Why these cvars

| Cvar | Value | Reason |
|---|---|---|
| `r_fullscreen` | `0` | Windowed. |
| `r_borderless` | `0` | Must be 0: borderless mode ignores `r_customMode` and covers the whole monitor (`src/gfx_d3d/r_init.cpp:1114-1120`). |
| `r_customMode` | `"640x480"` | Parsed by `sscanf("%ix%i")`, so the `x` form is required (`r_init.cpp:1226-1239`). Quotes keep it one token. |
| `vid_xpos` / `vid_ypos` | `0` / `0` | Window position. |

There are no `r_width`, `r_height`, `vid_width` or `vid_height` cvars in this build. `r_mode` does not need changing: in windowed, non-borderless mode, `R_SetCustomResolution` tries `r_customMode` first (`r_init.cpp:1121`).

Verified minimal settings used by all launchers:

```
r_aaSamples 1, r_vsync 0, com_maxfps 30
r_picmip_manual 1, r_picmip 3
r_lodBiasRigid 4, r_lodBiasSkinned 4
r_normalMap Flat
r_distortion 0, r_dof_enable 0, fx_draw 0
r_fog 0, r_fog_disable 1
r_enableDlights 0, r_heroLighting 0
r_bloomExpansionSource 0, r_motionblur_enable 0
r_filmTweakEnable 0, r_flashLightShadows 0
r_spotLightShadows 0, r_enablePlayerShadow 0
sm_enable 0
```

`r_normalMap` is an enum, so the literal `Flat` is used, not `0`. Do not add `r_glow`, `r_specular`, `snd_enablefx`, `voice_enable`, `r_texturebits` or lowercase `r_lightmap` — they are not registered in this build. If you edit the command by hand, the `fs_mods` value must keep both quotes: `+set fs_mods "kbcoop task8shots"`. `task10lobby` is left out because this package joins through the console `+connect` command, not the LAN lobby.

## `sp_minplayers`?

It does not exist here. `party_minplayers` is registered (`src/game_mp/pregame.cpp:84-95`, default 2) but belongs to the MP pregame, not the zombies start gate. The actual gate is `bo1_expectedplayers` (`src/qcommon/common.cpp:2402-2408`, default 1): the round starts when the number of connected players equals that exact value. The ten host wrappers exist to set this count quickly.

With `task8shots` loaded, a join window gives a group time to connect: once the first player joins, `bo1_join_freeze_ms` (default 20000 ms) is the window, and the round then starts with whoever is connected; the mod lowers `bo1_expectedplayers` to the connected count and sets `all_players_connected` (`mods/task8shots/maps/task8shots/_shots.gsc:856-963`). `bo1_join_freeze_ms 0` switches back to the legacy `task8_connect_timeout_ms` timer (default 30000 ms). There is no existing cvar for a strict "never start before N players" rule.

## Manual commands (equivalent to the batch files)

These assume the current directory is `build-koledzy\Release`, so `..\..\..\pluto_t5_full_game` resolves to the game assets folder.

Host, straight into a map:

```powershell
.\BO1Zombies.exe +set bo1_zombies 1 +set fs_b "C:\dev\projects\github\bo1zm10\build-koledzy\Release" +set fs_h "C:\dev\projects\github\bo1zm10\build-koledzy\Release" +set fs_cdpath "..\..\..\pluto_t5_full_game" +set fs_mods "kbcoop task8shots task10lobby" +set logfile 2 +set net_ip 0.0.0.0 +set net_port 3074 +set sv_maxclients 10 +set com_maxclients 10 +set bo1_expectedplayers 1 +set r_fullscreen 0 +set r_borderless 0 +set r_customMode "640x480" +set vid_xpos 0 +set vid_ypos 0 +set r_aaSamples 1 +set r_vsync 0 +set com_maxfps 30 +set r_picmip_manual 1 +set r_picmip 3 +set r_lodBiasRigid 4 +set r_lodBiasSkinned 4 +set r_normalMap Flat +set r_distortion 0 +set r_dof_enable 0 +set fx_draw 0 +set r_fog 0 +set r_fog_disable 1 +set r_enableDlights 0 +set r_heroLighting 0 +set r_bloomExpansionSource 0 +set r_motionblur_enable 0 +set r_filmTweakEnable 0 +set r_flashLightShadows 0 +set r_spotLightShadows 0 +set r_enablePlayerShadow 0 +set sm_enable 0 +devmap zombie_cod5_prototype
```

Host, menu instead of `+devmap`: remove the final `+devmap zombie_cod5_prototype`.

Client:

```powershell
.\BO1Zombies.exe +set bo1_zombies 1 +set fs_b "C:\dev\projects\github\bo1zm10\build-koledzy\Release" +set fs_h "C:\dev\projects\github\bo1zm10\build-koledzy\Release" +set fs_cdpath "..\..\..\pluto_t5_full_game" +set fs_mods "kbcoop task8shots task10lobby" +set name "Player 2" +set logfile 2 +set sv_maxclients 10 +set com_maxclients 10 +set bo1_pureclient 1 +set bo1_assert_nonfatal 1 +set r_fullscreen 0 +set r_borderless 0 +set r_customMode "640x480" +set vid_xpos 0 +set vid_ypos 0 +set r_aaSamples 1 +set r_vsync 0 +set com_maxfps 30 +set r_picmip_manual 1 +set r_picmip 3 +set r_lodBiasRigid 4 +set r_lodBiasSkinned 4 +set r_normalMap Flat +set r_distortion 0 +set r_dof_enable 0 +set fx_draw 0 +set r_fog 0 +set r_fog_disable 1 +set r_enableDlights 0 +set r_heroLighting 0 +set r_bloomExpansionSource 0 +set r_motionblur_enable 0 +set r_filmTweakEnable 0 +set r_flashLightShadows 0 +set r_spotLightShadows 0 +set r_enablePlayerShadow 0 +set sm_enable 0 +wait 300 +connect 192.168.1.21:3074
```

`3074` is the default port, so `+connect 192.168.1.21` also works. `+wait 300` is the documented form but is harmless rather than a real delay (`docs/bug-headed-join.md:78-80`). `+` commands are split up to 64 console lines at boot (`src/qcommon/common.cpp:2268-2282`), so put `+devmap` or `+connect` last.
