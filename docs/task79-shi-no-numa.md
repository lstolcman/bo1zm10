# Task 79 - Shi No Numa (`zombie_cod5_sumpf`): soaks, Hellhounds, frozen-dog root cause, missing anims

Status: **stock Shi No Numa PASS for the window/barricade sequence (torso yaw 90,
planks break, traverse/vault completes, zombie inside and attacking, no 0<->3 loop,
no traverse stall) on build `BO1Zombies.exe 2026-12-07 23:01:31`.** The owner paused
Windows/Linux dedicated and the 33-cell matrix on 2026-12-07 until the four old-COD
maps pass this stock window test; the previously recorded dedicated 6-minute cells are
historical, not final for the current build. The zombie distribution item is OPEN (same
retail nearest-target concentration as Verruckt). The map has a retail dog round; the
forced retail `special_dog_spawn` path was used because a 6-minute `/god` round never
advances past round 1. The dog work found and fixed two real anim bugs plus the wall/pair
wedge, and a human-zombie regression scare was isolated with an A/B build before anything
was committed.

Branch `69-70-dedicated-server`, base HEAD `af1f320`.

## Method

- Harness `tools/soak10-headed.ps1`: ten headed 640x480 clients, `/god` per player, strict
  round gate, `-Minutes 6 -SampleSec 60 -AnimStallMs 500`, client
  `+set bo1_animcmd_debug 1`, server `bo1_animcmd_debug 1` and the task 79 probes
  (`task8_zdist 5`, `task8_zones 1`, `bo1_pathdebug 1`). The stock window iteration used
  the 2-minute reproduction (`task8_windowplayer 1`, `bo1_actorsnap_ms 500`); the 6-minute
  requirement applies to the final cell after the four stock-map window tests.
- Dogs: a separate 2-3 minute run per config with `task8_force_dogs 6` and
  `bo1_actorsnap_ms 500`; the watchdog runs the retail
  `maps\_zombiemode_ai_dogs::init()` and `special_dog_spawn(undefined, 6)`.
- Configs: stock Windows `BO1Zombies.exe +set dedicated 1` is the only active config since
  the 2026-12-07 scope change; Windows `bo1zombies_dedicated.exe` and Linux
  `dist/linux/bo1zombies_dedicated` (clients to the WSL eth0 IP) are paused.
