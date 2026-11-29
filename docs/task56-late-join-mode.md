# Task 56 — late-join mode dvar: spectate until next round or spawn immediately

Status: **DONE** (2026-11-29). GSC-only (`mods/kbcoop`); no `.exe` change, no
rebuild. `main`, not pushed.

## Goal

A player who connects after round 1 has begun had exactly one behavior (Task
11b): spectate the team and spawn at the next `end_of_round`. Task 56 adds a
run-time choice, a server dvar passed on the `.exe` command line:

| `bo1_late_join_mode` | behavior |
|---|---|
| `0` (default) | **wait**: the Task 11b spectator path, unchanged — `spawnSpectator()` now, `level.spawnPlayer` at the next round end |
| `1` | **immediate**: the joiner is spawned playing in the current round through the same `level.spawnPlayer` call `respawn_between_rounds()` uses |

The normal first spawn (the round has not started yet) is not touched.

## What changed — `mods/kbcoop/maps/kbcoop/_kbcoop.gsc`

- `spawn_client()` reads `bo1_late_join_mode` once per connect. The normal
  first-spawn branch, the `mode 0` spectator branch and its struct/`spectator_respawn`
  placement are the same code as Task 11b; only the decision and the log lines are new.
- Every connect logs `kbcoop_join_mode t=<ms> n=<players> mode=<0|1> path=<normal|spectator|immediate>`.
  The dvar is seeded in `main_end()` (`arm t=...`) because the first `SetDvar`
  of a name is not written to the server log.
- `kbcoop_spawn_immediate()` (mode 1):
  - picks the `initial_spawn_points` struct farthest (2D) from the players
    already in the game (`kbcoop_farthest_join_struct`, `kbcoop_min_player_dist`,
    `kbcoop_hdist`);
  - if a body is within 48 units of that struct origin (the round-start
    1/1/1/1 case has every struct origin occupied), `kbcoop_join_point()` tries
    the eight 40-unit ring directions, grounds each with a temporary
    `script_model` + `placeSpawnpoint()` (`kbcoop_ground_point`, the Task 54
    idiom) and keeps the point farthest from the other players; a ring point in
    solid falls back to the struct origin;
  - the chosen point is carried by a temporary `script_model` assigned to
    `self.spectator_respawn`, because the retail `maps\_zombiemode::spectator_respawn`
    spawns the body on `self.spectator_respawn.origin`; `kbcoop_join_spot_cleanup()`
    puts the map struct back after `spawned_player` and frees the model, so a
    later round-end respawn uses the normal point;
  - sets `self.kbcoop_late`, starts the existing `unfreeze_after_spawn()` and the
    evidence thread, then `self thread [[level.spawnPlayer]]()` (the same call
    `respawn_between_rounds()` uses).
- Anti-body-stack protection: `task8shots`' `task8_no_intersection_kill()` already
  turns the retail 18-unit/1000-damage tracker off for more than 4 players.
  For 2-4 players `kbcoop_join_invuln()` waits for `spawned_player`, calls
  `EnableInvulnerability()` (a `ClientSpawn` clears `ps.otherFlags`, so setting
  it before the spawn would be lost), holds it for 3 s while the engine push
  separates the bodies, then `DisableInvulnerability()` and logs
  `kbcoop_join "invuln_off ... held_ms=3000"`. Normal play is not god mode.
- Evidence: `kbcoop_join "state ... ss=spectator|playing h= o="` on sessionstate
  changes and `kbcoop_join "playing ... h= al= o= score="` (plus the mode and
  spawn-point lines above).

`mods/README.md` documents the dvar and the logs. `dist/` was not edited (owner
WIP lives there); the dvar needs no launcher or menu change because the
launchers already forward `+set` arguments, and `bo1_late_join_mode` is unset
(= 0) unless the admin passes it.

## Validation (headed dedicated, 640x480, one machine)

Harness: `%TEMP%\opencode\t54-headed10p.ps1`, extended (temp copy only) with
`-LatePlayers N -LateAfterSec S` (launch extra clients after the host logs
`start_of_round`) and `-LateMove` (waits for the server's
`kbcoop_join "playing ... player=Player N"` line, focuses that client's window
and holds W twice through `keybd_event`, like `task8-input.ps1`). Host =
`build-koledzy\Release` dedicated server on `zombie_cod5_prototype`, clients
`fs_mods "kbcoop task8shots"`, `bo1_pureclient 1`, per-process run folders,
logs and `bo1_shots` JPGs. The changed `mods\kbcoop` was copied to
`build-koledzy\Release\mods` before every run.

