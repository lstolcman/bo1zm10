# Task 14 — loading screen hand-off (no unexplained black screen)

**Status: DONE (2026-11-26).** A black screen between the fastfile progress screen and the
first game frame is now covered by a centred status screen that names the current stage or
the player the game is waiting for. The screen swaps to the game on the first frame in which
the HUD and the world are visible; it does not skip or delay any load or initialization work.

Evidence JPGs (800x600):

| evidence | path | bytes | shows |
|---|---|---|---|
| waiting screen | `docs/shots/task14-loading-status.jpg` | 23,072 | `WAITING FOR PLAYERS` / `waiting for Player 2 to finish loading...` / `1/2 ready - round starts when all are ready, or after the timeout` |
| first game frame | `docs/shots/task14-first-frame.jpg` | 91,315 | the first clear game frame after the hand-off: Nacht spawn room, pistol, HUD `8 / 24`, round 1 |
| 10-player startup | `docs/shots/task14-10p-startup.jpg` | 128,863 | all ten Tab rows at 3000 points (Task 13 row layout unchanged) |

Working copies: `%TEMP%\opencode\t14-wait4-frames\t14-wait4_0050_f2.png` (waiting),
`%TEMP%\opencode\t14-wait4-frames\t14-wait4_0090_f2.png` (starting without Player 2),
`build\run\t14-handoff2-c1\main\screenshots\bo1_12800..bo1_14600.jpg` (status -> game
frame burst).

## What was black, and why

- The fastfile progress screen ends when `DB_GetLoadedFraction()` reports the map data is in
  memory. The client is still in `CA_LOADING` while `CL_InitCGame` loads the level fastfiles and
  runs `CG_Init`; then it sits in `CA_PRIMED` until the first server snapshot, and only then
  reaches `CA_ACTIVE`.
- `CL_CGameRendering` (`cl_scrn_mp.cpp`) returns before `CG_DrawActiveFrame` for every state
  other than `CA_ACTIVE`, so cgame does not draw during that gap. The connect/loading UI path
  calls `SCR_ClearScreen()`, which is the black screen seen by the player.
- Group wait: the Task 8/11b gate (`mods/task8shots` `task8_spawn`) holds the round until every
  expected player has loaded. The group wait keeps the screen black far longer than the load
  itself; a baseline listen host with `bo1_expectedplayers 3` and one client stayed black for
  the whole 15 s join window.
- The SP intro screen fade (`CG_SP_ScreenFadeIn`, `cg_sp_hud.cpp`) is also black for
  delay+fade (500+750 ms on a loopback server, 1000+750 ms remote) after the first snapshot.
  Its alpha is 1 until the fade starts.

Measured baseline (before the fix): a pure client showed ~1.5 s of black and then a ~1.5 s
fade; the listen host with a 15 s join window was black for the whole window.

## Chosen fix: status screen over the black, swap at the first real frame

Option (b) of the task was chosen (a centred status text over the black screen) instead of
option (a) (keeping the retail UI loading menu). Reason: the UI is shut down and rebuilt in
`CL_DownloadsComplete` and the zombie map does not use the MP connect menu; keeping a stock UI
menu up through `CA_ACTIVE` would need menu data/asset and UI lifecycle changes and would tie
the hand-off to the old menu system. Option (b) is one client draw function plus one server
status writer, and it works for the dedicated server and for the listen host.

`SCR_DrawLoadStatus` in `src/client_mp/cl_scrn_mp.cpp` draws after the normal UI/cgame draws:

- **CA_LOADING, map data still loading:** `LOADING MAP`, the map name, a stage list
  `[x] fastfiles / map data`, `[>] level setup / cgame init`, `[ ] first snapshot`,
  `[ ] first game frame`, and `map data: N%` (from `DB_GetLoadedFraction()`).
- **CA_LOADING after the map data, or CA_PRIMED:** the same list with `first snapshot` or
  `level setup / cgame init` current.
- **CA_ACTIVE, no group wait:** `STARTING GAME` with `first game frame` current. It stays up
  until `CG_BO1IsHudDrawn()` (latched first in-game HUD frame) **and** the SP screen fade alpha
  is below 0.12, so the fade's black frames are covered too.
- **CA_ACTIVE, group waiting:** `WAITING FOR PLAYERS`, the server line (for example
  `waiting for Player 2 to finish loading...`) and `1/2 ready - round starts when all are
  ready, or after the timeout`.
- **after the Task 8 timeout:** `STARTING WITHOUT A PLAYER`, `starting without Player 2`,
  `they did not finish loading and will join next round`.

The hand-off is immediate: the last status frame is drawn over the already-rendered world, and
the next frame is the game. The status screen is never left up over normal gameplay: the hand-
off latch is set once per level, so later scripted fades do not bring it back.