- Evidence: `%TEMP%\opencode\t79\zombie_cod5_sumpf\<cell>\` (server log, clients,
  `samples.txt`, `result.txt`, `missing-anims.txt`, `audit-result.txt`; dog cells also
  `shots/`).
- The clean baseline A/B build is the `af1f320` git worktree
  `C:\dev\projects\github\bo1zm10-clean` (build `19:25:01 (af1f320)`), same harness and
  map.

## Spawn placement and the dedicated water-height bug

The ten players are placed by `task8_spawn` from the map's four `initial_spawn_points`
structs (task-54 balanced round-robin, 3/3/2/2). The raw map origins are
`(10213,536,-500)`, `(9927,612,-500)`, `(10130,611,-500)`, `(10209,392,-500)`;
the engine `placeSpawnpoint` snap moves each to the wooden floor of the central
building's starting room at **z=-528.875**. This is the map's real retail spawn:
`sumpf_player_spawn_placement()` in `zombie_cod5_sumpf.gsc` does the same
`players[i] setorigin(structs[i].origin)` with those structs, and the room is the
starting room shown in `dog-stallfix/shots2/shot-001-client5.png` (Player2 and a
Hellhound on the wooden floor, light bulb, sandbags, window). It is **not** the water
bottom: `GetWaterHeight` at the spawn returns **-131072** (the no-water sentinel) on
the stock server.

The dedicated build exposed a separate bug. `src/dedicated/dedicated_stubs.cpp` stubbed
`R_WaterSimulationGetHeight()` as `return 0` instead of the real no-water sentinel
`-131072`. `CM_GetWaterHeight()` feeds that value into `PM_SetWaterLevel()`, and
`0 >= origin.z + 60` makes every dry room deep water (`waterlevel=5`). The dedicated
server therefore lifted the players from the spawn floor toward the water plane at
z~-46 (x/y fixed, no input), while the stock server kept them at -528.875.

Stock-vs-dedicated spawn probe (`task8_spawnprobe`, at the raw spawn x/y):

| server | `GetWaterHeight` at spawn | `GetWaterHeight` at floor | raw struct z | grounded z |
|---|---:|---:|---:|---:|
| stock `BO1Zombies.exe` | -131072 (dry) | -131072 (dry) | -500 | -528.875 |
| Windows dedicated, before fix | **0** (deep water) | **0** | -500 | -528.875 |
| Windows dedicated, after fix | -131072 (dry) | -131072 (dry) | -500 | -528.875 |
| Linux dedicated, after fix | PENDING | PENDING | -500 | -528.875 |

Player z after spawn (same map, same task8 placement):

| run | t+0.3 s | t+0.6 s | t+2 s | t+45 s | t+360 s | verdict |
|---|---:|---:|---:|---:|---:|---|
| stock | -528.875 | -528.875 | -528.875 | -528.875 | -528.875 | stable |
| Windows dedicated, before fix | -528.875 | -528.053 | ~-502 | ~-46 (bobbing) | ~-46 | **invalid**, floated |
| Windows dedicated, after fix | -528.875 | -528.875 | -528.875 | -528.875 | -528.875 | stable (10-player final, 0.25 s to 360 s) |
| Linux dedicated, after fix | PENDING | PENDING | PENDING | PENDING | PENDING | |

Fix: return the real no-water sentinel from the dedicated stub
(`src/dedicated/dedicated_stubs.cpp`). This is not a buoyancy/water change for the map:
the dedicated server has no renderer water simulation, so -131072 is the correct "no
water" answer, exactly what the stock build returns for a dry room. The spawn origins,
the task-54 3/3/2/2 layout and the player-spawn placement are unchanged.

The old `task8_spawnchk` only looked downward (`below_z`), so it could not see this
upward drift. It now also logs `above_z` (a live player more than 4 units above the
spawn floor) and the final cells below use it. A 1-player dedicated run after the fix
stayed at `(10213, 536, -528.875)` from spawn to t+63 s, with `below_z=none`.

## Window traverse stall and the boardtear loop

The window cell is not PASS. `linux-final2` and the first focused window runs showed
zombies breaking the planks and then holding at the window; `bo1_animstall` stayed 0
because the sampler skipped `AIS_SCRIPTEDANIM` (state 11). The primary bug is the
**traverse/vault not completing**, not the target selection:

```
bo1_actorsnap: e=953 script=specific state=11 anim=ai_zombie_traverse_v2 t=1.00 ...
bo1_actorsnap: e=960 script=specific state=11 anim=ai_zombie_traverse_v1 t=1.00 ...
bo1_actorsnap: e=962 script=specific state=11 anim=ai_zombie_traverse_v2 t=0.31/0.65 ...
```

The traverse script (`animscripts\traverse_zombie_shared::DoTraverse`) sets the anim and
then `traverseMode("gravity")`, the run anim and `zombie_end_traverse`; it should not need
an anim end notify. The client log shows a late duplicate of the one-shot command:

```
bo1_animcmd_drop: t=195431 ent=962 reason=out_of_order type=4 anim=42
  name=ai_zombie_traverse_v1 cmdtime=195300 watermark=195300
