# Task 65 — listen-host `cg_snapshot_mp.cpp(1210) ci->attachedVehEntNum != 0`: verification result

Date: 2026-11-30. Status: **DONE (verification only, no code change)**.
Baseline: `main` `902c99f` (Task 64). One commit. Source note (reference only):
`todos/bugs/listen-host-attachedvehentnum-assert.md`. Spec:
`dev/tasks/task65-attachedveh-assert/task65-attachedveh-assert.md`.

## Verdict

The reported assert did **not** fire on the current tree. Four headed listen-host
runs on `zombie_cod5_prototype` in round 2 (A1, A2, A3, B3) and two
`/map_restart` reconnect storms (B1, B2) produced:

- no `cg_snapshot_mp.cpp(1210)` / `ci->attachedVehEntNum` text in any host log;
- no new `Documents\BO1Zombies\crashdumps` folder;
- the host stayed alive; A1 and B3 reached **9/9** joiners `CS_ACTIVE`, A2/A3
  reached 8/9 (one known client-load timeout each, explained below), and the
  active joiners spawned and played.

`ClientConnect` was therefore **not** changed. The cgame assert and the
`bo1_assert_nonfatal` default were left untouched.

## Conditions and runs

Common: headed 640x480, Mode B listen host via Zombies -> Online -> CREATE
MATCH -> Start Match, `zombie_cod5_prototype` (set with
`/set ui_mapname zombie_cod5_prototype` before Start Match), `sv_maxclients 10`,
`com_maxclients 10`, `bo1_expectedplayers 1`, `bo1_late_join_mode 1`,
`developer 1`, `sv_cheats 1`, no `bo1_assert_nonfatal`.

Two Release builds of the same `902c99f-dirty` source were used. The owner deleted
the first build tree between runs; after that, `dist\_COMPILE_RELEASE.bat` rebuilt
from scratch:

- A1/A2/A3/B1/B2: `dist\game\BO1Zombies.exe` SHA-256
  `AB01831E7C3FA1EDC99189AE916AED7737714CB48574B5CE6DDEE2164F98A6DF`,
  `version.txt` build `2026-11-30T11:03:14.6+00:00`, banner
  `BO1Zombies Build 2026-11-30 12:02:35 (902c99f)`.
- B3 (after the rebuild): SHA-256
  `207CC790BE6BCB0C5925347B021815048995219C036C30008948F02246A1D7F9`,
  `version.txt` build `2026-11-30T12:48:07.0+00:00`, banner
  `BO1Zombies Build 2026-11-30 13:45:59 (902c99f)`.

The host is alone in round 2 before the burst. A test-only round-advance mod in
the ignored `dist\game\mods\task65round` tree ended round 1: after 20 s it cleared
`level.zombie_total` and killed the live axis actors, so the retail round ended and
round 2 started. The mod is not committed; it never touches client state.

| Run | Joiners launched | `CS_ACTIVE` | Host | Assert / crash folder |
|---|---|---|---|---|
| `t65-reproA1` | 9, 0.8 s apart | **9/9** | alive, all ten `ss=playing` in round 2 | none |
| `t65-reproA2` | 9, 0.8 s apart | 8/9; j9 timed out at `CS_CLIENTLOADING` (state 4) | alive, round 2, 9 players | none |
| `t65-reproA3` | 9, 0.8 s apart | 8/9; j2 timed out at `CS_CLIENTLOADING` (state 4) | alive, round 2, 9 players | none |
| `t65-reproB1` | 9, then `/map_restart` | 9/9 before restart; all ten `CS_CONNECTED -> CS_CLIENTLOADING` after it | alive at the 90 s check; Not Responding during the re-init | none |
| `t65-reproB3` (rebuilt exe) | 9, then `/map_restart` | **9/9** before restart | alive; unresponsive ~11 s during the re-init, then recovered | none |

