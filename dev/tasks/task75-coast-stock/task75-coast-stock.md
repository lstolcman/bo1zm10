# Task 75 - Coast retest: stock exe as the server

Status: DONE (2026-12-07)

Branch: `69-70-dedicated-server` (after task 74)

## Goal

Re-test `zombie_coast` with **three 20-minute runs** of a 10-player, god-mode,
headed (visible window on the user`s desktop) client lobby against the **stock executable server**:
`BO1Zombies.exe +set dedicated 1` (the original single-exe dedicated mode,
task 11), not `bo1zombies_dedicated.exe`. If the task-72 client crash
reproduces, analyze and fix it.

One of three configs; runs last, after task 73 (Linux) and task 74 (Windows).
Never run two configs at once.

## Context

Task 72 saw `windows/zombie_coast` fail at ~733 s in the retail
`clientscripts/_zombiemode.csc` burst thread (`playfx`/`playsound` received
script objects; VM exception cleanup faulted at `0x006B1DF9`, `0xC0000005`).
The Linux dedicated server passed the same map and clients, so the failure is
intermittent. Full evidence: `docs/task72-10-player-soak.md` ("Coast").

## Method

- Extend `tools\soak10.ps1` with a stock-server mode (e.g. `-StockServer`):
  same command lines as the dedicated exe, but `BO1Zombies.exe +set dedicated 1`
  instead of `bo1zombies_dedicated.exe`, still with piped stdin for
  `status`/`quit`.
- Map `zombie_coast`, 10 players, 20 in-world minutes, `/god` per player,
  headed clients (visible windows on the user's desktop, 640x480,
  `com_maxfps` 10-12; `/god` typed via SendInput).
- Three consecutive runs. Capture every client's engine log before reuse.
- On a crash: exact log, emergency log, exit code, GSC/VM location, compare
  with the task-72 crash, find and fix the mechanism, rerun until three clean
  20-minute runs exist.
- Server must end with 10 players, 0 deaths, no `Com_ERROR`, no asserts.

## Acceptance

- Three 20-minute PASS runs on the stock-exe server, or the exact failing runs
  with the crash mechanism and a fix.
- Fix committed with the detailed message; analysis appended to the task-72
  doc or a new `docs/task75-coast-stock.md`.
- Evidence under `%TEMP%\opencode\t75\`.

## Out of scope

Tasks 73 and 74, other maps.

---

## Result / detailed summary

**DONE 2026-12-07: 3/3 PASS on the stock-exe server, plus a death-path crash found and
fixed.**

Three 20-minute `zombie_coast` runs with ten headed 640x480 `/god` clients against
`build-dist\Release\BO1Zombies.exe +set dedicated 1` all passed: lobbies 130/130/130 s,
10/10 visible windows, ten `bo1_god: client N on` lines, 0 player deaths, 0
`Com_ERROR`, 0 asserts, server exit 0; RSS 507-607 MB. The stock server's
`generic_human` is 957 and every sampled client tree is 957, so the task-76 animtree
fix is active.

New `-StockServer` mode in `tools\soak10-headed.ps1`: engine log
`<home>\main\console_mp.log`, `status`/`dvardump`/`quit` through the Task 68
`CoD Black Ops WinConsole` with `WM_CHAR` (the stock exe has no `BO1_DEDICATED` stdin
pipe), hidden console, engine-child RSS/liveness, and `+set g_inactivity 0` (retail 120
dropped idle players). Dedicated mode unchanged.

The death check (headless stock dedicated + server test client + one headed client)
found a new crash: after 50 `bo1_deadactor` lines the server exited `0xC0000005` at
`0x004DFFDA` (`BG_Player_DoControllersSetup+0x5A`) at 256 s. The dump has `EDX=0`
(thread-local `bgs`) and reads address `0x1C`: `SV_UpdateBots` (from `SV_PreFrame`)
generates the bot command outside `ClientThink`'s `bgs` scope, and the bot's aim trace
hit the player (`SV_TracePoint -> G_DObjCalcPose -> G_PlayerController ->
BG_Player_DoControllersSetup`). Fixed in `src/server_mp/sv_main_mp.cpp` with a scoped
`bgs = &level_bgs` around bot command generation, restored before `SV_ClientThink`.
Both exes rebuilt. Post-fix death run: exit 0, 35 deadactor lines, 0 crash/assert/
`Com_ERROR`; listen-host watchkill JPGs show the death pose and a body flat on its back.
A post-fix 5-minute 10-player stock run also passed (10/10, 0/0/0, exit 0).

Evidence: `%TEMP%\opencode\t75\` (run1-3, death-run1, crash-052841, death-postfix,
death-listen-postfix2, postfix5), results
`build\run\soak\results-coast-stock-headed.txt` and `results-t75-postfix-5min.txt`,
write-up `docs/task75-coast-stock.md`.

