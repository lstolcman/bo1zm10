# 10-player spawn on zombie_cod5_prototype: players pile near one point / bodies clipped or stuck (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records a bug finding for a future owner decision. It is **not** a task
> and is not scheduled by the project task list (`PLAN.md`, `PROGRESS.md`,
> `handoff.md`, `dev/tasks/README.md`). Skip `todos/` during a task set. Do not
> change code, configs, mods or runner defaults because of this file.
>
> Promote it into a real task only after an explicit user decision.

Date: 2026-11-29

## Owner report

On `zombie_cod5_prototype` (Nacht der Untoten), 10 players spawn and they look
like they spawn near one spawn point. Sometimes they are stuck. The screenshot
shows a player body clipped/embedded at the stairs and several overlapping name
tags / `500` score rows.

Screenshot: `dev/bugs/stacked too many players.png` (owner-attached, 2026-11-29).

## Conditions

- Dedicated server, 10 players, **headed 640×480, ultra low settings**.
- Owner's launcher (`dist` runners / `build-koledzy\Release`), normal play
  (`task8_final 0`, `task8_invuln 0`).
- Task 54 (`72fa1d1`) recently changed the initial `task8_spawn` placement to
  balanced `3/3/2/2` with a 32-unit per-struct ring and a grounded fallback. This
  report is the owner's observation and **may still reproduce on the Task 54
  build**; it has not yet been reproduced in a controlled run for this note.

## Evidence

- Screenshot `dev/bugs/stacked too many players.png`: a body appears embedded at
  the stair/wall line, another body/limb in the foreground, and the scoreboard
  side shows several `500` rows (multiple players close together).
- Task 54's own headed 10-player logs (`%TEMP%\opencode\t54-after7-host.log`,
  `t54-after8-host.log`) show `counts=3/3/2/2 fallbacks=0`,
  `task8_spawnchk below_z=none`, ten `h=100 ss=playing`. So if the pile still
  appears, the struct count is probably not the whole cause: look at the engine
  push into tight geometry, a wrong floor under one offset, or a client that
  spawns through the late-join / `player_respawn_point` path instead of
  `task8_spawn`.

## Expected

- Ten players spawn at distinct, grounded points; no body inside another body,
  no one stuck, no one in the floor.

## Reproduction plan (future task, not this note)

1. Dedicated server on `zombie_cod5_prototype`, 10 expected players
   (`dist\Host Dedicated.bat 10`, `bo1_join_freeze_ms` large enough for all ten;
   or `bo1_strict_wait 1`).
2. Ten headed 640×480 clients with **ultra low** settings from
   `build-koledzy\Release` (the `dist` runners / the
   `%TEMP%\opencode\t54-headed10p.ps1` harness; per-client run folders keep the
   logs and `bo1_shots` JPGs).
3. On every run capture:
   - `task8_spawn … counts=…` (slot -> struct, final per-player origin),
   - `task8_spawnchk` (`below_z=`, `unmoved=`),
   - `task8_probe` / `task8_probe2` `d=` / `m=` after a held `+forward`,
   - 2-3 client JPGs of the spawn room from different clients,
   - `placeSpawnpoint` / "in solid" warnings.
4. Repeat 2-3 times; the owner reports "sometimes they stuck", so at least one
   run needs to reproduce the pile.

## What to look at later

- Task 54's ring spread and `fallback_in_solid` path.
- Engine GJK player push in the stair/wall corner (it can shove a stacked pair
  into geometry even when the origins are separate).
- The map's `initial_spawn_points` / `player_respawn_point` origins and their
  `placeSpawnpoint` "in solid" warnings (the first bug note's server log also
  shows three "Spawner … is in solid" lines on this map).
- Whether the affected player came from `task8_spawn` or from a `kbcoop`
  late-join / round-end respawn (`player_respawn_point` can put several players
  on one point).
- The Task 8 / eacad2f `task8_no_intersection_kill` >4-player override: it stops
  the anti-stack kill, so the remaining symptom is visual/collision, not damage.

## References

- Screenshot `dev/bugs/stacked too many players.png`.
- `docs/task54-balanced-spawn-placement.md` (the current placement and its
  `3/3/2/2`, ring, `below_z=none` evidence).
- `docs/bug-10p-round2-wounded.md` (the earlier 10-player pile/round-2 last-stand
  bug).
- `%TEMP%\opencode\t54-after7-host.log`, `t54-after8-host.log`.