Exact Repro A lines are in `docs/task65-reproA-lines.txt`: `Server:
zombie_cod5_prototype`, `task8_round start_of_round ... rn=2`,
`SV_DirectConnect: 9`, nine `Going from CS_CLIENTLOADING to CS_ACTIVE for
Task65J*`, nine `kbcoop_join_spawn ... reveal_ms=1500`, and
`task8_probe/task8_probe2 n=10 rn=2` all `ss=playing h=100`. That is the
report's pre-spawn window exercised on the current build; nothing asserted.

The valid nine-active bursts are **A1 (9/9)** and **B3 (9/9, rebuilt exe)**.
A2/A3 are supplementary 8/9 runs; their missing client is explained below, not
counted as a nine-joiner pass. In A1 and B3 the assert window was actually
exercised for all nine: the host log has nine `Going from CS_CLIENTLOADING to
CS_ACTIVE for Task65J*` lines, nine `kbcoop_join_spawn ... reveal_ms=1500`
lines (the 1500 ms pre-spawn hold), and `task8_probe n=10 rn=2` listing the host
plus all nine joiners. The host cgame parsed those snapshots; nothing asserted.

Repro B1 used `/map_restart` on the host console. The host log shows
`SV_ReconnectClients`-style reconnects for all ten clients
(`Going from CS_CONNECTED to CS_CLIENTLOADING`), followed by
`bo1_ccs: gamestate ...`, `CL_InitCGame` and the Task 64 deferred refill
(`deferred checksums client=-2017597643 server=-2017597643`,
`refilled 0 ... kept 767`). No assert/crash. The host window did go to
**"(brak odpowiedzi)" / Not Responding** during the map re-init; see the separate
open issue below.

## HTA launcher check

`t65-hta` (first build, 12:03): `dist\Server Host.hta` dedicated booted
`zombie_pentagon` (`Server: zombie_pentagon`, `bo1_level_restart "0"`) and
`dist\Server Join.hta` connected (`SV_DirectConnect: 1`,
`CS_CONNECTED -> CS_CLIENTLOADING`, client `CL_InitCGame 8.37 seconds`, no
`Com_ERROR`). The host never logged `CS_ACTIVE` within 120 s: the known Task
63/64 HTA client-load stall, unchanged. `launcher_server.json` was restored by
the harness.

## Why the zero does not reach the host cgame on this tree

The note's root cause is still true at the source: `ClientConnect` memsets the
client and only restores `sess.cs.clientIndex`, so `attachedVehEntNum` starts at
0 (`src/client_mp/g_client_mp.cpp:427`, `:446`). It becomes 1023 at
`ClientSpawn` (`:644`) and in `G_UpdateClientInfo`
(`src/game_mp/g_active_mp.cpp:2404-2408`).

The missing piece in the note is **when `G_UpdateClientInfo` runs**:

- `G_RunFrame` calls `ClientEndFrame` for **every in-use client entity**, not only
  for spawned players (`src/game_mp/g_main_mp.cpp:3567-3609`).
- `ClientEndFrame` calls `G_UpdateClientInfo` unconditionally before the
  `CON_CONNECTED` / session-state branches
  (`src/game_mp/g_active_mp.cpp:2535`).
- `ClientConnect` calls `G_InitGentity` (sets `r.inuse = 1`) and `ent->client`
  before it returns (`src/client_mp/g_client_mp.cpp:442-445`).

Therefore the first `G_RunFrame` after a connect writes 1023, many frames before
the client can reach `CS_ACTIVE` (which needs the gamestate round trip and the
first usercmd, `src/client_mp/sv_client_mp.cpp:1851-1872`). The 1500 ms
`bo1_join_reveal_ms` hold only delays the *spawn*; it does not leave the field
zero, because `ClientEndFrame` already ran. Task 61's snapshot sanitization
(`src/server_mp/sv_snapshot_mp.cpp:2292-2297`) only needs to cover rows below
`CS_ACTIVE`; for a `CS_ACTIVE` row the normal game state already carries 1023.

