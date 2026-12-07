# Task 79 - Verruckt (`zombie_cod5_asylum`): soaks, pathfinding, dogs, missing anims

Status: **cell PASS for soak/ping/anim-stall/missing-anim/dog (N/A); the zombie
distribution item is OPEN (improved, not even).** Three server configs, ten headed
`/god` clients, 6 in-world minutes each, unattended anim-stall sampler active. The
path-failure message ("couldn't find path to goal") went from 7,855-8,064 lines per
6-minute cell to **0** with the new per-zombie reachable-target fallback. The
distribution improved (every player gets pressure; no zero-target player; top-player
share roughly halved) but is not even, so it is not claimed as fixed.

Branch `69-70-dedicated-server`, base HEAD `539d921`.

## Method

- Harness `tools/soak10-headed.ps1`: ten headed visible 640x480 clients, `/god` per
  player, strict round gate, `-Minutes 6 -SampleSec 60 -AnimStallMs 500`, client
  `+set bo1_animcmd_debug 1`, server `bo1_animcmd_debug 1` and the task 79 dog/spread
  test switches (`task8_force_dogs 3`, `task8_zdist 5`).
- Three configs sequential:
  - stock Windows `build-dist\Release\BO1Zombies.exe +set dedicated 1`
  - Windows dedicated `build-dist\Release\bo1zombies_dedicated.exe`
  - Linux dedicated (WSL) `dist/linux/bo1zombies_dedicated` (clients to the WSL eth0 IP)
- Evidence `%TEMP%\opencode\t79\zombie_cod5_asylum\<stock|windows|linux>\` (final
  spread build: server log, clients, `samples.txt`, `result.txt`, `missing-anims.txt`,
  `audit-result.txt`). Earlier builds are kept as `*-before-fix`, `*-mode1`,
  `*-mode2`, `*-reachenemy`, `ab-control` (fallback 0), `spread1`, `none1`.
- Audit `tools/t79-anim-audit.ps1`; supporting `tools/t79-shots.ps1` was not needed
  because the sampler is the detector.

## Results (final build: path fallback + per-zombie spread target)

| config | soak | in-world | players | ping min/mean/max ms | 999 rows | interrupted | log MB/min | missing srv/cli/both | animtree srv/cli | stalls | Com_ERROR/assert/crash | exit |
|---|---|---|---:|---|---:|---:|---:|---|---|---|---:|---|
| stock `BO1Zombies.exe +set dedicated 1` | PASS | 6 min | 10/10 | 25 / 31.0 / 38 | 0 / 80 | 0 | 0.56 | 658 / 708 / 656 | 861 / 861 | 0 | 0 / 0 / 0 | 0 |
| Windows `bo1zombies_dedicated.exe` | PASS | 6 min | 10/10 | 26 / 34.8 / 71 | 0 / 80 | 0 | 0.53 | 658 / 708 / 656 | 861 / 861 | 0 | 0 / 0 / 0 | 0 |
| Linux `dist/linux/bo1zombies_dedicated` | PASS | 6 min | 10/10 | 26 / 31.7 / 42 | 0 / 80 | 0 | 0.76 | 658 / 708 / 656 | 861 / 861 | 0 | 0 / 0 / 0 | 0 |

- Path-failure line count in these three runs: **stock 0, Windows 0, Linux 0**
  (before the fix: stock 8,064 and Windows 7,855 in the same 6-minute cells).
- `bo1_pathdebug`: `map=zombie_cod5_asylum pathnodes=1675 actual=1675` (the map's path
  data loads completely).
- Server RSS 476-478 MB (stock), 405-407 MB (Windows/Linux). All ten `/god` lines,
  round 1, 19 live zombies; no player death, no `Com_ERROR`, no assert, no crash.
- The Linux final had two 60 s samples with an empty status table during a short
  hitch (players=0), then a complete 10-row table; 0 client "Connection interrupted"
  and the run passed with exit 0. Same one-sample hitch pattern as Nacht.

## Pathfinding: valid nodes, a closed power door, and target choice

### Instrumentation

`bo1_pathdebug 1` (new, default 0) prints, for every contained path failure, the
actor's nearest path node (index, origin, `bNearestNodeBad`), the goal and its nearest
node, the candidate count and the team/state/species. `bo1_actorsnap_ms N` (new,
default 0) prints every live actor's model/script/state/substate/anim/velocity/origin
every N ms. `Path_InitPaths` now logs the node count under the same dvar.

The failures were never a missing node:

```
bo1_pathdebug: e=771 origin=1084.0,194.0,64.1 goal=1098.0,19.8,64.1 radius=32.0
  from=854 from_pos=...,854 on the room side from_bad=0 from_valid=1
  to=1656 to_pos=1109,-71,64.1 to_candidates=22
