# Task 35 - `onlinegame` = "this process is in a network session"

Status: **DONE** (2026-11-27). Build `BO1 1ed1e7f-dirty 2026-11-27T17:10:15Z Release Win32`,
`build\Release\BO1Zombies.exe` 11,609,600 B, SHA-256
`7A95963430DE56A8B1155D82BA212B6EB4994623B5980ADAE9B39CEF3EF3B0DE`.

## 1. Symptom

A private-match guest asserted on map load (crash reports
`20261127-165611-1ed1e7f-dirty-client`, `20261127-165840-1ed1e7f-dirty-client`,
`20261127-165700`, `20261127-165916`):

```
assert: C:\projects_pc\cod\codsrc\src\qcommon\com_gamemodes.cpp(52):
        onlinegame && onlinegame->current.enabled
Assert_MyHandler <- ValidateGameModes <- SCR_UpdateFrame
role client, map zombie_theater, players 0, server time 0
```

The guest log showed the decisive order: `Setting state to CA_LOADING in CL_InitCGame`
(16123) immediately followed by `dvar set xblive_privatematch 1` (16127) - that is
`CG_ParseServerInfo` - and then the assert. Headless and headed runs in this task
reproduce the same two lines in the same order.

## 2. Conditions

- Windows 11 x64, MSVC 19.44.35230 x86, Release, no Steam client, 800x600 windowed.
- Host: Zombies -> Online -> Private Match (or a listen server with
  `xblive_privatematch 1`), Kino der Toten (`zombie_cod5_prototype`), 1-2 players.
- Guest: `+connect 127.0.0.1:3074` (and the console `connect`), loopback.
- The same assert is independent of the map: it fires on the first
  `ValidateGameModes` after cgame starts.

## 3. Root cause

- `onlinegame` is registered `false` for a headed client
  (`src/qcommon/common.cpp:2434` at the base commit). The only place this port raised
  it was the offline ZOMBIES -> ONLINE menu action
  (`src/ui/ui_shared.cpp:2996`, `setDvar onlinegame "1"`). A `+connect` guest and a
  console-created server never execute that action, so the dvar meant "the user
  picked ONLINE", not "this process is in a session".
- The host publishes `xblive_privatematch 1` as server info;
  `CG_ParseServerInfo` (`src/cgame_mp/cg_servercmds_mp.cpp:117` at the base commit)
  copies it to the guest's dvar. `ValidateGameModes`
  (`src/qcommon/com_gamemodes.cpp`, retail line 52) asserts whenever a
  private/wager/basic-training flag is set but `onlinegame` is 0. The guest never
  raised `onlinegame`, so the stock invariant fired.

## 4. Decision table

| Situation | Entry point | Result | Log reason |
|---|---|---|---|
| SP front end (boot / return to menu) | `Com_LoadFrontEnd_SP`, `SV_Map_f` front-end map | 0 | `offline (SP front end)`, `offline (SP front end map)` |
| Zombies solo (menu map) | `G_SP_ExitLevel` marker -> `SV_Map_f` keeps | 0 | no transition |
| Zombies online / private lobby host | stock ONLINE action (unchanged), `xpartygo`/`SV_MapRestart` | 1 | stock action |
| Console `map` / `devmap` (incl. `Host 10 Players.bat`) | `SV_Map_f` unmarked | 1 | `online (console map/devmap)` |
| Scripted changelevel / menu solo start | `G_SP_ExitLevel` marker | current | no transition |
| Game-over reload | `exitlevel()` -> `map_rotate` (see 7) | current (1 observed) | no transition |
| Empty-server auto reload | `SV_EmptyResetCheck` marker | current | no transition |
| Boot `+connect`, console `connect` | `CL_Connect_f` | 1 | `online (connect command)` |
| Browser / quickmatch / invite | `CL_Connect(serverInfo_t*)` | 1 | `online (server browser connect)` (code only, see 8) |
| Remote server info arrives | `CG_ParseServerInfo` remote | 1 | `online (remote server info)` (guard) |
| Local server info with private/wager/basic flag | `CG_ParseServerInfo` local | 1 | `online (stock online mode flag)` (guard) |
| Client disconnected to the menu | `CL_Disconnect` with no local server | 0 | `offline (client disconnect)` |

## 5. What changed