| run | shape | result |
|---|---|---|
| **A** `t56-a` mode 0 | 2 clients, expected 2, `bo1_join_freeze_ms 5000`, `task8_final 0`, `task8_invuln 0`; Player 3 joins mid-round | **PASS** — `mode=0 path=spectator`; Player 3 `ss=spectator h=100` for the rest of round 1, no mid-round spawn. No JPG (`-NoShots` per the validation command); the spectator state is the `task8_probe` line below, and the committed Task 11b JPG shows the same `SPECTATING` screen for this unchanged path |
| **B** `t56-b4` mode 1 | same shape, mode 1 | **PASS** — `mode=1 path=immediate`; Player 3 `ss=playing h=100` within 100 ms of the connect callback, JPG shows the in-world HUD with 500 points; `task8_probe` shows `o` moving from the spawn point to 263.9 units away after the W hold; no `bo1_death`/tracker damage during the join (first downing is a zombie `mod 7` at t=100300) |
| **C** `t56-c5` mode 1, 10-player pressure | 9 clients, expected 9, `bo1_join_freeze_ms 120000` (closed early by the retail flag), `sv_maxclients 11` (see limitations); Player 10 joins mid-round | **PASS** — round 1 `n=9 counts=3/2/2/2`; Player 10 `mode=1 path=immediate`, spawn point `(0, 464, 1.125)` = 36.66 units from the nearest body, `h=100 ss=playing` in the very next probe, all ten `h=100 ss=playing`, score 3000; no `mod 0 damage` at all; JPGs show normal ground/no interpenetration |
| extra `t56-o2` mode 1, offset | 4 clients (1/1/1/1, every struct origin occupied), Player 5 joins mid-round | **PASS** — `point=(-28.2843, 452.284, 1.125) gap=40`, actual spawn origin equals that point, `h=100 ss=playing`, moves 161.6 units; no tracker damage during the join |
| extra `t56-c4` literal freeze | 9 clients, `bo1_join_freeze_ms 5000`, Player 10 joins mid-round | immediate joins work, **but** the 5 s window expires before nine 640x480 clients load, so round 1 starts with 4 and Players 6-9 are themselves immediate joiners; also exposes the pre-existing pre-round tracker race with fewer than 5 connected players (see limitations). Not used as pass evidence |

All evidence runs: 0 `Com_ERROR`, no `script compile error`, no
`BO1_HEADLESS ASSERT`. The `script runtime error` counts in the host logs are
the pre-existing retail `maps/_zombiemode.gsc` (stats not implemented,
`_gameskill.gsc:2201`, laststand HUD) lines, none from `kbcoop`.

### Exact lines

**A — mode 0 (`%TEMP%\opencode\t56-a-host.log`)**

```
dvar set kbcoop_join_mode t=17050 n=1 mode=0 path=normal
dvar set kbcoop_join_mode t=24900 n=2 mode=0 path=normal
dvar set task8_round start_of_round t=32200 rn=1 n=2 unfrozen=2 invuln_off=2
dvar set kbcoop_join_mode t=61750 n=3 mode=0 path=spectator
dvar set task8_probe task8_probe t=62050 n=3 rn=1 | Player 1 e=1 o=(0, 424, 1.125) d=0 m=0 h=100 al=1 ss=playing | Player 2 e=2 o=(72, 496, 1.125) d=0 m=0 h=100 al=1 ss=playing | Player 3 e=3 o=(72, 240, 1.125) d=0 m=0 h=100 al=1 ss=spectator
dvar set task8_probe task8_probe t=84050 n=3 rn=1 | ... | Player 3 e=3 o=(72, 240, 1.125) d=0 m=0 h=100 al=1 ss=spectator
```

(No `task8_spawn`/`kbcoop_join` for Player 3 mid-round; it stays spectator
until the round ends. The run then loses its idle players to zombies, which is
normal play with `task8_final 0`.)

**B — mode 1, 2 players + late Player 3 (`%TEMP%\opencode\t56-b4-host.log`)**

```
dvar set kbcoop_join_mode t=61700 n=3 mode=1 path=immediate
dvar set kbcoop_join state t=61700 player=Player 3 ss=spectator h=0 al=0 o=(72, 240, 1.125)
dvar set kbcoop_join immediate t=61700 player=Player 3 n=3 point=(72, 240, 1.125) gap=197.585 tracker_guard=0
dvar set kbcoop_join state t=61800 player=Player 3 ss=playing h=100 al=1 o=(72, 240, 1.125)
dvar set task8_probe task8_probe t=62050 n=3 rn=1 | ... | Player 3 e=3 o=(72, 240, 1.125) d=0 m=0 h=100 al=1 ss=playing
dvar set kbcoop_join playing t=62800 player=Player 3 ss=playing h=100 al=1 o=(72, 240, 1.125) score=500
dvar set kbcoop_join invuln_off t=64700 player=Player 3 held_ms=3000
dvar set task8_probe task8_probe t=66050 n=3 rn=1 | Player 1 ... | Player 2 ... | Player 3 e=3 o=(-191.859, 240, 1.125) d=263.859 m=263.859 h=100 al=1 ss=playing
```

**C — mode 1, 9 players + late Player 10 (`%TEMP%\opencode\t56-c5-host.log`)**

