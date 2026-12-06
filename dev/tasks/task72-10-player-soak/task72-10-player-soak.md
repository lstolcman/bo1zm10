# Task 72 - 10-player multiplayer soak on every map + NaN assert audit

Status: TO BE STARTED

Branch: `69-70-dedicated-server` (after task 71)

## Goal

Prove the dedicated server survives long 10-player games on **every** map, on
**both** the Windows and the Linux server, and audit the non-fatal
`dobj_skel`/`cm_trace` NaN asserts by comparing Windows against Linux.

The owner's instruction: 10 players, each types `/god` (with the leading slash),
zombies must be unable to kill them, 20 minutes in-world per map, and the server
must still be healthy afterwards.

## Map set (authoritative: `dist\Server Host DEDICATED LAN.hta`)

11 entries:
`zombie_cod5_prototype`, `zombie_cod5_asylum`, `zombie_cod5_sumpf`,
`zombie_cod5_factory`, `zombie_theater`, `zombie_pentagon`,
`zombie_cosmodrome`, `zombie_coast`, `zombie_temple`, `zombie_moon`,
`zombietron`.

22 runs total (11 maps x Windows and Linux), 20 minutes in-world each after all
10 clients are `CA_ACTIVE`. This is a multi-hour run; build it resumable.

## Players

- 10 headless client processes (`BO1Zombies.exe` with `tools\headless.ps1`
  `-Client -RunDir build\run\soak\<map>\<n>`), each with a unique
  `+set name PlayerN`, `+connect <server>:<port>`, `+set logfile 2`, low fps
  (`-ClientMaxFps` 10-15) so the server and 10 clients fit on the 6-core host.
