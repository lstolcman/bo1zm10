# mods — what every mod in this repo does

This folder holds the game modifications this project ships. A mod is a folder
`mods\<name>\` that sits next to `BO1Zombies.exe` (`fs_basepath`): files in it
override the retail file with the same path, and the retail install
(`pluto_t5_full_game`) is never edited or copied. Some mods also need the
patched exe (see "The engine half" below).

Last updated: 2026-12-31 (`mysterybox` lid-speed/despawn + immediate final-gun reveal after lid open + all loaded guns + single-holder limits + teddy bears per round; Task 20/21
packaging plan, `mapkit` and all test mods are not shipped to players).

## How loading works

- **`fs_mods`** — `+set fs_mods kbcoop,task8shots,task10lobby`. Separators may
  be commas, spaces or semicolons (comma is suggested; the quoted space form
  is an optional fallback, and the whole `+set` clause must never be quoted);
  up to 16 names; `mods/` prefixes are optional. It is read at filesystem startup, so it must be on the process
  command line (it cannot come from a game `.cfg`). It is only honoured when
  `fs_basepath` is set and the game folder is `main`
  (`src/universal/com_files.cpp:2527-2535`). `mods\` is **never** read from
  `fs_cdpath` (the asset folder).
- **`fs_game mods/<name>`** — loads one mod and also moves the config/log/save
  folder into `mods\<name>`. Prefer `fs_mods` for normal play; `fs_game` is handy
  when developing one mod.
- **Later wins.** When two mods ship the same plain file, the one later in
  `fs_mods` wins.
- **`mods\_stack`** is added by the engine *above* the listed mods and is never
  named in `fs_mods` (the parser skips it). At parse time the engine writes
  `maps\_modstack_list.gsc` from the active list and calls
  `maps\<name>\_hooks::register()` for every mod that has a `_hooks.gsc`
  (`src/clientscript/cscr_parser.cpp:1240-1259`). That is how several mods can
  hook the same retail "fix for the day" script without shadowing each other.
- **Hook names** (`maps\_modstack.gsc`): `zombie_pentagon_ffotd::main_start` /
  `::main_end` (Five), `_zombiemode_ffotd::main_start` / `::main_end` (every
  other zombie map), and `mod_zones\<zone>::main`. A hook that waits does not
  hold back the next mod's hook.
- A mod without `_hooks.gsc` only adds files (an example is `task10lobby`, which
  ships an `.iwd` instead).
- **Startup proof in the log:** one `fs_mods: hooks of mods/<name>` line per
  mod that has a hooks file, then the mods' own lines (`task8_hook: main_start`,
  `late_join`, …).

### The engine half

These mods are only half a mod: the script folder alone does nothing useful
without the patched exe. This is why the release ships `BO1Zombies.exe`, not
just `mods\`:

| mod | engine part |
|---|---|
| `noperks` | clip-brush removal, `src/qcommon/cm_noperks.cpp`, dvar `noperks` (default 0) |
| `mysterybox` | `DvarExists` script builtin (`dvarexists`, `src/game_mp/g_scr_main_mp.cpp`) used to tell an absent dvar from a present empty one |
| `zinfo` | Tab overlay draw (`CG_SP_DrawTabInfo`, `src/cgame/cg_sp_hud.cpp`), gated on `bo1_mod_tabinfo` |
| `mapkit` | layout loader `src/qcommon/cm_mapkit.cpp` (dev tool, not shipped) |
| `task10lobby` | `bo1_lobbylist`, `bo1_lobbystart`, the larger `POOLSIZE_FONT`, in `src/win32/win_main.cpp` / `src/server_mp/sv_ccmds_mp.cpp` |
| all | 10-client arrays and `sv_maxclients`/`com_maxclients` handling |

## Release classes

- **default** — shipped and in `fs_mods`: loads on every launch.
- **optional** — shipped as a folder, but **not** in `fs_mods`: nothing reads it
  unless the player enables it.
- **dev** — source only, not shipped (`mapkit`).
- **test-only** — evidence/probe mods for a task; not shipped.

Default launch line:

```
+set bo1_zombies 1 +set sv_maxclients 10 +set com_maxclients 10
+set fs_mods kbcoop,task8shots,task10lobby
```

## At a glance

| mod | what it does | release |
|---|---|---|
| `kbcoop` | late join: join a running game, spectate, spawn at round end, same start money | default |
| `task8shots` | the 10-player script fixes (body model, spawn placement, zombie spawn notify, no-deadlock spawn wait) + evidence probes | default |
| `task10lobby` | LAN lobby helper on the retail front end (`task10_players` + the list hook) | default |
| `_stack` | not a mod: the shared hook chain every stacked mod registers into | always shipped |
| `hitmarker` | hit marker at the crosshair | optional |
| `zinfo` | Tab counter: zombies alive / left this round | optional |
| `horde` | next round when the current round's spawns are spent; live-zombie cap | optional |
| `zcap` | live zombie cap scaled by player count (24 at 1-4, +6 per extra player) | optional |
| `spawnrate` | faster spawns, shorter round pauses, optional rush | optional |
| `mysterybox` | faster Mystery Box lid open/close and post-close re-open (1-10x), immediate final-gun reveal after lid open (no randomizing/float-up/rise), configurable gun despawn (2-12 s), all loaded base/upgraded guns in the box, per-map single-holder limits and teddy bears per round | optional |
| `unlimitedpap` | Pack-a-Punch the same gun repeatedly | optional |
| `noperks` | no perk machines | optional |
| `nightmare` | all special enemies on Five and Kino | optional |
| `sandbox` | Five test playground (power, doors, perks, weapons) | optional |
| `mapkit` | custom map layouts from JSON (authoring tool) | dev — **not shipped** |
| `task4shots`…`task7shots` | spawn/visibility probes for Tasks 4-7 | test-only |
| `task11ded` | dedicated-server late-join evidence | test-only |
| `task12audit` | read-only retail-GSC risk logger | test-only |
| `task13scale` | scaling/bandwidth sampler and shot scheduler | test-only |

---

## Required mods (default)

### `kbcoop` — join a game in progress

- **Files:** `maps/kbcoop/_hooks.gsc`, `maps/kbcoop/_kbcoop.gsc` (2 files).
- **Hook:** `_zombiemode_ffotd::main_end` (every zombie map).
- **What it does:** a player who connects after round 1 has started is made a
  spectator (like a dead player) and respawns beside the team when the round
  ends. It wraps `level.spawnClient`, watches `start_of_round` / `end_of_round`
  and `level.spawnPlayer`, so no one is spawned at the map origin mid-round.
  `bo1_late_join_mode 1` instead spawns the joiner playing at once (Task 56).
- **Start money:** the retail `difficulty_init()` grants starting money only to
  players present at startup; a late joiner would otherwise stay at 0. `kbcoop`
  captures the value the game actually granted (`zombie_score_start_<N>p`, 3000
  at 5+ players) and gives it to a first spawn. A player with a session record
  gets that record back instead, never a second fresh grant. A normal death or
  round respawn does not run this path.

  | dvar | default | effect |
  |---|---|---|
  | `bo1_late_join_mode` | 0 | 0 = a mid-round joiner spectates and spawns at the next round end (Task 11b); 1 = the joiner is spawned **playing immediately** on the spawn point farthest from the team, so the current round can be played. Server dvar, `+set bo1_late_join_mode 1` on the `.exe` command line |
  | `bo1_late_join_initial_score` | unset/0/-1 | explicit late-join money override; unset uses the captured initial value |
  | `bo1_persist_new_points` | 3200 when set | first-ever points for a late joiner with no record; 0 = use the captured initial |
  | `bo1_persist_points` | unset/0 | Task 18 interface: 1 = restore from the disk store by identity. The disk store is Task 18; until it lands the record lives in `level` for the current game only |
  | `kbcoop_join_points_disable` | 0 | 1 disables the whole grant/restore path |
  | `bo1_reconnect_restore_profile` | 1 | Task 89: 1 restores the player's saved guns/ammo/Pack-a-Punch/perks/equipment on the reconnecting player's first real playing spawn (session-only in `level`, keyed like the points record; normal death/spectator clears the loadout, points keep the existing rules); 0 disables loadout capture/restore and uses the fresh-player initial points grant instead of the saved session record (`kbcoop_join_points_persist`/`kbcoop_join_points_disable` still apply) |

- **Reconnect loadout (Task 89):** while a player is playing and alive, `kbcoop` captures the held guns (including Pack-a-Punch names/options, clip/stock ammo and alternate-mode ammo), perks, lethal/tactical equipment counts and selected weapon/offhand classes every ~0.25 s under the player key. The next connection's first real playing spawn restores that profile after the stock spawn assignment; a late-join spectator spawn does not consume it. `kbcoop_loadout` logs `arm`, `capture`, `clear` (death/spectator/intermission), `restore` and `disabled`.
- **Log:** `kbcoop_join_mode t= n= mode= path=normal|spectator|immediate` on
  every connect, `kbcoop_join` for the immediate path
  (`immediate ... point= gap= tracker_guard=`, then
  `state ... ss=spectator|playing`, `playing ... h=`, `invuln_off`),
  `late_join`, `late_spawn`, `kbcoop_points init|apply|no_grant`
  (`source=initial|initial-cvar|restore`).
- **Immediate mode (Task 56):** the joiner uses the same
  `level.spawnPlayer` call as the round-end respawn, so it spawns with
  `h=100 ss=playing` and the captured start money. The spawn point is the
  `initial_spawn_points` struct farthest (2D) from every other player; when a
  body stands within 48 units of that struct origin the point is moved onto a
  grounded 40-unit ring direction farthest from the others. The point is carried
  by a temporary `script_model` in `spectator_respawn` for this spawn only (the
  map struct is restored afterwards). `task8shots` turns the retail 18-unit
  anti-body-stack kill off for more than 4 players; with 2-4 players `kbcoop`
  enables the engine invulnerability for 3 s after `spawned_player` and removes
  it, so the joiner cannot be downed by the tracker and normal play is not god
  mode. `kbcoop_join` logs `immediate ... point= gap= tracker_guard=`,
  `state ... ss=`, `playing ... h= o= score=` and `invuln_off ... held_ms=`.
- **Limits:** the session key is the display name until Task 18 adds a real
  identity; cross-session restore is Task 18.

### `task8shots` — the 10-player fixes

The name is historical (it started as the Task 8 soak probe). It carries the
script-side fixes that make 10 players work, and they must be on for play:

- **Files:** `maps/task8shots/_hooks.gsc`, `maps/task8shots/_shots.gsc`.
- **Hooks:** both `zombie_pentagon_ffotd` and `_zombiemode_ffotd`, `main_start`
  and `main_end` (so it runs before the retail function overrides are installed).
- **Body model for players 5+:** retail `_loadout::give_model()` switches on
  `GetEntityNumber()` with cases 0..3 only; entities 4+ get no model (invisible).
  The mod wraps the map's own `give_player_model_override` with `entity_num % 4`
  and sets `self.entity_num`, so players 5-10 get a retail character and arms.
  Maps without their own hook get a retail-copy table.
- **Spawn placement:** retail `coop_player_spawn_placement` indexes four
  `initial_spawn_points` structs 1:1 and sends extra players to the map origin.
  The mod installs a **balanced round-robin** through `level.Player_Spawn_func`:
  slot `i` gets struct `i mod nstruct`, so 4p=1/1/1/1, 5p=2/1/1/1, 8p=2/2/2/2,
  9p=3/2/2/2, 10p=3/3/2/2. Players sharing a struct are spread on a 32-unit
  horizontal ring (each grounded with `placeSpawnpoint`, falling back to the
  struct point and logging `task8_spawnwarn` if the offset is in solid) and face
  outward, so no two bodies start at distance 0. A single player keeps the exact
  struct point and yaw. The old name-keyed 1/3/3/3 layout and the "User 1 alone
  on struct 0" rule are gone; `task8_wraponly` is now the same wrap.
- **Zombie pressure:** retail `wait_network_frame()` waits for a
  `snapacknowledged` notify this port never raises, so exactly one zombie spawned
  per round. The mod raises it every 50 ms; round spawning then runs at the
  retail pace (19 zombies at 10p round 1).
- **No deadlock on a hung client:** instead of waiting forever on
  `all_players_connected`, `task8_spawn` waits at most
  `task8_connect_timeout_ms` (restarted on every new join), logs
  `task8_spawn_timeout ... missing= Player N`, lowers `bo1_roundminplayers` to the
  connected count and starts with the players who are there. `bo1_join_freeze_ms`
  adds the first-join window on an empty server; a group that reaches
  `bo1_roundminplayers` fully connected closes it early, even if more clients are
  still joining (issue #2).
- **Strict expected-player gate (`bo1_strict_wait 1`):** for a controlled group,
  `task8_spawn` waits with no window and no timeout until
  `getplayers().size >= bo1_roundminplayers` or the retail `all_players_connected`
  flag is set. It does not lower the party and does not raise the flag; it logs
  `task8_strict_wait arm/wait/close/force/timeout` (`t=`, `n=`, `expected=`,
  `force=`) every 5 s. Two admin escapes work from the dedicated console:
  `set bo1_roundminplayers <connected count>` (the loop re-reads the dvar every
  50 ms) or `set task8_strict_force 1`. `task8_strict_wait_ms > 0` bounds the gate
  and then falls back to the timeout path. Default `0` keeps the window above.
  The dvar is clamped to at least 1, so `set bo1_roundminplayers 1` is
  the lowest round-1 minimum; it does not turn this gate off.
  `bo1_lobbystart <map>` alone does not bypass the gate.
- **Anti-body-stack guard:** the retail
  `track_players_intersection_tracker` kill is neutralised for **more than 4
  players** (retail has four spawn points, and the round-end
  `spectator_respawn` puts several players on one `player_respawn_point`) and
  while infinite life is on. The engine's player push still separates the
  bodies. Four or fewer players keep the retail anti-stack behaviour.
- **No per-down cover-warning error:** `main_start()` sets
  `level.enable_cover_warning = false` (logged as
  `task8_cover_warning off t=...`). Retail `_gameskill::shouldShowCoverWarning()`
  calls `maps\_load_common::map_is_early_in_the_game()`, which reads
  `level.early_level[level.script]`; only a dev block sets that array, so
  outside `mapkit` it threw `cannot cast undefined to bool` at
  `_gameskill.gsc:2201` once per last stand. The dev flag skips the campaign
  cover warning only; the red last-stand overlay is unchanged.

| dvar | default | effect |
|---|---|---|
| `task8_final` | 0 | 1 starts the soak guard thread (test runs only) |
| `task8_invuln` | 0 | 1 = infinite life; only with `task8_final 1`. **Off for normal play** |
| `task8_invuln_off_ms` | 0 | >0 removes infinite life at that level time |
| `task8_connect_timeout_ms` | 30000 | max wait for more players before the round starts |
| `bo1_join_freeze_ms` | 20000 | first-join window on an empty server (`0` = old timer behaviour) |
| `bo1_strict_wait` | 0 | 1 = wait for at least `bo1_roundminplayers` (no window, no timeout) |
| `task8_strict_wait_ms` | 0 | >0 bounds the strict gate, then the timeout path starts the round |
| `task8_strict_force` | 0 | 1 on the dedicated console breaks the strict gate immediately |
| `task8_probe_ms` | 10000 | evidence probe interval (50 ms floor; unset/0 = 10 s) |
| `task8_nospawnfix`, `task8_nomodelfix` | 0 | 1 disables that fix (diagnosis only) |
| `bo1_roundminplayers` | set by the launcher | minimum players to start a round (clamped to 1..32) |

The anti-body-stack kill is off for a normal 5-10 player game independently of
`task8_invuln`; that dvar only adds the soak's 50 ms infinite-life guard.

- **Effects on a normal game:** log lines every 10 s (`task8_probe`,
  `task8_zombies`, `task8_hurt`), plus `task8_hook: main_start/main_end` and one
  `task8_spawn` + `task8_spawnchk` line per placement. The
  anti-body-stack kill is off when more than 4 players are connected. No god
  mode: the placement `EnableInvulnerability` is a spawn window and is removed
  at `start_of_round` in normal play. The Task 8 soak keeps it (its guard owns
  it).
- **Limits:** the probes are test instrumentation; expect verbose logs.

### `task10lobby` — the LAN lobby helper on the retail front end

- **Files:** `task10lobby.iwd` (a new IWD containing exactly
  `maps/frontend.gsc`) plus the readable source `maps/frontend.gsc`.
- **What it does:** the stock retail front-end script (interrogation room, chair
  cinematic, vision, `Start3DCinematic`) with one addition:
  `task10_lobby_watch` writes the connected player names to `task10_players` and
  opens the stock `menu_players` list when the host sets
  `task10_lobby_open 1`. `bo1_lobbylist` feeds that listbox from feeder 7,
  laid out as 10 rows and titled `LOBBY`.
  **The stock camera/vision setup must stay:** the main menu is a 3D UI drawn on
  the interrogation-room TV, so the earlier stripped "menu-only" script left the
  menu off-camera (dark room / chair) — see `docs/bug-quit-main-menu.md`.
- **Needs the exe:** `bo1_lobbylist` (repoint the listbox, 10 rows),
  `bo1_lobbystart <map>` (ROM `mapname` + `SV_MapRestart`, so clients are kept),
  and the larger `POOLSIZE_FONT`.
- **Limits:** this is a LAN list, not the retail Steam/Xbox Live party.

### `_stack` — the hook chain

Not a mod you load. The engine adds `mods\_stack` after the listed mods, writes
`maps\_modstack_list.gsc` from `fs_mods`, and every mod with a `_hooks.gsc`
registers its functions into `maps\_modstack`. `_stack` also carries the shared
modules `maps\_modenemies\*` used by `horde` and `nightmare`, and the per-map
`mod_zones` scripts. Ship it always; never put `_stack` in `fs_mods`.

---

## Gameplay extras (shipped, off by default)

### `hitmarker`

- `maps/hitmarker/_hooks.gsc` + `_hitmarker.gsc`, hook
  `_zombiemode_ffotd::main_end`.
- Wraps `level.overrideActorDamage`: white X for a body hit, orange for a
  headshot, red for the kill. Only the shooter sees it. Uses the retail
  `damage_feedback` material.
- `hitmarker 0/1` (default on when loaded).
- Works on every zombie map; stacks with any other `fs_mods` entry.

### `zinfo`

- `maps/zinfo/_hooks.gsc` + `_zinfo.gsc`, hook `_zombiemode_ffotd::main_end`.
- While Tab is held, two numbers appear at the left above the round number:
  **zombies alive** (`get_enemy_count()`) and **left this round**
  (`level.zombie_total` + alive). Sent with `SetClientDvars` twice a second.
- `zinfo 0/1` (default on when loaded). Needs the exe's `bo1_mod_tabinfo` draw
  path.

### `horde`

- `maps/horde/*`; hooks Five's own `zombie_pentagon_ffotd`, the shared
  `_zombiemode_ffotd` (all maps) and Shi No Numa's zone script.
- The next round starts as soon as the current round's spawn total is used up;
  zombies still alive carry over. Everything else is retail round logic (chalk,
  music, health/speed scaling, power-ups, thief round).
- `horde_max_zombies` (24, read every 0.5 s; clamped to `bo1_mod_maxactors`,
  default 84), `horde_hud 0/1`, `horde_start_round 0` (0 = round 1).
- Test aids in the script (off by default): `horde_tough`, `horde_open_doors`,
  `horde_power_on`, `horde_spawn_all`, `horde_perk_drop`, …; see the comments in
  `_horde.gsc`.
- Pairs with `zinfo` (`fs_mods horde,zinfo`); with `nightmare` it shares the
  `_stack` enemy modules.

### `zcap`

- `maps/zcap/_hooks.gsc` + `maps/zcap/_zcap.gsc`, hooks Five's
  `zombie_pentagon_ffotd::main_end` and the shared `_zombiemode_ffotd::main_end`
  (all maps); guarded with `level.zcap_started`, and the shared hook skips
  `zombie_pentagon`.
- Live zombie cap = `max(24, connected_players * 6)`: 24 at 1-4 players,
  30/36/42/48/54/60 at 5/6/7/8/9/10. Read every 0.5 s with `getplayers().size`
  and applied to `level.zombie_ai_limit` + `SetAILimit`. Above 24 the retail
  30 s stuck-zombie failsafe is turned off (mirrors `horde`).
- `zcap 0/1` (default 1 when loaded; `zcap 0` keeps retail 24). Needs
  `+set bo1_mod_maxactors 84` on the command line (the launchers' value);
  the scaled limit is clamped to `bo1_mod_maxactors - 8` (floored at 24),
  76 with 84, so 10 players (60) fits.
- **Do not stack with `horde`:** both write the live limit.

### `spawnrate`

- `maps/spawnrate/*`, hook `_zombiemode_ffotd::main_end`; all maps.
- Zombies spawn `spawnrate_mult` times faster and the round pauses shrink; a
  second filler spawner adds the spawns the retail loop's per-spawn overhead
  cannot reach.

  | dvar | default | effect |
  |---|---|---|
  | `spawnrate_mult` | 3 | spawn speed, 1 = retail, 0.05-50 |
  | `spawnrate_rush` | 1 | sprint from the spawn point to the barrier, then retail speed; 2 = log each |
  | `spawnrate_start_delay` | 0 | seconds from round start to first spawn; -1 = retail |
  | `spawnrate_round_gap` | 3 | seconds from last kill to next round; -1 = retail, 0 = none |
  | `spawnrate_max_zombies` | -1 | live cap; -1 = retail 24, clamped to `bo1_mod_maxactors` |

### `mysterybox`

- One optional mod for all maps: patched copies of the retail `maps/_zombiemode_weapons.gsc` and
  `clientscripts/_zombiemode_weapons.csc` (from `common_zombie_patch`; changed lines marked `MYSTERYBOX`), plus the
  `DvarExists` engine builtin (`dvarexists`, `src/game_mp/g_scr_main_mp.cpp/.h`). No hooks file: the plain files
  shadow the retail scripts. Rebuild/deploy `BO1Zombies.exe` with the mod.
- Speeds up the lid open/close and post-close trigger re-enable wait, and sets the gun despawn time. The final
  weighted-selected gun is shown immediately after the lid opens (no randomizing weapon-cycle, float-up or rise
  animation on the server or client); the trigger/F prompt returns `1.5 / N` after the lid closes (0.25 s at the
  default 6x, 1.5 s at 1x, 0.15 s at 10x; the retail 3 s wait applies only when the mod is omitted). At map start it adds every loaded base gun (up to
  `mysterybox_all_base_guns`) and optionally every loaded Pack-a-Punch upgrade (up to `mysterybox_upgraded_guns`) to
  the final box pool, excluding `m1911_zm`/`m1911_upgraded_zm`, `hand`, `minigun_zm`, `*lh*`, `gl_m16_upgraded_zm`,
  `mk_aug_upgraded_zm` and the Ballistic Knife bowie/sickle duplicates; `ak47_zm` is included. It also reads the
  per-map single-holder variable `bo1_<mapname>_single_gun_holders`.
- Teddy movement animation/destination logic, fire sale, wall-buy timing and stock weighting/ownership/limited-weapon
  filtering are preserved. The number of teddy bears per round is capped by `mysterybox_teddy_per_round`.

  | dvar | default | effect |
  |---|---|---|
  | `mysteryboxspeed_mult` | 6 | reveal speed, 1-10; 1 = retail lid open/close timing and mod post-close wait of 1.5 s. Divides lid open/close (0.5/N) and the post-close trigger re-enable wait (1.5/N); the chosen gun is shown immediately after the lid opens (no spawn cycle/float-up/rise) |
  | `mysteryboxspeed_despawn` | 4 when mult > 1, else 12 | seconds the gun stays in the box, 2-12; drives both the grab-window timeout and the sink-back `timer_til_despawn` |
  | `mysterybox_all_base_guns` | 1 | toggle A: 1 = all loaded base guns in the final box pool; 0 = retail box pool |
  | `mysterybox_upgraded_guns` | 0 | toggle B: 1 = loaded Pack-a-Punch upgrades can be awarded directly by the box; requires A. In game B=1 with A=0 logs `mysterybox: warning: cannot run upgraded drops while all-base toggle is off` and ignores B |
  | `mysterybox_teddy_per_round` | 1 | max teddy bears per round: 1 = one per round (default), 0 = zero teddies, -1 (any negative) = retail unlimited, N > 1 = max N per round; counted per `level.round_number` after Moon's free-location callback |
  | `bo1_<mapname>_single_gun_holders` | absent -> built-in stock default; present empty -> limits disabled | comma-separated gun model names capped at one holder team-wide (no counts); invalid tokens such as `10` are logged and ignored; upgrades share the base cap |

- Built-in default holder lists (used when the map variable is absent): prototype `thundergun_zm,crossbow_explosive_zm,knife_ballistic_zm`;
  asylum `freezegun_zm,crossbow_explosive_zm,knife_ballistic_zm`; sumpf and factory
  `tesla_gun_zm,crossbow_explosive_zm,knife_ballistic_zm`; theater `thundergun_zm,crossbow_explosive_zm,knife_ballistic_zm`;
  pentagon `freezegun_zm,crossbow_explosive_zm,knife_ballistic_zm`; cosmodrome
  `thundergun_zm,crossbow_explosive_zm,knife_ballistic_zm,zombie_nesting_dolls`; coast
  `humangun_zm,sniper_explosive_zm,crossbow_explosive_zm,knife_ballistic_zm,zombie_nesting_dolls`; temple
  `crossbow_explosive_zm,knife_ballistic_zm,shrink_ray_zm`; moon `knife_ballistic_zm,microwavegundw_zm`. Present and
  empty (`+set bo1_..._single_gun_holders ""`) disables all single-holder limits for that map.
- The server pushes speed/despawn to every client with `SetClientDvars` (one `mysterybox: speed Nx despawn Ds` log
  line when they change); the client box script no longer cycles random models or reads timing dvars, so a join
  launcher can always load the mod and an unmodded client still sees the immediate final server model. Startup logs (`games_mp.log`) show
  `mysterybox: box config ...`, `loaded ...`, `single-holder ...` and `box pool ...` lines.
- Launchers: `Run game.hta` and the two dedicated host launchers have integer sliders (speed 1-10x default 6x,
  despawn 2-12 s default 4 s). The two dedicated host launchers also have the teddy number field
  (`mysteryboxteddyperround`, default 1 = one per round, 0 = none, -1 = retail, N = max N) and the A/B checkboxes
  (`mysteryboxallbase` default true, `mysteryboxupgraded` default false; turning A off forces B off with a warning)
  and always pass `mysterybox_teddy_per_round`, `mysterybox_all_base_guns` / `mysterybox_upgraded_guns`. The single
  `mysterybox` mod loads when speed > 1, A/B needs it, or teddy is 0 or more; at 1x with the mod loaded it passes
  `mysteryboxspeed_mult 1` and `mysteryboxspeed_despawn 12` to keep lid open/close timing and despawn retail (the mod's post-close trigger wait is 1.5 s at 1x); at 1x with A off (B forced off)
  and teddy -1 it omits the mod and speed dvars (retail timing including the 3 s post-close wait). `Server Join via IP.hta` and `Join server DEBUG.hta` always load
  `mysterybox` for the client box script and pass no dvars. Details in `mods/mysterybox/README.md`.

### `unlimitedpap`

- `maps/unlimitedpap/*`, hook `_zombiemode_ffotd::main_end`; all maps.
- Pack-a-Punch accepts an already-upgraded weapon; each further pack doubles the
  price and the damage (5000 / 10000 / 20000 …; damage x1 / x2 / x4 …), capped at
  the 17th pack and 22nd damage step. No dvars.
- The machine loop is a patched copy of the retail perk script, marked
  `UNLIMITEDPAP` on every changed line; no new weapon assets.

### `noperks`

- `maps/noperks/*`, hook `_zombiemode_ffotd::main_end`; all maps.
- `noperks 1` (default 0) removes every perk machine at map load: buy triggers,
  machine models, Quick Revive's clip entity, Mule Kick, and the machines' baked
  clip brushes. Pack-a-Punch and the box stay; the free-perk power-up never
  drops.
- The clip removal is in the exe (`src/qcommon/cm_noperks.cpp`);
  `noperks_clip` reports the count.

### `nightmare`

- `maps/nightmare/*`; Five's own hook, the shared `_zombiemode_ffotd`, and the
  zone hooks for temple, coast, moon, pentagon and cosmodrome.
- `nightmare_level 0/1/2`: 0 off, 1 Nightmare (one of each special), 2 Hell
  (several at once). Adds the retail George Romero (director), astronaut
  (grab/teleport), napalm and shrieker zombies, from the first round
  (`nightmare_start_round 1`) and on respawn timers after each death.
- Per-type counts: `nightmare_george_max`, `nightmare_astro_max`,
  `horde_enemy_napalm_max`, `horde_enemy_sonic_max`; a value already set on the
  command line wins.
- Uses the unmodified retail AI scripts loaded from the other maps' fastfiles,
  through the shared `_stack` modules.

### `sandbox`

- `maps/sandbox/*`; Five only (its own `zombie_pentagon_ffotd` hook).
- Turns Five into a playground: power on, every door and debris open, DEFCON 5
  (portals lead to Pack-a-Punch), points, and use-pads in the conference room
  that give every perk, power-up and weapon and control the rounds.
- `sandbox_points`, `sandbox_round 8`, `sandbox_selftest 0` (test switch).
- Everything calls retail functions; where it mirrors a developer tool it
  follows the compiled-out `_zombiemode_devgui.gsc`.

---

## Map authoring (dev, not shipped)

### `mapkit`

- Not a map/DLC feature: every retail map and DLC zone comes from
  `pluto_t5_full_game\zone\Common` + `zone\English` and works without any mod.
- `mapkit` builds **custom layouts** on Five's assets from a JSON file:
  `+set fs_game mods/mapkit +set bo1_mod_mapkit <layout>`, layouts in
  `mods/mapkit/layouts/<name>.json`. `"empty":true` strips the retail world,
  collision, entities and pathnodes so the layout supplies floors, spawns,
  windows and zombie spawners. Engine side: `src/qcommon/cm_mapkit.cpp`.
- Not loaded unless `bo1_mod_mapkit` is set. **Excluded from the gamer release**
  (authoring tool; keep it in the source repo).

---

## Test-only evidence mods (not shipped)

These exist so a task's run can be measured from the log. They are inert unless
the task's launcher/dvars arm them.

| mod | what it measures |
|---|---|
| `task4shots` | 2-player run: every player's origin, angles, health, alive flag at fixed level times, to aim the visible client |
| `task5shots` | same for the 4-player run |
| `task6shots` | 6-player run + the spawn-conflict override used before `task8shots` existed |
| `task7shots` | 10-player run + the same spawn override (name-keyed 1/3/3/3 layout) |
| `task11ded` | dedicated server: round cleaner/probe for the late-join evidence |
| `task12audit` | read-only: logs the retail values the Task 12 risk audit cites (`expected`, spawn structs, start money, zombie budget) |
| `task13scale` | round sampler, zombie-cap drain, snapshot/bandwidth counters, scheduled screenshots (`task13_*` dvars) |

`t10iwdtest` and `t10probe` are **not in this folder**: they exist only under
`build\Release\mods` from the Task 10 experiments and must never be copied into a
release.

---

## Adding a mod

1. `mods/<name>/maps/<name>/_hooks.gsc` with
   `register() { maps\_modstack::add( "<hook>::main_start", maps\<name>\_<name>::main_start ); }`
   (and `main_end` if needed).
2. `mods/<name>/maps/<name>/_<name>.gsc` with the implementation.
3. Add `<name>` to `fs_mods`; it is loaded in list order. A mod without hooks
   just adds files.
4. Check the log for `fs_mods: hooks of mods/<name>` and your own lines.
5. Add a row to this file (class, map scope, dvars, limits).
