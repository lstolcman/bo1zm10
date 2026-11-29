# Bug: 10-player round-2 spawn leaves the team "wounded" (last stand)

Fixed 2026-11-29, mod-only (GSC). No `.exe` change, no C++ rebuild.

## Report

Hosting a private match from `dist\Host Menu.bat` and joining with
`Join Player 1.bat` ... `Join Player 10.bat`: the players connect, round 1
plays normally, and after the round ends and round 2 starts the clients are in
last stand ("wounded"). The host revives them, and some go wounded again. It
looks like too many players on one spawn point.

## Root cause

Two retail behaviours and one normal-play default in `task8shots`:

1. `maps\_zombiemode_spawner::track_players_intersection_tracker()` runs every
   0.5 s and does `dodamage(1000, (0,0,0))` to **both** players of any pair
   within 18 units (2D, `|dz| <= 60`). The result is a last stand:
   `bo1_death ... enter last stand ... mod 0 damage 322/363 health -222/-263`.
2. At `end_of_round`, `spectators_respawn()` calls `spawnPlayer` ->
   `spectator_respawn()` for every spectator. `check_for_valid_spawn_near_team()`
   selects a `player_respawn_point` with `revivee.entity_num + 1`; the model fix
   has already rewritten `entity_num` to `entity_num % 4`, and Nacht has four
   points, so with 10 players several share one origin. The new `ClientSpawn`
   clears `ps.otherFlags`, so the spawn-window invulnerability is gone.
3. `task8_no_intersection_kill()` returned true only when `task8_invuln != 0`.
   The normal launchers do not set that dvar, so the anti-body-stack kill was
   active in a normal 10-player game.

`Host Menu.bat` with no argument also leaves `bo1_expectedplayers 1`, so round 1
starts with the host alone and the `Join Player N` clients are kbcoop late
joiners; they all respawn together at the end of round 1.

The round-1 players were protected by `task8_spawn`'s
`EnableInvulnerability()`. In normal play nothing disabled it (the 50 ms guard
only starts with `task8_final 1`), so round 1 was accidentally immune and the
bug appeared at the first round-end `ClientSpawn`.

## Fix

`mods/task8shots/maps/task8shots/_shots.gsc`:

- `task8_no_intersection_kill()` returns true for `getplayers().size > 4` as
  well as while `task8_invuln` is on. The four retail spawn points cannot hold a
  5-10 player group; four or fewer players keep the retail anti-stack
  behaviour.
- `task8_round_watch()` calls `DisableInvulnerability()` at every
  `start_of_round` in normal play (`task8_final 0`), so the placement
  `EnableInvulnerability` is a spawn window only. The Task 8 soak keeps the flag
  because `task8_guard_watch` owns it (`invuln_off=0` at the round start).
- `mods/README.md` documents the normal 5-10 player behaviour.

No kbcoop change is required: kbcoop's `respawn_between_rounds` calls the same
retail `spectator_respawn`, which is the path that stacks the origins. The
damage comes from the retail tracker, not from kbcoop.

## Validation

10-client headless A/B on `zombie_cod5_prototype` (listen host `User 1` + 9 pure
clients), `bo1_expectedplayers 10`, `bo1_join_freeze_ms 5000`,
`task8_final 0`, `task8_invuln 0`, `task11ded` round cleaner to force the
round-end respawn. Tags `t52-respawn-old` and `t52-respawn-fixed`:

| | old `_shots.gsc` | fixed `_shots.gsc` |
|---|---|---|
| round 2 start | `t=56950 rn=2 n=8 unfrozen=8` | `t=54950 rn=2 n=9 unfrozen=9 invuln_off=9` |
| tracker last stand | 6 players at `t=46050`, `mod 0 damage 322`, `h -222` | none |
| late joiner spawn | `late_spawn t=46200 h=2` | `h=100` |
| `bo1_death` count | 6 | 0 |
| `task8_hurt` | `h 100 -> 2` for six players | none |
| `script runtime error` | 6 | 0 |

Logs: `%TEMP%\opencode\t52-respawn-old-host.log` and
`%TEMP%\opencode\t52-respawn-fixed-host.log`. The old code is exactly the
`HEAD` version of `_shots.gsc`; the fixed run used the working-tree file. Both
hosts exited 0 and all 9 pure clients exited 0 in the fixed run.

An older kbcoop-only 10-player run shows the same signature:
`build\run\host\main\console_mp.log:3278487`, clients 5/8/9 enter last stand in
the same frame with `mod 0 damage 363`.

## Limitations

- The anti-body-stack kill is off for any >4-player game, including a 5-player
  game where a pair stands close on purpose. The engine's own player push still
  separates bodies; zombies still damage players normally.
- Four or fewer players keep the retail anti-stack kill.
- The fix is a loose GSC under `mods/task8shots`; `build\Release\mods` and
  `build-koledzy\Release\mods` were synced by hand for the validation. A normal
  CMake build copies it through `copy_mods`.
- The user's original 15:21-15:32 server log had already been overwritten by the
  15:36 host start, so the A/B uses the same code path and scenario rather than
  that exact log.