1. `src/qcommon/com_gamemodes.h:21-22` declares
   `void Com_GameMode_SetOnlineSession(bool online, const char *reason)`.
   `src/qcommon/com_gamemodes.cpp:19-29` implements it: idempotent, prints
   `bo1_onlinegame: online|offline (reason)` only on a real transition and then
   `Dvar_SetBool(onlinegame, online)`. `ValidateGameModes` and
   `Com_GameMode_IsOnlineGame` are untouched.
2. `src/qcommon/common.cpp:2378-2382` registers the new bool dvar
   `bo1_scripted_map` (default 0) next to `bo1_expectedplayers`.
   `Com_LoadFrontEnd_SP` (`:3338-3341`) now clears it and calls the helper with
   `"SP front end"` instead of writing `onlinegame 0` directly (same value, plus a
   reason when returning from a session).
3. `src/client_mp/cl_main_pc_mp.cpp:295-297` (`CL_Connect`) and `:402-404`
   (`CL_Connect_f`) set 1 on the success paths only: after the
   `NET_IsLocalAddress || CD-key` check in `CL_Connect_f`, and inside the
   `NET_IsLocalAddress || CL_LocalClient_GetActiveCount` branch in `CL_Connect`.
   Covers boot `+connect`, console `connect`, browser/quickmatch/invite.
4. `src/client_mp/cl_main_mp.cpp:1437-1442` (`CL_Disconnect`) clears 0 when no
   local server runs. It also skips while `cl_serverLoadingMap` is set: a
   listen-server map load calls `CL_MapLoading` -> `CL_Disconnect` for the local
   client before `sv_running` is set, which otherwise undid the 1 that
   `SV_Map_f` had just decided (first headless `devmap` run: 1 followed by
   `offline (client disconnect)` right before `Server: ...`).
5. `src/cgame_mp/cg_servercmds_mp.cpp:125-135` (`CG_ParseServerInfo`): a remote
   server (`!cgs->localServer`) sets 1 with `"remote server info"`; a local
   listen server sets 1 only when one of the parsed private/wager/basic flags is
   set (`"stock online mode flag"`), keeping the stock mirror as a guard. This is
   the assert fix for any join path that does not run `CL_Connect_f`.
6. `src/game_sp/g_sp_level_exit.cpp:69-72` (`G_SP_ExitLevel`) sets
   `bo1_scripted_map 1` immediately before its `map`/`devmap` text. Covers the
   menu solo start (`ChangeLevel`), campaign `changelevel`, the game-over reload
   and mission exits.
7. `src/server_mp/sv_ccmds_mp.cpp`: `SV_Map_f` consumes the marker right after
   the map name is normalized and before any early return (`:335-348`), so a
   failed map cannot leave a stale marker. After the map-exists check and before
   the `sv_cheats` rule (`:399-407`) it sets 0 for `Com_IsSPFrontEndLevel(map)`,
   keeps the current value for a marked scripted map, and sets 1 for an unmarked
   console `map`/`devmap`.
8. `src/server_mp/sv_main_mp.cpp:1583-1584` marks the empty-server auto reload
   before its `map <current>`, so the automatic reload keeps the session type.
9. The marker is also cleared in `Com_LoadFrontEnd_SP` (item 2).

Not changed: `ValidateGameModes`, `xblive_privatematch` and the other `xblive_*`
state, the stock `onlinegame 0` (solo menu) / `onlinegame 1` (ONLINE action)
dvar actions, the rawfile pool (Task 36).

## 6. Validation

### Build

- Command (x86 VS 2022 environment, `UseEnv=true`):
  `cmake --build build --config Release -- /p:UseEnv=true`.
- `build\Release\BO1Zombies.exe` **11,609,600 B**, SHA-256
  `7A95963430DE56A8B1155D82BA212B6EB4994623B5980ADAE9B39CEF3EF3B0DE`,
  2026-11-27 18:10:29.
- Banner `BO1 1ed1e7f-dirty 2026-11-27T17:10:15Z Release Win32`
  (`bo1_version` in every run log).
- No new compiler warning: `%TEMP%\opencode\t35-build-1.log` (clean build) and
  `t35-build-2.log` (the `cl_serverLoadingMap` guard) have only the existing
  warnings in headers/minwindef and the libvpx `LNK4099` PDB notes; no warning
  points at a changed line.

### Headless (private desktop, no input; `tools\headless.ps1`)

All runs: exit 0, no `com_gamemodes` assert, no `BO1_HEADLESS ASSERT` unless
noted. Logs are `%TEMP%\opencode\t35-h*.log`.