```

The new `bo1_traverseapply` log records the client-side apply; the new
`bo1_traversestall` log records state 11 + `traverse`/`window` at t>=0.99 held >=2 s
(the old `bo1_animstall` skipped it). The final cell must have `traversestalls=0`.

**Stock window PASS (2-minute reproduction, `stock-window-floorf`, build
`BO1Zombies.exe 2026-12-07 23:01:31`).** `bo1_yaw` for e=643:
`desired=90.000000 current=70.609489 delta=19.390511` then
`desired=90.000000 current=90.000000 delta=0.000000 snapped=1`, i.e. the torso turned to
the window yaw and `orientdone` fired. The same run logged 48 boardtear commands, 17
traverse commands, `bo1_traversestall=0`, `bo1_animstall=0`, and e=643 inside at
`(10272.1,312.3,-528.9)` playing `ai_zombie_jap_attack_v2`/`v5` next to Player1.
`task8_windowwatch` shows e=643 `fav=1` (the inside player) with no 0<->3 flip.

**Main-floor stock rerun PASS (`stock-window-mainfloor`, same 23:01:31 build).** Player1
is at `(10245.4,378.071,-528.875)`, the trace floor is `-528.875` and the engine-settled
z is `-528.875` (`dz=0`), i.e. on the hut floor behind the window. `bo1_yaw` for
e=636/642/508/644/646/649 is `desired=90 current=90 delta=0 snapped=1`; the run logged
49 boardtear, 16 traverse and 412 attack commands, e=644/649 attacking Player1 at
`(10262.5,508.5)` / `(10230.3,486.5)`, `bo1_animstall=0` and `bo1_traversestall=0`.
The audit (`t79-anim-audit.ps1`, `stock`) reports `verdict=PASS`, ping
25/30.8/35 ms with 0/80 rows at 999, `windowloops=0`, `windowfav03flips=0`,
`traversestalls=0`, `pathspread_script=0`, animtree 879/879, missing
658/708/656. The stock Shi No Numa window verification is PASS. The stock-only
scope means Windows dedicated/Linux are not rerun now; the other three old maps
use the same stock exe + `task8shots` mod.

The same run also showed the **body yaw**: zombies approached with the torso not facing
the window. `linux-window-traverse` client logs have 124 `bo1_traverseapply` entries and
no traverse drop, so the client plays the anim; the server-side origin cycle is
`10358,223 -> 10407,210` (away from the window) then walk back to `10349,221` and repeat.
`Actor_UpdateBodyAngle_SP` notified `orientdone` only when the float32 delta was exactly
0; a Shi No Numa window yaw leaves a tiny residual (the same class as the Five
3.18772e-6 note), so `tear_into_building` took its 1 s timeout with the body still
sideways and the vault started in the old direction. The fix snaps a sub-0.01-degree
residual to the desired yaw and fires `orientdone`; `bo1_yaw` logs
desired/current/delta/notify/snapped, `bo1_negotiation` logs the pathnode start/end
origins/angles, and `bo1_actorsnap` now includes yaw.

A second yaw defect explains the `bo1_yaw` lines with desired/current 0/360 and
`delta=±180`, `snapped=0` even when the body was already at that yaw: the SP
signed-2^23 magic floor is not safe under the build's fast-math/SSE contraction. At
`turns=0.5`/`1.5` the optimiser can keep the fraction, so the normalizer's delta became
±180 and `orientdone` never fired. `Actor_FloorTurns_SP` now calls `floorf` directly;
the epsilon snap, pathnode angle/origin fields and point-relative body update remain.
The temporary test-watcher `OrientMode( "face point", p.origin )` nudge was removed after
it was suspected of masking the engine fix. The clean rerun without it
(`stock-window-nonudge`, same 23:01:31 build, Player1 at `(10226.9,404.296,-528.875)`,
`dz=0`) kept the full sequence on the test window (`first=(10340,221.5,-502)`,
`spot=(10368,234.01,-528.875)`): e=645 boardtears at yaw 90,
`window_attack_arm_l_out`, then `ai_zombie_traverse_v1` with yaw 90 from
`(10339.5,231.4,-530.5)` through `(10338.2,260.1,-524.4)` to
`(10343.2,288.7,-510.5)` (inside), then combat at `(10256.2,411.6,-528.9)` with
`ai_zombie_walk_attack_v2/v3` and `ai_zombie_jap_attack_v3`, i.e. it crossed the
boards and attacked Player1. The audit is PASS: ping 24/30.9/36 ms with 0/80 rows at
999, `windowloops=0`, `windowfav03flips=0`, `traversestalls=0`,
`pathspread_script=0`, `animstalls=0`, animtree 879/879, missing 658/708/656.
The same run had e=508 die at the window after `boardtear_m_5`/`window_attack`
(no traverse stall, no 0<->3 flip); e=645 is the completed test-window sequence.

`linux-window-yaw` adds the decisive yaw evidence. The negotiation nodes are correct:
start `(10340,224.5,-528.9)` yaw 90 / forward `(0,1)` (the window side) and end
`(10340,304.5,-528.9)` yaw 90 (80 units inside the hut), so the vault should move +y.
The actors' server yaw stayed **0.0** in `bo1_actorsnap`, including during
`ai_zombie_traverse_v2`, and the traverse still moved +x/-y. The body never turned.
The `bo1_yaw` logs show why: desired yaw 0/360, current 0, `delta=±180`, `snapped=0`, so
the script's face-angle 90 never reached `Actor_UpdateBodyAngle`. The GSC pathnode
`angles` field in `fields_3` is at offset 32, which is `forward[1]` in this
`pathnode_t` (1.0 for a 90-degree node), not `fAngle` at 24; `origin` at 20 is likewise
`vOrigin[2]/fAngle/forward`. The traverse `OrientMode("face angle", startNode.angles[1])`
therefore asked for yaw 1/0, and the `find_flesh`/code orientation (0/360) won.
Fix: `Scr_GetPathnodeField` returns `constant.vOrigin` for field 5 and
`(0, constant.fAngle, 0)` for field 6, and `Actor_SetAnimDeltas`'
`AI_ANIM_POINT_RELATIVE` case now calls `Actor_DecideOrientation`,
`Actor_UpdateBodyAngle` and `Actor_UpdateLookAngles` instead of returning with the old
code yaw. The epsilon `orientdone` snap remains. The test placement in the same run is
now valid: `point=(10288.3,330.551,-504.99)`, `actual` z `-526.776`, `floor=-528.875`,
`dz=2.1`, i.e. on the main floor inside the hut; the earlier `linux-window-floor`
10.6-unit step was the pre-relax rejection.

The `favoriteenemy` 0↔3 flip is a **secondary fallback**, not the root cause: retail
`find_flesh` re-acquires the closest player every 1-3 s and `ignore_player` can flip the
window zombie to another player. The engine spread guard (skip script goals/scripted
anims) is retained, and a watcher stops `find_flesh` while the zombie is in the window
state (`task8_windowguard`), restarting it after the actor leaves. In
`linux-window-findflesh` the watcher logged 8 `fav=0` observations and no 0↔3 flip, but
the traverse stall remains; the target guard alone is not the fix.

The `task8_windowplayer` probe now picks a point inside the hut from the spawn-room
centre, with a 16-unit z tolerance and up to 6 16-unit steps; it logs
window/trigger/room/point/floor/actual/dz and reverts Player1 if no clear point is found.
The earlier `linux-window-floor` run found a 10.6-unit step and reverted before the
tolerance was raised. `linux-window-inside`, `linux-window-guard` and `linux-window-ab0`
used the old `trigger_location` placement and are **invalid for the window PASS**; they
remain useful only as the before-fix A/B for the `find_flesh` guard.

The audit now counts `traversestalls`, `windowloops`, `pathspread_script` and
`windowfavflips`; details go to `missing-anims.txt`. The three 6-min cells stay PENDING
until the traverse completes and a valid inside player is attacked.

## Results (final additive build)

| config | soak | in-world | players | ping min/mean/max ms | 999 rows | interrupted | log MB/min | missing srv/cli/both | animtree srv/cli | stalls | Com_ERROR/assert/crash | exit |
|---|---|---|---|---:|---|---:|---:|---:|---|---|---|---:|---|
| stock `BO1Zombies.exe +set dedicated 1` | PASS | 6 min | 10/10 | 25 / 30.7 / 38 | 0 / 80 | 0 | 0.64 | 658 / 708 / 656 | 879 / 879 | 0 | 0 / 0 / 0 | 0 |
| Windows `bo1zombies_dedicated.exe` | PASS | 6 min | 10/10 | 23 / 44.1 / 196 | 0 / 80 | 0 | 0.56 | 658 / 708 / 656 | 879 / 879 | 0 | 0 / 0 / 0 | 0 |
| Linux `dist/linux/bo1zombies_dedicated` | PENDING | 6 min | 10/10 | PENDING | PENDING | PENDING | PENDING | PENDING | PENDING | PENDING | PENDING | PENDING |

- Path-failure lines: stock **0**; windows/linux PENDING.
- `task8_zones`: all ten players in `center_building_upstairs`; `power_on=0`. Shi No Numa's
  retail start room is one zone and the ten task-54 spawn structs are all inside it
  (`counts=3/3/2/2`), so the map has no disconnected player group and the reachability
  fallback is not exercised (0 path failures in the stock cell).
- Stock server RSS 503.3/504.9/504.9 MB, round 1, 19 live zombies, ten `/god` lines, no
  player death, no `Com_ERROR`/assert/crash, exit 0. Windows/Linux RSS: PENDING.

## Human-zombie regression isolation (stop-the-line A/B)

While the dog work was in progress the owner reported "zombies are not animating right at
all now" / "the zombies get the dogs anim". The dog work was stopped and A/B tested before
any commit.

| run | build | dogs | client actor tree evidence | result |
|---|---|---|---|---|
| A clean `af1f320` | worktree `19:25:01 (af1f320)` | no | `bo1_animtree_check: size=879 pureclient=1`, `resolved=38/38`; `bo1_animcmd_drops ... unresolved=0 out_of_order=0` | PASS, human zombies animate |
| B dog build, no dogs | main tree, `19:28:17` | no | `bo1_actortree kind=other ent=636 species=2 index=0 chosen=generic_human nodes=879`; `bo1_animcmd_applied kind=human ... name=ai_zombie_jap_walk_v3 tree=generic_human nodes=879`; drops unresolved=0 out_of_order=0 | PASS, human path unchanged |
| C dog build, dogs | main tree, `19:28:17` | 6 | `bo1_actortree kind=dog ent=636 species=3 index=8 chosen=zombie_dog nodes=62`; dog `zombie_dog_*` leaves; human tree still 879 | PASS, dog and human trees separate |
| D additive, dogs | final code, `19:47:02` | 6 | `bo1_actortree kind=dog ... species=3 ... zombie_dog 62` and `kind=other ... species=2 ... generic_human 879`; `bo1_animcmd_applied` human `ai_zombie_jap_walk_v1` / dog `zombie_dog_*` | PASS, 0 dog stalls, 127 dog attacks |

Final additive stock 6-minute cell: `bo1_animtree_check: size=879 resolved=38/38`,
`bo1_animcmd_drops unresolved=0 out_of_order=0`, 1042 human walk and 1462 human attack
commands, and `ch_dazed_a/c/d_death` death anims on the server; the client tree stayed
`generic_human` 879. The Windows and Linux final clean cells show the same client tree
(the client executable is shared); their AUDIT lines are below.

Mechanism of the scare: the first dog build had two **global** changes that were not
additive:

1. `Actor_SetAnimScript` restarted a script when `Actor_IsAnimScriptAlive()` was false for
   **every** species.
2. `g_actor_model_state.cpp` wrote `ent->s.lerp.u.actor.species` for **every** actor, and
   `actor_fields.cpp` wrote the species field a second time in addition to the existing
   `lerp.u.loopFx.period` union alias.

The clean A and the dog build B both show the human zombie on `generic_human` (879) with
species 2 and `ai_zombie_*` leaves, so the client dog-tree override never selected the dog
tree for a human. The final code keeps the pre-dog path exactly for every non-dog species:

- `Actor_SetAnimScript` restarts a dead script only when
  `self->species == AI_SPECIES_ZOMBIE_DOG`; humans keep the original early return.
- The species writes were removed. The existing `ActorScr_SetSpecies`
  `lerp.u.loopFx.period` union alias already sets the wire species (dog species 3 is
  observed in D without any added write).
- The client override is additive: species 3 selects the captured `zombie_dog` tree;
  species 2/0 keep the exact pre-dog `animtreeIndex`/`generic_human` selection.

## Dogs (Hellhounds)

### Spawn mechanism and data

`task8_force_dogs 6` waits for `all_players_connected`, runs the retail
`maps\_zombiemode_ai_dogs::init()`, then the retail mixed-round entry
`special_dog_spawn(undefined, 6)`:

```
task8_dogs_state before init dogs_enabled=1 dog_rounds_enabled=0 t=...
task8_dogs_state init done, spawns=1 locations=0 t=...
task8_dogs_state special_dog_spawn 6 dog(s) requested, spawns=1 locations=6 t=...
```

- `level.enemy_dog_spawns` has one `zombie_dog_spawner`; the zone manager fills
  `level.enemy_dog_locations` to 6 while `special_dog_spawn` waits.
- Six actors spawn: `model=zombie_wolf`, `species=3` (`zombie_dog`), aitype
  `aitype/zombie_dog` (`self.type = "zombie_dog"`, `self.animTree = "dog.atr"`).
- A natural dog round cannot happen in the 6-minute cell: the ten `/god` clients never
  kill, so the round stays 1 (`rn=1`) and `dog_rounds_enabled` is 0. The forced path is the
  retail `special_dog_spawn` used for mixed rounds; it is not a custom dog actor.

### Attack path

The live server anim names (D run, 2 minutes): 127 `zombie_dog_run_attack`, plus
`zombie_dog_attackidle_knock/bark/growl`, `zombie_dog_attack_look_*`,
`zombie_dog_run`, `zombie_dog_trot`, `zombie_dog_death_hit_back/left`. The dog script
`animscripts/zombie_dog_combat.gsc` (dumped with `developer 2`) drives
`meleeBiteAttackPlayer`: `ClearAnim(%root, 0.1)`, `SetFlaggedAnimRestart("meleeanim",
run_attack, 1.0, 0.2, 1.0)`, `DoNoteTracksForTime(1.2+random(0.4), "meleeanim",
::handleMeleeBiteAttackNoteTracks)`, then the loop repeats or ends. The live dog is in
`zombie_dog_run_attack` during the bite and returns to `zombie_dog_run`/`zombie_dog_idle`
between attacks.

### Frozen dog: root cause and fix

Pre-fix server (`dog-debug-species`, `dog-stock-fixed`):

```
bo1_animstall: e=659 model=zombie_wolf script=stop anim=zombie_dog_run_attack t=1.00 held=39000 alive=1 state=1 sub=100 species=3 vel=0.0 leaves=1 origin=9888.2,623.6,-528.9
...
bo1_animcmd_store: time 200000 ent 659 type 1 name root ...  (stop script ClearAnim)
bo1_animcmd_store: time 200000 ent 659 type 3 name zombie_dog_run_attack ... (combat/attack)
```

The stop script's `randomAttackIdle` calls `meleeBiteAttackPlayer`, which calls
`DoNoteTracksForTime`; that function's `ent endon("stop_notetracks")` ends the **stop
script thread** after the timeout. `pAnimScriptFunc` still points at the stop function, so
the old `Actor_SetAnimScript` early return (`if (pAnimScriptFunc == pAnimScriptFunc)`)
refused to restart it. The last `run_attack` leaf stayed at weight 1/time 1.00: the frozen
hellhound. This is server-side state, not only the client tree.

Final fix (`src/game/actor_animapi.cpp`): when the script function is the same but the
thread is dead, restart it **for `AI_SPECIES_ZOMBIE_DOG` only**. The restarted stop script
runs `ClearAnim(%root, 0.2)` and the idle/growl loop, so the run_attack leaf is cleared and
the dog keeps attacking/returning to run. Human species keep the exact pre-dog early
return.

### Client dog tree: second real bug

The server sends `es.animtreeIndex` from its own script-instance list. On a pure client the
list order differs (server `zombie_dog`=8, `dog`=9; client `zombie_dog`=7, `dog`=8), so
index 8 built the 2-node MP `dog` tree and every dog anim command was dropped:

```
bo1_animcmd_drop: t=132778 ent=636 reason=unresolved type=1 anim=0 name=? ...
bo1_animcmd: anim name hash ... not in this tree (size 2), command skipped
```

Pre-fix client: 3,127 unresolved dog commands in 3.2 minutes, `size 2` drops.
Fix: `src/clientscript/cscr_animtree.cpp` captures the client's `zombie_dog` tree when the
user-0 tree is built and exposes `Scr_GetClientZombieDogAnims()`;
`src/cgame_mp/cg_actors_mp.cpp` selects it only when the actor's wire species is
`AI_SPECIES_ZOMBIE_DOG` (3). Post-fix D: dog `zombie_dog` 62 nodes, dog leaves resolved;
the only remaining unresolved hash is the known Task 23 hash **553455173** (not in either
tree), `size 2` drops 0. Human zombies still use `generic_human` 879 and `ai_zombie_*`.

### Stuck at a wall / between players (new owner observation)

The later dog runs showed dogs parked at a wall or in a player pair with `script=stop`,
`vel=0`, cycling `zombie_dog_attackidle_growl`, `zombie_dog_attack_look_*` and
`zombie_dog_run_attack`. This is **not a held-time anim stall**: `bo1_animstall`
species=3 stayed **0**, and the actorsnap anim times advanced. It is a scripted
attack-idle/physics wedge.

Exact evidence (e-pair, two players deliberately 40 units apart; Player2 moved next to
Player1 after the spawns):

```
bo1_dogrange: e=643 enemy=2 target=2 sync=-1 fav=2 dist=103.9 spot=0 result=0
  hit=-1 hitType=-1 path=1 useMelee=1 useEnemyGoal=1
  codeGoal=10287.8,683.0,-527.9 finalGoal=10131.0,567.5,-528.9
  spots=0,0,0,0 dog=10160.2,648.6,-528.9 enemy_o=10153.4,544.9,-528.9
