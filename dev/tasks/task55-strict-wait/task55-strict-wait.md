# Task 55 - strict expected-player gate (`bo1_strict_wait`)

Status: TO BE STARTED

## Goal

Make `bo1_expectedplayers` a real gate on a dedicated server: the round must not
start until exactly that many players have finished loading and are in the
game. The current `task8shots` first-join window
(`bo1_join_freeze_ms`, default 20 s) deliberately starts round 1 with whoever is
connected so one hung client cannot deadlock the lobby
(`mods/task8shots/maps/task8shots/_shots.gsc:856-965`,
`docs/task11b-late-join.md`). That is the behavior the owner does not want as the
default for a controlled 10-player group.

Add a strict mode, keep the anti-hang fallback available as an opt-in, and keep
an admin escape hatch.

## Files

- `mods/task8shots/maps/task8shots/_shots.gsc` (`task8_spawn`)
- `mods/README.md` (dvar table)
- `dist/README.md`, `dist/Host Dedicated.bat`, `dist/Server Host.hta`
  (document/expose the new dvar; the HTA is a headed launcher, keep it working)
- `docs/task55-strict-wait.md`
- `PROGRESS.md`, `handoff.md`, this task file

## Implementation

1. New dvar `bo1_strict_wait` (default **0**):
   - `0` = current behavior: `bo1_join_freeze_ms` window / legacy
     `task8_connect_timeout_ms`; on timeout lower `bo1_expectedplayers` to the
     connected count, raise `all_players_connected`, start.
   - `1` = strict: **no window, no timeout**. Wait until
     `players.size >= GetDvarInt("bo1_expectedplayers")` or the retail
     `all_players_connected` flag is set. Do not lower `bo1_expectedplayers`,
     do not raise the flag yourself.
2. Admin escape hatch (must work from the dedicated console):
   - lowering `bo1_expectedplayers` to the connected count breaks the strict
     loop (poll it every 50-100 ms), or
   - setting `task8_strict_force 1` breaks it immediately (a plain `set` on the
     server console; log `task8_strict_force`).
   - `bo1_lobbystart <map>` still restarts the map and keeps the clients; the
     strict gate then applies to the new level, so document that the dvar/force
     path is the bypass, not `bo1_lobbystart` alone.
3. Optional bounded strict: `task8_strict_wait_ms` (default 0 = forever). If
   > 0 and the group is not full by then, fall back to the existing timeout
   path (lower expected, raise flag, start). This is the anti-hang fallback,
   opt-in only.
4. Logging: `task8_strict_wait` dvar line on arm/close/wait/timeout/force with
   `t=`, `n=`, `expected=`, `force=`.
5. Keep the existing `task8_spawn_timeout` / `task8_join_window` lines for
   non-strict runs unchanged.

## Test (headed, 10 players, dedicated server, 640x480)

Harness:
`C:\Users\Ryzen3600\AppData\Local\Temp\opencode\t54-headed10p.ps1`
(one dedicated server + N headed 640x480 clients, per-process logs).
`-Players` accepts a smaller number so the strict gate can be observed before
the rest join.

Run **A - strict holds**:
```
-Tag t55-a -Players 2 -DurationSec 40 `
-HostExtra "+set bo1_strict_wait 1 +set bo1_expectedplayers 10 +set task8_final 0 +set task8_invuln 0"
```
Expected: host log `task8_strict_wait ... n=2/10`, no
`task8_round start_of_round`, no `task8_spawn_timeout`; the two clients stay in
the loading/lobby state.

Run **B - strict completes**: same as A but `-Players 10` and a second launch
of the remaining 8 clients mid-run (or simply re-run with `-Players 10`); round
starts at `n=10`.

Run **C - admin escape**: strict, 2 clients, then on the dedicated console
`set bo1_expectedplayers 2` (the harness can send it with
`+set` at launch for the `-ClientExtra`? use a small PowerShell SendKeys/console
write or start a second host with the dvar already lowered). Expected: round
starts within a second, `task8_strict_force`/lowered-expected log line.

Pass criteria: A does not start; B starts at exactly 10; C starts after the
escape; no `Com_ERROR`, no `script runtime error`, clients exit normally.

## Commit

One commit on `main` (stage only your files; the working tree has owner WIP).
Subject `task55: strict expected-player gate`. Detailed body per `AGENTS.md`
(what happened, conditions, root cause, fix, validation, files, limitations).
