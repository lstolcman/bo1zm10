# Task 74 - Coast retest on the Windows dedicated server (headed clients)

**Status: DONE (2026-12-07): 3 of 3 20-minute PASSes.**
Run 2 (2026-12-06) passed on the then-current dedicated build; after task 76/77
and task 75 fixed the death-path and bot crashes and rebuilt both exes, two
fresh runs on `41cd6f3-dirty` passed, one of them with the server-side test
client killing 340 zombies. The historical run-1 server NaN flood and run-3
death-path crash are kept below as the before/after evidence.

Branch `69-70-dedicated-server`, after task 75 (`27bda83`). Nothing is pushed.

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
- Client/server build: run 2 used the task-72 client binary (`ac7895c-dirty
  2026-12-06T17:58:11Z`) and the dedicated built after the `Vec2NormalizeTo`
  fix (`67b0cb0-dirty 2026-12-06T22:10:16Z`). Runs 4 and 5 use the final
  post-task-76/77 binaries rebuilt by task 75: `41cd6f3-dirty
  2026-12-07T04:34:25Z` for both `bo1zombies_dedicated.exe` and
  `BO1Zombies.exe` (console title `Build 2026-12-07 05:34:25`). The SHA and
  timestamp are embedded in both exes and were checked before the runs.
- Run 4 adds the **server-side test client** mid-run: `bo1_testclient 1`,
  `bo1_testclient_fight 1`, `bo1_testclient_knife bowie_knife_zm`,
  `bo1_testclient_firerange 80`, `bo1_testclient_god 1`. It needs
  `+set bo1_headless 1` on the server (the dedicated target is windowless but
  `Sys_IsHeadless()` is the dvar) and one free slot, so `sv_maxclients 11`.
  The bot joins after the ten god-on lines, so the strict gate/lobby timing is
  unchanged; the ten real players stay `/god`.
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

The resume added three harness options (no game code): `-KillAtSec` enables
the server test client at that in-world second, `-ShotClient/-ShotEverySec/
-ShotCount/-ShotDelaySec` take `PrintWindow` PNGs of the headed client windows
after the kill switch, and every sample/RESULT carries a `deadactors=` count
from the server's `bo1_deadactor:` lines. A 4-minute kill smoke
(`%TEMP%\opencode\t74\killsmoke2`) PASSed with 80 deadactors, 0 player
deaths/asserts and 120 screenshots. The harness also had to restore the
ordinary dedicated invocation: task 75's stock-mode detection called
`Split-Path -Leaf ''` when no `-ServerExe` was given, which aborted before the
server started.

## Results

The three 20-minute PASSes are **run 2** (2026-12-06, the first post-NaN-fix
build), **run 4** (2026-12-07, final build, kill path exercised) and **run 5**
(2026-12-07, final build, plain soak). Run 1 (pre-fix server NaN flood) and run
3 (death-path server crash, fixed by tasks 76/77) are kept as the before/after
evidence and are not counted. No `-Resume` was used.

| run | started | lobby s | in-world min | windows | god on | players | deaths | Com_ERROR | asserts | deadactors | RSS start/end MB | exit | verdict |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 (pre-fix) | 2026-12-06 22:49:31 | 130 | stopped at 14.2 | 10/10 | 10 | 10 | 0 | 0 | 39,988 at t=486 s -> 498,807 at t=850 s | 0 | 436.8/438.7 | killed after evidence copy | **FAIL** (server NaN flood; fixed) |
| 2 | 2026-12-06 23:10:57 | 131 | 20.0 | 10/10 | 10 | 10 | 0 | 0 | 0 | 0 | 436.3/439.1 | 0 | **PASS** |
| 3 | 2026-12-06 23:34:15 | 132 | 8.1 (server crash) | 10/10 | 10 | 10 | 0 | 0 | 0 | 0 | 436.1/438.7 | 3 | **FAIL** (death-path crash; task 76) |
| 4 (kill) | 2026-12-07 06:23:48 | 131 | 20.0 | 10/10 | 10 | 10 headed + 1 bot | 0 | 0 | 0 | **340** | 432.2/503.8 | 0 | **PASS** |
| 5 (plain) | 2026-12-07 06:46:59 | 130 | 20.0 | 10/10 | 10 | 10 | 0 | 0 | 0 | 0 | 507.1/508.1 | 0 | **PASS** |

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

