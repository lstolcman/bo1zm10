# Task 73 - Coast retest on the Linux WSL dedicated server (headed clients)

**Status: INTERRUPTED (2026-12-07): the final-build (`52c6df3`) rerun was
stopped by the Linux jobqueue polling CPU burn (fix tracked as task 78); the
earlier pre-fix build (`67b0cb0`) has 3/3 PASS. The Linux config will be re-run
after task 78.**

Branch `69-70-dedicated-server`, after task 74 (`52c6df3`). Nothing is pushed.

## What was asked

Three 20-minute runs of `zombie_coast` on the Linux WSL dedicated server with
ten players who typed `/god` in their own in-game console, no player deaths, a
healthy server after every run, and the task-72 client crash analyzed and fixed
if it reproduced.

Headed is the requirement from 2026-12-06: ten separate `BO1Zombies.exe`
instances, each with a visible `CoDBlackOps` window on the owner's desktop. The
task-72 private-desktop `bo1_headless_client` path is **not** used. Tasks 74
(Windows dedicated) and 75 (stock `BO1Zombies.exe +set dedicated 1`) reuse the
same harness; their specs are updated by the coordinator.

## Harness

New: `tools\soak10-headed.ps1` (the headed counterpart of `tools\soak10.ps1`).

- One dedicated server: Linux = `tools\wsl-soak-server.sh` through `wsl.exe`
  with a stdin pipe for `status`/`dvardump`/`quit`; Windows =
  `build-dist\Release\bo1zombies_dedicated.exe` (or `-ServerExe`, e.g. the stock
  `BO1Zombies.exe` with `-ServerExtra '+set dedicated 1'`).
- Ten separate `BO1Zombies.exe` instances, each from its own run folder under
  `build\run\soak-headed\<map>\<runTag>\<n>` (own `main\console_mp.log`,
  `bo1_emergency.log`, `players`). Each client is `r_fullscreen 0`,
  `r_customMode 640x480`, `com_maxfps 12`, `r_vsync 0`, unique `+set name
  PlayerN`, `+set bo1_pureclient 1`, `+set bo1_mod_scriptvars 2`,
  `+set bo1_assert_nonfatal 1`, `+connect <WSL eth0 IP>:29308`. The windows are
  moved into a 5x2 grid (660x520 spacing) on the owner's desktop.
- Sound is off per client with the existing engine command-line switch
  `nosnd` (`WinMain` reads it into `s_nosnd`; `PC_StartWithNoSounds` then keeps
  the XAudio2 device closed). No new sound dvar was invented.
- `/god` is typed into each real console with `SendInput`: focus the client's
  `CoDBlackOps` window (AttachThreadInput + SetForegroundWindow, foreground
  checked before typing), press the console key (`VK_OEM_3`, scancode 0x29),
  send `/god` as KEYEVENTF_UNICODE text, press Enter. `bo1_clientCommands` is
  not used. The server's `bo1_god: client N on flags 0x...` line is the proof.
- Round gate: `bo1_roundminplayers` is set to `Players+1` (11) after the map
  loads, so round 1 cannot start while the clients load. After all ten clients
  are loaded and have their god-on line, it is lowered to 10. The first zombies
  therefore spawn only after every player is protected; the run has no spawn
  window.
- The in-world clock starts only after all ten status rows show score 500
  (spawned), ten god-on lines exist, and every client log has
  `CL_InitCGame: <n> seconds`.
- Lobby gate: the task8shots **strict expected-player gate** is enabled on the
  server command line (`+set bo1_strict_wait 1`; a `set` in the cfg is too early
  for the mod, like `task8_probe_ms`). `task8_spawn` waits for the live
  `bo1_roundminplayers` or the retail `all_players_connected` flag and logs
  `task8_strict_wait arm/wait/close`. The harness sets `bo1_roundminplayers 11`
  after the map loads and lowers it to 10 only after all ten god-on lines exist,
  so round 1 and the first zombie wave cannot start before every player is
  protected. The in-world soak is god-only; no invulnerability guard is used.
  This supersedes the task-72 note that the strict branch was unavailable: the
  mod has the branch and the dedicated server now runs it.
- Evidence per run: `server-<utc>.log`, `harness.log`, `samples.txt`,
  `summary.txt`, `clients\clientNN-harness.log`,
  `clients\clientNN\console_mp.log`, `clients\clientNN\bo1_emergency.log`,
  and Application Error 1000 entries when a client crashes. A client crash is
  detected from `bo1_emergency.log` (`BO1_HEADLESS CRASH:`) and from WerFault
  (`-p <pid>`), not only from the process exit code.

The server cfg and `task8shots` metrics are the task-72 method:
`+set bo1_mod_scriptvars 2`, `+set task8_probe_ms 250`, `sv_maxclients 10`,
`sv_timeout 120`, `dvardump task8_zombies` + `status` every 120 s.

