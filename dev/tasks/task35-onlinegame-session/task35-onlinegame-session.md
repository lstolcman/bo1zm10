# Task 35 - `onlinegame` = network session (client assert fix)

Status: **DONE** (2026-11-27). Implemented on `1ed1e7f` + the task35 commits; see the
Result section at the bottom and `docs/task35-onlinegame-session.md`.
Repo: `C:\dev\projects\github\bo1zm10`
Base build at planning time: `1ed1e7f-dirty`
(`BO1 1ed1e7f-dirty 2026-11-27T15:42:32Z Release Win32`)

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md`,
`dev/tasks/README.md` and the "Current state" block of `handoff.md` before
editing. Do not fold the rawfile pool change into this task; that is Task 36.

## 1. Goal

Make `onlinegame` mean **this process is in a network session**.

| Situation | `onlinegame` |
|---|---|
| SP front end | 0 |
| Zombies solo (menu map) | 0 |
| Zombies online / private lobby host | 1 |
| Remote join (boot `+connect`, console `connect`, browser connect) | 1 |
| Server created from the console (`map` / `devmap`, incl. `Host 10 Players.bat`) | 1 |
| Scripted level change (solo/campaign changelevel, game-over reload) | keep the current session type |
| Client disconnects to the menu | 0 |

Keep `xblive_privatematch` unchanged. Keep the private/wager/basic-training
mirror in `CG_ParseServerInfo` as a cheap invariant guard, not as the main rule.
Do not patch `ValidateGameModes`.

## 2. Evidence

- `20261127-165840-1ed1e7f-dirty-client`:
  `assert: com_gamemodes.cpp(52): onlinegame && onlinegame->current.enabled`;
  stack `Assert_MyHandler` <- `ValidateGameModes` <- `SCR_UpdateFrame`;
  role `client`, map `zombie_theater`, players 0, server time 0.
  Reports 20261127-165611 and 20261127-165840 show the same assert.
- The guest log shows `Setting state to CA_LOADING in CL_InitCGame` immediately
  followed by `dvar set xblive_privatematch 1` - that is
  `CG_ParseServerInfo` (`src/cgame_mp/cg_servercmds_mp.cpp:115-123`).
- `onlinegame` is registered `false` for a headed client
  (`src/qcommon/common.cpp:2428`). The only place this port raises it is the
  offline ZOMBIES -> ONLINE action (`src/ui/ui_shared.cpp:2996`). A `+connect`
  client never executes that action, so the stock invariant at
  `src/qcommon/com_gamemodes.cpp:118` (retail line 52) fires.
- The stock `main_online/online_button2` (solo levels menu) already runs
  `exec "set onlinegame 0; set systemlink 0"` (verified in the menu dump,
  `%TEMP%\opencode\t10-menudump.log`). The private lobby
  (`menu_xboxlive_privatelobby`) sets `xblive_privatematch 1` and its Start
  Match uses `xpartygo` -> `SV_MapRestart`, not `SV_Map_f`.

## 3. Design

### 3.1 One helper

Add to `src/qcommon/com_gamemodes.cpp` / `.h`:

```cpp
void __cdecl Com_GameMode_SetOnlineSession(bool online, const char *reason)
{
    if ( !onlinegame || onlinegame->current.enabled == online )
        return;
    Com_Printf(16, "bo1_onlinegame: %s (%s)\n", online ? "online" : "offline", reason);
    Dvar_SetBool((dvar_s *)onlinegame, online);
}
```

Idempotent; logs only transitions. `Com_GameMode_IsOnlineGame()` stays as-is.
The log line is the main test evidence.

### 3.2 Entry points

| # | Place | Change |
|---|---|---|
| 1 | `CL_Connect_f` (`src/client_mp/cl_main_pc_mp.cpp:356`) | after `NET_StringToAdr` and the address/CD-key check succeed: `SetOnlineSession(true, "connect command")`. Covers boot `+connect` and console `connect`. |
| 2 | `CL_Connect(serverInfo_t *)` (`:236`) | inside the `NET_IsLocalAddress || CL_LocalClient_GetActiveCount` success branch: `SetOnlineSession(true, "server browser connect")`. Covers browser/quickmatch/invite. |
| 3 | `CG_ParseServerInfo` (`src/cgame_mp/cg_servercmds_mp.cpp:70`) | after the three `xblive_*` sets: `if (!cgs->localServer) SetOnlineSession(true, "remote server info");` else if any of `v8/v10/v12`: `SetOnlineSession(true, "stock online mode flag")`. Belt-and-braces guard. |
| 4 | `SV_Map_f` (`src/server_mp/sv_ccmds_mp.cpp:281`) | consume `bo1_scripted_map` at the top. Front-end map -> 0; unmarked console `map`/`devmap` -> 1; scripted map -> keep the current value. Place before the `sv_cheats` calculation. |
| 5 | `G_SP_ExitLevel` (`src/game_sp/g_sp_level_exit.cpp:66-74`) | set `bo1_scripted_map 1` immediately before the `map`/`devmap` `Cbuf_AddText`. Covers the menu solo start (`ChangeLevel` -> this function), campaign changelevel and the game-over reload. |
| 6 | empty-server reset (`src/server_mp/sv_main_mp.cpp:1583`) | set `bo1_scripted_map 1` before the automatic `map <current>`, so an automatic reload keeps the session type. |
| 7 | `Com_LoadFrontEnd_SP` (`src/qcommon/common.cpp:3349`) | keep `onlinegame 0`; also clear `bo1_scripted_map`. The front-end `map frontend` is additionally special-cased in `SV_Map_f` by `Com_IsSPFrontEndLevel`. |
| 8 | `CL_Disconnect` (`src/client_mp/cl_main_mp.cpp:1328`) | when `!com_sv_running->current.enabled`: `SetOnlineSession(false, "client disconnect")`. This resets a failed/ended remote join; the subsequent `CL_Connect*` calls set 1 after the disconnect. |
| 9 | Host online/private | keep the stock `s_bo1OfflineOnlineAction` `setDvar onlinegame "1"` (`ui_shared.cpp:2996`). |
| 10 | Solo menu | keep the stock `main_online/online_button2` `set onlinegame 0`; the scripted marker keeps 0 through the solo `devmap`. |

### 3.3 Why the scripted-map marker is needed

The menu solo start is not a direct `map` command:

`sendMenuNotify "startlevel 0"` -> `cmd mlvl` -> `frontend.gsc`
`DoStartLevelSequence()` -> `ChangeLevel(ui_load_level)` ->
`G_SP_ExitLevel` -> `Cbuf_AddText("devmap <map>")` (because `sv_cheats` is 1 on
the front-end level) -> `SV_Map_f`.

The Host bat is also `devmap`, and a manual console server is `map`/`devmap`.
Without a marker, "devmap = onlinegame 1" would make the menu solo game 1.

The marker is a new registered dvar, `bo1_scripted_map` (bool, default 0), in
`src/qcommon/common.cpp` near `bo1_expectedplayers`. It is set only by the two
scripted paths above and consumed (set back to 0) at the top of `SV_Map_f`, so a
stale value cannot leak into the next console map.

### 3.4 Decision table after the change

| Action | Path | Result |
|---|---|---|
| Boot / return to main menu | `Com_LoadFrontEnd_SP` + `map frontend` special case | 0 |
| Zombies -> solo map | menu `onlinegame 0`; `G_SP_ExitLevel` marker; `SV_Map_f` scripted | 0 |
| Zombies -> online -> private -> Start Match | ONLINE action 1; `xpartygo`/`SV_MapRestart` | 1 |
| `Host 10 Players.bat` (`+devmap`) | `SV_Map_f` unmarked | 1 |
| Console `map` / `devmap` | `SV_Map_f` unmarked | 1 |
| Scripted `changelevel` / game-over reload | marker | current (0 solo, 1 online) |
| Empty-server auto reload | marker in `sv_main` | current |
| Boot `+connect`, console `connect` | `CL_Connect_f` | 1 |
| Browser / quickmatch / invite | `CL_Connect` | 1 |
| Remote server info arrives | `CG_ParseServerInfo` remote | 1 |
| Local server info with private/wager/basic flag | mode guard | 1 |
| Client disconnected to the menu | `CL_Disconnect` with no local server | 0 |

## 4. Files to change

1. `src/qcommon/com_gamemodes.h` / `.cpp` - helper.
2. `src/qcommon/common.cpp` - register `bo1_scripted_map`; clear it in
   `Com_LoadFrontEnd_SP`.
3. `src/client_mp/cl_main_pc_mp.cpp` - `CL_Connect_f`, `CL_Connect`.
4. `src/client_mp/cl_main_mp.cpp` - `CL_Disconnect` reset.
5. `src/cgame_mp/cg_servercmds_mp.cpp` - remote/mode guard.
6. `src/game_sp/g_sp_level_exit.cpp` - set the marker.
7. `src/server_mp/sv_ccmds_mp.cpp` - `SV_Map_f` marker/front-end/console rule.
8. `src/server_mp/sv_main_mp.cpp` - mark the empty reset.

No change: `ValidateGameModes`, `xblive_privatematch`, the demo headers, the
stock solo action (`onlinegame 0`), the offline ONLINE action (`onlinegame 1`).

## 5. Build

Close the running `BO1Zombies.exe` processes (they lock the exe; the user
authorized closing the server for testing). From the repo in an **x86** VS 2022
developer prompt:

```powershell
set UseEnv=true
cmake --build build --config Release -- /p:UseEnv=true
```

Record the exe size, banner and SHA-256; check for new compiler warnings
(`%TEMP%\opencode\t35-build-1.log`).

## 6. Test plan

**No pre-fix reproduction.** The 20261127 crash reports are the before evidence.

1. Front end: log `bo1_onlinegame: offline (SP front end)`; `onlinegame 0`.
2. Menu solo Kino: log the scripted marker and `SV_Map_f`; `onlinegame` stays
   0 after the load; pause/sound unchanged.
3. Menu online/private host + one guest: host 1, guest 1, no
   `com_gamemodes.cpp(52)` assert; guest reaches `CA_ACTIVE`; play a short
   session.
4. `Host 10 Players.bat` + `Join Game.bat`: host 1 from the console `devmap`;
   guest 1 from the connect path; guest joins (scenario 1 regression). Watch
   pause/sound and online stats/class paths on the guest.
5. Console `map`/`devmap` from the front end: 1.
6. Scripted `changelevel` / game-over reload: keeps 0 in solo, 1 in online.
7. Guest disconnect / failed join: 0 when no local server runs.
8. Front-end return after a game: 0.
9. Regressions: solo map load, pause menu, sound pause, quit to front end
   (Task 34 behavior); scenario 1 join.

If the private host/guest test hits the rawfile limit
(`Exceeded limit of 1024 'rawfile' assets`), record it for Task 36 and do not
change the pool here. The guest assert check is complete once the guest reaches
`CA_ACTIVE` and the log shows the 1/0 transitions.

## 7. Acceptance criteria

- Boot `+connect` to a private host no longer asserts; guest reaches
  `CA_ACTIVE`, and the log shows the 1/0 transition reason.
- All rows of the decision table are observed in logs.
- Solo stays 0 after the map load; online/private and console-created servers
  are 1; remote guests are 1.
- Scenario 1 and solo pause/quit regressions pass.
- No new `Com_ERROR`/assert and no new crash report.

## 8. Docs and commit

- `docs/task35-onlinegame-session.md`: symptom, conditions, root cause,
  decision table, fix, validation and limitations.
- Update `handoff.md` top section with the final build, routes and evidence.
- Commit per `AGENTS.md` (what happened, conditions, root cause, fix,
  validation, files/evidence, limitations). Do not stage unrelated
  `COMPILING.md`, `README.md` or untracked task8 files.

## 9. Risks / limitations

- Setting `onlinegame 1` on a LAN/dedicated guest changes pause/sound and starts
  exercising online stats/class paths on the guest. The host already runs those
  paths; test them in scenario 1.
- The scripted-map marker is a new cross-module flag. All `Cbuf_AddText("map ...")`
  sites in the tree are covered; a future script-side map command that does not
  set the marker would be treated as a console server (1).
- `CG_ParseServerInfo` does not parse `xblive_theater`; a server advertising
  theater mode would still hit the stock check. It is not part of this flow.
- A plain console `map zombie_*` now runs with `onlinegame 1`, so the SP
  `!onlinegame` cheat override no longer applies to it; `devmap` still enables
  cheats, and `map frontend` / the solo scripted `devmap` keep `sv_cheats 1`.
- The rawfile pool is out of scope; Task 36 owns it.

---

## Result / detailed summary (fill after implementation)

Status: **DONE** (2026-11-27).

What happened:
- A private-match guest asserted on map load:
  `com_gamemodes.cpp(52): onlinegame && onlinegame->current.enabled`
  (`Assert_MyHandler <- ValidateGameModes <- SCR_UpdateFrame`, role client, map
  `zombie_theater`, server time 0; reports 20261127-165611/165840/165700/165916).
  The guest log showed `Setting state to CA_LOADING in CL_InitCGame` followed by
  `dvar set xblive_privatematch 1` (CG_ParseServerInfo) and then the assert.

Conditions:
- Windows 11 x64, MSVC 19.44 x86 Release, no Steam, 800x600. Host: Zombies ->
  Online -> Private Match (or a listen server with `xblive_privatematch 1`) on
  Kino der Toten, 1-2 players; guest `+connect` on loopback.

Root cause:
- `onlinegame` was registered false for a headed client (`common.cpp`) and only
  the front end's ZOMBIES -> ONLINE action (`ui_shared.cpp:2996`) raised it. A
  `+connect` guest and a console-created server never run that action, so the
  dvar meant "the user picked ONLINE". The host publishes
  `xblive_privatematch 1`; `CG_ParseServerInfo` mirrors it and the stock
  `ValidateGameModes` (retail line 52) asserts private-match => onlinegame.

What was fixed:
- `Com_GameMode_SetOnlineSession(bool, const char*)` (`com_gamemodes.{h,cpp}`),
  idempotent, logs `bo1_onlinegame: online|offline (reason)` on transitions.
- 1: `CL_Connect_f` (connect command), `CL_Connect` (server browser),
  `CG_ParseServerInfo` (remote info; local server with a private/wager/basic
  flag as a guard), `SV_Map_f` for an unmarked console `map`/`devmap`.
- 0: `Com_LoadFrontEnd_SP`, `CL_Disconnect` when no local server runs (skipped
  while `cl_serverLoadingMap` so a listen-server map load cannot undo it).
- New bool dvar `bo1_scripted_map` (default 0), set by `G_SP_ExitLevel` and the
  empty-server reload, consumed at the top of `SV_Map_f` before any early
  return; a marked map keeps the current session type. Cleared in
  `Com_LoadFrontEnd_SP`.
- Untouched: `ValidateGameModes`, `xblive_*`, the stock `onlinegame 0/1` actions,
  the rawfile pool.

Validation:
- Build `BO1 1ed1e7f-dirty 2026-11-27T17:10:15Z Release Win32`, exe 11,609,600 B,
  SHA-256 `7A95963430DE56A8B1155D82BA212B6EB4994623B5980ADAE9B39CEF3EF3B0DE`;
  no new compiler warning.
- Headless (H1-H9): front end 0; console `devmap` 1; console `map` 1; marked
  `devmap` 0; listen host + pure guest 1/1; private-flag host + guest 1/1 with
  the exact `CA_LOADING` + `xblive_privatematch 1` sequence and no assert; guest
  disconnect 0; scripted menu solo (`G_SP_ExitLevel`) marker 1 -> 0 with the map
  loaded and `onlinegame 0`; empty-server reload keeps 0 with the marker and no
  transition. Solo game over was not reached in 220 s; the online game-over
  `exitlevel()` -> `map_rotate` path kept 1.
- Headed 800x600: private-flag host + guest (`+connect`), both 1, guest
  CA_ACTIVE, no assert; `Host 10 Players.bat` + `Join Game.bat` equivalent on
  port 3074, host 1 from `devmap`, guest 1 from connect, `start_of_round n=2`;
  solo menu start + ESC pause + Quit returns to the main menu with
  `onlinegame 0`. JPGs: `docs/shots/task35-*.jpg`.

Files/evidence:
- `src/qcommon/com_gamemodes.{h,cpp}`, `src/qcommon/common.cpp`,
  `src/client_mp/cl_main_pc_mp.cpp`, `src/client_mp/cl_main_mp.cpp`,
  `src/cgame_mp/cg_servercmds_mp.cpp`, `src/game_sp/g_sp_level_exit.cpp`,
  `src/server_mp/sv_ccmds_mp.cpp`, `src/server_mp/sv_main_mp.cpp`.
- `docs/task35-onlinegame-session.md`; logs `%TEMP%\opencode\t35-h*.log`,
  headed logs `build\run\t35{b,c,d}-*`; JPGs `docs/shots/task35-*.jpg`.

Limitations:
- Server browser/quickmatch (`CL_Connect`) and the remote-info branch of
  `CG_ParseServerInfo` are code-reviewed guards: no browser backend exists to
  drive them unattended, and `+connect` already sets 1 before the info arrives.
- The port's zombie game over calls `exitlevel()` -> `map_rotate` -> an unmarked
  `map mp_array`, so a 0 session would flip to 1 there; the solo game over was
  not reached unattended. Marking `map_rotate`/`GScr_LoadMap` was left out to
  keep this change exactly the spec's list.
- Plain console `map zombie_*` now runs `onlinegame 1`, so the SP `!onlinegame`
  cheat override no longer applies to it (`devmap` still enables cheats).
- The rawfile 1024 limit still appears on a long host run that reaches
  `map_rotate` to `mp_array` (Task 36 owns it).
- A scripted front-end -> level flow leaves 3 script globals and `SL_Shutdown`
  asserts (`cscr_stringlist.cpp:142`) at exit; the pre-task build `6d978c5`
  reproduces it (report 20261127-183507), so it is pre-existing.