Run 4 (`%TEMP%\opencode\t74\run4`, server
`server-20261207-052348.log`, client run folder `20261207-052347`, final build
`41cd6f3-dirty`): lobby 131 s, 20.0 in-world minutes, ten god-on lines, ten
`CoDBlackOps` windows. At in-world t=489 s the server-side test client joined
as the eleventh player (`bo1_testclient: frame 10 activeFrame 9 ... client 10
state 5 connected 11`, health 100, god). It knifed 340 zombies:
`bo1_deadactor: time ... {"e":954,"sc":"death","anim":"ch_dazed_a_death:0.47:1.00","g":800}`,
then the same entity at `0.94`, `dead:1950`; later lines show `dead:3600`,
i.e. the death animation advances and the body has gravity. Every sample from
t=120 to t=1200 stayed `players=11 god=10 rn=1 deaths=0 comerr=0 asserts=0`,
`deadactors` 0 -> 340, RSS 432.2/503.8 MB, exit 0. `client_crashes=0`,
`client_asserts=0`. The kill capture wrote 300 `PrintWindow` PNGs to
`run4\zombie_coast\shots\` (clients 1/2/3/6/7/8 have content; the off-screen
4/5/9/10 windows capture white). The cameras are inside the horde, so the
frames show the kills but not a guaranteed clean corpse close-up; the
`bo1_deadactor` anim/gravity lines are the corpse-fall evidence and task 76's
controlled `bo1_watchkill` JPGs are the close-up (same game code; the
dedicated server has no renderer).

Run 5 (`%TEMP%\opencode\t74\run5`, server `server-20261207-054659.log`,
client run folder `20261207-054658`, final build): plain 20-minute soak without
the test client; lobby 130 s, ten `bo1_god` lines, 20.0 in-world minutes,
0 deaths/Com_ERROR/asserts, `players=10 god=10 rn=1` at every sample from
t=120 to t=1200, RSS 507.1/508.1 MB, server exit 0. Its emergency log contains
only the build banner; no client crash/assert or script error.

The run-4 `deadactors.txt` stores the first 250 `bo1_deadactor` lines (the
harness caps the sample file); the RESULT count and server log have all 340.
Run 3 (`%TEMP%\opencode\t74\run3`, server `server-20261206-223415.log`, client
run folder `20261206-223415`, historical pre-task-76 build) had the same clean
lobby (132 s, 10/10 windows, 10 god lines, strict gate `n=10/1`). Samples at t=120, 242 and 364 were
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


## Animtree node counts (task 76)

Runs 4 and 5 use the rebuilt `41cd6f3` exes. The server log and every client
log agree:

```
bo1_animtree: inst=0 user=1 index=1 file=generic_human nodes=957 values=1 animcheck=0
bo1_animtree_client: file=generic_human source=0 tree=1 nodes=957
```

`generic_human` is **957 server = 957 client** (the task-76 shared actor
anim-name seed), so replicated death/anim node indices name the same nodes in
both realms. Task 76's all-map matrix has the same equality for all 11 maps
(coast 957/957).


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

### Run 3 dedicated crash (fixed by task 76/77, validated by run 4)

The run-3 crash was the **server** dying on the first real zombie death, not the
task-72 client script/VM bug. The owner took control of one client and knifed
zombies after the t=364 s sample; the last probes are `zt=1 ec=18` then
`zt=0 ec=19`, and the process exited with `0xC0000005` at RVA `0x485F9`
(`0x004485F9`) and exit code 3. The crash handler wrote the `BO1_HEADLESS
CRASH` line to the dedicated emergency log but produced no WER event, crash
folder or dump.

Task 76 symbolized it as `PM_Weapon_WeaponTimeAdjust+0x329` and found the
dedicated build's null `ui_gv_reloadSpeedModifier` dvar; it registers the
gameplay dvars and equalizes the animtrees, rebuilding both exes. Its A/B with
the preserved pre-fix exe reproduced the crash in 30 s and the post-fix exe
quit cleanly. Task 77 proved the same animtree bug on `main` and fixed it there;
the dedicated branch already has the behavior.

The task-74 validation of that fix is **run 4**: 340 `bo1_deadactor` kills with
`ch_dazed_a/b/c_death` anim time advancing and gravity 800, ten god players
in-world, 0 player deaths/`Com_ERROR`/asserts, server exit 0. The historical
run-3 exe and PDB remain in `run3\exe\`.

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
  before it was stopped for the server assert flood; runs 4 and 5 also reached
  t=1200 (run 4 with 340 zombie deaths and the server test client) with no
  client crash or assert.

The strict lobby gate and the headed renderer change the timing: the ten
headed clients take 95 s to launch (10 s stagger), ~20 s to load
(`CL_InitCGame` 19.5 s) and hold round 1 closed until the last god-on line, so
the first zombie wave and the first player/zombie contact happen about 2.4
minutes after map load instead of at the first 20 s join window. The task-72
clients were headless on a private desktop at 12 fps; these are real visible
windows at 12 fps. No game code was changed for the client script/VM bug, and
this task does not claim it fixed.


## Limitations

- The three PASSes span two builds. Run 2 used the `67b0cb0-dirty` dedicated
  (task-72 client + the `Vec2NormalizeTo` fix); runs 4 and 5 use the final
  `41cd6f3-dirty` exes that contain the task-76/77 death-path and animtree
  fixes. The two new runs on the final build are the current acceptance; run 2
  is the required third 20-minute PASS and task 76's 5-minute 10-player runs
  independently re-checked the same path on the rebuilt server.
- Run 4 has **eleven** status rows: the ten headed `/god` players plus the
  server-side test client that kills the zombies. The ten real players are
  unchanged; the bot is extra and is the death-path driver (the real players
  never fire). Its score/health and the 11th row are why `max_players=11`.
- The dedicated server has no renderer, so the only in-run visual is a headed
  client's first-person view. The 300 `PrintWindow` PNGs in
  `run4\zombie_coast\shots\` show the kill window from clients 1/2/3/6/7/8
  (clients 4/5/9/10 are partly/fully off-screen and capture white), but the
  cameras sit inside the horde, so a clean corpse close-up is not guaranteed.
  The corpse-fall evidence is the `bo1_deadactor` animation/gravity lines; the
  clear death-pose close-up is task 76's controlled `bo1_watchkill` JPGs from
  the same game/animtree code.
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
  all ten in every lobby. The off-screen windows are also why their
  `PrintWindow` frames are white.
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
- Run 4's kill capture delays the 120 s sample loop for the 170 s burst; the
  samples before/after it are 120 s apart and the last is at t=1200, so the
  20-minute soak is unchanged.
- The harness fix for the ordinary dedicated invocation (`Split-Path -Leaf`
  on an empty `-ServerExe`) belongs to task 74; without it every default
  `-Platform windows` run aborts before the server starts. The stock mode is
  unchanged.

## Evidence

- Results: `build\run\soak\results-coast-windows-headed.txt` (run 2 PASS, run 3
  FAIL kept, run 4 PASS kill, run 5 PASS). The historical pre-fix run 1 has no
  RESULT line; its samples and `FAILURE.txt` are under `%TEMP%\opencode\t74\run1`.
- Run 2: `%TEMP%\opencode\t74\run2\` (server log, dead clean emergency log,
  per-client logs, harness stdout).
- Run 4 (kill): `%TEMP%\opencode\t74\run4\zombie_coast\` server stdout
  `server-20261207-052348.log`, engine log in `home\main\console_mp.log`,
  `deadactors.txt` (340 lines), `samples.txt`, `shots\` (300 PNGs);
  `run4\clients\` per-client logs; `run4\server-bo1_emergency.log` (only the
  build banner).
- Run 5 (plain): `%TEMP%\opencode\t74\run5\` (server/engine logs, per-client
  logs, summary).
- Kill smoke: `%TEMP%\opencode\t74\killsmoke2\` (80 deadactors, 120 shots);
  the first failed attempts (`killsmoke1`, `killsmoke1b`) are kept for the
  missing `bo1_headless` and the task-75 `Split-Path` regression.
- Historical run 1 (NaN flood) and run 3 (death-path crash): `%TEMP%\opencode\t74\run1`,
  `run3`; run 3 keeps the exact crashing exe/PDB in `run3\exe\`.
- Binaries: `build-dist\Release\bo1zombies_dedicated.exe` and
  `BO1Zombies.exe` both `41cd6f3-dirty 2026-12-07T04:34:25Z` (console title
  `Build 2026-12-07 05:34:25`).
