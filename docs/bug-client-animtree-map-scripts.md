# Bug - a pure client's actor/dog animtrees miss the map's AI anim names (floating wall climb)

Status: **fixed 2026-12-05**, Release Win32, one commit on `main` (not pushed).

Follow-up to Task 23 (`docs/bug-client-zombie-anims.md`) and Task 47b.

## Symptom

Owner report (2026-12-05, `zombie_cod5_factory`): a zombie that tries to climb a wall/ledge
floats up it instead of playing the climb animation (screenshot: an upright zombie above the
sloped ledge, arms at its sides). On the same build, Shi No Numa's hellhounds (the `zombie_dog`
species) were also called out as needing a check.

This is the pure-client path: the host animated its own zombies, the joined client did not.

## Conditions

- A **pure client** (`bo1_pureclient 1`, no local listen server) joined to a host. A listen
  host's cgame uses the game server's tree and was never affected.
- `zombie_cod5_factory` (Der Riese); the same defect applies to every zombie map.
- Windows 10 x64, MSVC 19.44 x86, Release.
- Headless pairs (host + pure client) for the all-map check; a headed dedicated/listen host
  plus a headed pure client for the visual check.

## Root cause

Task 23 made the pure client's `generic_human` tree equal to the game server's by seeding 34
(35 after Task 47) leaf names that only the server scripts name. That list was measured on
`zombie_cod5_prototype`/`zombie_pentagon`; it is **not** the complete set for other maps.

The server's tree names come from scripts the client never compiles:

| source | where |
|---|---|
| `animscripts/zombie_*`, `animscripts/zombie_dog_*` | `GScr_SP_LoadZombieAnimScripts` / `GScr_SP_LoadZombieDogAnimScripts` |
| `aitype/<type>` for every `actor_<type>` entity | `GScr_SP_LoadEntityScripts` |
| `animscripts/traverse/<animscript>` for every `node_negotiation_begin` entity | `GScr_SP_LoadEntityScripts` |

The last row is what a climbing zombie uses: `zombie_jump_up_to_climb` names
`ai_zombie_jump_up_2_climb`, `zombie_jump_down_190` names `ai_zombie_jump_down_190`, and so on.
Measured on `zombie_cod5_factory` (pure client, before the fix): 862-client tree / 817 leaf names
against the server's 880 / 835. The 19 missing leaves:

```
ai_zombie_boss_jump_down_127_coast      ai_zombie_jump_down_127
ai_zombie_boss_jump_down_184_coast      ai_zombie_jump_down_184
ai_zombie_boss_jump_down_72_coast       ai_zombie_jump_down_190
ai_zombie_crawl_jump_down_127           ai_zombie_jump_down_72
ai_zombie_crawl_jump_down_184           ai_zombie_jump_down_96
ai_zombie_crawl_jump_down_189           ai_zombie_jump_up_2_climb
ai_zombie_crawl_jump_down_72            ai_zombie_monkey_jump_down_127
ai_zombie_crawl_jump_down_97            ai_zombie_monkey_jump_down_184
ai_zombie_crawl_jump_up_2_climb         ai_zombie_monkey_jump_down_190
                                        ai_zombie_monkey_jump_down_72
```

The name-hashed snapshot command for the climb therefore resolved to 0, was dropped as
`unresolved`, and the model kept its idle pose while the server moved it up the wall.

The same defect pruned the `zombie_dog` tree: 55 client nodes / 54 names against the server's
62 nodes / 54 names on the old build; the names it did get had no complete set for some maps.

A first attempt that only called `GScr_SP_LoadEntityScripts` in the client changed nothing:
`CGScr_LoadScripts` runs **before** `CL_CM_LoadMap`, so the entity parse point had never been
set and `G_ParseSpawnVars` returned no entities.

## Fix

| file | change |
|---|---|
| `src/cgame_mp/cg_main_mp.cpp` | On a pure client in zombie mode, compile `animscripts/zombie_{combat,death,init,pain,move,scripted,stop}` and the nine `zombie_dog_*` scripts in the client's `SCRIPTINSTANCE_SERVER` before `Scr_PrecacheAnimTrees`. The existing 35-name seed list stays as the fallback when the entity string is not resident. New `bo1_animtree_dump` dvar. |
| `src/game_sp/g_sp_levelstart.cpp/.h` | New `GScr_SP_LoadEntityScriptsForClient`: resets the entity parse point to `CM_EntityString()` and compiles each `aitype/<type>` / `animscripts/traverse/<animscript>` path **for names only** (no function handles stored, so nothing survives into a later local server). |
| `src/clientscript/cscr_animtree.cpp` | `bo1_animtree_dump 1` prints every parsed node: `inst`, `user`, tree file, index, `parts` and name, for a host/client diff. |
| `src/clientscript/cscr_parser.cpp` | `developer 2` also dumps each compiled `.gsc` source, so an anim name can be traced to the script that emits it (this is how the traverse scripts were found). |