bo1_dogrange: e=646 enemy=3 target=3 sync=-1 fav=3 dist=30.5 spot=1 result=0
  hit=-1 hitType=-1 path=1 useMelee=1 useEnemyGoal=1
  codeGoal=10074.0,574.7,-545.9 finalGoal=10131.0,567.5,-528.9
  spots=0,0,646,0 dog=10166.3,586.0,-528.9 enemy_o=10138.0,574.7,-528.9
```

- e=643 is outside the hut wall, the player inside (dog 10160,648; Player2 10153,545;
  dist 104). The 72-high dog hull cannot use the window/door the 64-high zombies use;
  all four melee attack spots fail (`spot=0`) and the stop script idles/growls. The
  `codeGoal` is the stale dog-spawn goal while the path points inside.
- e=646 is 30.5 units from Player3 but `spot=1 result=0`: the chosen melee spot is on
  the wrong side of the player pair for the facing check, and the dog stays put.
- `syncedMeleeEnt=-1` in both: the dog is not waiting on a synced-melee slot; it never
  starts the bite. This is not the 200 ms `dogAttackAllowTime` combat-idle wait.

Fix: a dog-only 2 s unstuck in `Actor_ZombieDog_Exposed_Think`. When the dog has a live
enemy, is not in attack range/combat, and its origin has not moved for 2 s, place it on
the melee spot already chosen by `Actor_SetMeleeAttackSpot_SP` (`codeGoal` x/y, enemy
floor z + 1), or 24 units from the enemy when no spot was chosen. The target is
preserved; player spawn placement is untouched. The move clears the path and the next
think attacks. Log line (gated by `bo1_animcmd_debug`):

```
bo1_dogunstick: e=654 enemy=3 from=10157.5,582.7,-528.9 to=10064.5,574.3,-527.9 dist=30.3 stuck=2000 t=143150
bo1_dogunstick: e=642 enemy=4 from=9895.7,634.4,-528.9 to=10234.3,474.9,-527.9 dist=405.6 stuck=2000 t=144750
```

The first version used the melee goal z (the attack-spot drop height, -545.9) and put
the dog 17 units below the floor; the final version uses the enemy floor z (-527.9).
The final i run: 4 unsticks, **0** species=3 stalls, **132** `run_attack` commands, and
the dogs attack after the move. The teleport is a last-resort after 2 s; it is a dog-only
test/fix path, not a player-spawn change.

### Dog death / disappear (new owner observation)

The Hellhound plays its death animation and is then removed; it does **not** leave a
persistent human-style corpse. Evidence from the D additive run:

```
bo1_animcmd_store: time 194950 ent 642 ... name zombie_dog_death_hit_left ...
bo1_actorsnap: e=642 ... script=death state=6 dead=1 anim=zombie_dog_death_hit_left t=0.26
bo1_actorsnap: e=642 ... script=death state=6 dead=1 anim=zombie_dog_death_hit_left t=0.64
bo1_actorsnap: e=642 ... script=death state=6 dead=1 anim=zombie_dog_death_hit_left t=1.00
bo1_animcmd_store: time 200100 ent 655 ... name zombie_dog_death_hit_back ...
bo1_actorsnap: e=655 ... script=death state=6 dead=1 anim=zombie_dog_death_hit_back t=0.17
bo1_actorsnap: e=655 ... script=death state=6 dead=1 anim=zombie_dog_death_hit_back t=0.60
bo1_actorsnap: e=655 ... script=death state=6 dead=1 anim=zombie_dog_death_hit_back t=1.00
```

The death anim time advanced to the end (1.00), `bo1_animstall alive=0` was 0, and the
next samples no longer contain the entity. No dog was removed before its death anim
started/played. This matches retail: Hellhounds fade/delete after the death animation,
unlike human zombies which leave a corpse. The death leaves are present on both realms
and resolve on the client after the `zombie_dog` tree fix.

### Dog run animation on the client

The move script selects `zombie_dog_run`/`zombie_dog_run_lean_L/R` and
`zombie_dog_trot` (the snapshots show both on the server). After the client tree fix,
the same commands resolve on the client:

```
bo1_animcmd_applied: kind=dog ... name=zombie_dog_idle tree=zombie_dog nodes=62
bo1_dogrange: ... anim=zombie_dog_trot ...
```

The only remaining unresolved dog hash is the known Task 23 **553455173** (not in
either tree; `size 62`); `size 2` drops are 0. The `dog-stallfix` screenshot
`shots2/shot-001-client5.png` shows the black Hellhound with red eyes next to Player2
during the live dog wave.

### Dog A/B, stalls, screenshot

- Pre-fix client-only tree fix (`dog-stock-fixed`): 43 `bo1_animstall` species=3 lines,
  held up to 44 s; client still 2-node tree.
- Pre-fix species + global restart (`dog-debug-species`): 38 stall lines, e=659 held
  20-39 s.
- Final additive D: **0** `bo1_animstall` species=3 lines, 127 `run_attack` commands,
  146/196 `run`/`idle` commands, human walk/attack commands present and client-resolved on
  `generic_human`.
- Final unstuck i (two players 40 units apart, forced dogs): 4 `bo1_dogunstick` moves
  (e=654 at 30.3 u, e=642 at 405.6 u, e=670 at 89.4 u, e=508 at 393.0 u), all to the
  chosen melee spot on the enemy floor (z=-527.9), **0** species=3 stalls, **132**
  `run_attack` commands, no dog left cycling without attacking after the move.
- The death sampler `bo1_animstall alive=0` is **0** for the dog deaths: the death anim
  advances to t=1.00 and the entity is removed.
- `bo1_pathfallback 0` vs `1`: PENDING (the pre-fix stall was in the stop-script thread/
  early return and the wall/pair wedge, not the Verruckt spread retarget; the dog-only
  restart and unstuck are independent of `bo1_pathfallback`).
- Screenshot: `%TEMP%\opencode\t79\zombie_cod5_sumpf\dog-stallfix\shots2\shot-001-client5.png`
  shows the black Hellhound with red eyes next to Player2 during the live dog run
  (pre-additive client-tree build; the final additive code uses the same dog tree and the
  dog-only server restart).

## Missing animations and stalls

PENDING final audit numbers. Pre-final observations:

- `generic_human` 879 nodes server and client on every config (sumpf is 18 more than
  Verruckt; all map trees match).
- Server missing set 658, client 708, both 656, server-only 2, client-only 52 (same shared
  data as Verruckt). New map-specific client-only rawfile: `exposure/zombie_cod5_sumpf.xpo`
  (data gap; no anim).
- Dog/monkey names: server missing 8 (`zd_attack_player_late` + seven `zombie_dog_*`
  pain/flashbang), client-only 48 MP `german_shep*` names (the MP DOG_ANIMS tree is not the
  SP `zombie_dog` tree). The live dog names (`zombie_dog_run_attack`, `zombie_dog_run`,
  `zombie_dog_trot`, `zombie_dog_attackidle_*`, `zombie_dog_death_*`) are present on both
  realms and resolve on the client after the tree fix.
- Human zombie live names on sumpf are the Japanese variants:
  `ai_zombie_jap_walk_v1/v2/v3`, `ai_zombie_jap_attack_v1..v6`, plus the shared
  `ai_zombie_walk_v1..v4`, `ai_zombie_walk_attack_v1..v4`, `ai_zombie_boardtear_*`,
  `ch_dazed_*_death`; all present on both realms.
- Stalls: PENDING final cells; dog species 0 in D.

## Distribution (OPEN)

The map's ten task-54 spawn points are all in `center_building_upstairs` (`counts=3/3/2/2`
over four structs); the retail `get_closest_valid_player` target selection is not spread by
the engine fallback because there are no path failures. The Verruckt fix is inactive here;
the pile-on is the retail nearest-target behavior, not the new fallback.

Stock final (`task8_zdist 5`, 97 samples; first/last are in-world seconds):

| player | samples | max simultaneous | first | last | target-samples |
|---:|---:|---:|---:|---:|---:|
| 1 | 64 | 12 | 47.4 | 362.4 | 401 |
| 2 | 29 | 4 | 72.4 | 362.4 | 46 |
| 3 | 13 | 2 | 57.4 | 357.4 | 17 |
| 4 | 44 | 3 | 52.4 | 362.4 | 87 |
| 5 | 43 | 3 | 77.4 | 347.4 | 84 |
| 6 | 1 | 1 | 357.4 | 357.4 | 1 |
| 7 | 0 | 0 | - | - | 0 |
| 8 | 0 | 0 | - | - | 0 |
| 9 | 10 | 2 | 72.4 | 307.4 | 11 |
| 10 | 61 | 7 | 62.4 | 362.4 | 212 |

Top-player share mean 22.3%, max 63.2% (12/19 in one sample); distinct simultaneous targets
mean 2.73, max 6; `none` average 4.24. Windows/Linux tables PENDING. **OPEN**: one player
holds up to 12 of 19 and two players (7 and 8) never received a target in this sample; this
is the retail nearest-target script with all ten players in one room, not the engine
fallback. The run is valid for soak/ping/anims; the distribution item is not PASS.

## Limitations

- One zone/one start room: the map cannot exercise the disconnected-player reachability
  fix; the path fallback is proven on Verruckt, not here.
- Dog force uses the retail mixed-round entry point because the 6-minute `/god` round does
  not advance; this is not a natural dog round.
- The `zombie_dog_stop` thread death/restart is fixed for dogs only; the human zombie path
  is deliberately unchanged.
- The known Task 23 hash 553455173 remains unresolved in the dog tree (not in either
  realm; harmless).
- Distribution OPEN: peak top-player share PENDING.
