# Player models beyond 4 players (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records what can be added later for player body/viewmodel variety. It is
> **not** a task, not a bug, and not part of any task set. When running the project
> task list (`PLAN.md`, `PROGRESS.md`, `handoff.md`), skip `todos/`. Do not change
> `_loadout::give_model`, `task8_give_model`, `bo1_mod_zones`, the runner configs or
> the zone layout because of this file.
>
> Option A (reuse the four stock characters for entities 4+) is the separate fix being
> implemented in the task 8 mod. This file only records the options for *more* models
> and unique characters after that fix.
>
> Promote an item from here into a real task only after an explicit user decision.

Date: 2026-11-26

## Why this exists

The retail `maps\_loadout::give_model()` switches on `GetEntityNumber()` with cases
0..3 only (`zdump_patch\maps\_loadout.gsc:846-949`). With 6/8/10 players, entities 4+
fall through and get **no body model** (invisible). The task 8 mod already replaces
that override and reuses the four stock characters by `entity_num % 4`, which makes
players 5+ visible but duplicates the first four characters.

This file answers the follow-up: **what other player models exist, and how could they
be used for players 5+ without breaking the click-and-play runner?**

Short answer:

- The four stock heroes are `c_usa_dempsey_body`, `c_rus_nikolai_body`,
  `c_jap_takeo_body`, `c_ger_richtofen_body`, with the arms
  `viewmodel_usa_pow_arms`, `viewmodel_rus_prisoner_arms`,
  `viewmodel_vtn_nva_standard_arms`, `viewmodel_usa_hazmat_arms`.
- There are 20+ additional zombie/cast player bodies (Five, DLC2, DLC5, Call of the
  Dead, Dead Ops Arcade, honor guard, Moon pressure suit).
- There are **40 MP/CAC player bodies + 40 heads + 40 arms** in
  `zone\Common\ui_viewer_mp.ff`, across 8 factions and 5 outfits.
- The 40 MP models are the easiest source of unique characters, but they are in a
  27 MB UI zone that the direct `devmap` harness does not load. Two deployment
  options are described below: B (use the stock `ui_viewer_mp.ff`) and C (build a
  small custom `zm_playermodels.ff`).

## Where player models live

A player is an ordinary XModel plus a script that calls `SetModel`/`Attach`. The
first-person arms are a separate XModel set with `SetViewModel`.

Chain:

1. Map script (`zombie_<map>.gsc`) sets
   `level.zombiemode_give_player_model_override = ::give_player_model_override`.
2. `maps\_zombiemode_load.gsc:917-929` calls that override, otherwise
   `maps\_loadout::give_model()`.
3. The character script (`character\c_*_zt::main()`) calls
   `self SetModel(...)` and `self Attach(head, "", true)`.
4. `maps\_zombiemode_load.gsc:987-1059` calls `player_set_viewmodel()`; the map can
   override it with `level.zombiemode_player_set_viewmodel_override`.
5. The XModel assets come from the loaded `.ff` zones; the script name and the
   XModel name are not always identical (for example
   `character\c_usa_dempsey_zt::main()` sets `c_usa_dempsey_body`).

Asset locations:

| Asset | Zone |
|---|---|
| `viewmodel_usa_pow_arms` | `common_zombie.ff` (loaded on every zombie level) |
| other stock arms | each `zombie_<map>.ff` |
| stock cast bodies/heads | each `zombie_<map>.ff` |
| 40 MP/CAC bodies, heads, arms | `ui_viewer_mp.ff` |
| campaign-only arms/fullbodies | campaign map zones |

## The four stock zombie characters

These are the models the retail maps use for slots 0–3. They are already loaded in
Nacht/Kino/Asylum/Factory/Sumpf/Temple.

| Slot | Character | Body (`SetModel`) | Head (`Attach`) | First-person arms (`SetViewModel`) |
|---|---|---|---|---|
| 0 | Dempsey | `c_usa_dempsey_body` | `c_usa_dempsey_head` | `viewmodel_usa_pow_arms` |
| 1 | Nikolai | `c_rus_nikolai_body` | `c_rus_nikolai_head` | `viewmodel_rus_prisoner_arms` |
| 2 | Takeo | `c_jap_takeo_body` | `c_jap_takeo_head` | `viewmodel_vtn_nva_standard_arms` |
| 3 | Richtofen | `c_ger_richtofen_body` | `c_ger_richtofen_head` (or `c_ger_richtofen_offcap`) | `viewmodel_usa_hazmat_arms` |

