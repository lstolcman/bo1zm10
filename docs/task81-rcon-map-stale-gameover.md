# Task 81 - RCON `map` leaves clients on a stale game-over scoreboard

**Status: DONE (2026-12-17).** Branch `fix/gameover-map-state` from `main`
`743bda48a07586b0a9fa6c73904b27652caa8c26`; Task 81 commit `16caa2f`
(`task81: reset client game-over UI on map changes`) plus the handoff state
record, not pushed. All final validation used **zombie maps only**; no MP map
was loaded.

## What happened

After a 3-player zombie game over on `zombie_cod5_sumpf`, RCON
`map zombie_cod5_factory` made the clients reload the new map while still
drawing the old intermission scoreboard and `Press R to restart` hint. The
server logged `bo1_quickrestart: the game is not over` when R was pressed on
the new level, so R could not clear the stale screen and the server had to be
restarted.

On a full map load `SV_SpawnServer` sends `loadingnewmap` and `G_InitGame`
resets the server level latch in `G_SP_ResetLevelExit`, but no `M 0` is sent.
Client-side `s_bo1GameOver` (`src/cgame_mp/cg_servercmds_mp.cpp`) and the hint
latch/cached caption state (`src/cgame/cg_sp_hud.cpp`) are module statics that
survive `CL_InitCGame`/`CG_Init`, same-map cgame restart and reconnect. Only
`CG_BO1SetGameOver(false)` or `CG_MapRestart` cleared the client state, and a
full RCON `map` runs neither.

## Conditions and root cause

- Windows 10 19044 x64, Release x86 build; 3 headed Windows clients (640x480,
  `nosnd`, `bo1_pureclient 1`, `fs_mods kbcoop,task8shots`).
- Servers: native Windows stock `BO1Zombies.exe +set dedicated 1` and the same
  full Windows executable under Wine 10 on the Debian 13 LXC
  (`192.168.100.113`, 3.5 GB RAM/no swap during validation, fresh exe copied
  from this branch, SHA-256
  `88328A584FC205715D18163BB0AC356AD66C46F76B3386FEDFF27BDE0B5A2954`,
  banner `743bda4-dirty 2026-12-16T22:42:46Z Release Win32`).
- Confirmed code path: `SV_Map_f` -> `SV_SpawnServer` -> `G_SP_ResetLevelExit`
  clears server state without notifying clients; `ClientBegin` only sent
  `M 1` for joiners while game over, never `M 0` for a fresh level; clients
  kept `s_bo1GameOver`, the hint first-frame latch and cached captions across
  the map change.

## Fix

- `src/cgame_mp/cg_servercmds_mp.{h,cpp}`: new shared
  `CG_BO1ResetGameOverState(localClientNum)` resets `s_bo1GameOver` and calls
  `CG_SP_ResetGameOverHint` (which resets the hint latch and cached
  end-screen captions). `CG_BO1SetGameOver(false)` and `CG_MapRestart` use
  it. Task 82 can extend this single helper with any further state.
- `src/cgame_mp/cg_main_mp.cpp`: `CG_Init` resets the game-over UI state on
  every cgame init.
- `src/client_mp/cl_cgame_mp.cpp`: `CL_RestartCGame` calls the helper on a
  same-map cgame restart.
- `src/client_mp/cl_main_mp.cpp`: `CL_Disconnect` and
  `CL_SetupForNewServerMap` call the helper on teardown/reconnect/new-map
  setup.
- `src/client_mp/g_client_mp.cpp`: `ClientBegin` sends reliable `M 0` to a
  client entering a fresh SP/zombie level (when the server latch is clear),
  so every reloaded client drops previous-level game-over UI. A joiner while
  the server is really in game over still gets `M 1`.

The wait-for-R policy, `missionfailed` handling, `map_rotate` suppression in
game over and the Task 48 zero-player dedicated rule were not changed; those
belong to Task 82. No DB/fastfile loading code was changed.

## Validation

