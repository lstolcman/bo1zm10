# Task 79 - Hellhound livelock, space jump and the client actor-tree assert flood

Status: DONE for the Hellhound fix (2026-12-08, stock Windows). Automated dog acceptance is
4 players (god and non-god) plus the 8-player non-god Der Riese bite cell. The 10-player
god/window dog cells are HELD for the owner's manual spread; the 10-player window smoke ran
separately (see below).

Builds:
- dog-fix engine evidence (4p god cells): `7dcbb1d-dirty 2026-12-08 10:19:33`
  (`BO1Zombies.exe` SHA256 `C98421816A73A9F345D035FB6EB7CBF7F196ACD61F5126FB9B02010E7AA0D8A9`);
  dedicated `bo1zombies_dedicated.exe` SHA256
  `1E9F60EF3A250F493E01AAEC93B308F0F78065F9C4683B2A813AE68370C89FE8`.
- final build (target-live, roof/angle guards, gated `bo1_dogdamage`):
  `2026-12-08 11:40:15`, `BO1Zombies.exe` SHA256
  `9D23FC80C751E7C4985859DC3833E5F3C4823881B57C1F5C8084C017E4B49A80`;
  dedicated SHA256 `7BCCBBC0741E38B6880BD4044366C5976AA9753A58A27B5DC07F95816BE82E00`.
  The later changes are dead-target/unsafe-ground guards plus a gated diagnostic; the 4p god
  cells have no dead players and no unsafe-ground fallback, so their result is unchanged.

## Symptom (frozen evidence)

Der Riese (`zombie_cod5_factory`), stock Windows, 10 headed `/god` clients,
`task8_force_dogs 6`, `bo1_animcmd_debug 1`, `bo1_actorsnap_ms 500`. Entity 648
(species 3, `zombie_wolf`):

- 36 `bo1_dogunstick` lines in 82 s, **29 with `from == to`**, about 2 s apart; the dog
  never damaged Player5.
- `bo1_dogrange`: 198 lines, **all `result=0`**, `spot=0`; `hit=9` 92x (a player 30 units
  east of the target), world 77x, `-1` 28x.
- The dog stayed `script=stop`, `anim=zombie_dog_run_attack`, `vel=0`.

