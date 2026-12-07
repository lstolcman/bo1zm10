# Task 74 - Coast retest: dedicated server on Windows

Status: DONE 2026-12-07 (3/3 PASS; run 4 kill path 340 zombie deaths)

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

**DONE (2026-12-07): 3/3 20-minute PASSes.**

The resume used the task-75-built final exes (`41cd6f3-dirty
2026-12-07T04:34:25Z`, console title `Build 2026-12-07 05:34:25`), which
contain the task-76/77 death-path and animtree fixes.

- Run 1 (pre-fix, 2026-12-06 22:49:31): FAIL. The dedicated server began a NaN
  assert flood between in-world t=364 s and t=486 s (39,988 asserts at t=486 s,
  224,518 at t=626 s, 498,807 at t=850 s); clients stayed healthy. Cause: the
  dedicated `Vec2NormalizeTo` stub returned 0 without writing `out`, and the
  server AI player-push path used the uninitialized vector. Fixed with the real
  client pure-math body (`dc475f6`); not counted.
- Run 2 (2026-12-06 23:10:57): **PASS**. Lobby 131 s, 20.0 in-world minutes,
  10/10 visible windows, ten god-on lines, 0 deaths/`Com_ERROR`/asserts, 0
  client crashes/asserts, RSS 436.3/439.1 MB, exit 0. RESULT line in
  `build\run\soak\results-coast-windows-headed.txt`.
- Run 3 (2026-12-06 23:34:15): FAIL (historical). The owner knifed a zombie; the
  server exited `0xC0000005` at `0x004485F9` (exit 3). Task 76 fixed the null
  `ui_gv_reloadSpeedModifier` and rebuilt; task 77 fixed the animtree on `main`.
  Exact exe/PDB preserved in `run3\exe\`.
- Run 4 (2026-12-07 06:23:48, **kill path**): **PASS**. Lobby 131 s, 20.0
  in-world minutes, 10/10 windows, ten god-on lines. At in-world t=489 s the
  server-side test client joined as an 11th player (`bo1_testclient 1`,
  `fight 1`, `knife bowie_knife_zm`, `firerange 80`, `god 1`, with
  `+set bo1_headless 1` and `sv_maxclients 11`) and produced **340
  `bo1_deadactor` kills** (`ch_dazed_a/b/c_death`, anim time advancing,
  gravity 800). 0 player deaths, 0 `Com_ERROR`, 0 asserts, 0 client
  crashes/asserts, RSS 432.2/503.8 MB, exit 0. 300 `PrintWindow` frames in
  `run4\zombie_coast\shots\`; the dedicated has no renderer and the cameras
  are in the horde, so the clear corpse close-up is task 76's controlled
  `bo1_watchkill` JPGs.
- Run 5 (2026-12-07 06:46:59, plain): **PASS**. Lobby 130 s, 20.0 in-world
  minutes, 10/10 windows, ten god-on lines, 0 deaths/`Com_ERROR`/asserts,
  RSS 507.1/508.1 MB, exit 0.
- Animtree node counts: server `bo1_animtree: inst=0 user=1 ... generic_human
  nodes=957`; client `bo1_animtree_client: file=generic_human ... nodes=957`
  (957 = 957).
- The task-72 client `_zombiemode.csc`/VM crash did **not** reproduce in any
  run. Evidence: `%TEMP%\opencode\t74\run1..run5\`, write-up
  `docs/task74-coast-windows.md`. No false PASS.