| # | Route | Command (abridged) | Observed |
|---|---|---|---|
| H1 | SP front end | `+set bo1_clientCommands 4000:onlinegame` | `Server: frontend`; `"onlinegame" is: "0"` at 4004 ms after CA_ACTIVE; no `bo1_onlinegame` line |
| H2 | console `devmap` | `+devmap zombie_cod5_prototype` | `online (console devmap)`; `"onlinegame" is: "1"` |
| H3 | marked scripted `devmap` | `+set bo1_scripted_map 1 +devmap ...` | no `bo1_onlinegame` line; `"onlinegame" is: "0"` |
| H4 | console `map` | `+map zombie_cod5_prototype` | `online (console map)`; `"onlinegame" is: "1"` |
| H5 | listen host + pure guest | host `+devmap`; guest `+set bo1_pureclient 1 +connect 127.0.0.1:3074` | host `online (console devmap)`; guest `online (connect command)`; `bo1_waitnames` 2 names; both `"onlinegame" is: "1"`; guest `disconnect` -> `offline (client disconnect)` |
| H6 | private-flag host + pure guest | host `+set xblive_privatematch 1 +devmap`; guest as H5 | host/devmap 1; guest/connect 1; guest log `Setting state to CA_LOADING in CL_InitCGame` then `dvar set xblive_privatematch 1` (the old assert sequence), no assert; CA_ACTIVE schedule ran; `"onlinegame" is: "1"` |
| H7 | scripted menu solo (real `G_SP_ExitLevel`) | front end + `exec t35solo` (`cmd mlvl startlevel 0`, `ui_load_level zombie_cod5_prototype`) | `dvar set bo1_scripted_map 1` (24330) -> `0` (24332); `Server: zombie_cod5_prototype`; `bo1_waitnames: hidden`; no `bo1_onlinegame` line; `"onlinegame" is: "0"` |
| H8 | solo game over | same as H7, 220 s of play | **not reached**: no `map_rotate` before autoquit at 220 s (`level.time 202900`, server still on the map). The online game-over path was seen in H5: `exitlevel()` -> `map_rotate` -> `map mp_array` kept 1 (no transition line) |
| H9 | empty-server auto reload | dedicated `+set bo1_scripted_map 1 +set bo1_dvardump 1 +devmap`, guest connects then `disconnect` | `bo1_empty_reset: empty for 2000 ms; restarting 'zombie_cod5_prototype'`, second `Server: zombie_cod5_prototype`, **no `bo1_onlinegame` line**, final autoquit dump `bo1_dvardump onlinegame 0 0x40 0 0` - the marker kept the current value |

H7/H8 end with exit code 3 and a `SL_Shutdown` assert
(`clientscript/cscr_stringlist.cpp(142): !(...)->totalRefCount`, 3 refs). This is
**pre-existing**: the same scripted front-end -> level flow on the pre-task build
(`6d978c5`, `build\run\t34-quit5\BO1Zombies.exe` 11,608,064 B) reproduces it
(crash report `20261127-183507-6d978c5-dirty-client`, same stack
`Assert_MyHandler <- SL_Shutdown <- Sys_Quit`). Not introduced here.

### Headed 800x600 (real frames, automated input only)

- **Private-flag host + guest** (`build\run\t35b-*`, `Tag t35b`, port 3082):
  host `online (console devmap)` + `"onlinegame" is: "1"`; guest
  `online (connect command)`, `CA_LOADING`/`xblive_privatematch 1` mirror,
  `bo1_waitnames: hidden ... 'HostPlayer|GuestPlayer'`, `"onlinegame" is: "1"`;
  no `com_gamemodes` assert, no `Com_ERROR`, both exit 0.
  JPGs: `docs/shots/task35-host-guest-private-host.jpg`,
  `docs/shots/task35-host-guest-private-guest.jpg`.
- **`Host 10 Players.bat` + `Join Game.bat` equivalent** (`build\run\t35c-*`,
  port 3074; `+set sv_maxclients 10 +set com_maxclients 10 +set
  bo1_expectedplayers 10 +devmap`, guest `+connect 127.0.0.1:3074`): host 1 from
  `console devmap`, guest 1 from `connect command`, guest reached CA_ACTIVE,
  `bo1_waitnames: hidden ... 'HostPlayer|GuestPlayer'`,
  `start_of_round t=31400 rn=1 n=2`, both exit 0, no assert/`Com_ERROR`.
  JPGs: `docs/shots/task35-host10-host.jpg`,
  `docs/shots/task35-host10-guest.jpg`.
