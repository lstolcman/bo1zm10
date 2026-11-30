# Task 64 — a headed client joining a zombie listen host must not fail `EXE_CONFIGSTRINGMISMATCH`

Status: **DONE** (2026-11-30). Spec: `dev/tasks/task64-configstring-mismatch/task64-configstring-mismatch.md`.
Branch `main`, one commit `task64: ...` (not pushed). Release `dist\game\BO1Zombies.exe`
11,397,632 B, SHA-256 `36632B24161F24F628AF877E356FA47497677458F8948E7608FA7D8EB342D2CF`,
`version.txt` build `2026-11-30T10:36:09.3+00:00`, hash `a062766-dirty`.

## What happened

The Task 46 limitation and `todos/findings.md` item 2 describe a headed client that
fails to join a listen host with `CCS_ValidateChecksums` /
`EXE_CONFIGSTRINGMISMATCH`: the client reports its config-string checksum 685916579
against the server's -626359222 (reports `20261128-090052-43d2c7a-dirty-client`,
`20261128-091249-43d2c7a-dirty-client`, both ending on the
`com_constantconfigstrings.cpp(99)` `gametype[0]` assert).

This run reproduced it exactly on the Task 63 exe
(`B21A0ABAFAC85A39DD11D479188CF89808C2F825937F9073E23EB925638D5749`, version
`f384dee...-dirty`) with a headed listen host on `mp_array` and a headed boot
`+connect` client (`t64-ctl4`):

```
join  : Error: Could not load stringtable "mp/configStrings/configStrings_pc_mp_array_tdm.csv".
join  : CCS: CCS_LoadConstantConfigStrings ... mp_array_tdm.csv: 685916579
join  : Error: Our config string checksum 685916579 doesn't match the server's checksum -626359222
join  : Com_ERROR: EXE_CONFIGSTRINGMISMATCH
host  : CCS: CCS_LoadConstantConfigStrings ... mp_array_tdm.csv: -626359222
host  : Going to CS_ZOMBIE from 4 for Task64Guest due to EXE_DISCONNECTED
```

Logs: `build\run\t64-ctl4\host\main\console_mp.log` lines 9364 (`Server: mp_array`),
14052 (server table -626359222), 19192-19199 (gamestate for `Task64Guest`, checksum
-626359222), 21310 (client dropped); `build\run\t64-ctl4\join\main\console_mp.log`
lines 12254-12262 (missing table, 685916579, mismatch, `Com_ERROR`).

The same control on a **zombie map** (`CREATE MATCH` → `zombie_theater`, `t64-ctl2`)
did not fail: both sides report -615138843 and the client reaches `CS_ACTIVE`
(`CL_InitCGame 9.36 s`). The new `bo1_ccs:` diagnostic shows why: the zombie maps'
constant table is **empty** (`rows=0 cols=0`; the checksum is the asset-name hash),
so the database fallback and the real table have the same value set (none). Only a
non-empty table (the MP maps; `mp_array` has `rows=1243 cols=2`) exposes the
mismatch. Task 46's host had rotated to `mp_array` when the client joined, which is
exactly this case.

`map mp_array` on a live CREATE MATCH host (`t64-ctl3`) is suppressed by the Task 48
game-over latch (`bo1_gameover: server latch set (waiting for R, no map_rotate)`), so
the rotation case is reproduced with a headed `+devmap mp_array` listen host. The
server spawn path is the same `SV_SpawnServer` → `Com_LoadLevelFastFiles` →
`CCS_LoadConstantConfigStrings`.

## Root cause

`CCS_LoadConstantConfigStrings` builds
`mp/configStrings/configStrings_pc_<mapname>_<gametype>.csv` and calls
`StringTable_GetAsset` (`src/universal/com_constantconfigstrings.cpp:101-151`). The
file lives in the map fastfile. `CL_ParseGamestate` calls it at
`src/client_mp/cl_parse_mp.cpp:407` **before** `CL_InitCGame` reaches
`Com_LoadLevelFastFiles` (`src/client_mp/cl_cgame_mp.cpp:1131`, via
`CL_DownloadsComplete` at `src/client_mp/cl_main_mp.cpp:1963`). At that point the
map zone is not loaded, the database substitutes the default stringtable
(`mp/defaultStringTable.csv`), and the checksum is the fallback for the requested
name. The server, whose `SV_SpawnServer` loads the map before its table load
(`src/server_mp/sv_init_mp.cpp:649` then `:704-709`), has the real table; with a
non-empty table the checksums differ and `CCS_ValidateChecksums` drops the join.

