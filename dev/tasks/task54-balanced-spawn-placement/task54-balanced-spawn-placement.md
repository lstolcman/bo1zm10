# Task 54 - balanced round-robin spawn placement, no stuck / in-ground players

Status: DONE 2026-11-29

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

---

## Result / detailed summary

DONE 2026-11-29. One commit on `main` (not pushed). Full write-up:
`docs/task54-balanced-spawn-placement.md`.

**What happened.** The Task 6/7 placement in
`mods/task8shots/maps/task8shots/_shots.gsc` was name-keyed: `User 1` alone
on struct 0, `Player N` -> struct `1 + ((N-2) mod 3)`. At 10 players that is
**1/3/3/3**: struct 0 unused, three bodies written to the same origin
(distance 0) on structs 1-3. Baseline reproduced on HEAD `18011c9` with the
headed 10-player harness: `t54-wave1` `counts=1/3/3/3` and `t54-beforeshot`
`counts=1/4/3/2` with four players at exactly `(72, 496, 1.125)`.

**Conditions.** `zombie_cod5_prototype` (Nacht), one dedicated server + headed
640x480 clients from `build-koledzy\Release` on one Windows machine,
`bo1_join_freeze_ms 120000`, `task8_final 0`, `task8_invuln 0`,
`sv_maxclients/com_maxclients 12`, `+forward` windows from the clients'
`players\config.cfg`. Harness `%TEMP%\opencode\t54-headed10p.ps1`.

**Root cause.** `task8_pick_struct()` used the player NAME (not the slot), and
`task8_spawn` pass 2 did `players[i] setorigin( structs[idx].origin )` with no
per-player offset, so players sharing a struct started at distance 0 and only the
engine GJK push separated them.

**Fix.** `task8_pick_struct()` is now `task8_wrap(i, nstruct)` (pure balanced
round-robin; `task8_wraponly` selects the same wrap, `task8_nospawnfix` still
disables the override, a malformed `nstruct` still falls back to the safe wrap).
Players sharing a struct are spread on a 32-unit horizontal ring
(`angle = 2*pi*k/cnt + struct yaw`, `k` = ordinal on that struct) and face
outward. Each offset point is grounded with a temporary `script_model` +
`placeSpawnpoint()` after a downward `BulletTrace` proves the floor is the
struct's own floor (+/-24 units); a blocked/far/missing-floor point falls back to
the struct origin and logs `task8_spawnwarn ... fallback_in_solid`. The written
z is never below the grounded struct origin. A single player on a struct keeps the
exact struct origin and yaw, and the round-start `FreezeControls(false)` /
`DisableInvulnerability()` path is unchanged. `task8_spawn` logs the final
origin/angle and `fallbacks=N`; new `task8_spawnchk` (6 s after placement)
logs `below_z=` and `unmoved=N/M`.

**Validation.** Two consecutive clean headed 10-player runs,
`%TEMP%\opencode\t54-after7-host.log` and `t54-after8-host.log`:
`counts=3/3/2/2 fallbacks=0`, `task8_spawnchk ... below_z=none`,
`bo1_death 0`, `Timing out client 0`, `Com_ERROR: 0`, all placed players
`h=100 al=1 ss=playing` with `d/m` grown 86.9-425.3 after the `+forward`
windows (e.g. after7 probes at `t=96050`). 5-player run `t54-spread5`:
`counts=2/1/1/1` with two players on struct 0 at `(0, 392)` and `(0, 456)`
facing opposite ways. JPGs inspected: `t54-spreadshot-c5-bo1_48000.jpg` (after:
Players 1/7/4/10 separate, tags readable), `t54-spreadshot-c1-bo1_54000.jpg`,
`t54-spreadshot-c7-bo1_48000.jpg` (feet on floor, no clipping),
`t54-after8-c1-bo1_82000.jpg`, `t54-beforeshot-c11-bo1_48000.jpg` (before:
tight cluster, overlapping tags).

**Files.** `mods/task8shots/maps/task8shots/_shots.gsc`, `mods/README.md`,
`docs/task54-balanced-spawn-placement.md`, `PROGRESS.md`, `handoff.md`,
`dev/tasks/README.md`, this file.

**Limitations.**
- `script runtime error` is 10 per run and they are the pre-existing retail
  `maps/_gameskill.gsc:573/578` + `_zombiemod.gsc:5896` class, which appears on
  the unmodified HEAD build at every real round start (2-player smoke: 80;
  HEAD 10-player `t54-wd5`: 406). Not caused by this change.
- Ten headed clients plus a dedicated server on one machine is flaky: in most
  runs exactly one client stays in `CS_CLIENTLOADING` and never enters the
  world (also on HEAD). The harness therefore launches a spare 11th client and
  gates on `bo1_expectedplayers 10`; the placement still gets ten players, and
  the evidence names the stalled player when it is one of Players 1-10.
- A client JPG cannot show bodies at distance 0 (each player faces outward and
  the engine push separates the stack in ~0.5 s); the pile is proven by the
  identical spawn origins in the log.
- Round 2+ respawns still use the retail `player_respawn_point` path (Task 52's
  anti-stack override), not this placement.