## Stage list and text

| state | title | stage list |
|---|---|---|
| CA_LOADING (map data < 100%) | `LOADING MAP` | `[>] fastfiles / map data` |
| CA_LOADING (map data 100%) | `LOADING MAP` | `[>] level setup / cgame init` |
| CA_PRIMED | `LOADING MAP` | `[>] first snapshot` |
| CA_ACTIVE, first frame pending | `STARTING GAME` | `[>] first game frame` |
| CA_ACTIVE, group wait | `WAITING FOR PLAYERS` | server text instead of the list |
| CA_ACTIVE, after timeout | `STARTING WITHOUT A PLAYER` | server text instead of the list |

## Where the missing-player name comes from

The Task 8 GSC only sees `getplayers()` (players already active) and infers the missing names
as `Player N` for its `task8_spawn_timeout` log. A loading client is not in `getplayers()`, so
the name cannot come from that dvar alone. Task 14 uses the server's real client table:

- `SV_BO1UpdateWaitStatus()` (`src/server_mp/sv_main_mp.cpp`, called from `SV_Frame` every
  500 ms) reads `svs.clients[]` and lists the real `client_t.name` of clients in
  `CS_CONNECTED`/`CS_CLIENTLOADING`. That is the authoritative "Player 2 is still loading".
- It writes the text as the server dvar `bo1_waitstatus` (`main|detail`) and broadcasts a
  reliable `v bo1_waitstatus "..."` server command to every client from `CS_CLIENTLOADING`.
  `CL_ParseCommandString` applies this one dvar immediately, before cgame exists, so a client
  that is still loading can show it; cgame's normal command path applies it again later.
  On a listen server the local client reads the server dvar directly.
- The Task 8 timeout is detected from `task8_spawn_timeout` (the `missing=` line, its second
  `restored_expected` write, or `task8_join_window` `expired`/`legacy_timeout`). At that point
  the text changes to `starting without <real loading names>`; `task8_round start_of_round`
  clears it. If no client is connected, the text is the generic `starting without the players
  who did not join` - no name is invented.
- The status writer only emits text when the Task 8/11b group-gate dvars exist
  (`bo1_expectedplayers`, `task8_round`, `task8_spawn_timeout`). A server without the mod gets
  no group text; the client still gets its own stage screen.
- If the only "loading" name is the local player (the server has not received its CA_ACTIVE
  report yet), the client shows the normal stage screen instead of "waiting for Player 1"; a
  multi-name list can still contain the local player for a fraction of a second.

## Test-only dvar

`bo1_loadstatus_hold_ms <ms>` (default **0**, off) keeps the status screen up for that long
after it would normally hide, so an 800x600 evidence screenshot has a stable frame. It does not
slow or skip a normal load. It was used only in the `t14-holdshot` check; the committed JPGs
use the natural screen.

## Evidence runs

### `t14-wait4` - waiting for a real player, then the timeout

Dedicated host (`zombie_cod5_prototype`, `fs_mods kbcoop,task8shots`,
`bo1_expectedplayers 2`, `bo1_join_freeze_ms 20000`, `sv_timeout 60`), headed Player 1 at
800x600, and a headless `-Client` Player 2 deliberately suspended in `CS_CLIENTLOADING` for
32 s. Host log (`%TEMP%\opencode\t14-wait4-host.log`):

```
Going from CS_CONNECTED to CS_CLIENTLOADING for Player 2
dvar set task8_join_window expired t=33000 opened=13000 n=1/2 freeze_ms=20000 flag=0
dvar set task8_spawn_timeout t=33000 expected=2 n=1 missing= Player 2 timeout_ms=30000 nojoin_ms=20000 window_start=13000 freeze_ms=20000 restore_expected=2
dvar set task8_round start_of_round t=43250 rn=1 n=1 unfrozen=1
```

Player 1 log (`%TEMP%\opencode\t14-wait4-p1.log`):

```
bo1_loadstatus: shown t=17663 conn=10 stage=3 hud=0 wait='waiting for Player 2 to finish loading...|1/2 ready - round starts when all are ready, or after the timeout'
bo1_loadstatus: shown t=32215 conn=10 stage=3 hud=0 wait='starting without Player 2|they did not finish loading and will join next round'
bo1_loadstatus: shown t=33865 conn=10 stage=3 hud=1 wait='starting without Player 2|they did not finish loading and will join next round'
bo1_loadstatus: hidden t=42247 conn=10 stage=3 hud=1 wait=''
```

JPG: `docs/shots/task14-loading-status.jpg` (the waiting screen). The timeout screen is
`%TEMP%\opencode\t14-wait4-frames\t14-wait4_0090_f2.png`.

### `t14-handoff2` - status -> first frame, no black gap

