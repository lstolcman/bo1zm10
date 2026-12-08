# Task 79 - Cosmodrome (Ascension) cymbal/space monkeys: forced retail round, live anim evidence

Status: **PASS for the forced monkey cell** (2026-12-08, stock Windows client +
stock Windows server, 10 headed `/god`, 3 in-world minutes). The Phase 2
cosmodrome cell had no monkeys because the retail monkey round never starts in a
round-1 `/god` soak; the test-only `task8_force_monkeys` probe now spawns real
retail Ascension monkeys and proves live run/attack/taunt/groundpound
animations. No engine behavior change, no other map, no dedicated/Linux cell.

Build: `BO1Zombies.exe` banner `2026-12-08 20:32:26` (`d1a1814-dirty`, source
committed as `f79fc52`); branch `69-70-dedicated-server`.

## Why the Phase 2 cosmodrome cell never spawned monkeys

The Phase 2 8-minute cosmodrome cell (`phase2-20261208-123531`) had
`horde_power_on=0`, round 1 and no perk purchase. The retail Ascension monkey
round is driven by `maps\_zombiemode_ai_monkey::monkey_round_tracker()` (the
map's copy inside `zombie_cosmodrome.ff`):

```
monkey_round_tracker()
{
    flag_wait( "power_on" );
    flag_wait( "perk_bought" );
    ...
    level.next_monkey_round = level.round_number + randomintrange( 1, 4 );
    while ( 1 )
    {
        level waittill( "between_round_over" );
        if ( level.round_number == level.next_monkey_round )
        {
            if ( !monkey_player_has_perk() ) { ... continue; }
            monkey_round_start();
            level.round_spawn_func = ::monkey_round_spawning;
            ...
        }
    }
}
```

Both waits block forever in a `/god` round-1 soak: the players never buy the
power or a perk, and the round never advances. `monkey_round_start()` (which sets
the monkey health, enabled spawners, pack/perk setup) is never called.
`monkey_round_spawning()` is the retail round-spawn function that calls
`monkey_pack_spawn()` once per pack; `monkey_pack_think()` spawns
`level.monkeys_per_pack` (3) monkeys through `monkey_pack_spawn()` ->
`spawner monkey_zombie_spawn( self )`.

Round 1 is also zone-gated: the map has 11 `monkey_zombie_spawner` entities, but
only the starting `centrifuge_zone` is enabled before power, so
`monkey_setup_spawners()` keeps 1 of 11. The force probe logs both facts.

## Probe (test-only, default off)

`task8_force_monkeys N` in
`mods/task8shots/maps/task8shots/_monkeys.gsc` (cosmodrome-only file):

1. polls the dvar and caps N at 9 (one pack; keeps the state dvar under the
   1023-character SetDvar limit);
2. waits for `all_players_connected` and one in-world (non-spectator, alive)
   player, so the pack has a valid enemy after the strict round gate;
3. seeds `level.zombie_health = 150` only when it is still undefined (the force
   can run before the round spawner initializes it; this killed two monkey think
   threads in the smoke run with `pair 'undefined' and '0.25'` at
   `monkey_setup_health`, line 564);
4. logs the spawner -> zone -> enabled -> origin map (`task8_monkeys_spawners`);
5. calls the retail `maps\_zombiemode_ai_monkey::monkey_round_start()`;
6. if round 1 has no enabled monkey spawner, enables exactly the zones that own
   a `monkey_zombie_spawner` through the retail
   `maps\_zombiemode_zone_manager::enable_zone()` (logged in
   `task8_monkeys_zonefix`) and rebuilds the list with the retail
   `monkey_setup_spawners()`;
7. sets `level.monkeys_per_pack = N` and calls one retail
   `level maps\_zombiemode_ai_monkey::monkey_pack_spawn()`;
8. logs `task8_monkeys_state` requested/spawned/entity/alive/origin, then one
   `live30` follow-up with the same entity list.

The dvar defaults to 0; a normal run never enters the function body past the
poll. No retail script, engine source or map file is changed.

The probe is deliberately **not referenced from `_shots.gsc`**: a compile-time
reference to `maps\_zombiemode_ai_monkey` in that always-loaded script made every
non-cosmodrome map fail the server script compile on 2026-12-08 (Kino:
`Could not find script 'maps/_zombiemode_ai_monkey'`, `inworld_min=0`). Load
`_monkeys::task8_force_monkeys_watch` from a cosmodrome-only mod/zone hook when a
monkey cell is needed.

## Results

| cell | build | in-world | players | forced | spawned | model | species | verdict |
|---|---|---|---:|---:|---:|---|---|---|
| smoke (`monkeys-smoke`, 1 player) | 20:32:26 `d1a1814-dirty` | 1 min | 1/1 | 3 | 3/3 | `c_zom_monkey_01` | 2 (zombie) | PASS |
| final (`monkeys-20261208-200300`, 10 headed `/god`) | 20:32:26 `d1a1814-dirty` | 3 min | 10/10 | 6 | 6/6 | `c_zom_monkey_01` | 2 (zombie) | PASS |

Exact final state lines (server `console_mp.log`):

```
dvar set task8_monkeys_state requested 6 t=8050
dvar set task8_monkeys_watch flag ready live=10 t=144100
dvar set task8_monkeys_state seeded zombie_health=150 t=144100
dvar set task8_monkeys_state players_ready spawners=11 init=1 t=144100
dvar set task8_monkeys_spawners spawners=11 storage_zone=0@-898,-124,-169.258 base_entry_zone=0@-1176,2088,-182.581 north_path_zone=0@1250,1823,-343.06 centrifuge_zone=1@-633,-111,-484.875 base_entry_zone2=0@-752,1856,-167.66 base_entry_zone2=0@8,1984,-162.973 storage_lander_zone=0@14,-1508,-161.722 base_entry_zone=0@-1344,1160,-164.225 +3
dvar set task8_monkeys_state round_start spawners=11 enabled=1 pack_max=11 t=144100
dvar set task8_monkeys_state spawning requested=6 enabled=1 t=144100
dvar set task8_monkeys_state spawned=6/6 packs=1 tries=15 e664 a1@-624.073,-61.1524,-484.875 e668 a1@-648.621,-13.4895,-484.875 e681 a1@-584.734,-37.9078,-484.875 e666 a1@-591.401,-77.7605,-484.875 e688 a1@-640,-116,-454 e672 a1@-666,-150,3384
dvar set task8_monkeys_state live30 spawned=6 t=189100 e664 a1@-608.99,-2.55086,-484.875 e668 a1@-644.726,15.8326,-484.875 e681 a1@-563.07,-2.748,-484.875 e666 a1@-592.807,-33.5377,-484.875 e688 a1@-623.394,-46.4576,-484.875 e672 a1@-643.514,-15.5898,-484.875
```

The six were still alive at `live30` (in-world ~45 s), all on the start-room floor
(z=-484.875). e688/e672 were still descending from the lander at the spawn sample
(z=-454 / z=3384) and had landed by `live30`. `task8_monkeys_zonefix` stayed
`init 0`: the starting `centrifuge_zone` had one enabled spawner, so the zone
fallback was not needed on this map. Ten of the eleven spawners are in disabled
zones at round 1, which limits a forced pack to the start area; that is a test
limitation, not a spawn failure.

The health seed was required: the 1-player smoke (without it) logged
`pair 'undefined' and '0.25'` at `maps/_zombiemode_ai_monkey.gsc:564`
(`monkey_setup_health`), killing two monkey think threads. The final run with the
seed has no monkey health error.

## Tree and animation evidence

Animtree lines, same build, server vs one pure client:

| tree | server | client |
|---|---:|---:|
| `generic_human` | 962 | 962 |
| `zombie_cymbal_monkey` | 2 | 2 |
| `zombie_dog` | 62 | 62 |
| `dog` | 2 | 2 |

The server list is `cymbal=7, zombie_dog=8, dog=9`; the client list is
`zombie_dog=7, dog=8, cymbal=9` (the known order difference). The space-monkey
actor does not use `zombie_cymbal_monkey`: its script is
`#using_animtree("generic_human")` and its `animname` is `monkey_zombie`, so its
tree is the 962-node `generic_human` on both realms. `zombie_cymbal_monkey` is
still the 2-node MP weapon tree whose whole content is `o_monkey_bomb`; it is the
cymbal-monkey bomb, not the Ascension actor. The `ai_zombie_monkey_jump_*` names
are in `generic_human` (e.g. `ai_zombie_monkey_jump_down_72/90/127/184/190/222/
240`, `ai_zombie_monkey_jump_up_222`), not in the 2-node tree.

Live server names for the six forced monkeys (`bo1_animcmd_store`, final cell):

| anim | count |
|---|---:|
| `ai_zombie_monkey_idle_01` | 34 |
| `ai_zombie_monkey_run_01` | 12 |
| `ai_zombie_monkey_run_02` | 5 |
| `ai_zombie_monkey_attack_01` | 98 |
| `ai_zombie_monkey_attack_02` | 111 |
| `ai_zombie_monkey_attack_03` | 94 |
| `ai_zombie_monkey_attack_04` | 55 |
| `ai_zombie_monkey_attack_05` | 46 |
| `ai_zombie_monkey_attack_06` | 52 |
| `ai_zombie_monkey_attack_07` | 60 |
| `ai_zombie_monkey_taunt_01` | 2 |
| `ai_zombie_monkey_taunt_02` | 14 |
| `ai_zombie_monkey_taunt_03` | 12 |
| `ai_zombie_monkey_taunt_04` | 15 |
| `ai_zombie_monkey_taunt_05` | 14 |
| `ai_zombie_monkey_groundpound_01` | 22 |
| `ai_zombie_monkey_groundpound_02` | 10 |
| `ai_zombie_monkey_groundpound_03` | 18 |
| `ai_zombie_monkey_groundpound_04` | 16 |

`bo1_actorsnap` sampled the six model `c_zom_monkey_01`, `species=2`, through
`script=move`, `script=combat` and `script=scripted` states with the matching
`run`/`attack`/`taunt`/`groundpound` leaves; 2157 monkey actor samples, 0
`bo1_animstall` lines. There is no monkey `trot` animation in the retail set
(`trot` is the Hellhound cycle); the monkey uses `run_01/02` and `sprint_01..04`.
`sprint` did not appear live because the `/god` players never damage a monkey
(`monkey_zombie_speed_watcher` only switches to sprint after damage).

**Death** was not exercised: all ten players are `/god` and never damage a
monkey, so no monkey died. The three death names
(`ai_zombie_monkey_death_01/02/03`) are present in the shared `generic_human`
ATR and the client resolves all monkey commands (`unresolved=0`); a later
damage-enabled cell is needed for a live death sample.

Client-side check (ten clients, final cell): `bo1_animcmd_drops` last values sum
to `unresolved=0`, `out_of_order=8` (re-sent window duplicates), `no_tree=0`,
`root=0`, `nonleaf=0`; no `anim name hash ... not in this tree` line and no
`bo1_animcmd_stall`; no monkey `Could not load xanim/model/rawfile` on the
server or any client. No client asserts (`client_asserts=0`).

## Distribution

- Spawn: 11 `monkey_zombie_spawner` entities; only `centrifuge_zone` (the start
  zone) was enabled, so all six took that spawner and the retail lander drop.
  `task8_monkeys_state` shows them scattered over roughly 80 units in the start
  room after landing, not stacked on one point.
- Target: in both `task8_zdist` samples all six monkey entity numbers
  (`e664/e668/e681/e666/e688/e672`) had `favoriteenemy` entity **7 = Player7**
  (the `task8_zdist` target suffix prints entity number + 1, so `>p8` is
  Player7's entity 7; the per-player count line `p7=6` matches). That is the
  retail monkey **pack** enemy. The 18-20 normal zombies in the same samples
  spread over Player1/Player2/Player3 (last samples `p1=2..4, p2=8..13,
  p3=0..6`, `p7=6` are the six monkeys). The pack-level target is retail
  `monkey_pack_update_enemy` / `monkey_pack_choose_enemy` behavior, not the
  per-zombie spread fallback; the forced cell does not change the task-54
  player spawn placement.

## RESULT / AUDIT

Harness RESULT (final cell):

```
RESULT;platform=windows;map=zombie_cosmodrome;verdict=PASS;headed=1;minutes=3;players=10;server_mode=stock;slots=10;lobby_sec=133;inworld_min=3;windows=10;max_players=10;deaths_engine=0;com_errors=0;crashes=0;asserts=0;assert_sites=none;god_on=10;god_off=0;client_god=10;client_asserts=0;client_crashes=0;getnum_max=10;zombies_max=24;zombie_total=18;round=1;rss_start_mb=523;rss_end_mb=525;rss_peak_mb=525;zombie_deadactors=0;kill_at_sec=0;shots=0;server_exit=0;error=;utc=2026-12-08T20:08:34Z;logdir=%TEMP%\opencode\t79\monkeys-20261208-200300\zombie_cosmodrome;runroot=build\run\soak-headed\zombie_cosmodrome\monkeys-20261208-200300;server_log=%TEMP%\opencode\t79\monkeys-20261208-200300\zombie_cosmodrome\home\main\console_mp.log
```

Audit (`tools\t79-anim-audit.ps1`, stock):

```
AUDIT;server=stock;map=zombie_cosmodrome;verdict=PASS;inworld_min=3;players=10;ping_min=25;ping_mean=31.2;ping_max=38;ping_999=0;ping_rows=50;interrupted=0;log_mb=4.2;log_mb_min=1.4;missing_server=653;missing_client=701;missing_both=651;missing_server_only=2;missing_client_only=50;animtree_server=962;animtree_client=962;animtree_match=1;dog_server_missing=8;dog_client_only=48;animstalls=0;stall_live=0;stall_dead=0;stall_anim=0;stall_max_held=0;comerr=0;asserts=0;crashes=0;windowloops=0;pathspread_script=0;windowfavflips=0;traversestalls=0;windowfav03flips=0;windowplayer_dz=-999;windowplayer_ok=0;windowyaw_snapped=0;boardtear_yaw_ok=0;traverse_inward=0;windowfavchanges_inbreach=0;breachlock_blocked=2;breachlock_released=25;pathfail=0;players_max=10;windowpass=CHECK;release_predicate=17;release_invalid=8;release_timeout=0;breachlock_timeouts=0;breachlock_mode=1;breachlock_acquires=25;windowfavchanges_raw=0;windowfavchanges_strict=0;blocked_script_goal=0;blocked_specific=2;blocked_unsafe=0;blocked_scripted=0;blocked_custom=0;blocked_negotiation=0;windowwatch_records=0
```

`windowpass=CHECK` is expected: cosmodrome has no window-test placement in this
cell (the audit's window columns are Shi No Numa/Verrückt-specific). The
anim/monkey columns are the relevant ones.

Server log size 4.2 MB / 3 min, 0 `Com_ERROR`, 0 asserts, 0 crashes, exit 0.
The same 7 round-start script runtime errors as Phase 2 appear
(`zombie_cosmodrome_lander.gsc:1132` and `_gameskill` `coop_healthscalar`); they
are pre-existing and not monkey-related. No monkey health or load error.

## Limitations

- Test-only force path: it bypasses `monkey_round_tracker` (power/perk waits)
  and calls the retail `monkey_round_start()` + one `monkey_pack_spawn()`; it
  does not run `monkey_round_spawning`'s full pack loop or the round-end/perk
  reward path. A normal run is untouched (`task8_force_monkeys` default 0).
- One pack (N<=9) at the single starting-zone spawner; the other ten spawners
  stay in disabled zones, so this is not a distribution test across Ascension.
- No live death animation in a `/god` cell (no damage source); the names are
  present and client-resolvable. No thundergun/perk-attack path was exercised
  (no perks bought).
- The map's 7 pre-existing round-start script runtime errors
  (`zombie_cosmodrome_lander.gsc:1132` "not an entity" and the `_gameskill`
  `coop_healthscalar` errors) also occur in the Phase 2 cell; they are not
  monkey-related and are not engine asserts/Com_ERROR.
- Stock Windows only; no dedicated/Linux cell and no other map.
