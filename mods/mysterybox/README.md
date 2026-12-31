# mysterybox - Mystery Box speed/despawn, all loaded guns and single-holder limits (NOT part of the original game)

One mod folder, kept apart from the base game. Every zombie map keeps its retail rules except the changes below:
the Mystery Box lid open/close and post-close re-open delay can be sped up, the final chosen gun is shown immediately
just after the lid opens (no randomizing weapon-cycle or float-up/rise animation), the gun despawn time is
configurable, all loaded base guns (and optionally their loaded Pack-a-Punch upgrades) can be awarded by the box, and
each map can limit chosen guns to one holder team-wide. One mod (`mods/mysterybox`, loaded once in `fs_mods`); there
is no second mod.

## Dvars

| dvar | default | effect |
|---|---|---|
| `mysteryboxspeed_mult` | 6 | reveal speed multiplier, 1 to 10. 1 = retail lid open/close timing (0.5 s) and 1.5 s post-close trigger wait (retail 3 s only when the mod is omitted). Read on the server when the box is used; the server pushes it to every client with `SetClientDvars` (kept for compatibility with older scripts). Divides the lid open/close (0.5/N) and the post-close trigger re-enable wait (1.5/N; 1.5 s at 1x, 0.25 s at 6x default, 0.15 s at 10x); the final weighted gun is always shown immediately after the lid opens. |
| `mysteryboxspeed_despawn` | 4 when `mysteryboxspeed_mult` > 1, otherwise 12 | seconds the gun stays in the box, 2 to 12. Independent of the multiplier: drives both the grab-window timeout and the sink-back animation. |
| `mysterybox_all_base_guns` | 1 (enabled) | Toggle A. 1 = every loaded base gun (except the exclusions below) is in the final Mystery Box drop pool; 0 = the retail box pool. |
| `mysterybox_upgraded_guns` | 0 (disabled) | Toggle B. 1 = loaded Pack-a-Punch upgraded versions can also be awarded directly by the box. Requires Toggle A. |
| `mysterybox_teddy_per_round` | 1 (enabled) | Max teddy bears per round. 1 = one per round; 0 = zero teddies (box never moves); -1 = retail unlimited; N > 1 = max N per round. Read on the server at each box roll. |

## Teddy bears per round

`mysterybox_teddy_per_round` caps how many teddy bears the Mystery Box can roll in one round. An absent or empty
dvar means `1` when the mod is loaded, so one teddy per round is the default. `0` suppresses every teddy (the box
always gives the normal weapon), any negative value (`-1`) skips the cap and keeps the retail probabilistic teddy
rules, and `N > 1` allows at most `N` teddies per round.

The cap is checked in `treasure_chest_weapon_spawn()` after the retail chance calculation and after Moon's
`_zombiemode_chest_joker_chance_mutator_func` (`check_for_free_locations`), so it composes with Moon's hacked-box
logic, fire sales and `no_fly_away`. Teddies are counted per `level.round_number`; the count only increments when a
teddy actually wins the roll. A suppressed teddy sets the chance to `-1` and falls through to the normal weapon.
Each allowed or suppressed teddy writes a `mysterybox: teddy allowed|suppressed round=... count=... cap=...` log line.

Reveal timing when the mod is loaded (retail vs `mysteryboxspeed_mult` = N):

| Part | Retail | With mod / multiplier N | Default (6x) |
|---|---|---:|---:|
| Lid open | 0.5 s | 0.5 / N s | 0.083 s |
| Final weapon reveal | after 3.9 s spawn cycle + 3.9 s client float-up/rise | immediately after the lid opens: final weighted gun spawned at its floating height, no randomizing cycle, no client float-up/rise | 0.083 s (after lid open) |
| Lid close | 0.5 s | 0.5 / N s | 0.083 s |
| Wait after lid close (re-enable trigger / F prompt) | 3 s | 1.5 / N s | 0.25 s |
| Gun despawn / grab-window timeout | 12 s | `mysteryboxspeed_despawn` s | 4 s |