The old report's snapshot held exactly clients 1..9 with the newest at 0. That is
consistent with a path where the slot was in the snapshot but not in
`G_RunFrame`'s `0..level.maxclients-1` set (the report's host slot 1 / joiner
slot 10 predates Task 60's listen-slot accounting), or a same-frame snapshot
before the first `ClientEndFrame`; neither path was observed on this tree. The
assert was not weakened to prove this.

## Why one joiner timed out in the 9-client burst (A2/A3, and the B2 j9 shape)

Exact lines: `docs/task65-timeout-lines.txt`.

The timed-out client was **not** stuck before `CL_InitCGame` and was **not** dropped
by the assert. Both captured cases completed the map load and then stalled in the
client's `LOADING... clients` media/UI phase:

- `t65-reproA2`, `Task65J9`:
  - host: `SV_DirectConnect: 9`, `Going from CS_CONNECTED to CS_CLIENTLOADING for
    Task65J9`, then `Timing out client #9(Task65J9), state was 4`,
    `Going to CS_ZOMBIE from 4 for Task65J9 due to EXE_TIMEDOUT`,
    `9:Task65J9 EXE_TIMEDOUT`;
  - client: `bo1_ccs: CL_InitCGame map='zombie_cod5_prototype'` (line 15194),
    `bo1_ccs: deferred checksums client=-2017597643 server=-2017597643`
    (equal), `refilled 0 ... kept 762`, `Setting state to CA_LOADING in
    CL_InitCGame`, `LOADING... clients` (line 18592), then the last lines are
    missing menufile/material errors (`ui/hud_zombie_cod5_prototype.txt`,
    `ui_mp/scriptmenus/briefing.menu`, `loadout_splitscreen.menu`,
    `headicon_american`, xpo/vision rawfiles). No `CL_FirstSnapshot`,
    `CA_ACTIVE` or `CS_ACTIVE` after that.
- `t65-reproA3`, `Task65J2`:
  - host: `SV_DirectConnect: 9` (j9 connected), `Timing out client
    #2(Task65J2), state was 4`, `Going to CS_ZOMBIE from 4 for Task65J2 due to
    EXE_TIMEDOUT`;
  - client: `CL_InitCGame` (line 15194), equal deferred checksums,
    `LOADING... clients`, then the last line is
    `Unlock_Bink_textures2: LockRect failed (0x00000000); skipping the Bink plane
    copy` (line 17391). No `CA_ACTIVE`/`CS_ACTIVE` after that.

State 4 is `CS_CLIENTLOADING` (`src/client_mp/sv_client_mp.cpp`). The server did
not drop the client for `g_inactivity` (the host ran `g_inactivity 0`); it dropped
it through `SV_CheckTimeouts` after `sv_timeout` (240 s,
`src/server_mp/sv_init_mp.cpp:1099`; the host log records `sv_timeout "240"`).
The client had stopped sending usercmds while its main thread was still in the
client-side `LOADING... clients` asset/media load.

**Classification:** the known one-client load stall, class (b) — `CL_InitCGame`
done but never `CS_ACTIVE` — not a new Task 61/62/64 regression. The same class is
documented in Task 55/60/63 (the HTA runs that never logged `CS_ACTIVE`) and the
Task 62 handoff note "the known client-load stall cost 1-2 clients per run". The
stall is after the map fastfile and the Task 64 constant-table refill succeeded
(equal checksums, `refilled 0`), and it is in the client's media/UI/Bink path, not
in `ClientConnect` or the snapshot path. It is why A2/A3 are 8/9; the B2 j9 log
also stopped at `LOADING... clients`, so it is the same shape, but B2's host and
j9 logs were deleted before they could be captured.

