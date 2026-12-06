# Task 74 - Coast retest: dedicated server on Windows

Status: HELD 2026-12-06 (1/3 PASS; death-path server crash -> task 77)

Branch: `69-70-dedicated-server` (after task 73)

## Goal

Re-test `zombie_coast` with **three 20-minute runs** of a 10-player, god-mode,
headed (visible window on the user`s desktop) client lobby against the **Windows dedicated server**
(`build-dist\Release\bo1zombies_dedicated.exe`). If the task-72 client crash
reproduces, analyze and fix it.

One of three configs; task 73 (Linux) runs first and task 75 (stock exe) runs
after this one. Never run two configs at once.

## Context

Task 72 saw `windows/zombie_coast` fail at ~733 s: client 3 crashed in the
retail `clientscripts/_zombiemode.csc` burst thread (`playfx`/`playsound`
received script objects; VM exception cleanup faulted at `0x006B1DF9`,
`0xC0000005`). The Linux server passed the same map and clients, so it is
intermittent. Full evidence: `docs/task72-10-player-soak.md` ("Coast"),
`%TEMP%\opencode\t72\windows\zombie_coast\`.

## Method

- Same harness and settings as task 73, server platform `windows`.
- Map `zombie_coast`, 10 players, 20 in-world minutes, `/god` per player,
  headed clients (visible windows on the user's desktop, 640x480,
  `com_maxfps` 10-12; `/god` typed via SendInput).
- Three consecutive runs. Capture every client's engine log before reuse.
- On a crash: exact log, emergency log, exit code, GSC/VM location, compare
  with the task-72 crash, find and fix the mechanism, rerun until three clean
  20-minute runs exist.
- Server must end with 10 players, 0 deaths, no `Com_ERROR`, no asserts.

## Acceptance

- Three 20-minute PASS runs on the Windows dedicated server, or the exact
  failing runs with the crash mechanism and a fix.
- Fix committed with the detailed message; analysis appended to the task-72
  doc or a new `docs/task74-coast-windows.md`.
- Evidence under `%TEMP%\opencode\t74\`.

## Out of scope

Tasks 73 and 75, other maps.

---

## Result / detailed summary

**HELD / NOT ACCEPTED (2026-12-06): 1 of 3 20-minute PASSes.**

- Run 1 (pre-fix, 22:49:31): FAIL. The Windows dedicated server began a NaN
  assert flood between in-world t=364 s and t=486 s (39,988 asserts at t=486 s,
  224,518 at t=626 s, 498,807 at t=850 s); the clients stayed healthy. Cause:
  the dedicated `Vec2NormalizeTo` stub returned 0 without writing `out` and the
  server AI player-push path used the uninitialized vector. Fixed with the real
  client pure-math body; the dedicated was rebuilt (`67b0cb0-dirty
  2026-12-06T22:10:16Z`).
- Run 2 (23:10:57): **PASS**. Lobby 131 s, 20.0 in-world minutes, 10/10 visible
  windows, ten god-on lines, 0 deaths, 0 `Com_ERROR`, 0 server asserts, 0 client
  crashes/asserts, RSS 436.3/439.1 MB, server exit 0. RESULT line in
  `build\run\soak\results-coast-windows-headed.txt`.
- Run 3 (23:34:15): FAIL. The owner took control of one client and knifed
  zombies; on the first real zombie death the dedicated server exited
  `0xC0000005` at `0x004485F9` (RVA `0x485F9`, exit code 3), emergency log
  `run3\server-bo1_emergency.log`, harness error `server unresponsive: no
  status output for 487 s (log stopped at 20605663 bytes)`. This is the
  death-path issue assigned to task 77; no game code was changed for it here.
  Exact binary/PDB are preserved in `run3\exe\`.
- The task-72 client `_zombiemode.csc`/VM crash did **not** reproduce in any
  run. Evidence: `%TEMP%\opencode\t74\run1|run2|run3\`, write-up
  `docs/task74-coast-windows.md`. No false PASS; the remaining runs are held
  until task 77 fixes the death-path crash.

