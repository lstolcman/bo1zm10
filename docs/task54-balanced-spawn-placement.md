# Task 54 - balanced round-robin spawn placement, no stuck / in-ground players

Status: DONE 2026-11-29. One commit on `main` (not pushed).
Files: `mods/task8shots/maps/task8shots/_shots.gsc`, `mods/README.md`.
Spec: `dev/tasks/task54-balanced-spawn-placement/task54-balanced-spawn-placement.md`.

## What was wrong

The Task 6/7 spawn override in `mods/task8shots` replaced the retail
`coop_player_spawn_placement` with a name-keyed layout:

```
"User 1"        -> struct 0 (alone)
"Player N" N>=2 -> struct 1 + ((N-2) mod 3)
```

Struct 0 (the map's first `initial_spawn_points` point) was reserved for the
local user, so a dedicated server with ten remote players produced **1/3/3/3**:
three players on structs 1, 2 and 3. Every player on one struct got the same
`setorigin( structs[idx].origin )`, i.e. three bodies at distance 0 on one point,
relying on the engine's GJK player push (~0.5 s) to separate them. Task 6/7
already showed the consequences: `d23=0`, the retail anti-body-stack tracker
downing the stack, and a visual pile.

## What changed

`task8_pick_struct()` is now a pure balanced round-robin:

```
slot i -> struct i mod nstruct      (task8_wrap)
```

No name keying, no "User 1" struct reservation. `task8_wraponly` is still read
and logged (it selects the same wrap) and `task8_nospawnfix` still disables the
override. Counts for Nacht (4 structs):

| players | counts |
|---|---|
| 4 | 1/1/1/1 |
| 5 | 2/1/1/1 |
| 8 | 2/2/2/2 |
| 9 | 3/2/2/2 |
| 10 | 3/3/2/2 |

Players sharing a struct are now spread instead of stacked
(`task8_ground_point`, new):

- ring radius **32** units, angle `2*pi*k/cnt + struct yaw` (k = ordinal on
  that struct, in placement order); the player faces the same angle, so each
  body faces outward,
- the offset point is grounded with the same temporary
  `script_model` + `placeSpawnpoint()` idiom the four structs already get,
- a downward `BulletTrace` first proves the floor under the offset is the
  struct's own floor (within +/-24 units). A point with no floor, a trace that
  starts in solid, or a `placeSpawnpoint` result far from the request falls
  back to the struct origin and logs
  `task8_spawnwarn ... fallback_in_solid off=(..) trace=(..) fraction=..`,
- the written z is never below the grounded struct origin,
- a single player on a struct keeps the exact struct origin and yaw (so the
  human "User 1" is unchanged),
- `task8_spawn` logs the final per-player origin and angle and
  `fallbacks=N`.

Diagnostics added (log only, no behaviour change):
`task8_spawnchk` - 6 s after the placement it reports `below_z=` (any body
origin under its grounded spawn z, i.e. feet in the floor) and `unmoved=N/M`
(players whose probe distance is still 0). `ps.pm_flags` is not exposed to GSC,
so movement is the observable freeze signal; the round-start
`FreezeControls(false)` / `DisableInvulnerability()` path is untouched.

## Evidence (headed 10-player, dedicated, 640x480)

Harness: `%TEMP%\opencode\t54-headed10p.ps1` (one dedicated server + 11 headed
clients; the 11th is a spare, see Limitations), `zombie_cod5_prototype`,
`bo1_join_freeze_ms 120000`, `task8_final 0`, `task8_invuln 0`,
`sv_maxclients/com_maxclients 12`.

### Before (HEAD `18011c9`)

`%TEMP%\opencode\t54-beforeshot-host.log`:

```
task8_spawn t=49650 n=10 structs=4 wraponly=0 counts=1/4/3/2
 | s0=Player 1 e=1 g=0 o=(0, 424, 1.125) a=(0, 180, 0) ...
 | s1=Player 2 e=2 g=1 o=(72, 496, 1.125) a=(0, 120, 0) ...
 | s4=Player 5 e=5 g=1 o=(72, 496, 1.125) a=(0, 160, 0) ...
 | s7=Player 8 e=8 g=1 o=(72, 496, 1.125) a=(0, 200, 0) ...
 | s9=Player 11 e=11 g=1 o=(72, 496, 1.125) a=(0, 240, 0) ...
```

Four players on struct 1 at the identical origin (distance **0**). With exactly
Players 1-10 the same code produced `counts=1/3/3/3` (`t54-wave1-host.log`,
`task8_spawn t=70550 n=10 ... counts=1/3/3/3`, Players 2/5/8 all at
`(72, 496, 1.125)`).

JPG `%TEMP%\opencode\t54-beforeshot-c11-bo1_48000.jpg`: Players 3, 4, 7 and 10
in one tight cluster, their name tags overlapping.

### After (two consecutive clean runs, same harness)

Run `t54-after7`, `%TEMP%\opencode\t54-after7-host.log`:

```
task8_join_window closed t=45750 opened=17800 n=10/10 freeze_ms=120000 flag=1
task8_spawn t=45750 n=10 structs=4 wraponly=0 counts=3/3/2/2 fallbacks=0
 | s0=Player 2 e=1 g=0 o=(-2.79753e-06, 392, 1.125) a=(0, 180, 0) ...
 | s1=Player 1 e=2 g=1 o=(72, 464, 1.125) a=(0, 180, 0) ...
 | s2=Player 3 e=3 g=2 o=(-2.79753e-06, 272, 1.125) ...
 | s3=Player 4 e=4 g=3 o=(72, 208, 1.125) ...
 | s4=Player 5 e=5 g=0 o=(-27.7128, 440, 1.125) a=(0, 300, 0) ...
 | s5=Player 6 e=6 g=1 o=(44.2872, 512, 1.125) a=(0, 300, 0) ...
 | s6=Player 7 e=7 g=2 o=(5.59506e-06, 336, 1.125) a=(0, 360, 0) ...
 | s7=Player 8 e=8 g=3 o=(72, 272, 1.125) a=(0, 360, 0) ...
 | s8=Player 9 e=9 g=0 o=(27.7128, 440, 1.125) a=(0, 420, 0) ...
 | s9=Player 10 e=10 g=1 o=(99.7128, 512, 1.125) a=(0, 420, 0) ...
task8_spawnchk t=52050 after_ms=6300 below_z=none unmoved=10/11
task8_round start_of_round t=55950 rn=1 n=11 unfrozen=11 invuln_off=11
```

Run `t54-after8`, `%TEMP%\opencode\t54-after8-host.log`:

```
task8_join_window closed t=48050 opened=18400 n=10/10 freeze_ms=120000 flag=1
task8_spawn t=48050 n=10 structs=4 wraponly=0 counts=3/3/2/2 fallbacks=0
 (same four struct origins/ring positions as after7; this run a different
  client stalled, so the placed set is Players 1-9 + 11)
task8_spawnchk t=54050 after_ms=6000 below_z=none unmoved=11/11
task8_round start_of_round t=58300 rn=1 n=11 unfrozen=11 invuln_off=11
```

Probes after the round start (both runs, `task8_probe` / `task8_probe2`,
`t=96050`): all placed players `h=100 al=1 ss=playing` with `d=` grown to
86.9-425.3 units (`+forward` windows from the harness config), e.g. after7
`Player 1 d=192.795 m=192.795`, `Player 2 d=258.582`, `Player 3 d=191.859`,
`Player 4 d=263.859`, `Player 5 d=377.668`, `Player 6 d=425.286`,
`Player 7 d=86.8593`, `Player 8 d=249.35`, `Player 9 d=213.651`,
`Player 10 d=88.406`.

Counter counts (host logs, whole run): `bo1_death 0`, `Timing out client 0`,
`Com_ERROR: 0`, `BO1_HEADLESS ASSERT 0`. `task8_hurt` is nonzero (10-11) only
because the watcher logs the initial `alive 0 -> 1` spawn transition once per
player; there is no `hurt ... h A -> B` damage line in either run.

`script runtime error` is 10 in both runs. All of them are the pre-existing
retail difficulty path `maps/_gameskill.gsc:573/578` (`setsaveddvar` with an
undefined difficulty operand) plus `_zombiemode.gsc:5896` (`Stats not
implemented`); the same class appears on the unmodified HEAD build as soon as a
round actually starts (2-player smoke: 80 errors; 10-player HEAD run
`t54-wd5`: 406). Not caused by the spawn change.

### Spacing evidence (5 players, ring)

`%TEMP%\opencode\t54-spread5-host.log`:

```
task8_spawn t=47850 n=5 structs=4 wraponly=0 counts=2/1/1/1 fallbacks=0
 | s0=Player 1 g=0 o=(-2.79753e-06, 392, 1.125) a=(0, 180, 0)
 | s4=Player 5 g=0 o=(5.59506e-06, 456, 1.125) a=(0, 360, 0)
```

Two players on struct 0 at `(0,424)`, 32 units apart, facing opposite ways.

### JPGs inspected (640x480)

- `%TEMP%\opencode\t54-spreadshot-c5-bo1_48000.jpg` (after, 10p): Player 5
  looks across the spawn room at Players 1, 7, 4 and 10 - four readable name
  tags, bodies clearly separated by the new ring, all standing on the floor.
- `%TEMP%\opencode\t54-spreadshot-c1-bo1_54000.jpg` (after): Player 1 facing the
  barred window, feet on the floor, `Round` intro, HUD 10 x 3000.
- `%TEMP%\opencode\t54-spreadshot-c7-bo1_48000.jpg` (after): Player 7 next to a
  wall, camera at standing height, no clipping into the floor.
- `%TEMP%\opencode\t54-after8-c1-bo1_82000.jpg` (after, movement): in-game view
  with the 10-row scoreboard strip after walking.
- `%TEMP%\opencode\t54-beforeshot-c11-bo1_48000.jpg` (before): tight cluster
  with overlapping name tags.
- `%TEMP%\opencode\t54-after3-c1-bo1_90000.jpg` (earlier after run): pistol +
  HUD + 10 x 3000 rows, clean floor.

No client JPG can show bodies at distance 0: each player faces outward from the
struct point, and the engine push separates the stack within ~0.5 s (Task 6/7
measurements), so the "pile" is proven by the identical spawn origins in the
log, not by a screenshot.

## Limitations

- Ten headed clients plus a dedicated server on one machine is flaky at the
  connect stage: in most runs exactly one client stays in `CS_CLIENTLOADING`
  and never enters the world (server log `bo1_waitnames ... N loading`,
  client never loads the map even though it received the gamestate). It is not
  caused by this change (same on HEAD) and it is not fixed by relaunching the
  client. The harness therefore launches a spare 11th client (`Player 11`) and
  gates on `bo1_expectedplayers 10`; if the stall hits Player 1-10 the spare
  takes that slot and the placement is still ten players over four structs.
  When the stall hits Players 1-10 the evidence names that player as absent.
- The retail `_gameskill`/`_zombiemod` script runtime errors above are
  pre-existing and out of scope for this GSC-only task.
- `task8_spawnchk` on a 2 s probe cadence can only catch in-ground/spawn
  problems in the first ~6 s window; later drift is covered by the normal
  probes.
- Ring spread is horizontal-only and 32 units; on a map whose struct is against
  a wall the fallback keeps everyone on the struct point (logged). Nacht never
  hit it (`fallbacks=0` in every run).
- Round 2+ respawns still use the retail `player_respawn_point` path, not this
  placement; Task 52's anti-stack override covers that.