The zombie maps have an empty table, so their fallback checksum equals the server's
(asset-name hash only) and those joins "worked" while never actually loading any
constant values.

## Fix

The table load and validation are deferred until the map fastfile is loaded, and the
constant strings the server omitted are refilled from the real table before
`CG_Init`:

- `src/client_mp/cl_parse_mp.cpp`
  - `CL_ParseGamestate` stores the gamestate mapname/gametype/server checksum,
    clears the constant table (no stale/default rows are copied into the
    gamestate) and marks the table pending. Demos keep the old immediate load and
    validation (`CL_LoadGamestateConstantTableNow`).
  - Every config-string write is recorded in `s_csPresent`; the server sends every
    constant row that differs from its table, so a present value always wins over
    the table.
  - `CL_ApplyDeferredGamestateConstantConfigStrings` (called by `CL_InitCGame`) loads
    the real table, validates the checksum against the stored server value, and
    rebuilds the gamestate string block in index order: sent strings are kept, and
    the omitted constant indices are filled from the table. Byte 0 stays 0
    (`CL_GetConfigString` returns it for an absent index), the 0x10000
    `MAX_GAMESTATE_CHARS` limit is checked again, and `CL_ParseMapCenter` is re-run
    because config string 13 can be a refilled constant.
- `src/client_mp/cl_cgame_mp.cpp`: `CL_InitCGame` calls the refill after the map
  fastfile load and before `CG_Init`; it also logs the map names, `svRunning` and
  `zoneLoaded` state.
- `src/client_mp/cl_main_mp.h`: the new function declaration.
- `src/universal/com_constantconfigstrings.cpp`: permanent `bo1_ccs:` diagnostic
  with map, gametype, requested file, resolved table name, rows/columns and checksum
  (a fallback was previously invisible).