## Validation

### All 10 zombie maps: server tree vs pure-client tree (name and `XAnimParts`)

Each map: a listen host (its client tree is the game server's) and a separate pure client, both
on the fixed build, `bo1_animtree_dump 1`. The comparison checks every server leaf name exists
in the client tree **with non-null `XAnimParts`**.

| map | generic_human server/client leaves | zombie_dog server/client leaves | missing | no-parts |
|---|---|---:|---:|---:|
| zombie_cod5_prototype | 815 / 816 | 54 / 54 | 0 | 0 |
| zombie_cod5_asylum | 815 / 816 | 54 / 54 | 0 | 0 |
| zombie_cod5_sumpf (Shi No Numa) | 833 / 834 | 54 / 54 | 0 | 0 |
| zombie_cod5_factory (Der Riese) | 835 / 836 | 54 / 54 | 0 | 0 |
| zombie_theater (Kino) | 899 / 900 | 54 / 54 | 0 | 0 |
| zombie_pentagon (Five) | 882 / 882 | 54 / 54 | 0 | 0 |
| zombie_cosmodrome (Ascension) | 915 / 916 | 54 / 54 | 0 | 0 |
| zombie_coast (Call of the Dead) | 910 / 911 | 54 / 54 | 0 | 0 |
| zombie_temple (Shangri-La) | 960 / 961 | 54 / 54 | 0 | 0 |
| zombie_moon | 997 / 997 | 54 / 54 | 0 | 0 |

The `+1` on most maps is the Task 47 `ai_zombie_quad_jump_down_vent` seed, which is harmless.
Every other client tree (vehicles, player, tank, animated props, fxanim props, zombie monkey,
critter, map-specific trees, multiplayer) also matched exactly.

### Headed pure client, Der Riese (the reported map)

`dist\game` fixed build, headed host on `zombie_cod5_factory` and a headed pure client
(`bo1_pureclient 1`, `net_port 3075`, `+connect 127.0.0.1:3074`):

```
bo1_animtree_preload: compiled 16 zombie anim scripts and the map entity scripts
bo1_animtree_preload: seeded 35 AI-only anim names into generic_human
bo1_actoranims: size 881
bo1_animtree_check: size=881 pureclient=1
CL_InitCGame: 14.20 seconds
task8_hurt ... h=100 ss=playing
start_of_round rn=1 n=1
```

`bo1_animcmd_drops ... unresolved=1` is the known FNV hash **553455173** (`bo1_animcmd: anim
name hash 553455173 not in this tree`), documented in Task 23 as a name that is in neither the
host nor the client tree. No zombie anim name is missing.

## Files / evidence

- Code: the four files in the table above.
- Logs: `%TEMP%\opencode\animv-{host,cli}-<map>.log` (all-map pairs),
  `C:\Users\Ryzen3600\Documents\BO1Zombies\main\console_mp.log` (headed client),
  `C:\Users\Ryzen3600\Documents\BO1ZombiesServer\main\console_mp.log` (headed host).
- Tools: `tools\headless.ps1` pairs; `bo1_animtree_dump 1`, `bo1_animtree_check 1`,
  `bo1_animcmd_debug 1`.
- Dumps: `build\run\anim-dump1\main\bo1_gsc_0_animscripts_traverse_*.gsc` (developer 2).

## Limitations

- A **live dog round** was not forced in this run; the dog result is the tree/parts diff (all
  54 `zombie_dog` leaves), not a recorded hellhound animation. The anim-command resolver uses
  the same name-hash path as the human tree, which was exercised live.
- The fix is for pure clients. A listen host already used the game server's tree.
- `bo1_animtree_preload 0` is the control: it skips both the script compile and the seed, so
  the old 862-node tree returns.
- The `ai_zombie_quad_jump_down_vent` seed remains an extra leaf on maps that do not name it.
- `developer 2` now writes one `.gsc` file per compiled script (203 files on a zombie map);
  dev-only, no runtime effect at the default `developer 0`.