```

Both nodes exist (`1675` nodes, `actual=1675`) and the A* returns no path: the two
ends are in different components. The 192/512-unit nearest-node searches are not the
problem.

### Zone and door evidence

`task8_zones 1` logs every enabled zone volume and the power flag:

```
task8_zones t=296000 players=10 power_on=0 | west2_downstairs_zone=6 | west_downstairs_zone=4
```

The ten task-54 spawn points are split **6/4** across `west2_downstairs_zone` and
`west_downstairs_zone`. The map script connects exactly those two zones only through
the power flag (`zombie_cod5_asylum.gsc:137 add_adjacent_zone("west_downstairs_zone",
"west2_downstairs_zone", "power_on")`). Every door element is a `script_brushmodel`
that calls `DisconnectPaths()` at door classification
(`_zombiemode_blockers.gsc:229`) and `ConnectPaths()` only when it opens
(`:606`). With idle `/god` players nobody uses the master switch, `power_on` stays 0,
the door stays closed and the two occupied zones stay path-disconnected. The path
queries are correct; the goal is unreachable.

### Why one player absorbs the horde (the pile-on is real, not stock-acceptable)

The target is chosen by the retail script with **no reachability test**:

- `_zombiemode_spawner.gsc:4013` `player = get_closest_valid_player(self.origin,
  self.ignore_player)`, then `:4032 self.favoriteenemy = player`.
- `_zombiemode_utility.gsc:996 get_closest_valid_player` removes `ignore_player` and
  takes `GetClosest(origin, players)` (pure distance).
- On `bad_path`, `_zombiemode_spawner.gsc:4082 zombie_pathing` adds the current
  `favoriteenemy` to `ignore_player` and re-picks (`:4143`); entries return only after
  `ignore_counter > 3` (`:4004`). A zombie therefore cycles "closest unreachable" ->
  "ignore" -> "next closest" -> ... and can keep a far reachable player while a near
  player sits in its ignore list.

Old Windows final (mode 2 build, no spread target), `task8_zdist_line`:

```
t=384050: p1=0 p2=1 p3=0 p4=0 p5=1 p6=4 p7=10 p8=0 p9=0 p10=0 none=3
```

Ten of nineteen zombies targeted Player7 while standing at y=115..195; Player2 at
y~190 was 15-80 units away. The per-entity timeline shows the mechanism:

```
e771 -> p7 (t=82.8) -> p4 (227.8) -> p7 (232.8) -> p4 (252.8) -> p7 (257.8)
e790 -> p5 (237.8) -> p7 (242.8) -> p4 (292.8) -> p7 (297.8) -> p4 (317.8) -> p7 (322.8)
```

The flip-flop is the ignore-list cycle; Player2 was ignored for the whole window. The
pile-on also appears with `bo1_pathfallback 0` (no engine fallback at all):
`stock control t=237050: p1=10 p2=1 ... none=0`. It is the stock script, not the new
fallback.

**Mechanism: (a) stock sticky nearest target ignoring reachability, made worse by
(c) cross-door target selection.** Not (b) spawner clustering: the failing origins are
all over the map (closets at (56,-38), (-119,132), (2031,493), (1444,-1597), ...) and
spawners are spread; not (d) the new fallback, which is absent in the control.

### Fix (per-zombie, spread, never one global target)

`src/game/actor_zombie_exposed.cpp` (`Actor_FindPathToGoalDirect_SP`), default
`bo1_pathfallback 1`:

1. When the current goal has a path, nothing changes (the script's target is kept).
2. When the current goal has no path:
   - clear line of sight to the same goal -> direct chase, no `bad_path` (the actor's
     movement layer already steers);
   - otherwise build the live enemy-player list and test paths in a **hash-rotated
     order starting at `hash(entnum)`**. The first reachable player becomes
     `favoriteenemy`/`codeGoal` and the actor keeps that path. The rotation spreads
     the population over the reachable players instead of every zombie taking the
     nearest one; the choice is per zombie and never a single global target.
   - if no player is reachable, the retail `bad_path`/500 ms path stays.
3. `Sentient_NearestNode` now retries an actor's nearest node at 512 units when the
   192-unit search finds nothing (previously clients only). This is a path fallback
   for actors spawned/pushed off the graph; it does not change a target.

`bo1_pathfallback 0` is the A/B control (code and spawn placement unchanged).
**Spawn placement is untouched**: `task8_spawn` still uses the balanced round-robin
over the eight `initial_spawn_points` (final log counts `2/2/1/1/1/1/1/1`, the
task-54 separate-areas design). No zone filtering, no grouping.

### Distribution per player (the owner's table)

`task8_zdist 5` counts `actor.favoriteenemy` every 5 s (real targets, not nearest
player). Controls are 2-minute runs with `bo1_pathfallback 0` on the same build;
finals are the 6-minute cells above. `first/last` are in-world seconds; `samples`
is how many 5 s samples had at least one zombie on that player.

**Windows control (fallback 0, 2 min, 51 samples)** - top count mean 1.63, top share
mean 8.6%, max 42.1%; distinct players mean 1.94, max 9; none mean 3.00.

| player | samples | max simultaneous | first | last |
|---:|---:|---:|---:|---:|
| 1 | 15 | 8 | 51.2 | 121.2 |
| 2 | 14 | 3 | 56.2 | 121.2 |
| 3 | 9 | 2 | 71.2 | 121.2 |
| 4 | 8 | 3 | 66.2 | 121.2 |
| 5 | 11 | 2 | 51.2 | 121.2 |
| 6 | 10 | 2 | 61.2 | 121.2 |
| 7 | 5 | 2 | 66.2 | 116.2 |
| 8 | 6 | 3 | 71.2 | 111.2 |
| 9 | 12 | 4 | 56.2 | 121.2 |
| 10 | 9 | 2 | 61.2 | 116.2 |

**Windows FINAL (spread, 6 min, 97 samples)** - top count mean 2.56, top share mean
13.5%, max 31.6%; distinct players mean 4.65, max 10; none mean 4.29.

| player | samples | max simultaneous | first | last |
|---:|---:|---:|---:|---:|
| 1 | 42 | 4 | 62.6 | 362.6 |
| 2 | 43 | 2 | 72.6 | 362.6 |
| 3 | 65 | 6 | 37.6 | 362.6 |
| 4 | 44 | 4 | 62.6 | 357.6 |
| 5 | 53 | 6 | 57.6 | 362.6 |
| 6 | 11 | 1 | 42.6 | 97.6 |
| 7 | 59 | 6 | 57.6 | 362.6 |
| 8 | 54 | 4 | 87.6 | 362.6 |
| 9 | 39 | 3 | 72.6 | 352.6 |
| 10 | 41 | 3 | 67.6 | 362.6 |

**Stock FINAL (6 min, 98 samples)** - all ten get targets; p3 max 9 (47.4% of 19 at
one sample), top share mean 16.9%, max 47.4%; distinct mean 3.99, max 9; none mean
3.80. p1 53 samples/119 target-samples, p3 61/221, p5 57/95, p7 54/189, p9 52/147,
the rest 16-27 samples.

**Linux FINAL (6 min, 97 samples)** - all ten get targets; p3 max 7, p6 59 samples /
200, top share mean 14.2%, max 36.8%; distinct mean 4.51, max 9; none mean 4.20.

**Before the spread fix (Windows mode-2 final, 6 min, 97 samples)** - p9 and p10 had
**0 samples**, p8 4; top share mean 23.2%, max 52.6%; distinct mean 3.05; none mean
3.76. That is the pile-on the owner saw.

Reading: every player now gets pressure (no zero-target player in any final), the
top-player share roughly halved (mean 13.5-16.9% vs 23.2%; max 31.6-47.4% vs 52.6%)
and distinct simultaneous targets rose (3.99-4.65 vs 3.05). **Still OPEN:** one
player can hold 6-9 of 19 at a sample (47.4% peak on stock), and the script's
distance/ignore cycle re-asserts a nearest target between engine updates. This is a
real residual concentration, not a PASS on even distribution.

### The `none` zombies (the "5 did not approach")

The zdist `none` entries are now listed per entity (`n<e>@x,y`) in `none1` (3 min,
63 samples): 33 entities had a none window; each window is 4-13 samples (20-65 s)
at its spawn, and every one of those entities has a target before/after. Examples:
e752 none 147-197 s, origin (56,-38) -> (823,448); e756 none 157-312 s, origin
(-119,132) -> (1216,-874); e775 none 187-242 s, (2461,-83) -> (1590,-110). At any
instant 3-5 zombies are in the spawn/emergence pipeline (find_flesh has not set
`favoriteenemy` yet); they are not a fixed stuck set. The old "5 never approached"
is therefore mostly the per-instant emergence count; the genuine pile-on is the
target selection above.

## Dogs (Hellhounds)

**N/A on this map data; no config can spawn them.** Evidence:

- `zombie_cod5_asylum.gsc:27` sets `level.dogs_enabled = false`; the map never calls
  `maps\_zombiemode_ai_dogs::init()` and never calls `enable_dog_rounds()`.
- The forced attempt ran the retail module from the task 79 test thread
  (`task8_force_dogs 3`): `bo1_pathdebug`-independent lines
  `task8_dogs_state before init dogs_enabled=0 dog_rounds_enabled=0` then
  `init done, no zombie_spawner_dog_init entity, enemy_dog_spawns empty,
  dog_locations=0`. `dog_spawner_init` returns before `level.enemy_dog_spawns` is
  filled because the map has no `zombie_dog_spawner` entity; `special_dog_spawn`
  would index an empty array. The guard logs this instead of spawning.
- The shared dog assets still load: `bo1_animtree ... file=zombie_dog nodes=62`,
  and the dog xanim set has the known gaps (below), but no dog actor, bite or
  `zd_attack_player*` can be reached on Verruckt. The dog columns are N/A, not PASS
  for a live attack path.

## Missing animations and stalls

- `generic_human` 861 nodes server and client (match); every map tree matches.
- Missing unique names: server 658, client 708, both 656, server-only 2, client-only
  52 (same on all three configs - shared data).
- Server-only: `maps/gametypes/tdm.gsc`, `scriptdebugger/help.txt`.
- Client-only: 48 `german_shep*` names (the MP DOG_ANIMS tree), plus the known
  `vision/creek_1_water.vision`, `exposure/*.xpo`, `clientscripts/_destructible.csc`.
- Both realms missing include `zd_attack_player_late` and the dog miss names
  (`german_shepherd_attack_player_miss*`); `zd_attack_player_late` is only assigned
  in `zombie_dog_init.gsc` and is never used by `zombie_dog_combat.gsc`, so it is not
  on a live path even on a dog map. The 8 server-only `zombie_dog_pain_*` are the
  same data gap as Nacht.
- Human-zombie attack/death names are present on both realms and were played:
  `ai_zombie_attack_v1/v2/v4/v6`, `ai_zombie_attack_forward_v1/v2`,
  `ai_zombie_walk_attack_v1..4`, `ai_zombie_boardtear_l/m/r_*`,
  `ch_dazed_a/b/c/d_death` (server `bo1_animcmd_store` counts; the client has the same
  861 tree and `bo1_animcmd_drops ... unresolved=0`).
- **Stalls: 0 on all three configs** (`bo1_animstall: live=0 dead=0`, max held 0).
  A 3-minute `bo1_actorsnap_ms 5000` run observed the zombies in scripted board-tear,
  traversal, move and combat states with advancing anims; no held pose.

## Limitations

- Distribution is improved but **OPEN**, not PASS: the peak single-player share is
  47.4% (stock, 9/19) in one sample and 31.6-36.8% on the dedicated configs; the
  retail `get_closest_valid_player`/`ignore_player` loop can still re-assert a
  nearest target. A fully even distribution needs a script-side reachability/spread
  choice (a separate feature), not an engine fallback.
- The controls are 2-minute runs; the full-length before is the Windows mode-2 final
  (97 samples) because the old builds were replaced. The 2-minute control already
  shows the pile-on (Windows `p1=8` at t=91.2; Linux `p1=8` at t=88.4; stock `p1=7`).
- No live dog or cymbal monkey can spawn on Verruckt (map data); the dog audit is
  N/A with the init/spawner evidence above.
- The Linux Nacht log was removed by an earlier cleanup, so the Nacht path-message
  comparison uses the stock and Windows Nacht logs (0 lines) plus the Linux Nacht
  audit result (0 stalls); the Verruckt Linux final is complete.
- The `bo1_actorsnap`/`task8_zdist` lines are added to the server log and enlarge it
  (0.5-0.8 MB/min here); they are off by default.
