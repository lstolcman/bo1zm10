# Task 14b — names-only "waiting for players to load:" list

Status: **DONE (2026-11-26)**, commit `eb61fe6`. This is the small mainline
replacement for the heavy Task 14 loading/waiting status screen (which stays on
branch `task14-loading-screen`). During the black zombie loading gap the client
now draws one centred panel with the exact header

```
waiting for players to load:
```

and one white row per connected client, in client-slot order. There are no
Points/Kills/Headshots columns, no percentages, no stage list and no timeout
text. The change touches 9 source files (315 inserted lines) instead of Task
14's 852 lines / 16 files.

## Why the screen is black, and why UI-only was not enough

On a zombie map the fastfile progress screen ends before the world exists. The
client sits in `CA_LOADING`/`CA_PRIMED`, where `CL_CGameRendering`
(`src/client_mp/cl_scrn_mp.cpp`) returns without calling cgame and the normal
`SCR_ClearScreen()` path paints black. With the Task 8/11b group gate the black
interval lasts until every expected player has loaded (or the join window
expires), and after the first snapshot `CG_SP_ScreenFadeIn` adds a black intro
fade.

Task 14 already established on its branch that the retail UI/connect menu cannot
cover this interval: `CL_DownloadsComplete` shuts down/rebuilds the UI,
`SCR_DrawScreenField` skips the MP connect path for `zombiemode`, and cgame does
not execute server commands before its first snapshot. GSC/UI-only was therefore
not viable. Task 14b keeps the code minimal instead of bringing that branch's
stage screen, timeout text or test hold dvar back to `main`.

## Data path

`SV_BO1UpdateWaitNames()` (`src/server_mp/sv_main_mp.cpp`) is called from
`SV_Frame` right after `SV_EmptyResetCheck()`.

* It returns unless `com_sv_running` and `zombiemode` are set, then runs every
  500 ms.
* It scans `svs.clients[0 .. com_maxclients-1]`, in slot order, and includes
  every client with `header.state >= CS_CONNECTED`; demo clients
  (`bIsDemoClient`) are skipped.
* Names are the real `client_t.name` values. `"`, `|` and control characters are
  replaced by `'`; an empty name falls back to `Player <slot+1>`.
* The list is `|`-separated, capped at 512 bytes and 16 rows. `anyLoading` is
  true while any included client is in `CS_CONNECTED` or `CS_CLIENTLOADING`.
* When the list changes, the server writes `bo1_waitnames`
  (`Dvar_SetStringByName`, which auto-registers it), broadcasts a reliable
  `v bo1_waitnames "<list>"` with `SV_SendServerCommand(NULL, ...)`, and logs
  one evidence line:
  `bo1_waitnames: N names (M loading): '<list>'` (tag 16).
* While `anyLoading`, the unchanged list is re-sent every ~2 s, so a client that
  only just reached `CS_CLIENTLOADING` still receives it. A listen host reads the
  shared dvar directly.
* With no connected clients the list/dvar is cleared (and logged once).

`CL_ParseCommandString` (`src/client_mp/cl_parse_mp.cpp`) whitelists exactly
`v bo1_waitnames "..."`: it parses the dvar name and copies the quoted value
(512-byte buffer) into `bo1_waitnames`. This is required because cgame only
applies server commands with its first snapshot; the waiting list is needed
before that. No other command is intercepted.

## Draw and latch

`SCR_DrawWaitNames(localClientNum)` (`src/client_mp/cl_scrn_mp.cpp`) is called at
the end of `SCR_DrawScreenField`, after the normal UI/cgame draws.

* Guarded by `zombiemode` and `cls.uiStarted`; it does nothing before
  `CA_LOADING`.
* It reads `bo1_waitnames`; an empty list leaves the screen black (no empty
  panel).
* It shows while `connstate < CA_ACTIVE`, or `CG_BO1IsHudDrawn()` is false, or
  `CG_SP_GetScreenFadeAlpha() >= 0.12f` (the black intro fade). Once the HUD has
  drawn and the fade is clear it latches `done` for that level, so later scripted
  fades or late joins cannot overlay gameplay.
* The latch resets when `connstate < CA_LOADING`, and when the cgame HUD latch
  goes true -> false (`CG_Init` on a new level).
* Geometry: a centred panel 320 virtual units wide (640x480 virtual space,
  `scrPlaceView[0]`), height `34 + 16*names`, thin light border, dark translucent
  fill. The header uses an accent colour, names are left-aligned white text via
  `UI_TextWidth`/`UI_DrawText`; the panel is `UI_FillRect` from `ui/ui_atoms.h`.
  Names longer than the panel are scaled down to fit. Ten rows fit at 800x600
  with no clipping.
* One log line is written when the panel starts showing, when the name list
  changes while it is up, and when it hides:
  `bo1_waitnames: shown t=.. conn=.. hud=.. names='...'` /
  `bo1_waitnames: hidden t=.. conn=.. hud=.. names='...'`. There is no per-frame
  spam.

The three small cgame hooks are the same validated ones from
`task14-loading-screen` (`373495d`), not a merge of that branch:

