# Task 74 - Coast retest on the Windows dedicated server (headed clients)

**Status: HELD / NOT ACCEPTED (2026-12-06): 1 of 3 20-minute PASSes.**
The first 20-minute attempt exposed a Windows dedicated-server NaN assert flood
(fixed, `Vec2NormalizeTo`), the second attempt passed 20 minutes, and the third
crashed the dedicated server on the first real zombie death when the owner took
a client and knifed a zombie. That death-path crash is task 77; no further run
was started in task 74.

Branch `69-70-dedicated-server`, after task 73 (`67b0cb0`). Nothing is pushed.

## What was asked

Three 20-minute runs of `zombie_coast` against the Windows dedicated server
(`build-dist\Release\bo1zombies_dedicated.exe`) with ten headed clients, `/god`
per player, no player deaths, a healthy server after every run, and the task-72
client crash analyzed and fixed if it reproduced. Task 73 (Linux server) and
task 75 (stock exe server) are the other two configs; only one runs at a time.

## Setup

- Same harness as task 73: `tools\soak10-headed.ps1 -Platform windows`.
- Ten separate `BO1Zombies.exe` processes, each with a real visible
  `CoDBlackOps` window on the owner's desktop (`r_fullscreen 0`,
  `r_customMode 640x480`, `com_maxfps 12`, `r_vsync 0`, `nosnd`), unique
  `+set name PlayerN`, `+set bo1_pureclient 1`, `+set bo1_mod_scriptvars 2`,
  `+set bo1_assert_nonfatal 1`, `+connect 127.0.0.1:29208`.
- `/god` is typed into each real in-game console with `SendInput` (focus,
  console key, Unicode text, Enter). `bo1_clientCommands` is not used. The
  server's `bo1_god: client N on flags 0x1` line is the proof.
- Strict lobby gate: `+set bo1_strict_wait 1` on the server command line,
  `bo1_roundminplayers 11` after the map loads, lowered to 10 only after all
  ten god-on lines exist. Round 1 and the first zombie wave therefore start
  after every player is protected.
- The in-world clock starts only after ten status rows show score 500 and all
  ten god-on lines exist; `dvardump task8_zombies` + `status` every 120 s.
- Server: `bo1zombies_dedicated.exe` (Windows, port 29208), `sv_maxclients 10`,
  `sv_timeout 120`, `+set bo1_mod_scriptvars 2`, `+set task8_probe_ms 250`,
  `+set bo1_assert_nonfatal 1`, own home folder per run, `zone`/`main`/`mods`
  junctions into the staged build.
- Client/server build: the task-72 client binary (`ac7895c-dirty
  2026-12-06T17:58:11Z`) that task 73 also used, and the dedicated server
  `ac7895c-dirty 2026-12-06T16:58:06Z` for run 1. Runs 2 and 3 use the rebuilt
  dedicated server `67b0cb0-dirty 2026-12-06T22:10:16Z`, which contains the
  `Vec2NormalizeTo` fix described below; no other source change was made (the
  client target does not compile `dedicated_stubs.cpp`).
- Machine: Ryzen 5 3600, 80 GB RAM, RTX 3090, Windows 10 IoT LTSC 21H2,
  1920x1080 desktop. Input desktop at start: `Default`.

## Method

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\soak10-headed.ps1 `
  -Platform windows -Maps zombie_coast -Minutes 20 -Players 10 -SampleSec 120 `
  -LobbyTimeoutSec 900 -StartStaggerSec 10 -LoadTimeoutSec 300 -GodRetries 5 `
  -ResultFile build\run\soak\results-coast-windows-headed.txt `
  -LogRoot "$env:TEMP\opencode\t74\runN"