## Method

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\soak10-headed.ps1 `
  -Platform linux -Maps zombie_coast -Minutes 20 -Players 10 -SampleSec 120 `
  -LobbyTimeoutSec 900 -StartStaggerSec 10 -LoadTimeoutSec 300 -GodRetries 5 `
  -ResultFile build\run\soak\results-coast-linux-headed.txt `
  -LogRoot "$env:TEMP\opencode\t73\headed\runN"
```

## Final-build rerun (HEAD `52c6df3`, 2026-12-07) - interrupted

The Linux dedicated was rebuilt from HEAD with
`wsl -e bash /mnt/c/dev/projects/github/bo1zm10/tools/wsl-build-dedicated.sh`.
`dist/linux/bo1zombies_dedicated`: 42,282,924 B, 2026-12-07 07:15:58, banner
`BO1 52c6df3-dirty 2026-12-07T06:14:21Z Release Win32 - Linux 32-bit dedicated
server build`. The headed client is the task-74/76 build
(`build-dist\Release\BO1Zombies.exe`, 2026-12-07 05:34:25, banner
`41cd6f3-dirty`).

A short load (`%TEMP%\opencode\t73final\smoke`, one headed client, 1 min)
logged:

```text
bo1_animtree_seed: inst=0 seeded 1 of 35 AI-only actor names into generic_human
bo1_animtree: inst=0 user=1 index=1 file=generic_human nodes=957 values=1 animcheck=0
bo1_animtree_client: file=generic_human source=0 tree=1 nodes=957
```

The server and client `generic_human` trees are 957; the smoke PASSed.

**The final-build rerun was interrupted on 2026-12-07.** The Linux dedicated
burns ~2.2 CPU cores in jobqueue worker polling: `jqWorkerSleep` waits 1 ms and
the Linux `PulseEvent` shim is just `SetEvent` on a manual-reset event, while
Windows rounds the 1 ms wait up to ~15 ms, so the same code polls far less. On
the ten-client single-host rig the owner saw ping 999 / "Connection
interrupted" every few seconds and stopped the rerun; run 3b had already
stopped producing status output for 499 s
(`server unresponsive ... log stopped at 11989229 bytes`). The fix is tracked as
task 78; the Linux config will be re-run after it. The final-build rows below
are kept as server-side evidence with that caveat; they are **not** three
final-build PASSes.

| run | mode | started | lobby s | in-world min | windows | god on | players | deadactors | deaths | Com_ERROR | asserts | nodes srv/cli | RSS start/end MB | exit | verdict |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | plain | 07:20:01 | 197 | 20.2 | 10/10 | 10 | 10 | 0 | 0 | 0 | 0 | 957/957 | 432.6/434.2 | 0 | PASS (server-side; CPU caveat) |
| 2 | plain | 08:11:55 | 187 | 20.1 | 10/10 | 10 | 10 | 0 | 0 | 0 | 0 | 957/957 | 432.5/434.2 | 0 | PASS (server-side; CPU caveat) |
| 3 attempt | kill t=480 | 08:36:44 | 185 | 18.7 | 10/10 | 10 | 11 | 166 | 0 | 0 | 0 | 957/957 | 432.4/434.1 | 0 | **FAIL** (client 10 renderer crash) |
| 3b attempt | kill t=480 | 09:06:01 | 191 | 8.3 | 10/10 | 10 | 10 | 0 | 0 | 0 | 0 | 957/957 | 432.5/0 (last sample 434.1) | 15 | **FAIL** (server unresponsive; task 78) |

The first run-2 attempt (`%TEMP%\opencode\t73final\run2`, started 07:44:51) had
ten players in every sample through t=1200, and the server log's last status
table has all ten (score 3000), but the final `Request-Status` read a 4-row
partial table during an 11.6 s server hitch and the harness wrote `final status
has 4 players, expected 10`. The harness now falls back to the last complete
status table in the 1 MB log tail; run 2 (`run2b`) is the final run 2 attempt.
The false-FAIL line is kept in
`build\run\soak\results-coast-linux-headed-final.txt`; no false PASS.

### Death path (run 3)

Run 3 starts the Linux server with `+set bo1_headless 1` (the new
`BO1_HEADLESS` env in `tools\wsl-soak-server.sh`), `sv_maxclients 11`, and at
in-world t=480 s the harness sends `bo1_testclient 1`,
`bo1_testclient_fight 1`, `bo1_testclient_knife bowie_knife_zm`,
`bo1_testclient_firerange 80`, `bo1_testclient_god 1`. The bot joined as the
eleventh player; the ten real players stayed `/god`. Run 3 recorded **166
`bo1_deadactor` lines** (`ch_dazed_a/b/c/d_death`, anim time advancing 0.06 ->
0.99, gravity `g:800`, `dead:200/400/...`), 0 player deaths, 0 server
`Com_ERROR`, 0 asserts and server exit 0. Client 10 then crashed at in-world
1123 s in the renderer job worker: `0xC0000005` at `0x008E489D`
(`R_AllocModelLighting`, read at `0x20`), called from
`R_AddAllSceneEntSurfacesCamera` on `jqTempWorkerLoop`. This is not the task-72
script/VM crash; the crash report is
`%USERPROFILE%\Documents\BO1Zombies\crashdumps\20261207-085903-41cd6f3-dirty-client\`.
The perturbed run 3b produced 0 `bo1_deadactor` before the server became
unresponsive at 8.3 min (task 78); the death-path PASS is not complete. The
server-side death evidence above is valid with the client-crash/CPU caveat.

### Node counts

Every final-build attempt sampled server
`bo1_animtree: inst=0 ... file=generic_human nodes=957` and client
`bo1_animtree_client: file=generic_human ... nodes=957` in all ten client logs
(run1 10/10, run2b 10/10, run3 10/10, run3b 10/10). The client
`bo1_animtree_seed` line says `generic_human names not found, tree stays
pruned`; the tree is 957, equal to the server.

## Results - earlier pre-fix build (`67b0cb0`, 2026-12-06)

Run 1 used the first version of the harness; runs 2 and 3 use the same harness
plus the emergency-log/WerFault watcher added before run 2. The game behavior is
unchanged.

| run | lobby s | in-world min | windows | god on | deaths | Com_ERROR | asserts | RSS start/end MB | verdict |
|---|---|---|---|---|---|---|---|---|---|
| 1 | 195 | 20.2 | 10/10 | 10 | 0 | 0 | 0 | 432.5/434 | **PASS** |
| 2 | 198 | 20.2 | 10/10 | 10 | 0 | 0 | 0 | 432.4/434.1 | **PASS** |
| 3 | 198 | 20.1 | 10/10 | 10 | 0 | 0 | 0 | 432.5/434.1 | **PASS** |

Run 1 was the first harness (the default task8 join window; it happened to
get all ten god before the first wave). Run 2 is the strict-gate harness
(`run2d`); run 3 uses the same. The first run-2 attempt (`run2`) failed with the
default 20 s join window and is documented under "Attempts" below; it is not
one of the three PASSes.

Run 1: `server-20261206-193715.log`, `harness.log`, `samples.txt` under
`%TEMP%\opencode\t73\headed\run1\zombie_coast\`. The ten visible window lines
are in `harness.log` (client 1 at 117 s ... client 10 at 50 s; class
`CoDBlackOps`, rect 656x519, grid positions 0..2640 x 0..520). The ten
`bo1_god: client N on` lines are in the server log. The samples stayed at
`players=10 god=10 ec=12 rn=1 deaths=0 comerr=0 asserts=0` for the whole run;
the server exited 0.

## Attempts before the final runs

- **Run 2, first attempt (21:01:43, `run2`), FAIL.** All ten clients loaded,
  all ten typed `/god`, but the map's first zombie wave starts at server level
  time ~64 s, before the slower headed clients are active. At level time
  64100/64250 two clients entered last stand
  (`bo1_death: time 64100/64250 enter last stand client 3/4`), and the round
  gate then opened with only five rows at score 500 (the other five at 400/420
  from the damage). The harness reported `only 5/10 players spawned after the
  round gate opened`. This is not a task-72 client crash: there was no
  `BO1_HEADLESS CRASH`, no assert and no script error; the clients were alive.
  Evidence: `%TEMP%\opencode\t73\headed\run2\` (server log, harness.log).
  The task-72 headless clients loaded fast enough to be god before the first
  wave; the headed clients take 21 s of client load plus the 10 s launch
  stagger, so the first wave can arrive first.
- **Fix.** Run 1 (and the mod's task8 soak history) uses the default
  `bo1_join_freeze_ms 20000`: a 20 s first-join window starts the round with
  whoever is in, which is fine for the fast headless clients but not for the
  headed 10 s stagger. The headed harness now enables the task8shots strict
  expected-player gate on the server command line (`+set bo1_strict_wait 1`),
  sets `bo1_roundminplayers 11` after the map loads, and lowers it to 10 only
  after all ten god-on lines exist. The mod's `task8_strict_wait` dvar logs
  the gate wait (`n=10/11`) and the round/spawn starts after the lowering, with
  every player already god. The soak is god-only, no invulnerability guard.
  Changes: `tools\soak10-headed.ps1`, `tools\wsl-soak-server.sh`; the
  task8shots GSC is unchanged.
- An invulnerability-guard variant (`task8_invuln` on the command line) was
  tried during the diagnosis; the guard thread never logged its off state and
  the console dvar change did not stop it, so those attempts were stopped and
  discarded. The strict expected-player gate is the final fix.

## Resource check

At run 1 in-world t=120 s the ten headed clients held 11,857 MB combined RSS
(1.17-1.19 GB each; full renderer plus both script instances), the WSL server
444 MB, and the machine reported 73% total CPU load (Ryzen 5 3600, 6 cores/12
threads, RTX 3090, 80 GB RAM). Ten headed clients fit; no fallback to headless
was needed.

## Task-72 crash analysis

The task-72 `windows/zombie_coast` failure is documented in
`docs/task72-10-player-soak.md`. The full crash report from the failing client
is preserved at
`C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps\20261206-175431-ac7895c-dirty-client\20261206-175431-ac7895c-dirty-client.zip`
(`console_mp.log`, `bo1_emergency.log`, `crash.txt`, `crash.dmp`); the extracted
copy and the log excerpt are under `%TEMP%\opencode\t73\task72-crash\` and
`%TEMP%\opencode\t73\task72-coast-client03-console-excerpt.txt`.

The crash is `VM_UnarchiveStack+0x49` (`0x006B1EC9`, read at `0x00006AF1`) when
`VM_Resume` restores a client `wait` stack. The first script error is
`type object is not an int` at `clientscripts/_zombiemode.csc:1251` (the
`zombie_rise_burst_fx` style `playfx(i,billow_fx,...)` after `wait(.25)`); the
locals (`i`, `localPlayers`, `snd_played`, `burst_fx`) are wrong, then the
exception cleanup trips `cscr_variable.cpp(3032)/(2610)/(1608)` and the client
exits `0xC0000005`. The client pools were not exhausted (no `T72SCR: vm guard`
line). This is consistent with a stale client wait entry: the rise-burst thread
is ended (`stop_zombie_rise_fx`) around the wait, the archived stack buffer is
freed/reused, and the time-array entry is later resumed with another buffer's
locals. That analysis belongs to the Windows task-72 client and is not changed
by this task.

**In this task the signature did not reproduce in any of the three runs.**
Run 1 passed the exact task-72 crash window (client 3 launched 20:37:57,
`t=550 s` in-world at 20:50:11; the 20:51:44 sample at t=635 s already had ten
players). Run 2 (client 3 at 21:50:12, crash window 22:02:25) had the t=503
(22:02:02) and t=634 (22:04:12) samples with ten players; run 3 (client 3 at
22:15:09, window 22:27:22) had t=504 (22:26:50) and t=636 (22:29:01) the same.
Every client `bo1_emergency.log` contains only the build line, no client
`BO1_HEADLESS CRASH`/`ASSERT`, no `script runtime error` in any
`console_mp.log`, and the strict runs report `client_crashes=0` and
`client_asserts=0`. No game code was changed to mask it; the task-72
`windows/zombie_coast` client bug remains a separate pre-existing client-side
issue and is not claimed fixed here.

## Limitations

- The ten clients are on the owner's desktop; the input desktop must be
  `Default` for `SendInput` to reach the game windows. The harness records the
  input desktop name at start.
- The clients use `bo1_assert_nonfatal 1` (the same as task 72): a pre-existing
  client assert is logged and recorded as client evidence, not as a server
  pass. The three-run PASS criteria are the server's 10 players, 0 deaths,
  0 `Com_ERROR`, 0 server asserts, no client crash, and the 20 in-world minutes.
- The five-second god retry window can log `no bo1_god on` before the server
  line arrives; the line is checked again before any retry, and a client that
  already has god is not re-sent.
- Evidence is under `%TEMP%\opencode\t73\headed\`; the run folders are
  `build\run\soak-headed\zombie_coast\<runTag>\`. They are never reused.
- Run 1 used the first headed harness (no strict gate; the emergency/WerFault
  watcher was added before run 2). It passed the same 20-minute criteria. Runs
  2 and 3 use the strict-gate harness. The failed first run-2 attempt remains
  as a `FAIL` line in `results-coast-linux-headed.txt`; it is not counted as
  one of the three PASSes and no false PASS is recorded.
- `task8_strict_wait` prints `expected=1` (the value captured at map init)
  while the live `bo1_roundminplayers` is 11; the evidence is the `n=10/11`
  wait, the harness lowering it to 10, and the ten spawns immediately after.
  The strict results report `getnum_max=10`; the older run-1 line reports 4
  because its sampler read the pre-strict `bo1_getnumconnected` line.
- The task-72 `windows/zombie_coast` client crash is a separate client-side
  issue. It did not reproduce here, so this task does not claim a fix for it;
  the task-72 analysis and the preserved crash report remain the reference.