- `/god`: typed in the real console the engine strips a leading `/` or `\` in
  `src\client\cl_keys.cpp:519-522`, but the scripted path
  (`bo1_clientCommands` -> `Cbuf_AddText`, `src\win32\win_main.cpp:685-693`)
  does **not**. Make the scripted path behave exactly like typing: strip one
  leading `/` or `\` before `Cbuf_AddText` (guarded to the headless client
  path). Then `+set bo1_clientCommands "5000:/god"` is a faithful "player typed
  /god".
- Acceptance per player: the server receives the `god` client command
  (`Cmd_God_f`, `src\game_mp\g_cmds_mp.cpp:1282`, toggles `FL_GODMODE`), the
  client log shows the god-mode confirmation, and no player dies during the
  20 minutes (no `GAME_` death lines / no respawn).
- The server must show 10 connected players in `status`/`bo1_getplayers`.

## Runs

For each map and platform:

1. Start the server (Windows: `bo1zombies_dedicated.exe +exec dedicated.cfg
   +set sv_maxclients 10 +set net_port 29<map-index>`; Linux: the ELF binary
   through WSL with the same args and the symlinked `~/bo1-run`).
2. Start the 10 clients staggered, each with a distinct `+set name`, and wait
   until the server reports 10 players `CA_ACTIVE` (or a hard timeout, recorded
   as a FAIL for that map).
3. Once all 10 are active, start the 20-minute timer. Every 2 minutes append a
   sample to the result file: server `status` summary, player count, zombie
   count if available, free memory, assert counts.
4. At the end take final evidence (`status`, `bo1_getplayers`, `map`), then stop
   the clients and the server with `quit`.
5. Record for each run: map, platform, time to full lobby, in-world minutes,
   max players, max zombies, deaths, `Com_ERROR`, asserts (including the NaN
   ones), peak server RSS, and log paths.

Logs and the result table live under `%TEMP%\opencode\t72\<platform>\<map>\`
and `build\run\soak\...`; the summary table goes into
`docs/task72-10-player-soak.md`.

## NaN assert audit

The task 70 Linux run logged non-fatal `dobj_skel.cpp(461)` and `cm_trace` NaN
asserts (510 in the 60 s sample). Do this before the long matrix:

1. Reproduce both asserts on one map on Windows and on Linux with the same
   client count, and capture the full assert lines plus surrounding log.
2. Compare counts and stacks per map; classify each assert: (a) present on both
   platforms -> pre-existing engine behaviour, document and do not mask;
   (b) Linux-only -> investigate layout/math differences
   (`-malign-double`, x87 vs SSE, uninitialised POD globals/vtables, the
   `__thiscall` class of fixes), find the mechanism, fix it if it is real, and
   rerun the affected map.
3. Do not silence asserts by removing them; only fix genuine causes. Document
   every decision with file:line.

## Harness to write

`tools\soak10.ps1` (host side):
- `-Platform windows|linux`, `-Maps a,b,c`, `-Minutes 20`, `-Players 10`,
  `-Resume` (skip runs already marked PASS in the results file).
- Starts/stops the server, starts/stops 10 headless clients via
  `tools\headless.ps1 -Client -RunDir ...`, waits for the lobby, samples, and
  writes a machine-readable result line per run.
- Must be re-runnable, must not copy game assets, must not touch the owner's
  desktop (headless private desktops only), must clean up its own processes.

## Acceptance

- All 11 maps on Windows and all 11 on Linux complete 20 in-world minutes with
  10 god-mode players, or the exact failing maps are recorded with evidence.
- Server stays responsive (`status` answers) after each 20 minutes; no
  `Com_ERROR`/crash; memory does not grow without bound (report start/end RSS).
- NaN asserts classified per platform; real Linux-only causes fixed and
  re-verified; pre-existing Windows ones documented.
- `docs/task72-10-player-soak.md` with the full table, the assert audit and the
  limitations; task 72 row updated.

## Out of scope

Task 71 (curl/CA/Debian), packaging, client changes beyond the `/` strip.

---

## Result / detailed summary

**IN PROGRESS (2026-12-06).** Harness, `/god` path, dedicated shutdown fixes
and the NaN assert fix are committed; the 22-run matrix is running detached.
Task 72 becomes DONE only when every one of the 22 rows is a real PASS.

### Commits (branch `69-70-dedicated-server`, not pushed)

- `231c431` task72: match the console in scripted client commands and pure clients
- `8855b47` task72: keep god mode through spawn and log the god client command
- `45b9945` task72: stop the dedicated server from crashing on client drop/quit
- `f13ed3c` task72: implement ConvertQuatToMat in the dedicated build
- `c6f922e` task72: add the 10-player dedicated soak harness
- `f79e474` task72: add the per-map matrix watchdog driver
- `da775c4` task72: give the dedicated build the real primary light accessors
  (asylum/sumpf `SP_light` map-load crash, crash reports 03:23:33/03:23:46)
- `8062eed` task72: give the dedicated build the real `CG_AllocAnimTree`
  (coast/temple/moon/zombietron `XAnimCreateTree` map-load crash)
- `a40c05c` task72: make the matrix driver honor its own results file
- `ebf6473` task72: let a later PASS supersede an earlier matrix FAIL
- `355e16e` task72: test clients scriptvars 2 + non-fatal asserts
- `8990f6b` task72: ignore setdstat on the dedicated server (moon lobby crash)
- `c58fae8` task72: accept zombietron's custom zero-score lobby
- `fc915c4` task72: use the 11-bit entity range for pentagon on both sides

### Harness

`tools\soak10.ps1` plus `tools\wsl-soak-server.sh`; exact command in
`docs/task72-10-player-soak.md`. Results:
`build\run\soak\results.txt` (`RESULT;...` per run, `-Resume` skips only
PASSes with at least the requested minutes/players). Evidence:
`%TEMP%\opencode\t72\<platform>\<map>\`.

### Assert audit (done)

- Windows 10 players, 5 min: 0 asserts.
- Linux 10 players, 5 min, pre-fix: 27,561 asserts, sites
  `dobj_skel.cpp(406/461/701)` and `cm_trace.cpp(1939/1970)`; task 70's
  1-client sample had the same site family (1,680 in about 60 s).
- Mechanism: `dedicated_stubs.cpp` had an empty `ConvertQuatToMat`; the
  caller's 3x3 axis matrix stayed uninitialised. Linux stack garbage was
  non-finite, so bone transforms became NaN; Windows stack happened to be
  finite. `-mfpmath=sse` made it worse (81,990 in 2 min), so x87/SSE was not
  the cause.
- Fix: the real quaternion-to-matrix body is in the dedicated build. Linux
  10 players, 2 min after the fix: 0 asserts. The assert checks were not
  removed.

### `/god`

The scripted `bo1_clientCommands` path now strips one leading `/` or `\` like
the console. `Cmd_God_f` accepts a connected pre-spawn client and
`ClientSpawn` keeps `FL_GODMODE`; the server logs
`bo1_god: client N on flags 0x...` per slot. A 10-client run has ten god-on
lines, ten players at score 500, and 0 deaths.

### Matrix

See `docs/task72-10-player-soak.md` for the live table. The authoritative
results are `build\run\soak\results-clean.txt`; the older `results.txt` is
raw debugging evidence (two drivers overlapped once). The detached driver is
`tools\soak10-matrix.ps1 -ResultFile build\run\soak\results-clean.txt` (PID
in `%TEMP%\opencode\t72\matrix.pid`, progress
`build\run\soak\matrix-status.txt`, log
`%TEMP%\opencode\t72\matrix-clean-out.log`). If the session ends, re-run the
same command; it skips PASSes and writes FAIL only when a run really failed.

Known failing rows at 10:24 local: Windows `zombie_pentagon` (1022-entity
limit), `zombie_coast` (client script-variable pool), `zombie_temple` (client
fatal NaN assert + 67k non-fatal server asserts), `zombie_moon`
(`GScr_SetDStat` null), `zombietron` (score-0 gate); all five now have
fixes/settings and need a `-Resume` re-run. Linux: `zombie_cod5_prototype`
(no clients; transient slot contention), `zombie_pentagon` (9/10 lobby; the
11-bit server loads but one client stalls and the server hitches 3.8-4.5 s);
asylum/sumpf/factory/theater PASS; cosmodrome..zombietron still running.
Task 72 is not DONE until the re-run resolves these rows.