```

A 2-minute smoke run (same settings, `-Minutes 2`, `-SampleSec 60`,
`-LogRoot %TEMP%\opencode\t74\smoke1`) validated the Windows harness before the
20-minute attempts. Each attempt is a fresh run with no `-Resume`, its own
client run folder (`build\run\soak-headed\zombie_coast\<runTag>\`) and its own
`%TEMP%\opencode\t74\runN` evidence folder. The 2-minute smoke PASSed (lobby
133 s, 10/10 windows, 10 god lines, 0 deaths/Com_ERROR/asserts, RSS
436.2-438.5 MB); it is not one of the three required 20-minute runs.

## Results

Only **one** 20-minute run passed. The first 20-minute attempt (run 1) failed
on the server NaN asserts described below; the fix was built and two new runs
were started from scratch. Run 3 crashed the dedicated server on the first real
zombie death (owner input), so the three-PASS acceptance is **not** met and the
task is held for task 77. No `-Resume` was used and no PASS is recorded for a
run that did not complete.

| run | started | lobby s | in-world min | windows | god on | deaths | Com_ERROR | asserts | RSS start/end MB | exit | verdict |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 (pre-fix) | 22:49:31 | 130 | stopped at 14.2 | 10/10 | 10 | 0 | 0 | 39,988 at t=486 s -> 498,807 at t=850 s | 436.8/438.7 | killed after evidence copy | **FAIL** (server NaN flood) |
| 2 | 23:10:57 | 131 | 20.0 | 10/10 | 10 | 0 | 0 | 0 | 436.3/439.1 | 0 | **PASS** |
| 3 | 23:34:15 | 132 | 8.1 (server crash) | 10/10 | 10 | 0 | 0 | 0 | 436.1/438.7 | 3 | **FAIL** (dedicated crash on first zombie death; task 77) |
| 4 | not started | | | | | | | | | | task held |

Run 2 (`%TEMP%\opencode\t74\run2`, server
`server-20261206-221057.log`, client run folder `20261206-221057`): lobby
131 s, ten `bo1_god: client N on flags 0x1` lines, ten status rows at score
500 after the strict gate opened at server t=144.55 s (`reason=flag`,
`n=10/1`), ten `CoDBlackOps` windows at 640x480 with the expected 5x2 grid
positions (0..2640 x 0..520). Every 120 s sample from t=120 to t=1200 stayed
`players=10 god=10 rn=1 deaths=0 comerr=0 asserts=0` (`ec` 18-19), RSS
438.5-439.0 MB, server exit 0. Client evidence: ten `bo1_emergency.log` files
contain only the build line; the client `console_mp.log` files contain no
`script runtime error` (the only match is the expected
`Com_ERROR: Server Disconnected - Server quit` when the harness stops the
server). `client_crashes=0`, `client_asserts=0`.

Run 3 (`%TEMP%\opencode\t74\run3`, server `server-20261206-223415.log`, client
run folder `20261206-223415`) had the same clean lobby (132 s, 10/10 windows,
10 god lines, strict gate `n=10/1`). Samples at t=120, 242 and 364 were
`players=10 god=10 deaths=0 comerr=0 asserts=0`. The owner then took control of
one client and knifed zombies: the last engine probes are
`task8_zombies t=511050 zt=1 ec=18` and `t=527550 zt=0 ec=19`, the first real
zombie death. At 23:43:05 the dedicated process died with
`BO1_HEADLESS CRASH: exception 0xC0000005 at 0x004485F9
(bo1zombies_dedicated.exe+0x485F9)` in its emergency log; the harness saw the
log stop and reported `server unresponsive: no status output for 487 s (log
stopped at 20605663 bytes)`, exit code 3, `crashes=1`. All ten clients were
alive with god on; `client_crashes=0`, `client_asserts=0`. There was no WER
Application Error event, no crash report folder and no dump; the exact exe and
PDB are preserved in `run3\exe\`. Full evidence and the exact RESULT line:
`%TEMP%\opencode\t74\run3\FAILURE.txt`, engine log
`run3\zombie_coast\home\main\console_mp.log` (147 MB), server emergency log
`run3\server-bo1_emergency.log` (759 bytes), clients `run3\clients\`.


## Server NaN assert flood (first 20-minute attempt, fixed)

The first 20-minute attempt (`%TEMP%\opencode\t74\run1`, 22:49-23:11) was a
**FAIL**, not the task-72 client crash: the **Windows dedicated server** began
asserting in its physics/trace code between in-world t=364 s and t=486 s and
then asserted every frame. The client side stayed healthy (ten players, ten
god-on lines, round 1, `ec=19`, 0 deaths, 0 `Com_ERROR`, RSS 438.7 MB, no
client crash or assert); the server also stayed up and kept all ten players,
but the assert count grew from 39,988 at t=486 s to 498,807 at t=850 s. The
harness spent about five minutes per sample parsing the flood, so the attempt
was stopped at t=850 s after copying the evidence. No PASS line was written.

The flood is a repeating trace/AABB pattern (full copy
`%TEMP%\opencode\t74\run1\server-bo1_emergency.log`, 72,867,985 bytes,
697,717 `BO1_HEADLESS ASSERT` lines, first sample sites also in
`run1\FAILURE.txt`):

```
phys_gjk_collision_detection.h(268): aabb_is_valid
phys_gjk_collision_detection.h(234): aabb_is_valid
phys_gjk_collision_detection.h(234): aabb_is_valid
sv_world.cpp(132): !IS_NAN((origin))
sv_world.cpp(132): !IS_NAN((origin))
```

with later samples also counting `cm_trace.cpp(594/595/629/630/701/702/1669)`,
`sv_world.cpp(892)`, `bg_misc.cpp(1370/1465)` and `g_items.cpp(1768/1781)`
(`trBase`/`fraction` NaN). This is one or more entities whose origin became
NaN; `SV_LinkEntity` then asserts on every link, and every character/trace
query with that AABB asserts too.

### Root cause

`Vec2NormalizeTo` was an empty dedicated stub:

```cpp
// old src/dedicated/dedicated_stubs.cpp
double __cdecl Vec2NormalizeTo(const float *v, float *out) { return 0; }
```

It returns 0 but does not write `out`, yet it is not client/renderer code. The
server AI calls it in `game_mp/actor_mp.cpp`:

- `Actor_CalcultatePlayerPushDelta` (line 3606) normalizes the pusher's
  velocity into `moveDir`; if the pusher is standing still (all ten god-mode
  test clients are), it then normalizes the player view direction into
  `moveDir` at line 3610. With the stub both calls leave `moveDir` as
  uninitialized stack, and the function builds `pushDir` from it.
- The caller (`Actor_PhysicsCheckMoveAway`, lines 3523-3525) writes
  `self->Physics.vWishDelta = length * vDelta` and runs `Actor_Physics`. On
  MSVC the stack garbage contained NaN bits, so the actor's character
  controller produced a NaN origin; Windows was affected while the same stub
  happened to stay quiet on Linux/gcc in task 73 (the same benign-garbage
  asymmetry the task-72 `ConvertQuatToMat` stub had in the opposite
  direction).
- `Actor_CalcultatePlayerPushDelta` is reached when a zombie comes close
  enough to a player, which explains the delay: the first 6-7 in-world minutes
  were clean, then the first player/zombie push poisoned one actor and the
  trace asserts repeated every frame.

The fix is to give the dedicated build the real pure-math body, copied from
the client implementation in `cgame/cg_drawtools.cpp`: compute the 2D length,
divide by it (scale 1 for a zero-length vector), write both output components
and return the length. This is the task-72 `ConvertQuatToMat` fix pattern: a
pure vector helper is not a subsystem that a dedicated server may stub out.
It also removes the spurious AI failsafe comparisons in
`Actor_PhysicsCheckMoveAwayNoWorse` (line 3339), which used an uninitialized
`wish[]` before.

### Run 3 dedicated crash (not fixed in task 74)

The run-3 crash is the **server** dying on the first real zombie death, not the
task-72 client script/VM bug. The owner took control of one client and knifed
zombies after the t=364 s sample; the last probes are `zt=1 ec=18` then
`zt=0 ec=19`, and the process exited with `0xC0000005` at RVA `0x485F9`
(`0x004485F9`) and exit code 3. The crash handler wrote the `BO1_HEADLESS
CRASH` line to the dedicated emergency log but produced no WER event, crash
folder or dump. Per the coordinator, the death/animation path (standing corpse)
is task 77/76: **no fix and no code change for it was made in task 74**. The
exact crashing exe and PDB are preserved in `run3\exe\` for that task.

## Task-72 crash analysis

The task-72 `windows/zombie_coast` client crash did **not** reproduce. Its exact
signature is a `clientscripts/_zombiemode.csc` burst thread that resumes from
`wait(.25)` with object values in its locals, logs `type object is not an int` /
`cannot cast object to string` at lines 1244/1246/1249/1251/1297, trips
`cscr_variable.cpp(1608/2610/3032)` and exits `0xC0000005` in
`VM_UnarchiveStack+0x49` (`0x006B1EC9`, read at `0x00006AF1`; the task-72
commit message quotes the earlier `0x006B1DF9`). The preserved crash report is
`C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps\20261206-175431-ac7895c-dirty-client\`
and the log excerpt is `%TEMP%\opencode\t73\task72-crash\`.

What was checked in every run, including the pre-fix run 1:

- No client process exited on its own (all ten were stopped by the harness),
  `client_crashes=0`, `client_asserts=0`.
- No `BO1_HEADLESS CRASH:` or `BO1_HEADLESS ASSERT:` line in any client
  `bo1_emergency.log`; every copied file contains only the build banner.
- No `script runtime error`, `exceeded maximum number of script variables` or
  `T72SCR: vm guard` line in any client `console_mp.log`.
- The task-72 crash window was covered explicitly. In the original failure
  client 3 crashed 733 s after its launch, which is in-world t~620 s with the
  headed lobby; the samples at t=609 and t=730 in run 2 had ten players, and
  run 2 reached t=1200 without a client problem. Run 1 passed the same window
  before it was stopped for the server assert flood.

The strict lobby gate and the headed renderer change the timing: the ten
headed clients take 95 s to launch (10 s stagger), ~20 s to load
(`CL_InitCGame` 19.5 s) and hold round 1 closed until the last god-on line, so
the first zombie wave and the first player/zombie contact happen about 2.4
minutes after map load instead of at the first 20 s join window. The task-72
clients were headless on a private desktop at 12 fps; these are real visible
windows at 12 fps. No game code was changed for the client script/VM bug, and
this task does not claim it fixed.


## Limitations

- **Acceptance is not met.** Only run 2 is a 20-minute PASS; run 1 failed on
  the pre-fix server NaN flood and run 3 failed on the server crash at the
  first real zombie death. The task is held for task 77; no false PASS is
  recorded.
- The run-3 crash is a pre-existing death-path/server issue exposed by the
  owner's knifing, not caused by the `Vec2NormalizeTo` fix (run 2 passed the
  same fix for a full 20 minutes, and the crash happens exactly when a zombie
  dies). It is not analyzed or fixed here; the exact binary and PDB are
  preserved.
- The first run's NaN flood was a dedicated stub bug: `Vec2NormalizeTo`
  returned 0 without writing `out`, and the server AI push path used the
  uninitialized vector. The fix is a pure-math copy of the client body. The
  Linux dedicated binary used in task 73 was not rebuilt, so a future Linux
  run should include this fix even though task 73 saw no asserts.
- The ten clients are on the owner's desktop; the input desktop must be
  `Default` for `SendInput` to reach the game windows. It was `Default` in
  every run.
- With a 1920x1080 desktop the 5x2 grid puts the fourth and fifth columns at
  x=1980/2640, partly or fully outside the visible area (task 73 used the same
  geometry). The windows are real `WS_VISIBLE` `CoDBlackOps` top-level windows
  and are focused through the window manager, not clicked, so `/god` reached
  all ten in every lobby.
- The clients use `bo1_assert_nonfatal 1` (the same as task 72): a pre-existing
  client assert would be logged as client evidence, not as a server pass. None
  occurred.
- Client `console_mp.log` files append and the run folders are reused by the
  next run; this task copied every client `console_mp.log`,
  `bo1_emergency.log` and the harness logs to
  `%TEMP%\opencode\t74\runN\clients\` after each attempt.
- The server stdout log can stop earlier than the engine `console_mp.log`
  (run 3: 20.6 MB stdout vs 147 MB engine log). The run-3 evidence keeps both;
  the engine log has the last task8 probes and the vehicle script-error tail.
- The Windows dedicated assert/crash log lives next to the exe
  (`build-dist\Release\main\bo1_emergency.log`, `Sys_EmergencyPath`). It is
  copied into `runN\server-bo1_emergency.log` and moved out of the build tree
  after each run so the next harness does not re-read old lines.