At 1x with the mod loaded the lid open/close is 0.5 s, the post-close trigger delay is 1.5 s and the despawn 12 s,
while the mod still skips the retail 40/39-cycle randomizing/float-up and shows the final gun immediately after the
lid opens. At 1x the launchers omit the speed/despawn dvars (and when the box toggles also do not need the mod, omit
`mysterybox` from `fs_mods`), so the game uses full retail behavior including the 3 s post-close wait, the
randomizing animation and rise. At the default 6x the post-close wait is 0.25 s and at 10x it is 0.15 s.
Loading the mod directly with `+set fs_game mods/mysterybox` (or `fs_mods mysterybox`) uses the script defaults 6x
and 4 s unless the dvars are set. When a dedicated host runs at 1x but keeps Toggle A on (default) it still loads the
mod and passes `mysteryboxspeed_mult 1` and `mysteryboxspeed_despawn 12` so lid open/close timing and despawn stay
retail (the mod's post-close trigger wait is 1.5 s at 1x), while the mod's immediate reveal still applies.

## All loaded guns in the Mystery Box

At map start (after level initialisation, in `mysterybox_pool_init`) the mod probes the map's loaded registered
weapons with the existing `GetWeaponIndexFromName()` builtin (it does not register missing weapons at that point)
and classifies them using the map's `level.zombie_weapons` base/upgrade names.

- **Toggle A on (default):** every loaded base gun enters the final box pool, including wall buys and
  loaded-but-unregistered guns such as `ak47_zm`. Existing base entries keep their stock cost/hint/vox/weighting;
  a missing entry (for example `ak47_zm`) gets a small box entry and the default weighting. Stock special box
  weapons already included by the map (cymbal monkey, Gersh, dolls, quantum bomb, etc.) are unchanged.
- **Excluded always:** `m1911_zm` and `m1911_upgraded_zm` (initial pistol and its upgraded form), the debug
  `hand` gun, `minigun_zm` (Death Machine), left-hand models (`*lh*`), duplicate/alt-mode models
  `gl_m16_upgraded_zm` and `mk_aug_upgraded_zm`, and the Ballistic Knife bowie/sickle duplicate definitions
  (`knife_ballistic_bowie_zm`, `knife_ballistic_sickle_zm` and their upgrades). Canonical Ballistic Knife
  (`knife_ballistic_zm` / `knife_ballistic_upgraded_zm`) remains; giving it still maps to the bowie/sickle
  variant when the player carries that melee weapon.
- **Toggle A off:** the box pool is the retail pool (`include_weapon(..., in_box=true)` entries). No new base
  entries are enabled.
- **Toggle B on (A on):** loaded Pack-a-Punch upgrades of the canonical loaded base guns are added to the final
  pool and given with `GiveWeapon(weapon, 0, get_pack_a_punch_weapon_options(weapon))`. Aliases, left-hand
  models, `m1911_upgraded_zm` and other exclusions stay out. With B off (default) upgrades stay out even with A on.
- **Dependency:** if B is 1 while A is 0, the mod ignores B and logs
  `mysterybox: warning: cannot run upgraded drops while all-base toggle is off (mysterybox_upgraded_guns ignored)`.

Stock weighting, ownership (`has_weapon_or_upgrade`), limited-weapon, fire-sale/other-box and toggle filtering
are kept. An added upgrade entry shares its base gun's ownership check and single-holder count.

## Per-map single-holder variables

One server string dvar per map: `bo1_<mapname>_single_gun_holders`, comma-separated gun model names limited to
**one holder team-wide**:

| map variable | built-in default (variable absent) |
|---|---|
| `bo1_zombie_cod5_prototype_single_gun_holders` | `thundergun_zm,crossbow_explosive_zm,knife_ballistic_zm` |
| `bo1_zombie_cod5_asylum_single_gun_holders` | `freezegun_zm,crossbow_explosive_zm,knife_ballistic_zm` |
| `bo1_zombie_cod5_sumpf_single_gun_holders` | `tesla_gun_zm,crossbow_explosive_zm,knife_ballistic_zm` |
| `bo1_zombie_cod5_factory_single_gun_holders` | `tesla_gun_zm,crossbow_explosive_zm,knife_ballistic_zm` |
| `bo1_zombie_theater_single_gun_holders` | `thundergun_zm,crossbow_explosive_zm,knife_ballistic_zm` |
| `bo1_zombie_pentagon_single_gun_holders` | `freezegun_zm,crossbow_explosive_zm,knife_ballistic_zm` |
| `bo1_zombie_cosmodrome_single_gun_holders` | `thundergun_zm,crossbow_explosive_zm,knife_ballistic_zm,zombie_nesting_dolls` |
| `bo1_zombie_coast_single_gun_holders` | `humangun_zm,sniper_explosive_zm,crossbow_explosive_zm,knife_ballistic_zm,zombie_nesting_dolls` |
| `bo1_zombie_temple_single_gun_holders` | `crossbow_explosive_zm,knife_ballistic_zm,shrink_ray_zm` |
| `bo1_zombie_moon_single_gun_holders` | `knife_ballistic_zm,microwavegundw_zm` |

Rules:

- No numeric suffixes/counts: a listed gun name means limit 1; an unlisted gun has no holder limit.
- **Variable absent:** use the built-in default list above (stock map `add_limited_weapon` selections).
- **Variable present and empty:** disable all single-holder limits for that map. With `+set` write an empty
  string (`+set bo1_zombie_theater_single_gun_holders ""`, as systemd does).
- **Variable present with names:** only those guns are limited; removing an entry makes that gun unlimited.
  The mod writes `level.limited_weapons[base] = 1` for the parsed list. A listed upgrade name is normalized to
  its base gun.
- **Invalid tokens:** a token that is not a loaded/known gun model (for example `10`) is logged with a
  `mysterybox: warning: ... invalid token '<token>' ignored` line and ignored; it is not treated as a count.
- **Upgrades share the base cap:** an upgraded version counts as a holder of its base and is removed from the
  box pool together with the base when the base's cap of 1 is reached; a listed upgrade token is normalized to
  the base.
- `m1911_zm` stays out of the box regardless of these lists.

Example config line:

```
+set bo1_zombie_theater_single_gun_holders "thundergun_zm,crossbow_explosive_zm,knife_ballistic_zm"
```

## Engine builtin used for absent vs empty

`GetDvar()` returns `""` for both an absent dvar and a present empty one. The engine now registers a minimal
server script builtin **`DvarExists(<dvar name>)`** (`dvarexists`, implemented in
`src/game_mp/g_scr_main_mp.cpp` / `.h`) that checks the engine dvar registry through `Dvar_FindVar` and returns 1
when the dvar exists, 0 when absent. The mod uses it to distinguish "variable absent -> built-in stock default
list" from "variable present and empty -> limits disabled". No companion `_set=1` marker variables are used
anywhere. The rebuilt `BO1Zombies.exe` is required for `DvarExists`.

## Files

- `maps/_zombiemode_weapons.gsc` - patched copy of the retail file from the loaded `common_zombie_patch` fastfile
  (changed lines marked `MYSTERYBOX`). Contains the timing changes plus:
  - `mysterybox_pool_init` (after one frame, when `level.initializing` is 0), `mysterybox_build_loaded_lists`,
    `mysterybox_apply_box_pool`, `mysterybox_apply_single_holders`, `mysterybox_log_box_pool`;
  - `mysterybox_teddy_per_round` and the per-round teddy count in `treasure_chest_weapon_spawn` (the teddy cap);
  - `treasure_chest_ChooseWeightedRandomWeapon` limited-weapon filtering updated so a limited base removes its
    loaded upgrade too and counts other boxes/powerups/PAP machines offering the upgrade; ownership checks
    treat an upgrade box entry as its base;
  - `treasure_chest_give_weapon` gives upgraded drops with Pack-a-Punch weapon options.
  Exact locations: `treasure_chest_lid_open` / `treasure_chest_lid_close` open/close `0.5 / N`;
  `treasure_chest_weapon_spawn` calls `treasure_chest_ChooseWeightedRandomWeapon` once, waits for the lid to open
  and spawns the final model immediately (no spawn cycle/rise); `treasure_chest_think` re-enable wait is `1.5 / N`;
  `treasure_chest_timeout` and `timer_til_despawn` use `mysteryboxspeed_despawn()`.
- `clientscripts/_zombiemode_weapons.csc` - patched copy of the retail client script (changed lines marked
  `MYSTERYBOX`). `weapon_floats_up` no longer cycles random weapon models or rises them; it only cleans up client
  models and returns, so the server's final model is shown immediately to the buyer and every other client.
- `mysteryboxspeed_sync` logs `mysterybox: speed <N>x despawn <D>s` when values change and pushes both dvars to
  every player with `SetClientDvars` (including late joins).
- Startup logs (also in `games_mp.log`; server units pass `g_logSync 1` so they are flushed immediately):
  - `mysterybox: box config map=<map> all_base=<0|1> upgraded=<0|1> teddy_per_round=<cap>`
  - `mysterybox: teddy allowed|suppressed round=<r> count=<n> cap=<cap>` on each teddy roll that wins or is capped
  - `mysterybox: loaded base=<n> upgraded=<n> excluded=<names>`
  - `mysterybox: single-holder var=<name> source=default|set|empty list=<names>` (or `limits=disabled`)
  - `mysterybox: box pool base=<n> upgraded=<n>` plus one `mysterybox: pool base|upgraded <name>` line per
    final box entry.
  - warning lines for invalid tokens and the B-without-A case above.

## Loading

- `+set fs_game mods/mysterybox` or `+set fs_mods ...,mysterybox` (stacks with other mods). The launchers use
  `fs_mods`.
- **Dedicated host launchers** (`dist\Server Host DEDICATED LAN.hta`, `dist\Server Host DEDICATED INTERNET.hta`)
  have the number field and two checkboxes under **Zombies**:
  - **Teddy bears per round** (`mysterybox_teddy_per_round`, number field, default 1): 1 = one per round, 0 =
    zero teddies, -1 = retail unlimited, higher = that many per round.
  - **All loaded base guns in the Mystery Box** (`mysterybox_all_base_guns`, default 1; 0 returns the retail pool)
  - **Allow Pack-a-Punch upgraded guns in the Mystery Box** (`mysterybox_upgraded_guns`, default 0; requires A;
    turning A off forces B off with a warning in the launcher).
  They save/load as `mysteryboxteddyperround` / `mysteryboxallbase` / `mysteryboxupgraded` in
  `Documents\BO1ZombiesServer\launcher_server.json` and are always passed in the command preview as
  `+set mysterybox_teddy_per_round <N>`, `+set mysterybox_all_base_guns <0|1>` and
  `+set mysterybox_upgraded_guns <0|1>`. The launcher loads the single `mysterybox` mod when speed is above 1x,
  Toggle A/B needs it, or the teddy value is 0 or more; at 1x with the mod loaded it passes `mysteryboxspeed_mult 1`
  and `mysteryboxspeed_despawn 12` so lid open/close timing and despawn stay retail (the mod's post-close trigger
  wait is 1.5 s at 1x); at 1x with A off, B forced off and teddy -1 it omits the mod and speed dvars, keeping
  retail timing (including the 3 s post-close wait), pool and teddy rules.
- **Run game launcher** (`dist\Run game.hta`) keeps the speed/despawn sliders only. Above 1x it loads the mod
  (so the default A=on/B=off pool and `mysterybox_teddy_per_round` 1 apply); at 1x it omits the mod and speed dvars
  (retail timing/pool/teddy rules).
- **Join launchers** (`dist\Server Join via IP.hta`, `dist\Join server DEBUG.hta`) always append `mysterybox` to
  `fs_mods` for the client box script override and pass no box dvars (the pool and single-holder limits are
  server-side; the server sends speed/despawn with `SetClientDvars`).

## Not covered

- Wall-buy weapon show timing, fire-sale behavior, box models/animations other than lid open/close, teddy movement
  animation/destination logic and supply-drop timing are unchanged; the randomizing weapon-cycle and float-up/rise
  animations are intentionally removed and the teddy cap is unchanged.
- Box selection still runs on the server; clients are not required for the reveal timing (the server spawns the
  final model immediately after the lid opens), and the client script override only prevents client-side randomizing
  if an older server still sets the box random flag.
