# Task 73 - Coast retest: dedicated server on Linux (WSL)

Status: DONE 2026-12-06 (3/3 PASS, headed)

Branch: `69-70-dedicated-server` (after task 72)

## Goal

Re-test `zombie_coast` with **three 20-minute runs** of a 10-player, god-mode,
**headed (visible window on the user`s desktop) client** lobby against the **Linux WSL dedicated server**.
If the task-72 client crash reproduces, analyze it and fix it.

This is one of three configs; the others are task 74 (Windows dedicated) and
task 75 (stock `BO1Zombies.exe +set dedicated 1` server). Run them one at a
time, never concurrently.

## Context

Task 72 saw `windows/zombie_coast` fail at ~733 s: client 3 crashed in the
retail `clientscripts/_zombiemode.csc` burst thread (`playfx`/`playsound`
received script objects; VM exception cleanup faulted at `0x006B1DF9`,
`0xC0000005`), while the server stayed healthy. The same map on the **Linux**
server passed 20 minutes with the same clients, so the failure is intermittent.
Full evidence: `docs/task72-10-player-soak.md` ("Coast") and
`%TEMP%\opencode\t72\windows\zombie_coast\client03-a1-stdout.log`.

## Method

- Reuse `tools\soak10.ps1` / `tools\soak10-matrix.ps1`; server platform `linux`.
- Map: `zombie_coast` only. Players: 10. Minutes: 20 in-world after all ten are
  `CA_ACTIVE`. `/god` per player as in task 72.
- **headed clients**: a visible game window on the user's desktop, the
  `tools\headed.ps1` path - **not** `bo1_headless_client`/private-desktop
  clients. 10 instances, 640x480, `com_maxfps` 10-12, unique names. Type `/god`
  in each real console via SendInput (activate window, `~`, `/god`, Enter).
  Record the window-created line and the server's `bo1_god: client N on` for
  every player. Do not use `bo1_testclient_*` on the owner's desktop.
- Three consecutive runs, fresh clients and server each time. Keep each run's
  logs before the run folders are reused.
- If a client crashes: capture the exact engine log, `bo1_emergency.log`, exit
  code, and the GSC/VM location; compare with the task-72 coast crash; find the
  mechanism and fix it. Then rerun until three clean 20-minute runs exist.
- The server must show 10 players, 0 deaths, 0 `Com_ERROR`, 0 asserts at the
  end of every run.

## Acceptance

- Three 20-minute PASS runs on the Linux server with 10 god-mode headed clients, or the exact failing runs with the crash mechanism and a fix.
- Any fix is committed with the detailed message format; the coast crash
  analysis is appended to `docs/task72-10-player-soak.md` or a new
  `docs/task73-coast-linux.md`.
- Evidence under `%TEMP%\opencode\t73\`.

## Out of scope

Tasks 74 and 75 (other configs), other maps.

---

## Result / detailed summary

**DONE 2026-12-06: 3/3 PASS with ten headed clients.**

- Run 1 (`run1`): lobby 195 s, 20.2 in-world minutes, 10/10 visible window
  lines, 10 `bo1_god: client N on`, 0 deaths, 0 `Com_ERROR`, 0 asserts,
  RSS 432.5/434 MB.
- Run 2 (`run2d`): lobby 198 s, 20.2 in-world minutes, 10/10, 10 god,
  0/0/0, RSS 432.4/434.1 MB, `getnum_max=10`.
- Run 3 (`run3`): lobby 198 s, 20.1 in-world minutes, 10/10, 10 god,
  0/0/0, RSS 432.5/434.1 MB, `getnum_max=10`.
- The first run-2 attempt (`run2`) FAILED: the default task8 join window
  started round 1 with the first five clients while the slow headed clients
  were still loading; the first zombie wave put clients 3/4 in last stand.
  The harness now passes `+set bo1_strict_wait 1` on the server command line,
  sets `bo1_roundminplayers 11` after the map loads and lowers it to 10 only
  after all ten god-on lines. `task8_strict_wait` logs the wait at
  `n=10/11`; round 1 and the first wave start after the lowering, with all ten
  players already god. The FAIL line remains in
  `build\run\soak\results-coast-linux-headed.txt` (no false PASS).
- The task-72 `windows/zombie_coast` client crash **did not reproduce**: no
  `BO1_HEADLESS CRASH`/assert in any client `bo1_emergency.log`, no
  `script runtime error` in the client logs, all ten clients alive at the
  733 s window and at t=1200. The task-72 analysis in
  `docs/task73-coast-linux.md` ("Task-72 crash analysis") is unchanged; no game
  code was changed to mask it.
- New `tools\soak10-headed.ps1`: reusable `-Platform windows|linux`,
  `-ServerExe`, `-ServerExtra`, `-Minutes`, `-Players`, `-LogRoot`,
  `-ResultFile`; ten separate headed windows, `nosnd`, SendInput `/god`,
  per-PID emergency/WerFault monitoring. Tasks 74/75 must use the same headed
  path.
- Evidence: `%TEMP%\opencode\t73\headed\run1|run2d|run3\` (server log,
  `harness.log`, `samples.txt`, per-client `console_mp.log`,
  `bo1_emergency.log`, harness log); results
  `build\run\soak\results-coast-linux-headed.txt`; write-up
  `docs/task73-coast-linux.md`.
- Ten headed clients fit: 11,857 MB combined client RSS, 73% total CPU load,
  WSL server 444 MB (Ryzen 5 3600 6c/12t, 80 GB RAM, RTX 3090).