Evidence: `%TEMP%\opencode\t79\dogs-20261208-055104\zombie_cod5_factory\`.

## Root cause

1. **Guard/fallback mismatch.** The fallback placed the dog 24 units from the enemy on the
   current bearing plus +1 Z, but the next think's guard was `dist <= 24.0f`; the 3D
   distance reads ~24.02, so the guard did not fire and the same destination was written
   again (`from == to`).
2. **The stop script's bite was invisible.** `zombie_dog_stop::randomAttackIdle` calls
   `zombie_dog_combat::meleeBiteAttackPlayer` when the enemy is inside `ai_meleeRange`, so
   `run_attack` plays while `pAnimScriptFunc` is still the stop script. The exposed think's
   `attackScriptRunning` only tested `pAnimScriptFunc == combat`.
3. **All four canonical melee spots blocked.** `meleeAttackDist = 64` for dogs and the old
   code had only a blind 24-unit fallback when no spot was returned. In the 10-player spawn
   Player9 sat 30 units east of Player5, so every spot/direct trace hit Player9 or the world.
4. **A dog could attack and still be stuck (retest).** A non-god retest had bites that all hit
   the wall/another player, none the target. Suppressing the unstick for every attack frame
   kept it there. A bite result now feeds the stuck detector: 2.5 s of attack frames without a
   target hit repositions the dog; a target hit resets the timers.
5. **A dog could keep a run_attack leaf after its target died (retest).** The 4p non-god
   preliminary had 173 `bo1_animstall` species=3 lines at `run_attack t=1.00` because
   `targetEnt` became undefined and the dead combat leaf kept `attackScriptRunning` true.
   `DogAnimIsRunAttack` now requires a live target; the final non-god cells have 0 stalls.
6. **Space jump / wall crash (owner report).** A dog on the `specific` jump-up script
   (`zombie_dog_traverse_up_40`) was restarted after its thread ended, every ~0.65 s. Each
   play applied the anim root motion again, so the dog climbed `z 33 -> 175 -> 298 -> 360`
   and died `zombie_dog_death_front` at z=360 (the same lines exist in the frozen build).
   The dead-dog restart in `Actor_SetAnimScript` was added for the stop-script freeze but
   applied to every dog script; it now applies only to the **stop** script.
7. **A blind fallback could land on a roof (8p retest).** The ground helper allowed a floor up
   to 96 above the enemy; the 8p preliminary teleported e=635 to z=157 over the player. The
   helper now allows at most +8 above and 96 below the enemy; a failed fallback tries the
   clear-angle ring instead of repeating, and no teleport is made without a floor.
8. **The 4/8-player test gate never opened.** The harness started `bo1_roundminplayers` at
   `Players + 1` and only lowered it after all god-on lines. With 4 clients the strict gate
   waited at `n=0/5`, the clients stayed `ss=spectator`, and the round/dogs never started.
   The 4/8-player test path now starts at `bo1_roundminplayers 4/8`, spawns first, types
   `/god` after the spawn proof for god cells, and defers `task8_force_dogs` until then.
9. **The client `cscr_animtree.cpp(1979)` flood.** `CG_SP_GetActorClientAnims` called
   `Scr_GetClientAnims(index, SCRIPTINSTANCE_SERVER)` on a pure client; the SERVER script
   instance is freed after `CG_Init`, so it asserted every actor frame (`xanim_num[CLIENT]=0`).
   `bo1_animtree_check 0` does not gate it (measured 21,425 with 1 and 19,439 with 0 per client
   per 3 min). The final code selects the dog tree first and uses the client fallbacks on a
   pure client; all final cells report 0 client asserts.

## Fix (engine, dog-only except the client tree caller)

- `src/game/actor_zombie_dog_exposed.cpp:134` `DogAnimIsRunAttack`: dominant weighted server
  leaf, `run_attack`, **and a live target**; a dead/undefined target clears the leaf state.
- `src/game/actor_zombie_dog_exposed.cpp:319` `DogFindClearAttackPos`: 24/20/28/16-unit ring,
  30-degree steps, clear first-entity line to the enemy; same X/Y (< 2.5 u horizontal) and a
  floor more than 24 u from the enemy are rejected.
- `src/game/actor_zombie_dog_exposed.cpp:378` `DogGroundTeleportSpot`: probes down from above,
  requires a floor no more than +8 above / 96 below the enemy and a free 72-high dog hull.
  Used by the fallback, the melee spot and the angle search.
- `src/game/actor_zombie_dog_exposed.cpp:410` `Dog_NoteMeleeResult`: last level.time the bite
  hit its current target (`ActorCmd_Melee` records it).
- `src/game/actor_zombie_dog_exposed.cpp:434` `DogUnstickIfStuck`: `inAttackRange` resets the
  timers; the 24-unit ring is accepted with +0.5; a destination within 1.5 u or without a
  floor is never used; a failed fallback tries the clear-angle ring; 2.5 s of attack frames
  without a target hit allows a move; rejects retry after 4 s, a move waits 3 s.
- `src/game/actor_zombie_dog_exposed.cpp:674` the exposed think includes the stop script's
  `run_attack` in `attackScriptRunning`, so it starts the combat script.
- `src/game/actor_animapi.cpp:73` the dead-dog script restart is restricted to the stop script.
- `src/game/actor_script_cmd.cpp:613` records the bite hit; `:619` `bo1_dogbite: e= target= hit=
  t=` (`bo1_animcmd_debug` only).
- `src/cgame_mp/cg_actors_mp.cpp:106` pure-client actor tree selection (assert flood fix).

Diagnostic/test only (separate commit): `src/game_mp/g_combat_mp.cpp:1014` `bo1_dogdamage`
before the client/actor dispatch (`g_debugDamage`, `sv_cheats 1`), and
`tools/soak10-headed.ps1` `-NoGod`, `-SpawnFirst` and the 4/8-player spawn-first gate.

## Validation

10 headed `/god` (god cells) / 4 or 8 headed non-god (bite cells), `bo1_animcmd_debug 1`,
`bo1_actorsnap_ms 500`, `bo1_animstall_ms 500` (hold 2000), `task8_force_dogs 6`,
`bo1_animtree_check 0` on clients. `bo1_dogdamage` cells add `sv_cheats 1,g_debugDamage 1`.

| cell | build | in-world | dogs | z>150 | unsticks moved/from==to | dogrange spot=1 / spot=0, result=1 | bites target/other/miss | deaths | species 3 stalls | client dog/human tree | asserts |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Der Riese 4p god | 10:19 | 3 min | 6 | 0 | 6+2 samepos / 0 | 55 / 7, 18 | 244 / 0 / 11 | 0 (god) | 0 | 62 (4/4) / 881 | 0 |
| SNN 4p god | 10:19 | 3 min | 6 | 0 | 15+2 samepos / 0 | 51 / 0, 22 | 260 / 0 / 20 | 0 (god) | 0 | 62 (4/4) / 879 | 0 |
| Der Riese 4p non-god | 11:19 | 3 min | 6 | 0 | 5+0 / 0 | 42 / 13, 6 | 12 / 0 / 7 | 3 dog (mod 7, damage 40) | 0 | 62 (4/4) / 881 | 0 |
| SNN 4p non-god | 11:40 | 3 min | 6 | 0 | 2+0 / 0 | 32 / 1, 4 | 12 / 0 / 2 | 3 dog (mod 7, damage 40) | 0 | 62 (4/4) / 879 | 0 |
| Der Riese 8p non-god | 11:40 | 3 min | 6 | 0 | 18+0 / 0 (angle 11, fallback 5, spot 2) | 48 / 77, 26 | 26 / 3 / 11 | 7 dog | 0 | 62 (8/8) / 881 | 0 |

Dog damage (8p non-god, `bo1_dogdamage`): 29 lines, e.g.
`bo1_dogdamage: target:3 client:1 health:100 damage:103 attacker:642 weapon:dog_bite_zm
dir:-0.65,0.36,-0.42`, then `health:60`, `health:20`, `health:2` — the bite drops health in
40-point steps and the `bo1_death` lines are `mod 7 damage 40 health -20`. `bo1_dogbite`
matches the target (26 target hits). The 4p non-god Der Riese has the same `bo1_death`
pattern (3 dog deaths) and `bo1_dogbite` target hits; its build predates the dogdamage line.

Melee spots: at 4p the majority are clear (Der Riese 55/62 `spot=1`, SNN 51/51); Der Riese
still has 7/62 `spot=0` lines (wall/other actor), so the 10-player clustering is the main
trigger, not the only one, and the blocked-spot fallback is still covered. At 8p Der Riese
48/125 `spot=1`; the angle/fallback moved 16 dogs, all `moved=1`, no space, no `from==to`.

### 4/8-player gate proof

Before (SNN 4p with the old +1 gate): `dvar set bo1_roundminplayers 5`,
`task8_strict_wait wait t=... n=0/5 expected=1`, `task8_probe n=4 ... ss=spectator`, no round
and no dogs. After: `roundminplayers set to 4 (4-player spawn-first, no +1 gate)`,
`lobby ready: 4 clients loaded, 0 god-on lines, status 4 rows`,
`post-spawn god: 4/4 on after the 4-player spawn`,
`deferred dog set applied after the spawn proof: task8_force_dogs 6`,
`all 4 players spawned; starting the in-world clock`, `round=1`, 4/4 `ss=playing`,
`task8_dogs_state special_dog_spawn 6 ...`. 8p: `roundminplayers set to 8 (8-player
spawn-first)`, 8/8 spawned, `round=1`, deferred dogs. `sv_maxclients 4/8` in both.

### Window smoke (separate from the dog cells)

Dedicated Windows (build 10:53 stock / 10:58 dedicated), SNN, 10 headed `/god`, 2 min,
`task8_windowplayer 1`, `bo1_breachlock 1`, `task8_fleshguard 0`, `bo1_animtree_check 0`,
spawn-first gate 10 (the test path only; the 10p dog cells stay held). Harness PASS: 10/10
windows, 10 god, 0 deaths, 0 `Com_ERROR`, 0 asserts, 2.0 in-world min. Audit: `windowpass=FAIL` **only** on the raw
`windowfav03flips=21`; `windowfavchanges_strict=0`, `windowplayer_ok=1`, `windowyaw_snapped=1`,
`boardtear_yaw_ok=1`, `traverse_inward=1`, `release_timeout=0`, `breachlock_timeouts=0`,
`breachlock_mode=1` (22 acquires, 3 blocked). The same raw 0<->3 flips are the known human
window issue this task's testing constraint says is not fixed; the dog diff does not touch the
human breach code. Do not read the window FAIL as a dog regression.

## Held 10-player cells and manual recipe

The 10-player automated god/window dog cells are **HELD** (owner will spread players by hand).
Manual recipe: 10 headed clients, move them to separate areas by hand, then on the server
console `set task8_force_dogs 6`, `set bo1_animcmd_debug 1`, `set bo1_actorsnap_ms 500`,
`set bo1_animstall_ms 500`; watch `bo1_dogunstick` (`moved=1`, no `from == to`),
`bo1_dogrange` (spot/result) and `bo1_dogbite` (target hits).

## Forced-wave despawns (investigated, not a forced-spawn bug)

The 5/6 SNN dogs that disappeared 40-60 s after spawn were killed by the retail
`maps\_zombiemode::round_spawn_failsafe`, which `dog_init` starts on every dog. It waits 30 s
and then, if the actor has not moved 24 units from the previous check, runs
`self dodamage(self.health + 100, (0,0,0))` (`maps/_zombiemode.gsc`, `round_spawn_failsafe`).
The five dogs were standing at one origin in `script=combat` / `zombie_dog_run_attack` with
`vel=0`, so each dies at its 30 s/60 s check; the last `zombie_dog` anim command of each matches
that check time. The `removed entity is not an entity` exceptions at
`maps/_zombiemode_ai_dogs.gsc` lines 676/710/714/717 are the `dog_death` FX cleanup after the
entity was removed. The fire-dog variant sets `a.nodeath` and does `self delete()` on death, so
it has no death animation by design. The forced-spawn path is unchanged.

## Limitations

- The 10-player automated god/window dog cells are held (manual spread test).
- The retail `round_spawn_failsafe` still kills a dog that stays within 24 units for 30 s, even
  while it is biting. That is retail behavior; it is not changed here.
- One hidden dog per forced wave stays at its spawn (`script=stop`, idle) in these runs; it is
  a forced-spawn/stalking quirk, not the exposed think, and is unchanged.
- The 8p non-god cell's 11 `reason=angle` moves are the clear-angle fallback working around a
  player pair; all moved, none into space and none `from == to`. The dog still bites (26 target
  hits); this is acceptable for the bite cell, but a future run could reduce the orbit with a
  longer per-dog angle cooldown.
