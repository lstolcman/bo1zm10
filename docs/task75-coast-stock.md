# Task 75 - Coast retest with the stock executable as the server

**Status: DONE (2026-12-07): 3/3 PASS on the stock-exe server; death-path crash fixed.**

Branch `69-70-dedicated-server`, after task 76 (`41cd6f3`). Nothing is pushed.

## What was asked

Three 20-minute runs of `zombie_coast` with ten headed (visible desktop) `BO1Zombies.exe`
clients, each `/god`, against the **stock executable server**
`build-dist\Release\BO1Zombies.exe +set dedicated 1` (the task-11 single-exe dedicated
mode), not `bo1zombies_dedicated.exe`. A client or server crash is analyzed and fixed
only if it is a new cause. Zombies must die and fall on at least one run.

## Harness: `-StockServer`

`tools\soak10-headed.ps1` gained `-StockServer` (the documented
`-ServerExe build-dist\Release\BO1Zombies.exe -ServerExtra '+set dedicated 1'` pair
auto-enables it too). The dedicated mode is unchanged.

Three engine facts shape the stock mode:

1. **No stdout.** `Sys_Print` mirrors to stdout only in the `BO1_DEDICATED` target
   (`src/win32/win_main.cpp:1627`). The stock exe's console goes to the Task 68 window
   and `logfile 2` writes `<fs_h>\main\console_mp.log`; the harness reads that file for
   every server line and status block.
2. **No piped stdin.** `Sys_ConsoleInput` reads stdin only under `BO1_DEDICATED`
   (`src/win32/win_syscon.cpp:466`); the full exe reads its `CoD Black Ops WinConsole`
   window. `status`, `dvardump` and `quit` are posted as `WM_CHAR` to that window's
   input line (`EnumChildWindows` -> the bottom single-line `Edit`), so the harness does
   not need focus or `SendInput`. A probe confirmed `status` answers and `quit` exits 0
   with the window hidden. The original piped-stdin request is not implemented by the
   stock exe; the console-window path is its real admin input.
3. **Retail inactivity.** The full exe's default config has `g_inactivity 120`; the
   dedicated target's does not. Both idle `/god` players were dropped at server time
   ~168 s in the first 2-player smoke run. Stock mode passes `+set g_inactivity 0`
   (harness-only; the dedicated invocation does not).

Stock mode also:

- resolves the engine child of the `cmd /c` wrapper for RSS and liveness, and hides the
  Task 68 console immediately (`ShowWindow(SW_HIDE)`); the console still receives
  `WM_CHAR` and keeps logging, as the probe and the runs showed;
