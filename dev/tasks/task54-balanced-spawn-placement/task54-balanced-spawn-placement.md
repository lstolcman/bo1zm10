# Task 54 - balanced round-robin spawn placement, no stuck / in-ground players

Status: TO BE STARTED

## Goal

When a 10-player zombie game starts, place the players fairly across the map's
`initial_spawn_points` structs and make sure nobody starts stuck inside another
body, inside the floor, or unable to move.

The owner asked for a round-robin distribution:

```
4 players -> 1/1/1/1
5 players -> 2/1/1/1
8 players -> 2/2/2/2
9 players -> 3/2/2/2
10 players -> 3/3/2/2
```

The current layout is name-keyed (`mods/task8shots/maps/task8shots/_shots.gsc`,
`task8_pick_struct` / `task8_ring3`): Player 1 -> struct 0, Players 2..10 ->
structs 1,2,3 in a 3-way ring, i.e. **1/3/3/3** at 10 players. Struct 0 is
under-used and three players are stacked on the same point.

## Files

- `mods/task8shots/maps/task8shots/_shots.gsc` (spawn placement, logging)
- `mods/README.md` (spawn section)
- `docs/task54-balanced-spawn-placement.md` (write-up + evidence)
- `PROGRESS.md`, `handoff.md` (current-state block)
- this task file (fill the result section at the end)

Do **not** touch the owner WIP in `dist\*`, `bo1_expectedplayers/`, `dev/bugs/`
or `todos/findings.md`.

## Implementation

1. **Balanced round-robin.** In `task8_spawn`, assign slot `i` to
   `task8_wrap(i, nstruct)` (pure `i % nstruct`). Remove the name-keyed
   `task8_ring3` special case and the "User 1 -> struct 0 alone" rule for
   dedicated servers / normal play. Keep the `task8_wraponly` override and the
   `task8_nospawnfix` switch. The fallback for a malformed `nstruct` stays the
   safe wrap.
2. **Counts.** Keep `cnt[]` and `used[]`; the logged `counts=` string must show
   the balanced pattern above.
3. **No overlap stuck.** Players sharing one struct still get the same grounded
   origin today. Add a deterministic spread so two players never start at
   distance 0:
   - For the `k`-th player at a struct with `cnt` players, offset the origin on
     a small horizontal ring/fan (e.g. radius 24-40 units, angle
     `2*pi*k/cnt`), then ground the offset point (Spawn a temp `script_model`,
     set its origin, `placeSpawnpoint()`, read the origin back, Delete).
   - Keep the yaw fan (`-40/0/+40`, pair `-20/+20`); the offset and yaw should
     point the player outward.
   - Never offset through a wall: after grounding, if the point is in solid,
     fall back to the struct origin (the engine push already separates bodies).
     Log the final origin for every player.
4. **No in-ground.** The current `placeSpawnpoint()` on a `script_model` already
   grounds the four structs, but validate the final per-player origin (trace /
   `placeSpawnpoint`) and never write a z below the grounded struct origin. Add
   a small upward epsilon (e.g. +1 unit) if the engine's feet origin needs it.
   Log any `placeSpawnpoint` warning ("in solid").
5. **Movement.** Keep the round-start `FreezeControls(false)` /
   `DisableInvulnerability()` path unchanged (Task 8 / eacad2f). Add a log line
   when a placed player is still frozen or below the struct z at the first
   `task8_probe` (diagnosis only, no behavior change beyond the spawn fix).

## Test (headed, 10 players, dedicated server, 640x480)

Use the dist runs, not a headless host:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File `
  C:\Users\Ryzen3600\AppData\Local\Temp\opencode\t54-headed10p.ps1 `
  -Tag t54-a -Players 10 -DurationSec 100 `
  -HostExtra "+set bo1_join_freeze_ms 120000 +set task8_final 0 +set task8_invuln 0"
```

The harness starts one dedicated server plus 10 headed 640x480 clients
(`build-koledzy\Release`), each in its own run folder, logs `build\run\t54-a\*\main\console_mp.log`
and `%TEMP%\opencode\t54-a-*.log`, and copies the client JPGs.

Pass criteria for **two consecutive runs** (connect order is stochastic):

- `task8_spawn ... counts=3/3/2/2` (or 3/2/3/2 depending on slot order) - no
  1/3/3/3 and no player at the map origin.
- 10 players in `task8_probe` / `task8_probe2`, all `ss=playing` / `h=100`.
- `d=`/`m=` grows for every player after `start_of_round` when a key is held
  (use `-ClientExtra "+set bo1_clientCommands \"45000:+forward;51000:-forward\""`).
- `bo1_death`, `task8_hurt`, `Timing out client`, `Com_ERROR:` and
  `script runtime error` counts are 0.
- At least 3 client JPGs inspected: no player body inside the floor, no two
  bodies interpenetrating at spawn, all 10 name tags readable on one scoreboard
  shot if possible.

Record exact run tags, log paths and JPG paths in the task result.

## Commit

One commit on `main` (the working tree already has owner WIP - stage only your
files). Subject `task54: balanced round-robin spawn placement`. Body must cover
what happened, conditions, root cause, fix, validation (runs, counts, logs, JPGs)
and limitations, per `AGENTS.md`. Sync `mods/task8shots` into
`build-koledzy\Release\mods` for the tests; that copy is not committed.