Dedicated host + one headless `-Client` 800x600 pure client, no test hold;
`+set bo1_shots "9000-20000/200"` took back-buffer shots at 200 ms. Frames from
`build\run\t14-handoff2-c1\main\screenshots\`:

- `bo1_12800.jpg`, `bo1_13000.jpg`, `bo1_13200.jpg`: `STARTING GAME` status screen on black.
- `bo1_13400.jpg`, `bo1_13600.jpg`, `bo1_13800.jpg`: the same status text over the fading-in
  world (the status stays until the fade is clear).
- `bo1_14000.jpg`: first frame without status text (game/HUD, spawn room).
- `bo1_14600.jpg`: first clear game frame - copied to
  `docs/shots/task14-first-frame.jpg`.

The client log confirms the hand-off: `bo1_loadstatus: shown ... wait=''` at t=16594,
`hidden t=17089 conn=10 stage=3 hud=1`. There is no black frame between the last status frame
and the game: the luminance of the shot burst rises from the status screen (black + text) into
the game without dropping back to black.

### `t14-10p-a` - normal 10-player startup unchanged

The Task 12 runner (dedicated host + 10 pure clients, `fs_mods kbcoop,task8shots,task12audit`,
150 s) was used for a normal-startup regression check. Evidence block over the host log
(`%TEMP%\opencode\t14-10p-a-host.log`):

```
dvar set task8_spawn task8_spawn t=44150 n=10 structs=4 wraponly=0 counts=1/3/3/3 | ...
dvar set task8_round start_of_round t=54350 rn=1 n=10 unfrozen=10
task8_spawn_timeout          0
Timing out client            0
BO1_HEADLESS ASSERT          0
Com_ERROR:                   0
script runtime error         6   (the known _gameskill.gsc:573/578 class)
Exceeded limit               0
```

All ten clients were in-game (`WATCHDOG: Player 1..10 in-game`), the host exited 0, Players
1-6 exited 0, and Players 7-10 were stopped by the launcher at the host autoquit (normal
cleanup). Player 1's status log shows the real names and the live ready count, e.g.
`waiting for Player 9, Player 10 to finish loading...|8/10 ready`, then
`hidden t=44220 conn=10 stage=3 hud=1 wait=''`. JPG:
`docs/shots/task14-10p-startup.jpg` (all ten Tab rows at 3000 points; the Task 13 row/label
layout is unchanged).

## Code

- `src/client_mp/cl_scrn_mp.cpp`: `SCR_DrawLoadStatus`, called at the end of
  `SCR_DrawScreenField`; stage list, server wait text, self-only filter, HUD+fade hand-off,
  the test hold dvar, and the `bo1_loadstatus` transition log.
- `src/server_mp/sv_main_mp.cpp` / `.h`: `SV_BO1UpdateWaitStatus`, called from `SV_Frame`.
- `src/client_mp/cl_parse_mp.cpp`: immediate `bo1_waitstatus` apply in
  `CL_ParseCommandString`.
- `src/cgame_mp/cg_draw_mp.cpp` / `.h`: latched `CG_BO1IsHudDrawn()` and
  `CG_BO1ResetHudDrawn()`.
- `src/cgame_mp/cg_main_mp.cpp`: reset the HUD latch at `CG_Init`.
- `src/cgame/cg_sp_hud.cpp` / `.h`: `CG_SP_GetScreenFadeAlpha`.
- Win32 Release rebuild (`$env:UCRTContentRoot='C:\Program Files (x86)\Windows Kits\10\'`,
  `cmake --build build --config Release`): `build\Release\BO1Zombies.exe` 11,489,280 bytes,
  2026-11-26 09:20:40; build log `%TEMP%\opencode\t14-build-8.log`. The test-only
  `bo1_loadstatus_hold_ms` is registered in `win_main.cpp` with the other test dvars
  (default 0).

## Limitations

- The status text is plain English, not a localization entry.
- The group-wait text depends on the Task 8/11b mod dvars; a server without them only gets the
  client's own stage screen.
- A completely hung/suspended client cannot draw its own status; the other clients see
  `waiting for <name>`. That is the Task 8 deadlock situation the text is for.
- PrintWindow can return a stale DWM frame during the fade (it showed the last status text for
  a few frames after the client log said hidden); the game's own back-buffer screenshots
  (`bo1_shots`) are authoritative. The waiting JPG is a PrintWindow frame over the black gap;
  the first-frame and 10p JPGs are game back-buffer shots.
- The waiting JPG and the first-frame JPG come from different runs (the 2-player timeout run
  and the solo no-hold run); both are from the same Task 14 code and both are 800x600 (the
  later commits only moved the hand-off reset and registered the test-only dvar).
- Task 16b, Task 11b Part B, Task 20 (full build) and Task 21 (packaging) were not touched;
  Task 20/21 remain ON HOLD.