`viewmodel_usa_pow_arms` lives in `common_zombie.ff`; the other three are in every
base map zone. The body/head pairing is set by the character script; if the body is
set directly, attach the head too.

## More zombie/cast player models

These are player-capable bodies already shipped in the zombie zones. Fullbody models
(`_fb`) include the head; `_body` models usually need the matching head attached.

| Map / mode | Body models | Head | Arms |
|---|---|---|---|
| **Five** (Pentagon) | `c_usa_pent_jfk_fb_zt`, `c_usa_pent_mcnamara_fb_zt`, `c_usa_pent_nixon_fb_zt`, `c_cub_pent_castro_fb_zt` | included | `viewmodel_usa_pow_arms` for all four |
| **Cosmodrome** (DLC2) | `c_usa_dempsey_dlc2_body`, `c_rus_nikolai_dlc2_body`, `c_jap_takeo_dlc2_body`, `c_ger_richtofen_dlc2_body` | included | stock four arms |
| **Moon** (DLC5) | `c_usa_dempsey_dlc5_body`, `c_rus_nikolai_dlc5_body`, `c_jap_takeo_dlc5_body`, `c_ger_richtofen_dlc5_body` | `c_*_dlc5_head` (separate) | stock four arms |
| **Moon pressure suit** | `c_zom_moon_pressure_suit_body_player` | `c_zom_moon_pressure_suit_helm` | `viewmodel_zom_pressure_suit_arms` |
| **Call of the Dead** | `c_zom_sarah_michelle_gellar_fb_player`, `c_zom_robert_englund_fb_player`, `c_zom_danny_trejo_fb_player`, `c_zom_michael_rooker_fb_player` | included | `viewmodel_zom_gellar_arms`, `viewmodel_zom_englund_arms`, `viewmodel_zom_trejo_arms`, `viewmodel_zom_rooker_arms` |
| **Dead Ops Arcade** | `c_usa_blackops_body3_fb_zt`, `c_zom_blue_guy_fb_zt`, `c_zom_red_guy_fb_zt`, `c_zom_yellow_guy_fb_zt` | included | none (third person) |
| **Base-map extra** (Nacht/Asylum/Factory/Sumpf/Kino/Temple) | `c_ger_honorguard_body1`, `c_ger_honorguard_body2` | `c_ger_zombie_head1..4` | any stock arms |

Slot mapping for the zombie casts, from the map scripts:

- Five: 0 JFK, 1 McNamara, 2 Nixon, 3 Castro.
- Cosmodrome: 0 Dempsey, 1 Nikolai, 2 Takeo, 3 Richtofen (`dlc2` bodies).
- Moon: 0 Dempsey, 1 Nikolai, 2 Takeo, 3 Richtofen (`dlc5` bodies + heads).
  The Moon override also has a connect-order counter and assigns the last expected
  player to slot 3.
- Call of the Dead: 0 Gellar, 1 Englund, 2 Trejo, 3 Rooker.
- Nacht/Kino/Asylum/Factory/Sumpf/Temple: Dempsey/Nikolai/Takeo/Richtofen.
- Dead Ops Arcade: the DOA cast via the `zombietron` branch.

The honor-guard pair is already in the base-map zones and is a cheap way to get two
extra distinct bodies on Nacht without loading anything new. It is a German honor
guard uniform, not a hero character; `character\c_ger_honorguard_zt::main()` sets the
body, a random head and the damage models.

The zombie NPC bodies (`c_zom_cosmo_*`, `c_zom_moon_tech_*`, `c_viet_zombie_*`,
`c_zom_pent_*`, `c_zom_soldier`/`barechest`/`scuba`, `c_zom_quad_body`, etc.) also
exist in the zones, but they are zombies, not player characters. Using them as
players will look like a zombie and may lack the player damage/gib models.

## The 40 MP/CAC player models

`zone\Common\ui_viewer_mp.ff` contains the multiplayer create-a-class character set:

- 40 body models
- 40 head models (5 per faction)
- 40 arms models
- 2 vehicle xmodels (`t5_veh_rcbomb_allies`, `t5_veh_rcbomb_axis`)

It is 8 factions × 5 outfits:

`<outfit>` = `armor`, `camo`, `flak`, `standard`, `utility`

| Faction | Body model | Head model | Arms model |
|---|---|---|---|
| US SOG | `c_usa_sog_mp_body_<outfit>` | `c_usa_sog_mp_head_1..5` | `viewmodel_usa_sog_<outfit>_arms` |
| US CIA | `c_usa_cia_mp_body_<outfit>` | `c_usa_cia_mp_head_1..5` | `viewmodel_usa_cia_<outfit>_arms` |
| US CIA winter | `c_usa_ciawin_mp_body_<outfit>` | `c_usa_ciawin_mp_head_1..5` | `viewmodel_usa_ciawin_<outfit>_arms` |
| Russian Spetsnaz | `c_rus_spet_mp_body_<outfit>` | `c_rus_spet_mp_head_1..5` | `viewmodel_rus_spet_<outfit>_arms` |
| Russian Spetsnaz winter | `c_rus_spetwin_mp_body_<outfit>` | `c_rus_spetwin_mp_head_1..5` | `viewmodel_rus_spetwin_<outfit>_arms` |
| NVA | `c_vtn_nva_mp_body_<outfit>` | `c_vtn_nva_mp_head_1..5` | `viewmodel_vtn_nva_<outfit>_arms` |
| Cuban rebels | `c_cub_rebels_mp_body_<outfit>` | `c_cub_rebels_mp_head_1..5` | `viewmodel_cub_rebels_<outfit>_arms` |
| Cuban tropas | `c_cub_tropas_mp_body_<outfit>` | `c_cub_tropas_mp_head_1..5` | `viewmodel_cub_tropas_<outfit>_arms` |

The game's own CAC scripts inside `ui_viewer_mp.ff` show the exact usage:

```gsc
self SetModel( bodyModel );
self SetViewModel( armsModel );
self Attach( headModel, "", true );
```

`mpbody\*.gsc` maps faction/outfit to body and viewmodel; `mphead\*.gsc` maps the
outfit to a default head:

| Outfit key | CAC asset name | Default head |
|---|---|---|
| `armor` | `ordnance_disposal_mp` | `head_1` |
| `camo` | `camo_mp` | `head_2` |
| `flak` | `hardened_mp` | `head_3` |
| `standard` | `standard_mp` | `head_4` |
| `utility` | `utility_mp` | `head_5` |

Any head 1–5 can be attached; use a head from the same faction. The MP bodies are
body+head pairs, not fullbody models.