- waits for `sv_running 1` in the engine log **and** `map: <map>` from `status` before
  the lobby starts (the full exe's `Server: <map>` line appears before the level is in);
- reads the server emergency log from `build-dist\Release\main\bo1_emergency.log`
  (the stock exe writes it under `fs_b`, not `fs_h`);
- keeps the dedicated mode's `bo1_assert_nonfatal 1`, strict gate
  (`bo1_roundminplayers Players+1` -> `Players` after ten god-on lines), ten visible
  clients, `/god` by real `SendInput`, and the same 20-minute criteria.

## Method

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\soak10-headed.ps1 `
  -StockServer -Maps zombie_coast -Minutes 20 -Players 10 -SampleSec 120 `
  -StartStaggerSec 10 -LobbyTimeoutSec 900 `
  -ResultFile build\run\soak\results-coast-stock-headed.txt `
  -LogRoot "$env:TEMP\opencode\t75\runN" -RunTag t75runN
```

Three consecutive runs, no `-Resume`, each into a fresh `LogRoot` and client run folder.
The in-world clock starts after ten `CL_InitCGame` lines, ten `bo1_god: client N on`
lines from the stock server's game module, and ten spawned status rows.

## Results: three 20-minute stock-server runs

| run | lobby s | in-world min | windows | god on | deaths | Com_ERROR | asserts | RSS start/end MB | server exit | verdict |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 130 | 20.0 | 10/10 | 10 | 0 | 0 | 0 | 507.7/509.5 | 0 | **PASS** |
| 2 | 130 | 20.0 | 10/10 | 10 | 0 | 0 | 0 | 507.6/606.9 | 0 | **PASS** |
| 3 | 130 | 20.0 | 10/10 | 10 | 0 | 0 | 0 | 606.7/607.0 | 0 | **PASS** |

Every run: ten visible `CoDBlackOps` windows and ten `bo1_god: client N on` lines;
samples steady at `players=10 god=10 ec=19 rn=1 deaths=0 comerr=0 asserts=0`; no
client `script runtime error`, no client `BO1_HEADLESS CRASH`/`ASSERT`; the only client
`Com_ERROR` is the expected `Server Disconnected - Server quit` after the harness ends
the server. The stock server's `generic_human` is **957** nodes and every sampled client
tree is 957 (`bo1_animtree_seed: inst=0 seeded 1 of 35 AI-only actor names`), i.e. the
task-76 fix is active in the stock exe. The stock server's `GAME_DROPPEDFORINACTIVITY`
matches in run 1 are localization-asset names, not drop events. RSS starts at 507 MB
(507/606 MB after the first run's working set was trimmed); run 2 grew ~100 MB during
the lobby and then stayed flat, run 3 stayed flat at 607 MB.

## Death check and the new crash it found

The ten god players do not shoot, so the three soak runs have no zombie deaths. A
separate stock-exe death run was made: headless dedicated (the same game module) with
the server-side test client (`bo1_testclient_fight 1`, `bowie_knife_zm`,
`firerange 80`) plus one headed pure client at the spawn, 5 minutes, `bo1_autoquit`.

**Pre-fix run** (`%TEMP%\opencode\t75\death-run1`): 50 `bo1_deadactor` lines (all
`ch_dazed_*_death` with gravity 800) and then the server exited `0xC0000005` at
`0x004DFFDA` (`BO1Zombies.exe+0xDFFDA`) at level time 256 s. The crash report
(`Documents\BO1Zombies\crashdumps\20261207-052841-dc475f6-dirty-server`, extracted under
`%TEMP%\opencode\t75\crash-052841`) gives:

```
exception: 0xC0000005 at 0x004DFFDA, read at 0x0000001C
EIP=004DFFDA EAX=0A6F7578 EBX=06187438 ECX=00000000 EDX=00000000 ESI=00000002 EDI=01874D60
fault   BO1Zombies.exe!BG_Player_DoControllersSetup+0x5A
frame 1 BO1Zombies.exe!G_PlayerController+0x8C
frame 2 BO1Zombies.exe!G_DObjCalcPose+0xA1
frame 3 CM_PointTraceToEntities_r+0x8A (server trace)
frame 4 BO1Zombies.exe!SV_TracePoint+0x485
frame 5 BO1Zombies.exe!G_SP_HeadlessFightCommand+0x1F09
frame 6 BO1Zombies.exe!SV_UpdateBots+0xB6
frame 7 BO1Zombies.exe!SV_ServerThread+0x725
```

`EDX` is the thread-local `bgs` pointer and the faulting read is
`[bgs + es->number*4 + 0x14]` (`bgs->proneTime[2]`), so `bgs` was **null**.
`SV_UpdateBots` runs from `SV_PreFrame` (`sv_main_mp.cpp:1207`), outside `ClientThink`'s
`bgs = &level_bgs` scope (`g_active_mp.cpp:1746-1767`). The test client's aim trace hit
the headed player; `SV_TracePoint` -> `G_DObjCalcPose` -> `G_PlayerController` ->
`BG_Player_DoControllersSetup` read the null `bgs`. `G_PlayerController`'s
`iassert(bgs == &level_bgs)` was logged and continued (nonfatal asserts), then the
dereference crashed.

This is a new cause: not the task-74 `PM_Weapon_WeaponTimeAdjust` crash
(`0x004485F9`), not the task-72 client `_zombiemode.csc` VM crash, and not the task-76
animtree/index mismatch. It is in shared server code and could also hit the dedicated
target whenever a test-client trace hits a player; the earlier dedicated death runs
did not exercise that exact trace.

**Fix** (`src/server_mp/sv_main_mp.cpp`, `SV_UpdateBots`): save the thread's `bgs`, set
`bgs = &level_bgs` for the bot command generation (`G_SP_HeadlessReplayCommand` /
`G_SP_HeadlessMoveCommand` / `G_SP_HeadlessFightCommand` / `SV_BotThink`), then restore
it before `SV_ClientThink`, which sets and clears `bgs` itself and asserts `bgs == 0` on
entry. The wrapper is deliberately narrow: real clients never enter this branch
(`bIsTestClient`), so the ten-player soak path is unchanged. Both the stock exe and the
dedicated target were rebuilt (`41cd6f3-dirty 2026-12-07T04:34:25Z`).

**Post-fix run** (`%TEMP%\opencode\t75\death-postfix`, same scenario, autoquit 300 s):
**exit 0**, 35 `bo1_deadactor` lines (33 with `ch_dazed_*_death`, anim time advancing
0.09 -> 0.90, gravity 800), 0 crash, 0 assert, 0 `Com_ERROR`. No new crash report was
created. The exact trace path that crashed at 256 s ran to the 300 s autoquit.

**Visual** (`%TEMP%\opencode\t75\death-listen-postfix2`): the stock exe as a real-window
listen host with `bo1_testclient_realwindow 1` and `bo1_testclient_watchkill 3`,
`r_aaSamples 1` (the default 4x MSAA made `GetRenderTargetData` fail with `0x8876086c`).
The host logged 34 `bo1_deadactor` lines and wrote 60 back-buffer JPGs to
`build-dist\Release\main\screenshots\`. Key frames copied to
`%TEMP%\opencode\t75\death-listen-postfix2\shots\`:

- `bo1_watch1_1.jpg`: the zombie in the death pose, arms up, starting to fall;
- `bo1_watch1_5.jpg`: the same body collapsed/crouched on the floor next to a standing
  zombie;
- `bo1_watch2_5.jpg` / `bo1_watch2_12.jpg`: the body face-down/on its side on the floor;
- `bo1_watch3_5.jpg` / `bo1_watch3_12.jpg`: the body **flat on its back** on the floor,
  legs sprawled, next to the shooter. This is the "zombies die and fall" evidence.

The listen host was stopped by its `Seconds` timeout, so it has no exit-code value; the
dedicated post-fix run above is the exit-0 evidence.

## Post-fix real-client check

After the rebuild, the same `-StockServer` harness ran ten headed `/god` clients for
5 minutes on the rebuilt stock exe (`41cd6f3-dirty 2026-12-07T04:34:25Z`, console title
`BO1Zombies Build 2026-12-07 05:34:25`):

```
RESULT;...;verdict=PASS;...;lobby_sec=130;inworld_min=5;windows=10;max_players=10;
deaths_engine=0;com_errors=0;crashes=0;asserts=0;god_on=10;server_exit=0
```

10/10 windows and god-on lines, 130 s lobby, 5.0 in-world minutes, RSS 507.7/509.5 MB,
0 deaths/`Com_ERROR`/asserts, exit 0. The rebuilt server logs the same
`bo1_animtree_seed: inst=0 seeded 1 of 35 ...` and `generic_human nodes=957`. Result
`build\run\soak\results-t75-postfix-5min.txt`; log
`%TEMP%\opencode\t75\postfix5\zombie_coast\`.

## Limitations

- The three 20-minute PASS runs used the pre-fix exe
  (`41cd6f3-dirty 2026-12-07T00:55:59Z`). The bot-path fix was made afterwards; it only
  changes the `bIsTestClient` branch of `SV_UpdateBots`, which the ten real clients never
  enter. A post-fix 10-player stock run (above) checks the rebuilt binary on the same
  path; the three 20-minute soak numbers are unchanged by the fix.
- The stock exe has **no piped-stdin console path** (`Sys_ConsoleInput`'s pipe reader is
  `BO1_DEDICATED` only). The task's requested stdin `status`/`quit` is not implemented by
  this binary; the harness uses the Task 68 console window with `WM_CHAR`, which is the
  stock exe's real admin input.
- `+set g_inactivity 0` is a harness-only dvar: the full exe's retail default of 120 s
  dropped idle `/god` players in the first smoke run. The dedicated-target runs do not
  need it and the stock PASS runs all have it.
- The visual death proof is from a real-window listen host (same game module and
  animtree code), because a dedicated server has no renderer. The watchkill camera is
  close to the corpse and a standing zombie sometimes blocks the clearest frames; the
  `bo1_watch3_*` pair is unambiguous.
- The bot-path fix is in shared server code, but it was only exercised by the test-client
  trace; the ten-player god soak never runs `SV_UpdateBots` for a real client.
- The stock server RSS varies between runs (507 MB vs 607 MB after the first run's
  working set was trimmed); within a run it stays flat after the lobby, with no
  monotonic growth.
- The client `Com_ERROR: Server Disconnected - Server quit` in every client log is the
  expected teardown message after the harness ends the server; it is not a run error.
- The crash report zip is 80 MB (over the 20 MB upload cap) and stays under
  `Documents\BO1Zombies\crashdumps\`; the extracted copy is under `%TEMP%`.

## Evidence

- Results: `build\run\soak\results-coast-stock-headed.txt` (three PASS lines) and
  `build\run\soak\results-t75-postfix-5min.txt` (post-fix check).
- Three runs: `%TEMP%\opencode\t75\run1|run2|run3\zombie_coast\` (engine log, harness,
  samples, client evidence).
- Smoke runs (harness bring-up, kept): `%TEMP%\opencode\t75\smoke\` (inactivity drop),
  `smoke2\` (PASS after `g_inactivity 0`).
- Pre-fix death crash: `%TEMP%\opencode\t75\death-run1\` (50 deadactor lines, emergency
  log `build-dist\Release\main\bo1_emergency.log`), crash report
  `Documents\BO1Zombies\crashdumps\20261207-052841-dc475f6-dirty-server\` extracted to
  `%TEMP%\opencode\t75\crash-052841\`.
- Post-fix death run: `%TEMP%\opencode\t75\death-postfix\` (exit 0, 35 deadactor).
- Visual: `%TEMP%\opencode\t75\death-listen-postfix2\shots\` and the full 60-frame set in
  `build-dist\Release\main\screenshots\`.
- Code: `tools\soak10-headed.ps1`, `src/server_mp/sv_main_mp.cpp` (`SV_UpdateBots`).