Harness: `%TEMP%\opencode\task81\t81.ps1` (evidence logs/screenshots in
`%TEMP%\opencode\task81\<run-tag>\`; every run has `harness.log`,
`PASS-FAIL.txt`, `rcon-*.txt`, `clients\clientN-console_mp.log`, and PNG
PrintWindow screenshots). Release client and Windows dedicated/server target
were built from the branch with the `COMPILING.md` options; the LXC Wine run
used the fresh exe from the same `build-dist\Release` build.

| Run (tag) | Server | Result | Key exact PASS lines |
|---|---|---|---|
| `win-case1-final` | Windows stock `+set dedicated 1` | **15 PASS / 0 FAIL** | `PASS: case1 3 clients enter game over on zombie_cod5_sumpf`; `PASS: case1 client 1..3 clean new-level UI - init=True m0=True staleFrame=False staleHint=False comerr=False mapOk=True`; `PASS: case1 fresh round after RCON map (no R press) - start_of_round=True`; `PASS: case1 server has no bo1_quickrestart: the game is not over`; `PASS: regression client 1 R forwarded to server`; `PASS: regression server restarts via fast_restart`; `PASS: regression fresh round after R restart - start_of_round=True` |
| `wine-case1-final` | Wine 10 / Debian 13 LXC | **15 PASS / 0 FAIL** | Same 15 case1 + R regression PASS lines; RCON `map zombie_cod5_factory` -> 12212-byte response; all 3 clients reload clean |
| `win-case2-final` | Windows stock | **10 PASS / 0 FAIL** | `PASS: case2 clients reload zombie_cod5_asylum during normal play`; `PASS: case2 client 1..3 clean new-level UI ... staleFrame=False staleHint=False`; `PASS: case2 fresh round after RCON map - start_of_round=True`; `PASS: case2 same-map client 1..3 clean new-level UI`; `PASS: case2 same-map restart fresh round - start_of_round=True` |
| `wine-case2-final` | Wine LXC | **10 PASS / 0 FAIL** | Same 10 case2 PASS lines; normal-play `map zombie_cod5_asylum` and repeated same-map RCON map both clean |
| `win-case3-final` | Windows stock | **7 PASS / 0 FAIL** | `PASS: case3 map commands sent while client 3 loading/rapidly - 3 maps sent 800 ms apart`; `PASS: case3 clients reach final map zombie_theater`; `PASS: case3 client 1..3 clean new-level UI ...`; `PASS: case3 clean fresh round on final map - start_of_round=True`; `PASS: case3 server has no bo1_quickrestart: the game is not over` |
| `wine-case3-final` | Wine LXC | **7 PASS / 0 FAIL** | Same 7 case3 PASS lines (client 3 still loading observed; maps factory -> asylum -> theater) |
| `win-listen-final` | Windows listen host CREATE MATCH | **11 PASS / 0 FAIL** | `PASS: listen host CREATE MATCH starts zombie_theater`; `PASS: listen host+joiners enter game over - roundPlaying=True`; `PASS: listen host+joiners reload zombie_cod5_factory`; `PASS: listen map reload leaves clean client UI`; `PASS: listen reconnect/new joiner clean UI - load=True active=True m0=True stale=False`; `PASS: listen host has no bo1_quickrestart: the game is not over` |
| `win-extra-final2` | Windows stock | **18 PASS / 0 FAIL** | `PASS: extra map_restart client 1..3 clean reload UI - event=CL_InitCGame: 11.xx seconds m0=True staleFrame=False staleHint=False mapOk=True comerr=False`; `PASS: extra explicit map zombie_cod5_factory clients reload`; `PASS: extra map_rotate rotation queue is zombie-only`; `PASS: extra map_rotate selected next zombie map zombie_cod5_asylum`; `PASS: extra map_rotate client 1..3 clean new-level UI ...`; `PASS: extra map_rotate fresh round and no game-over UI` |
| `wine-extra-final` | Wine LXC | **18 PASS / 0 FAIL** | Same 18 extra PASS lines; RCON `map_rotate` response: `"sv_mapRotation" is:"map zombie_cod5_asylum map zombie_cod5_sumpf"` and `Setting map: zombie_cod5_asylum.` |

Additional checks in every final run:

- Every server log (`server-home\main\console_mp.log`, or
  `server-console_mp.log` for Wine, and `host\main\console_mp.log` for listen)
  contains **0** `bo1_quickrestart: the game is not over` lines and **0**
  `Com_ERROR` lines; copied client logs also contain 0 `Com_ERROR`.
- All tested maps were `zombie_cod5_sumpf`, `zombie_cod5_factory`,
  `zombie_cod5_asylum`, `zombie_theater`; the map_rotate rotation queue was
  explicitly set to zombie maps only. No `mp_array`/MP map was loaded.
- Screenshots reviewed: `wine-case1-final\case1-gameover-c1.png` (scoreboard +
  `Press R to restart`), `wine-case1-final\case1-after-map-c1.png` (fresh
  factory round), `wine-extra-final\extra-maprotate-c1.png` (fresh asylum
  round), `win-listen-final\listen-after-map-host.png` (clean listen-host
  factory view).
- RCON command evidence is saved in each run folder's `rcon-*.txt`; the
  map_rotate response explicitly shows the zombie-only rotation and selected
  map. No RCON `map` path hung or left a stale scoreboard/hint in any final
  run.

### Crash observed during an earlier extra run (classified unrelated)

`C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps\20261217-102023-743bda4-dirty-client`
(zip extracted to `%TEMP%\opencode\task81\crash-20261217-102023\`)

- Build `743bda4-dirty`; role client; map `zombie_cod5_asylum`; crash during
  the first `win-extra-final` run while client 2 loaded `zombie_cod5_asylum`
  after `zombie_cod5_factory` on `map_rotate`.
- Signature: `BO1_HEADLESS ASSERT: db_assetnames.cpp(691): name` ->
  `Name "(null)" not found for asset type material`; then
  `0xC0000005` read at `0x00000000` at `0x006D694F`
  (`BO1Zombies.exe+0x2D694F`).
- Symbols from the matching build PDB (`llvm-symbolizer`): fault in
  `DB_LinkXAssetEntry`, caller `DB_AddXAsset` -> `Load_MaterialHandle` ->
  `Load_GfxWorld` -> `Load_XAssetHeader` -> `DB_LoadXFileInternal` ->
  `DB_TryLoadXFileInternal` -> `DB_TryLoadXFile` -> `DB_Thread` ->
  `Sys_ThreadMain`. The crash happens inside the fastfile DB worker while
  `Com_LoadLevelFastFiles` loads `zombie_cod5_asylum`, before
  `Setting state to CA_LOADING in CL_InitCGame` and before any Task 81 cgame
  reset code (`CG_Init`/`CG_MapRestart`/`CL_RestartCGame`) runs. The
  client log shows the previous `zombie_cod5_factory` fastfile unloading and
  the new asylum fastfile loading; no `Com_ERROR` preceded it.
- Treated as an unrelated pre-existing intermittent fastfile/asset-name DB
  worker crash, not caused by Task 81 (no DB/fastfile code changed; the
  repeat `win-extra-final2` and `wine-extra-final` both loaded `zombie_cod5_asylum`
  cleanly on all three clients, 18/18 PASS). Recorded as a follow-up; no code
  change in Task 81.

## Files / evidence

- Changed source: `src/cgame_mp/cg_servercmds_mp.{h,cpp}`,
  `src/cgame_mp/cg_main_mp.cpp`, `src/client_mp/cl_cgame_mp.cpp`,
  `src/client_mp/cl_main_mp.cpp`, `src/client_mp/g_client_mp.cpp`.
- Docs/registry: this file, task 81 spec Result section,
  `dev/tasks/README.md` Task 81 row, `handoff.md` Current state.
- Evidence root: `%TEMP%\opencode\task81\` (final runs listed above;
  `%TEMP%\opencode\task81\t81.ps1`; crash extract in
  `%TEMP%\opencode\task81\crash-20261217-102023\`).
- LXC test servers were started one at a time from the fresh exe and all
  task81 Wine processes were stopped after each run; the existing production
  Wine server on port 29000 was not touched. Test run directories remain
  under `/opt/bo1zm-wine-server/runs/` and are inert.

## Limitations

- Dedicated RCON map tests exercise `CG_Init` / `CL_SetupForNewServerMap`
  resets; the same-map `CL_RestartCGame` path is code-covered and the
  `CL_Disconnect` reset is wired on teardown, but a same-process reconnect
  while keeping the old client process was not reproduced on the dedicated
  tests (Task 82 has the headed reconnect cases A/B/C on this branch).
- `map_rotate` was tested in normal play with a zombie-only queue; game-over
  `map_rotate` remains intentionally suppressed by the Task 48 wait-for-R
  policy (unchanged here; Task 82 owns the canonical latch/empty-reset work).
- Listen-host CREATE MATCH smoke was run on the native Windows host; the LXC
  Wine dedicated tests covered dedicated server mode only.
- The unrelated intermittent `DB_LinkXAssetEntry`/material-name crash above
  remains a separate follow-up; the repeat runs passed cleanly.