`viewmodel_vtn_nva_standard_arms` (Takeo's arms) is literally the CAC NVA standard
arms. `viewmodel_usa_pow_arms` and `viewmodel_rus_prisoner_arms` are campaign POW
arms, and `viewmodel_usa_hazmat_arms` is a separate hazmat model — they are not part
of the 40 CAC arms.

Campaign-only arms also exist in the campaign zones, for example
`viewmodel_usa_marine_arms`, `viewmodel_usa_cia_camo_arms`,
`viewmodel_usa_jungmar_arms`, `viewmodel_usa_blackops_urban_arms`,
`viewmodel_rus_reznov_winter_arms`, `viewmodel_usa_ubase_arms`. They are not loaded
in zombies unless a campaign zone is loaded or a custom zone includes them.

## What Nacht actually has loaded

`zombie_cod5_prototype.ff` contains:

- the four base cast bodies + heads
- `c_ger_honorguard_body1/2` + `c_ger_zombie_head1..4`
- `viewmodel_rus_prisoner_arms`, `viewmodel_vtn_nva_standard_arms`,
  `viewmodel_usa_hazmat_arms`
- `viewmodel_usa_pow_arms` from `common_zombie.ff`
- **not** the marine, DLC2, DLC5, Five, COTD, DOA or MP models

The Nacht map script installs the Kino cast
(`zombie_cod5_prototype.gsc:89-111`). The current task 8 default branch uses
`c_usa_marine_michael_carter_player_zm`, which is **not in any zombie zone** (it is a
campaign model). That branch must use the map's actual cast instead. Option A is the
separate fix for that.

`level.campaign` is `"american"` on zombie maps (`_loadout.gsc:564-579`), so the
`level.campaign == "none"` early return in the current replacement is not triggered
on zombies. It is still worth checking the `task8_model` dvar on the first run.

## Option A — stock models only (being implemented separately)

Use `e = entity_num % 4` and the map's actual cast:

- Nacht/Kino/Asylum/Factory/Sumpf/Temple → Dempsey/Nikolai/Takeo/Richtofen
- Five → JFK/McNamara/Nixon/Castro
- Cosmodrome → DLC2 cast
- Moon → DLC5 cast
- Coast → COTD cast
- DOA → DOA cast

Set both body and arms for every entity, including 4+. Players 5+ are visible but
duplicate the first four characters. The two honor-guard bodies can be added for
players 5–6 on base maps if two more distinct looks are wanted without loading a new
zone.

This is the smallest change and needs no extra assets. It is **not** what this file
is about; it is recorded here only as the baseline.

## Option B — use the stock `ui_viewer_mp.ff`

The 40 MP/CAC models are already in the stock game install:

```
C:\dev\projects\github\pluto_t5_full_game\zone\Common\ui_viewer_mp.ff
```

The runner sets:

```
set bo1_mod_zones ui_viewer_mp
```

`bo1_mod_zones` loads it as an extra level zone after the map
(`src/qcommon/common.cpp:3117-3154`), with `allocFlags 0x4000` and `freeFlags 0`
(`common.cpp:3149-3151`). The zone is freed with the level. The same dvar raises the
`_MOD` asset pool capacities (`src/database/db_registry.cpp:3782-3812`) and adds the
256 MB physical-memory allowance (`src/universal/physicalmemory.cpp`).

Pros:

- no new files; every player already has the stock zone
- all 40 bodies, 40 arms and 200 head combinations are available
- no linker work, no custom zone to validate

Cons:

- 27.6 MB zone, 122 xmodels, 190 materials, 609 images
- it is normally a UI zone; the direct `devmap` harness does not load it, so the
  extra-zone line is required for the harness
- pool pressure is real; check for `Exceeded limit of ... assets`
- `bo1_mod_zones` is only read when `fs_mods` or `fs_game` is active

## Option C — build a small `zm_playermodels.ff`

Build a custom zone containing only the models actually used (for example six MP
characters) and load it with `bo1_mod_zones zm_playermodels`.

The file goes in a `zone\Common` folder, **not** next to the IWDs:

```
C:\dev\projects\github\bo1zm10\build\Release\zone\Common\zm_playermodels.ff
```

or, for a shared install:

```
C:\dev\projects\github\pluto_t5_full_game\zone\Common\zm_playermodels.ff
```

The engine resolves a zone as (`src/database/db_registry.cpp:3152-3227`):

1. `<exe folder>\zone\Common\<name>.ff`
2. `<fs_cdpath>\zone\Common\<name>.ff` — the stock game install
3. `<exe folder>\zone\<language>\<name>.ff`
4. `<fs_cdpath>\zone\<language>\<name>.ff`

`Sys_DefaultInstallPath()` is the **exe folder** (`src/win32/win_common.cpp:31-56`).
The exe folder is `build\Release` for `Play.bat`/`headed.ps1`, or
`build\run\<tag>` for `headless.ps1 -RunDir`. `headless.ps1` junctions
`zone\` from `build\Release` into the run folder when `build\Release\zone` exists
(`tools\headless.ps1:156-171`), so one copy of the custom zone is shared by every
client run folder.

Do **not** put the fastfile in `main\` next to the `.iwd` files. IWDs are the
loose-file/rawfile search path; fastfiles are loaded from `zone\Common` (or
`zone\<language>`). Do **not** put it in `mods\<mod>\` for `bo1_mod_zones`; that
path is only used for the special `mod.ff` (`DB_ModXFileHandle` checks
`zoneName == "mod"`).

Build with OAT Linker, loading the stock zone so the linker can resolve the assets:

```
Linker.exe ^
  --load "C:\dev\projects\github\pluto_t5_full_game\zone\Common\ui_viewer_mp.ff" ^
  --load "C:\dev\projects\github\pluto_t5_full_game\zone\Common\common_zombie.ff" ^
  --output-folder "C:\dev\projects\github\bo1zm10\build\Release\zone\Common" ^
  "tools\zones\zm_playermodels.zone"
```

The `.zone` source lists the chosen xmodels and their outfit/head/arms dependencies,
for example:

```
>game,T5
xmodel,c_usa_sog_mp_body_standard
xmodel,c_usa_sog_mp_head_4
xmodel,viewmodel_usa_sog_standard_arms
xmodel,c_usa_cia_mp_body_standard
xmodel,c_usa_cia_mp_head_4
xmodel,viewmodel_usa_cia_standard_arms
...
```

The output is `zm_playermodels.ff`. The runner sets:

```
set bo1_mod_zones zm_playermodels
```

Pros:

- only the chosen models and textures; much smaller than 27 MB
- lower pool/memory pressure
- no stock-install changes
- the file travels with the build; players do not run the linker

Cons:

- one-time linker work and dependency validation
- the file must be included in the build/release package
- if a player copies only the exe, the zone is missing; the release should include
  the whole build folder

## Option B vs Option C

| | **Option B — `ui_viewer_mp.ff`** | **Option C — `zm_playermodels.ff`** |
|---|---|---|
| New files | none | one `.ff` (a few MB) |
| Location | stock `zone\Common\ui_viewer_mp.ff` | `build\Release\zone\Common\zm_playermodels.ff` |
| Who has it | every player (ships with the game) | every player with the build folder |
| Runner setting | `set bo1_mod_zones ui_viewer_mp` | `set bo1_mod_zones zm_playermodels` |
| Models | all 40 CAC bodies/arms | only the chosen models |
| Memory | 27.6 MB, 609 images | small |
| Build step | none | one-time OAT Linker build |
| Risk | pool pressure; UI zone | linker/dependency mistakes; missing file |
| Player experience | just run the runner | just run the runner; file is in the build |
| Requires `fs_mods`/`fs_game` | yes | yes |

The GSC model-assignment code is identical for both. Only the zone name in
`bo1_mod_zones` changes.

## Suggested GSC shape for players 5+

If this is ever implemented, keep the map's stock cast for slots 0–3 and use the MP
models for slots 4+:

```gsc
// e = entity_num
if ( entity_num < 4 )
{
    // map's own cast (Kino, Five, DLC2, DLC5, COTD, DOA, ...)
    return;
}

idx = (entity_num - 4) % 6;

body = level.task8_mp_body[idx];
head = level.task8_mp_head[idx];
arms = level.task8_mp_arms[idx];

self SetModel( body );
self Attach( head, "", true );
self SetViewModel( arms );
self.voice = "american";
self.skeleton = "base";
```

Example 10-player mapping:

| Player | Body | Head | Arms |
|---|---|---|---|
| 5 | `c_usa_sog_mp_body_standard` | `c_usa_sog_mp_head_4` | `viewmodel_usa_sog_standard_arms` |
| 6 | `c_usa_cia_mp_body_standard` | `c_usa_cia_mp_head_4` | `viewmodel_usa_cia_standard_arms` |
| 7 | `c_usa_ciawin_mp_body_standard` | `c_usa_ciawin_mp_head_4` | `viewmodel_usa_ciawin_standard_arms` |
| 8 | `c_rus_spet_mp_body_standard` | `c_rus_spet_mp_head_4` | `viewmodel_rus_spet_standard_arms` |
| 9 | `c_rus_spetwin_mp_body_standard` | `c_rus_spetwin_mp_head_4` | `viewmodel_rus_spetwin_standard_arms` |
| 10 | `c_vtn_nva_mp_body_standard` | `c_vtn_nva_mp_head_4` | `viewmodel_vtn_nva_standard_arms` |

For 8 players stop at player 8; for 6, stop at player 6. Use `camo`/`flak`/`armor`/
`utility` bodies or heads 1–5 for more variety. Do not attach a head to a fullbody
model (Five/COTD/DOA/DLC2); only the MP body+head set needs it.

`PreCacheModel` for the chosen bodies/heads/arms should run during level init (the
`level.zombiemode_precache_player_model_override` hook, before any waits), or rely
on the `bo1_mod_zones` lazy linking (`bo1_mod_lazymodels 1`). Precache is safer for
pure clients because each process resolves the model locally.

## Runner / click-and-play notes

- `bo1_mod_zones` is only read when `FS_ModsActive()` is true, i.e. `fs_mods` or
  `fs_game` is set (`src/qcommon/common.cpp:3134-3135`). The task 8 runner already
  uses `fs_mods kbcoop,task8shots`; a plain `Play.bat` without mods will ignore the
  dvar.
- Add the dvar to the **host and every client**. The host reads it from the map
  config before `devmap`; the clients can read it from their key/config file.
- `bo1_mod_zones` accepts at most 6 space-separated names. Append the model zone to
  any existing list (for example the nightmare extra zones).
- The zone name is the file stem, no `.ff` extension.
- For a self-contained build, put the custom zone in
  `build\Release\zone\Common`; `headless.ps1 -RunDir` junctions it into every run
  folder. For a shared install, put it in the stock `zone\Common`.
- The runner should check the file exists and print a clear error if a release
  package is missing it. For Option B there is nothing to check; the stock install
  already has `ui_viewer_mp.ff`.

## Caveats to test if this is ever implemented

- `c_usa_marine_michael_carter_player_zm` is not in any zombie zone; never use it as
  the fallback on Nacht or other zombie maps.
- The map's retail `give_player_model_override` is map-specific (Nacht/Kino, Five,
  DLC2, DLC5, COTD, DOA). A replacement must preserve the map cast for slots 0–3.
  Moon's override uses a connect-order counter; replacing it changes the retail slot
  assignment.
- The map's `player_set_viewmodel_override` switches only on cases 0..3 and uses
  `self.entity_num`; for entities 4+ the switch falls through. The mod must set the
  arms itself for 4+ (Option A already does for Five/Kino, not Nacht).
- MP bodies are body+head; attach the head. Fullbody models must not get a head.
- Test last stand, revive, dismemberment, and the Wonder Weapons with the MP arms.
  The skeleton is `base`, but the damage/gib models differ from the stock heroes.
- Watch the log for `Exceeded limit of ... assets` and `precache xmodel '...' failed`.
  Option B loads 27.6 MB / 609 images; Option C is much smaller.
- `ui_viewer_mp` is normally loaded in the MP menu path, but the direct `devmap`
  harness and pure `+connect` clients may skip it. The `bo1_mod_zones` line is the
  reliable way to load it on every process.
- The `ui_viewer_mp` zone also contains the CAC rawfiles (`mpbody\*.gsc`,
  `mphead\*.gsc`), which define `level.cac_assets`. They are harmless in zombies and
  can be used directly instead of hardcoding the names.

## Recommendation

- **For a quick test / iteration:** Option B. Add one `bo1_mod_zones ui_viewer_mp`
  line; no new files, all 40 models available. Verify pools and the 6/8/10-player
  run.
- **For the final release:** Option C. Build a small `zm_playermodels.ff` with the
  six chosen models, place it in `build\Release\zone\Common`, include it in the
  build package, and change the dvar to `zm_playermodels`. The stock install stays
  untouched, and the players still just run the same runner.

## References

- Retail `give_model`: `zdump_patch\maps\_loadout.gsc:846-949`
- Spawn hook: `zdump_patch\maps\_zombiemode_load.gsc:917-929`
- Viewmodel hook: `zdump_patch\maps\_zombiemode_load.gsc:987-1059`
- Nacht cast: `zdump_nacht\maps\zombie_cod5_prototype.gsc:89-134`
- Kino arms: `zdump_patch\maps\_zombiemode_load.gsc:1007-1027` and
  `raw_theater\maps\zombie_theater.gsc:25-29`
- Cosmodrome cast: `raw_cosmo\maps\zombie_cosmodrome.gsc:796-846`
- Moon cast: `raw_moon\maps\zombie_moon.gsc:1154-1237`
- Moon pressure suit: `raw_moon\maps\zombie_moon.gsc:93-95`, `:1239-1286`
- COTD cast: `raw_coast\maps\zombie_coast.gsc:123-125`, `:1157-1206`
- DOA precache: `raw_zombietron\maps\zombietron.gsc:165-188`
- CAC body/head scripts: `ui_viewer_mp.ff` rawfiles `mpbody\*.gsc`,
  `mphead\*.gsc`
- Zone resolution: `src/database/db_registry.cpp:3152-3227`, `:4580-4625`
- `bo1_mod_zones`: `src/qcommon/common.cpp:3117-3154`
- Zone loads / pools: `src/database/db_registry.cpp:3782-3812`,
  `src/database/db_registry.cpp:5476-5522`,
  `src/qcommon/common.cpp:2808-2872`
- Run-folder zone junction: `tools/headless.ps1:156-171`
- Current task 8 model override: `mods/task8shots/maps/task8shots/_shots.gsc:153-268`