- **Solo menu start + pause + quit to the front end** (`build\run\t35d-solo`):
  `bo1_scripted_map 1` -> `0`, solo map loaded and spawned with
  `"onlinegame" is: "0"`; ESC pause menu (Resume Carnage / Settings / Restart
  Level / Quit), DOWN x3 + ENTER + DOWN + ENTER returned to
  `Server: frontend`; the 70 s dump after the return still reads
  `"onlinegame" is: "0"`; final window is the main menu. Task 34 behaviour
  (pause menu, quit to the menu) intact.
  JPGs: `docs/shots/task35-solo-pause.jpg`,
  `docs/shots/task35-solo-frontend.jpg`.
- All headed windows were closed with `WM_CLOSE`; no user input or screenshot
  was requested.

Extra probe (not part of the matrix): a console `map frontend` on an online
listen server logs `offline (SP front end map)` and loads the front end, but the
SP front-end level then drops with
`Com_ERROR: Actor_InitAnimScript: no init animscript loaded for species 0`
in this build. The normal quit path above is clean; the probe is not a
regression of this task (the same front-end level/zone transition).

## 7. Game-over follow-up

The spec assumed `G_SP_ExitLevel` covers the game-over reload. In this port the
zombie level script's game over calls `exitlevel()` (GSC) -> `g_main_mp.cpp`
`ExitLevel()` -> `Cbuf_AddText("map_rotate")`, and `SV_MapRotate_f` issues an
**unmarked** `map mp_array` (the first `sv_mapRotation` entry). With the session
already 1 this keeps 1 (H5). With a 0 session it would set 1; the solo game over
was not reached unattended (H8), so that half is unverified. Marking
`map_rotate`/`GScr_LoadMap` was left out to keep this change exactly the spec's
list; it is the one known gap in the "game-over keeps the current value" row.

## 8. Limitations

- `CL_Connect(serverInfo_t*)` (server browser / quickmatch / invite) and the
  `CG_ParseServerInfo` "remote server info" branch cannot be reached unattended
  in this port (no server-browser backend and the `+connect` path sets 1 before
  the server info arrives). They are code-reviewed guards; the actual asserted
  scenario (`+connect` + private mirror) is covered by H6 and the headed t35b.
- A plain console `map zombie_*` now runs with `onlinegame 1`, so the SP
  `!onlinegame` cheat override no longer applies to it; `devmap` still enables
  cheats and `map frontend`/the solo scripted `devmap` keep `sv_cheats 1`
  (spec section 9).
- `CG_ParseServerInfo` still does not parse `xblive_theater`; unchanged.
- The rawfile limit `Exceeded limit of 1024 'rawfile' assets` still appears when
  a host runs long enough to reach the game-over `map_rotate` to `mp_array`
  (H5's 120 s host run, crash report `20261127-181631`; the first menu-solo
  probe hit it too, `20261127-182851`). Task 36 owns the pool; nothing here
  changes it.
- The pre-existing `cscr_stringlist.cpp(142)` shutdown assert after a scripted
  front-end -> level flow (see 6) is not fixed here.
- Only one GPU/one machine: headed runs used the 1152x864 desktop, 800x600
  windows; the guest window was placed at x=352 so `PrintWindow` captures the
  full 800x600 client area.

## 9. Evidence index

- Code: `git show` of the task35 commit (see PLAN/PROGRESS).
- Headless logs: `%TEMP%\opencode\t35-h1-frontend.log`, `t35-h2-devmap.log`,
  `t35-h3-scripted-marker.log`, `t35-h4-console-map.log`, `t35-h5-host.log`,
  `t35-h5-guest.log`, `t35-h6-host-private.log`, `t35-h6-guest-private.log`,
  `t35-h7b-menu-solo.log`, `t35-h8-solo-gameover.log`,
  `t35-h9-empty-host.log`, `t35-h9-empty-guest.log`.
- Headed run logs: `build\run\t35b-host\main\console_mp.log`,
  `build\run\t35b-guest\main\console_mp.log`,
  `build\run\t35c-host\main\console_mp.log`,
  `build\run\t35c-guest\main\console_mp.log`,
  `build\run\t35d-solo\main\console_mp.log`.
- JPGs: `docs/shots/task35-*.jpg` (also copied to `%TEMP%\opencode`).
- Harnesses (temp only): `%TEMP%\opencode\t35-headed.ps1`,
  `t35-build.bat`; the headless matrix uses `tools\headless.ps1`.