A B3 j9 stall was captured on the rebuilt exe: full minidump
`%TEMP%\opencode\t65-hung-b3-j9-20261130-135828.dmp` (1.26 GB), log
`%TEMP%\opencode\t65-hung-b3-j9-20261130-135828.log`, process info
`...-info.txt`. Its log again shows `CL_InitCGame`, then
`LOADING... clients`, last line `Unlock_Bink_textures2: LockRect failed
(0x00000000); skipping the Bink plane copy` at 13:52:37. cdb (`cdb-amd64` and
`cdb-x86`, `~*k`, `!wow64exts.sw`) could not unwind the WOW64 guest stacks from
the dump (one frame, `RetAddr 0`); the guest stack memory is not resolvable in
this dump. The dump is kept for a debugger with working WOW64 support.

## Open issue (separate from the assert): Not Responding during map restart

The owner reported the server game window going to Windows "Not Responding"
after a restart during this task. Evidence captured:

- **B1**: host PID 20084, started 13:09:00, `/map_restart` at 13:11:14. The
  13:13:02 screenshot still shows the title suffix `(brak odpowiedzi)` and the
  loading screen "waiting for players to load: Player, Task65J1..J8":
  `docs/shots/task65-reproB1-host-not-responding.jpg`. The host log (surviving
  tail in `docs/task65-reproB1-host-tail.txt`) shows it was still in the map
  re-init: `bo1_ccs: load map='zombie_cod5_prototype'`, `Game Initialization`,
  `task8_join_window arm t=122300`, then reconnects for all ten clients at
  `Going from CS_CONNECTED to CS_CLIENTLOADING`, `bo1_ccs: gamestate`,
  `CL_InitCGame`, `deferred checksums ...`, `refilled 0 ...`. No
  `Hitch warning` line in the 36,168-line log and no `start_of_round` after the
  restart before the harness killed the host at 13:13:07 (~113 s after the
  command).
- **B2**: host PID 31248, started 13:18:20; 8 joiners active at 13:22:03
  (`active=8`), `/map_restart` issued while j9 (PID 30772) was still at
  `LOADING... clients` (its log last changed 13:20:43). The harness log
  `docs/task65-reproB2-run.txt` records `watch: host exited` at 13:44:29 with no
  dump, and the host was killed before a stack could be taken. By the time the
  hung j9 was inspected, PID 30772 was already gone; the owner had also deleted
  `build/`, so its exe/PDB/log were unavailable. **No j9 or host stack exists for
  B2.**
- **B3** (rebuilt exe): host PID 6480, started 13:49:41; 9/9 joiners
  `CS_ACTIVE` in round 2; `/map_restart` at 13:52:05. The watch (1000 ms
  `SendMessageTimeout`) first saw the window unresponsive at 13:52:16
  (`t65-reproB3-host-hung.png`) and responsive again at 13:52:17
  (`t65-reproB3-host-recovered.png`): **~11 s**, CPU ~303-320% of one core, title
  never showed `(brak odpowiedzi)`. The host log shows the same map load /
  `SV_ReconnectClients` batch and no assert. This is the known synchronous map
  re-init hitch (~10 s Task 62 scale) when all clients are loaded.
- The B2 host log is gone (owner deleted `build/`); only the harness log and the
  B1/B3 temp copies survive.

**Classification:** (a) + (b). The client-side load stall is the known
one-client stall (section above). The long host unresponsive window correlates
with at least one client still in `LOADING... clients` when `/map_restart` runs:
B1 (8 active + j9 loading) stayed unresponsive >113 s and showed the
`(brak odpowiedzi)` title; B2 (8 active + j9 loading) stayed unresponsive until
it was killed after ~22 min. With all nine clients loaded, B3 recovered in ~11 s.
The B1 log shows forward progress through the map load and the reconnect batch
(`bo1_ccs: load`, `Game Initialization`, `task8_join_window arm`, all ten
`Going from CS_CONNECTED to CS_CLIENTLOADING`, `bo1_ccs: gamestate`,
`CL_InitCGame`, `deferred checksums`, `refilled 0`), so this is not proven to be
a deadlock; it is a long synchronous re-init that includes a client still
loading. Candidate (c) Task 62 `bo1_level_restart`/`task8_spawn` is not supported
by the logs (`bo1_level_restart "0"` for `/map_restart`, and the all-loaded B3
recovered normally); candidate (d) Task 64 is not supported (the checksums were
equal and the refill succeeded). A host stack is still missing for the long
case; the B3 j9 dump is the only new artifact.
This issue does **not** change the assert verdict and is not fixed here.