* `cg_draw_mp.cpp/.h`: `CG_BO1IsHudDrawn` / `CG_BO1ResetHudDrawn`, a latch in
  `CG_Draw2DInternal` (the existing `Sys_HeadlessNoteHud` refactor).
* `cg_main_mp.cpp`: `CG_BO1ResetHudDrawn()` in `CG_Init`.
* `cg_sp_hud.cpp/.h`: `CG_SP_GetScreenFadeAlpha`.

## Build

Incremental Win32 Release, exit 0 (log
`%TEMP%\opencode\t14b-build-1.log`):

```
$env:UCRTContentRoot='C:\Program Files (x86)\Windows Kits\10\'
cmake --build build --config Release
```

`build\Release\BO1Zombies.exe` = **11,489,792 bytes**, 2026-11-26 11:41:43
(previous mainline exe 11,485,696 bytes). Task 20/full rebuild was not run.

## Evidence

### 1p sanity — `t14b-1p-a`

Dedicated host, `bo1_expectedplayers 1`, one pure client at 800x600. Logs
`%TEMP%\opencode\t14b-1p-a-{host,c1}.log`; host and client exited 0.

```
host:   bo1_waitnames: 1 names (1 loading): 'Player 1'
client: bo1_waitnames: shown t=14945 conn=10 hud=0 names='Player 1'
client: bo1_waitnames: hidden t=17486 conn=10 hud=1 names='Player 1'
```

No `Com_ERROR:`, `BO1_HEADLESS ASSERT`, timeout or crash.

### 2p — `t14b-wait-c` (JPG)

Dedicated host, `bo1_expectedplayers 2`, `bo1_join_freeze_ms 20000`; headed
Player 1 at 800x600 and a headless Player 2 deliberately suspended in
`CS_CLIENTLOADING` for 20 s (`%TEMP%\opencode\t14b-2p.ps1`, temp-only).
Player 1 keeps the panel while Player 2 loads. Logs
`%TEMP%\opencode\t14b-wait-c-{host,p1,p2}.log`.

```
host: bo1_waitnames: 1 names (1 loading): 'Player 1'
host: bo1_waitnames: 2 names (1 loading): 'Player 1|Player 2'
P1:   bo1_waitnames: shown t=17845 conn=10 hud=0 names='Player 1|Player 2'
P1:   bo1_waitnames: hidden t=33949 conn=10 hud=1 names='Player 1|Player 2'
P2:   bo1_waitnames: shown t=32443 conn=10 hud=0 names='Player 1|Player 2'
host: task8_round start_of_round t=43150 rn=1 n=1 unfrozen=1
```

Player 2 resumed after the suspension and the round started after the panel
hid; no deadlock. No `Com_ERROR:`, `BO1_HEADLESS ASSERT`, `Timing out client` or
crash in any of the three logs. Host, Player 1 and Player 2 all exited 0.

Committed JPG: `docs/shots/task14b-waiting-list.jpg`, **800x600, 14,657 bytes**,
converted at quality 90 with `System.Drawing` from the real 800x600
PrintWindow frame `%TEMP%\opencode\t14b-wait-c-frames\t14b-wait-c_0048_f2.png`.
It shows the black loading screen with the centred panel, the exact lowercase
header `waiting for players to load:` and exactly two rows, `Player 1` and
`Player 2`; no other columns or text, nothing clipped.

### 10p — `t14b-10p-a`

Dedicated host + 10 pure clients on `zombie_cod5_prototype`,
`bo1_expectedplayers 10`, `bo1_join_freeze_ms 60000`
(`%TEMP%\opencode\t14b-10p.ps1`, temp-only). Host log
`%TEMP%\opencode\t14b-10p-a-host.log`:

```
bo1_waitnames: 10 names (10 loading): 'Player 1|Player 2|Player 3|Player 4|Player 5|Player 6|Player 7|Player 8|Player 9|Player 10'
dvar set task8_round start_of_round t=52650 rn=1 n=10 unfrozen=10
```

All ten names are distinct and in slot order; the round started with n=10. Host
and Players 1-10 all exited 0. Zero `Com_ERROR:`, `BO1_HEADLESS ASSERT`,
`Timing out client`, `Exceeded limit`; the only script errors were the 6 known
`_gameskill.gsc:573/578` lines (pre-existing Task 8 class). A 10p JPG was not
captured; the 2p JPG above is the committed UI evidence.

## Limitations

* English only; the header is fixed.
* A completely hung client cannot draw its own screen; the other clients see its
  name in the list.
* The server refreshes its list every 500 ms and re-sends an unchanged list
  every ~2 s while somebody is loading; a just-connected name can take up to
  ~2 s to appear on a client that is already past its first snapshot.
* The panel has no score/Ping/death columns by design (Task 19 owns the Ping
  column; Task 14's stage list and timeout text stay on its branch).
* The list is capped at 16 rows / 512 bytes; the current 10-player maximum is
  well below that.
* Task 20 (full build) and Task 21 (packaging) were not run and remain ON HOLD.