```
dvar set task8_spawn task8_spawn t=40150 n=9 structs=4 wraponly=0 counts=3/2/2/2 fallbacks=0 | ...
dvar set task8_round start_of_round t=50400 rn=1 n=9 unfrozen=9 invuln_off=9
dvar set kbcoop_join_mode t=81450 n=10 mode=1 path=immediate
dvar set kbcoop_join state t=81450 player=Player 10 ss=spectator h=0 al=0 o=(0, 464, 1.125)
dvar set kbcoop_join immediate t=81450 player=Player 10 n=10 point=(0, 464, 1.125) gap=36.6606 tracker_guard=1
dvar set kbcoop_join state t=81550 player=Player 10 ss=playing h=100 al=1 o=(0, 464, 1.125)
dvar set task8_probe2 task8_probe2 t=82050 n=10 rn=1 | Player 6 ... | Player 7 ... | Player 8 ... | Player 9 ... | Player 10 e=10 o=(0, 464, 1.125) d=0 m=0 h=100 al=1 ss=playing
dvar set kbcoop_join playing t=82550 player=Player 10 ss=playing h=100 al=1 o=(0, 464, 1.125) score=3000
dvar set kbcoop_join invuln_off t=84450 player=Player 10 held_ms=3000
dvar set task8_probe2 task8_probe2 t=84050 n=10 rn=1 | ... | Player 10 e=10 o=(0, 464, 1.125) d=0 m=0 h=100 al=1 ss=playing
bo1_death: time 112100 enter last stand client 3 mod 7 damage 60 health -20   (first downing; 30 s after the join, zombie melee)
```

Counts for `t56-c5`: `bo1_death 9` (all `mod 7` zombie melee, first at
t=112100), `task8_hurt 30`, `Timing out client 0`, `Com_ERROR: 0`,
`script runtime error 406` (pre-existing retail only), `BO1_HEADLESS ASSERT 0`.

### Evidence paths

Host logs (working copies in `%TEMP%\opencode`):

- `t56-a-host.log` — run A, mode 0
- `t56-b4-host.log` — run B, mode 1 (2 players + late Player 3)
- `t56-c5-host.log` — run C, mode 1 (9 players + late Player 10)
- `t56-o2-host.log` — extra offset case (4 players + late Player 5)
- `t56-c2-host.log`, `t56-c4-host.log`, `t56-o-host.log` — earlier variants and checks
- client logs `t56-<tag>-c<N>.log`; run folders under `build\run\t56-*`

JPGs (640x480, working copies):

- `%TEMP%\opencode\t56-b4-c3-bo1_20000.jpg` — Player 3 in the world after the
  immediate join (pistol, 500 points, `Hold F to buy Kar98k`)
- `%TEMP%\opencode\t56-c5-c10-bo1_40000.jpg` — Player 10's own view, ten-row
  scoreboard all 3000, Player 5 visible ahead, normal floor
- `%TEMP%\opencode\t56-c5-c3-bo1_55000.jpg`, `t56-c5-c7-bo1_55000.jpg` — clean
  floor/walls, no body interpenetration

## Limitations / notes

- **`sv_maxclients 10` hides the tenth player from server scripts in this
  port.** In `t56-c` (harness default `sv_maxclients 10`) the tenth client was
  accepted as client `num 10`, but `getplayers()` only iterates client slots
  `0..sv_maxclients-1`, so Player 10 never appeared in `task8_probe` even though
  `kbcoop_join` saw it playing. Run C therefore uses `sv_maxclients 11` (the
  Task 55 spare-slot shape) so all ten are script-visible. This is a pre-existing
  port/engine off-by-one, not a Task 56 change; it needs its own task.
- **The spec's `bo1_join_freeze_ms 5000` cannot give a 9-player round-1 group**
  with 640x480 clients on one machine: the window expires ~20 s after the first
  connect, round 1 starts with 4, and Players 6-9 join mid-round (the `t56-c4`
  variant). Run C uses `120000` like Task 54/11b, closed early by the retail
  `all_players_connected` flag (`n=9/9 flag=1`), so the late 10th is a genuine
  mid-round join. `t56-c4` confirms mode 1 also works for several joiners at
  once.
- **Pre-existing pre-round tracker race below 5 players.** In `t56-c3`/`t56-c4`
  the first four clients are connected for ~10 s before the fifth (the harness
  pauses 10 s at the halfway point); while they are unspawned at the map origin
  the retail anti-stack tracker (`mod 0 damage 460`) downs them before
  `task8_spawn` places them. This is the retail `<5 players` behavior, not the
  late-join mode; normal 5-10 player games have `task8_no_intersection_kill`
  active. It is the same class as the Task 52 round-2 report.
- `spawnPlayer` still waits in retail `synchronize_players`; in a running game
  the `all_players_connected` flag is already up, so it returns at once. A
  dedicated server whose flag was never raised (before round 1) is not a
  late-join case.
- The immediate spawn does not change zombie targeting, round logic or the
  points grant: the joiners get the captured initial score through the existing
  `kbcoop_apply_join_points` (`source=initial`, 500 at 3 players, 3000 at 10).
- With `-LatePlayers`/`-LateMove`, the harness changes live only in
  `%TEMP%\opencode\t54-headed10p.ps1` and are not part of the repo.
- The temporary `script_model` used as the `spectator_respawn` point is freed
  one second after `spawned_player`; the map struct is restored first, so
  round-end respawns keep the Task 11b behavior.