## Limitations

- The assert is timing-dependent: it needs a snapshot of a `CS_ACTIVE` row before
  the first `ClientEndFrame` has written 1023. The zero initializer is still in
  `ClientConnect`; a future change that snapshots a client before its first
  `G_RunFrame`, or puts a slot outside `level.maxclients`, can bring the assert
  back. The cgame assert remains the detector.
- Rounds 1 -> 2 were advanced by the test-only `task65round` mod (ignored
  `dist\game` tree), not by a human playing. The report was round 4; the window is
  the same from `CS_ACTIVE` on, but the round number differs.
- A2/A3 had one joiner time out during load (8/9 `CS_ACTIVE`); the timed-out
  client was in `LOADING... clients` after a successful `CL_InitCGame` and equal
  Task 64 checksums, and the server dropped it at state 4 after `sv_timeout 240`
  (`EXE_TIMEDOUT`). A1 and B3 had 9/9. The known client-load stall explains the
  8/9 runs; it is not an assert.
- Repro B used `/map_restart`, not the `R` game-over `fast_restart`; it exercises
  the same `SV_ReconnectClients`/`ClientConnect` path but not the Task 62
  `bo1_level_restart 1` branch.
- The restart Not Responding issue is a separate open issue (above). The B2 host
  and j9 stacks/dumps were not captured because both processes were gone and the
  build tree was deleted before inspection. B1/B2 `build\run` paths are also gone;
  the surviving copies are under `%TEMP%\opencode\t65-*` and the `docs/` files
  listed below. The B3 j9 full minidump and log were captured, but the WOW64 guest
  stacks could not be unwound with cdb; the log identifies the stall phase.

## Files / evidence

- Spec: `dev/tasks/task65-attachedveh-assert/task65-attachedveh-assert.md`.
- This result: `docs/task65-attachedveh-assert.md`.
- Repro A exact lines: `docs/task65-reproA-lines.txt`.
- Timeout cause lines: `docs/task65-timeout-lines.txt`.
- Repro B1 host tail (last 160 lines, map re-init): `docs/task65-reproB1-host-tail.txt`.
- Repro B2 harness log (host hang timeline): `docs/task65-reproB2-run.txt`.
- Screenshots: `docs/shots/task65-reproA1-host-round2.jpg`,
  `docs/shots/task65-reproA1-host-10p.jpg`,
  `docs/shots/task65-reproB1-host-not-responding.jpg`; B3
  `%TEMP%\opencode\t65-reproB3-host-{hung,recovered,after-burst}.png`.
- B3 j9 stall: `%TEMP%\opencode\t65-hung-b3-j9-20261130-135828.dmp` (1.26 GB),
  `...-135828.log`, `...-135828-info.txt`; cdb attempts
  `t65-hung-b3-j9-stacks*.txt` show the WOW64 unwinding limit.
- Surviving logs outside `build/`: `%TEMP%\opencode\t65-reproA{1,2,3}-host.log`,
  `t65-reproA{1,2,3}-run.log`, `t65-reproB1-{host,j1..j9}.log`,
  `t65-reproB1-*.png`, `t65-reproB2-run.log`, `t65-reproB2-*.png`,
  `t65-reproB3-*.log`, `t65-reproB3-*.png`, `t65-build.log`,
  `t65-build2.log`.
- No code change; `src/client_mp/g_client_mp.cpp`,
  `src/server_mp/sv_snapshot_mp.cpp` and
  `src/cgame_mp/cg_snapshot_mp.cpp` are unchanged from `902c99f`.