The refill was chosen over preloading the map in `CL_ParseGamestate`: the preload
reuse asserted `cm_load_obj.cpp(1451)` `cm.mapEnts` (the `CL_ShutdownAll` /
`Com_Restart` between the parse and `CL_InitCGame` releases the zone's assets), and
unloading/reloading the level there would have loaded the map twice. The deferred
path keeps the normal single map load and the normal `CG_Init` asset state.

## Validation

Fixed build: `dist\game\BO1Zombies.exe` 11,397,632 B SHA-256
`36632B24161F24F628AF877E356FA47497677458F8948E7608FA7D8EB342D2CF`, `version.txt`
build `2026-11-30T10:36:09.3+00:00`, hash `a062766...-dirty`. Build log
`%TEMP%\opencode\t64-build.log`: 0 errors, no new warnings from the four changed
files (only the pre-existing project warnings).

### Mode B, headed listen host on `mp_array` (the Task 46 case)

`t64-fix6`: headed 640x480 `+devmap mp_array` listen host (`bo1_zombies 1`) plus a
headed boot `+connect 127.0.0.1:3074` client, `developer 1`.

| side | line | value |
|---|---|---|
| client | `build\run\t64-fix6\join\main\console_mp.log:16117` | `load map='mp_array' ... rows=1243 cols=2 checksum=-626359222` |
| client | `:16119` | `deferred checksums client=-626359222 server=-626359222` |
| client | `:16120` | `refilled 775 constant config strings, kept 481 sent values, dataCount=28455` |
| client | `:21272` | `CL_InitCGame: 22.76 seconds` |
| host | `build\run\t64-fix6\host\main\console_mp.log:14017` | server table `rows=1243 ... -626359222` |
| host | `:21484` | `Going from CS_CLIENTLOADING to CS_ACTIVE for Task64Guest` |

The 775 refilled rows are the constants the server omitted because they match its
table; the 481 kept values are rows the server sent because they differ. No
`EXE_CONFIGSTRINGMISMATCH`, no `Com_ERROR`. The client is in `mp_array`'s
`CHOOSE A TEAM` screen (mp_array is an MP map inside a zombie process), captured in
`docs/shots/task64-fixed-join-mparray.jpg` (client window at x=660; the host window
is the strip on the left).

### Mode B, headed listen host on `zombie_theater` (regression)

`t64-fix7`: same CREATE MATCH navigation as the pre-fix control (`Zombies → Online
→ CREATE MATCH → Start Match`), headed boot-connect client at x=660.

| side | line | value |
|---|---|---|
| client | `build\run\t64-fix7\join\main\console_mp.log:16305` | `load map='zombie_theater' ... rows=0 cols=0 checksum=-615138843` |
| client | `:16307` | `deferred checksums client=-615138843 server=-615138843` |
| client | `:16308` | `refilled 0 constant config strings, kept 884 sent values, dataCount=21681` |
| client | `:17795` | `CL_InitCGame: 8.83 seconds` |
| host | `build\run\t64-fix7\host\main\console_mp.log:28854` | `Going from CS_CLIENTLOADING to CS_ACTIVE for Task64Guest` |

Both windows are in the theater world: `docs/shots/task64-fixed-join-theater.jpg`
(host on the left, joined client on the right). No mismatch, no assert, no crash
folder. The zombie table is empty, so the refill count is 0, as expected.

### HTA dedicated join (control)

`t64-hta` (`%TEMP%\opencode\t63-hta.ps1`, `build\run\t64-hta`): dedicated
`zombie_pentagon` host + HTA `Server Join` client. The client log
`build\run\t64-hta\client-new.log:12358` has `bo1_ccs: gamestate ...
serverChecksum=-1584606261`, `:16297-16299` the real (empty) pentagon table
`rows=0 ... -1584606261` with `deferred checksums client=-1584606261
server=-1584606261`, and `:17767 CL_InitCGame: 8.36 seconds`. The host saw
`SV_DirectConnect: 1`, `CS_CONNECTED -> CS_CLIENTLOADING`, `task8_join_window closed
n=1/1`, `start_of_round n=1`; no `EXE_CONFIGSTRINGMISMATCH`/`Com_ERROR`. The known
Task 63 HTA stall remains (host never logs `CS_ACTIVE` for the join within 120 s),
unchanged by this task. `launcher_server.json` was restored.

### Crash folders

Checked before the run and after each final run
(`C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps`). The final build's runs
(`t64-fix6`, `t64-fix7`, `t64-hta`) created none. Two reports come from rejected
intermediate builds and are kept as evidence:

| report | content | source |
|---|---|---|
| `20261130-110346-a062766-dirty-client` | `cm_load_obj.cpp(1451)` `cm.mapEnts` | preload-reuse attempt: reused the gamestate-loaded zone after `Com_Restart` released its assets |
| `20261130-111832-a062766-dirty-client` | `!cls.gameState.stringData[0]` (retail `cl_cgame_mp.cpp(850)`) | first refill attempt without reserving byte 0 |

Both causes are fixed (the deferred path and `newCount = 1`).

## Files

- `src/client_mp/cl_parse_mp.cpp` — deferred table state, presence tracking, refill.
- `src/client_mp/cl_cgame_mp.cpp` — refill call after the map fastfile load.
- `src/client_mp/cl_main_mp.h` — declaration.
- `src/universal/com_constantconfigstrings.cpp` — `bo1_ccs:` diagnostic.
- `docs/shots/task64-fixed-join-theater.jpg` — fixed client in the theater world.
- `docs/shots/task64-fixed-join-mparray.jpg` — fixed client in mp_array's team select.
- Logs: `build\run\t64-ctl{2,3,4}\*`, `build\run\t64-fix{6,7}\*`,
  `build\run\t64-hta\*`; copies `%TEMP%\opencode\t64-*.log`.
- Harness: `%TEMP%\opencode\t64-modeb.ps1` (CREATE MATCH/`+devmap` host + headed
  boot-connect joiner), `t64-build.cmd` (VsDevCmd x86 + git on PATH + the Release
  script).

## Limitations

- The zombie maps' constant tables are empty (`rows=0`), so for a plain zombie map
  the fix changes only **when** the table is loaded/validated (after the map) and
  keeps the existing checksum; the visible fix is on a non-empty table such as
  `mp_array` (the Task 46 rotation case).
- The `mp_array` client reaches `CS_ACTIVE` and the map's CHOOSE A TEAM screen, not a
  playable MP round (a zombie-mode process on an MP map); "both play" is shown on
  `zombie_theater` (`task64-fixed-join-theater.jpg`).
- A mismatch now drops the client **after** the map fastfile load instead of before
  it (the error text/screen is unchanged); a failed join costs the map load first.
- The console `connect` route (Task 46's route) was not re-run; the boot `+connect`
  route and the HTA join were. The HTA join still ends in the known Task 63
  never-`CS_ACTIVE` stall on the dedicated host.
- The join screenshots use `CopyFromScreen`; the final joiners are at x=660 so their
  window is not covered by the host. The HUD/scoreboard was checked visually only
  (no `gametype[0]` assert, no crash, no `Com_ERROR`); a dedicated 10-player soak
  was not part of this task.
- The `techrope_global_black is missing TECHNIQUE_BUILD_FLOAT_Z(1)` /
  `..._missing TECHNIQUE_NONE(255)` line at the bottom of the world frames is a
  pre-existing material warning, not a Task 64 error.
