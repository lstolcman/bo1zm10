# Task 76 - dead zombies stand: dedicated weapon crash and server/client animtree mismatch

**Status: DONE (2026-12-07).** Windows and Linux dedicated servers build the same
`generic_human` animtree as the client on all 11 zombie maps, the dedicated weapon
crash is fixed, and a killed zombie plays its death animation and falls. Two 10-player
5-minute coast regressions on the Windows dedicated had 39 and 40 zombie deaths, 0
player deaths, 0 `Com_ERROR`, 0 asserts and exit 0.

Branch `69-70-dedicated-server`, after task 74 (`dc475f6`). Nothing is pushed.

## What was asked

Three linked problems from task 74 run 3 / the owner's headed coast game:

1. the dedicated server crashed on the first real weapon use (`0xC0000005` at
   `0x004485F9`);
2. the server's `generic_human` animtree had 956 nodes against the client's 957, so
   replicated node indices could name the wrong animation;
3. a dead zombie stayed standing (no death animation, no fall).

Task 74 is held on the crash, task 75 (stock exe) waits for this task; task 77
reproduces the problem on a `main`-based branch.

## Symptoms and evidence

### 1. Dedicated weapon crash (reproduced)

Task 74 run 3 died as soon as the owner knifed a zombie. The preserved emergency log
(`%TEMP%\opencode\t74\run3\server-bo1_emergency.log`) says:

```
BO1_HEADLESS CRASH: exception 0xC0000005 at 0x004485F9 (bo1zombies_dedicated.exe+0x485F9)
```

Symbolizing that offset against the preserved PDB gives:

```
PM_Weapon_WeaponTimeAdjust+0x329
  <- PM_Weapon+0x594
  <- PmoveSingle+0x1374
  <- Pmove+0x16D
  <- ClientThink_real+0xF68
  <- ClientThink
```

The faulting instruction is `movss xmm1, dword ptr [eax+0x18]` with
`eax = [ui_gv_reloadSpeedModifier]`. `bg_weapons.cpp:2809` dereferences that dvar on
the reload branch (`weaponstate` 10..16) without a null check. The dvar is registered
by the UI module (`ui_gametype_variants_mp.cpp:910`), which the dedicated target does
not compile: `dedicated_stubs.cpp:1926` defined the pointer as null. The same branch is
reached by a reload, a weapon raise, or a knife give, so the first real weapon use is
enough (task 74 and the task-76 baseline below).

### 2. Animtree mismatch

Task 74 run 2 (server log) and a pure client:

```
bo1_animtree:        inst=0 user=1 index=1 file=generic_human nodes=956 values=1 animcheck=0
bo1_animtree_client: file=generic_human source=0 tree=1 nodes=957
```

Every other tree matched (multiplayer 809, player 13, zombie_coast 6). `ParseNode`
(`cscr_animtree.cpp:1556`) prunes a node unless the loaded scripts name it or
`bComplete`/`bAnimCheck` is set; `com_animCheck` defaults to 0
(`common.cpp:2628`) and is only applied to the server script instance in `Com_Frame`
(`common.cpp:3729`), long after the level's trees are built.

The task 23/47 client seed list was the actual difference: the pure client seeded 35
AI-only leaf names (`ai_zombie_idle_*`, `ai_zombie_traverse_*`, ...,
`ai_zombie_quad_jump_down_vent`) into its `generic_human` names object before
`Scr_PrecacheAnimTrees`; the game server did not. On `zombie_coast` 34 of those names
were already named by the scripts, so the client carried exactly one extra node
(`ai_zombie_quad_jump_down_vent`), but that node sits at index 51: 849 of the 910
created leaf nodes had a client index one higher than the server's. The old
`animv-host/client-zombie_coast.log` pair from the task-47 era shows the same 956/957
and the index shift.

The three missing death xanims in the task evidence
(`coverstand_death_left/right`, `corner_standr_deatha`, `covercrouch_death_1/2/3`)
and `shock/zombie_death.shock` are **not** server-only: the client logs the same
`Could not load xanim` lines. They are absent from this install on both realms. Across
the 10-player coast run the server misses 651 xanims and the client 699; the
server-only set is empty. The anims that actually play on death are present with
`XAnimParts` (`ch_dazed_a/b/c/d_death`, the boss and thundergun death sets).

### 3. Standing dead zombie

The death command is stored by the server and sent by name hash
(`G_StoreAnimCommand`, `AnimCommandNameHash`), so a different node count alone does not
have to break it, but any index-encoded command and any name the client tree pruned
does. With the trees byte-identical the client resolves every death command the server
stores, and the corpse's actor tree (`CG_SP_TransitionActors` / `CG_SP_SwapCorpseTree`)
keeps playing the death state instead of staying in its idle pose.

## Fix

### 1. Register the gameplay dvars the dedicated build stubbed out

`src/dedicated/dedicated_null.cpp`, new `Dedicated_RegisterGameplayDvars()`, called
from `CL_InitDedicated()` after `Com_InitDvars`:

| dvar | retail default / range | why it is needed |
|---|---|---|
| `ui_gv_reloadSpeedModifier` | 0.0, [0,4], flags 0 | `PM_Weapon_WeaponTimeAdjust` reload branch; the confirmed crash |
| `ui_items_no_cost` | 0, [0,1], flags 0x80 | `bg_unlockable_items.cpp` through `Dvar_GetInt` |
| `custom_class_mode` | 0, [0,1] | `bg_unlockable_items.cpp`; set from the client UI on a listen server |
| `ui_useCustomClassInfo` | 0, [0,4] | `bg_unlockable_items.cpp` |
| `ui_readingSaveDevice` | false | `game_sp/g_sp_loadgame.cpp` calls `Dvar_SetBool`, which is not null-safe |
| `r_zombieNameAllowDevList` | true, flags 0x1000 | `g_scr_sp_ai.cpp setzombiename` |
| `xblive_clanmatch` / `theater` / `wagermatch` / `basictraining` / `matchEndingSoon` | false | `com_gamemodes.cpp ValidateGameModes` dereferences them without a null check |
| `cg_paused` | alias of `cl_paused` | shared `bg_wind.cpp`/`ragdoll_update.cpp` reads |

The dvar audit of `dedicated_stubs.cpp`: the remaining null dvar globals are read only
by client/cgame/renderer/audio TUs that the dedicated target does not compile, or are
null-guarded (`cl_shownet`, `clanName`, `debugStats`, `r_shaderWarming`) or are
registered by shared code (`com_statmon`, `g_compassShowEnemies`,
`r_reflectionProbeGenerate`, `r_smp_worker_threads`). No live bgame/game/qcommon path
is left with a silent null.

### 2. One shared actor anim-name seed, applied by both realms

The 35-name list moved from `cgame_mp/cg_main_mp.cpp` to
`bgame/bg_animation.cpp` (`g_bgActorExtraAnimNames`) and is now seeded by
`BG_SP_SeedActorAnimNames()` right before `Scr_PrecacheAnimTrees` in `BG_LoadAnim`.
The game server and the client's cgame script load both use it, so both parse the same
node set and order from `animtrees/generic_human.atr`.

Two details found by the Linux test:

- the scratch `scr_anim_s` entries must outlive the seed function because
  `Scr_PrecacheAnimTrees` writes the node index through them afterwards; the server
  uses static storage;
- only names the loaded scripts do not already reference are emitted. Re-emitting all
  35 names added duplicate entries to the same name chain; the Linux server hung in
  `Scr_CreateAllAnimTreeData`, while Windows happened to tolerate it. On the maps
  measured most seed names are already present; coast seeds 1 of 35, pentagon 0 of
  35, theater 1 of 35.

`bo1_animtree_preload 0` still disables the seed on a client for comparison.

The alternative (forcing `bComplete`/`com_animCheck` for both script instances) was
rejected: it makes every tree complete (more memory and a larger per-map load) instead
of the small union of names the client already needed, and it does not explain the
missing-asset differences.

### 3. Not changed

- No `com_animCheck` default change and no assert silenced.
- The missing xanim assets are not in this install for either realm; no code can make
  their parts appear. The death sets that the zombie scripts actually use
  (`ch_dazed_*_death`) are present.
- Explosive weapons on the dedicated (ray gun, grenade) crash separately in
  `DynEntSv_GetClosestEntities` (`G_RadiusDamage <- MissileImpact`); that is a
  pre-existing dedicated path bug, out of scope here, and the validation runs avoid
  explosives.

## Validation

### A. Crash A/B (same scenario: dedicated + `bo1_testclient` knife)

Pre-fix binary (the preserved task-74 run-3 exe,
`%TEMP%\opencode\t74\run3\exe\bo1zombies_dedicated.exe`), 30 s run on
`zombie_coast` with the test client knife:

```
BO1_HEADLESS CRASH: exception 0xC0000005 at 0x004485F9 (bo1zombies_dedicated.exe+0x485F9), thread 33676
```

exit code 3. Post-fix binary, same scenario: the server logs
`bo1_dedicated_dvars: registered ui_gv_reloadSpeedModifier=0.0 [0,4], ...` and runs to
a clean `quit` (exit 0, 0 `BO1_HEADLESS CRASH`). Evidence:
`%TEMP%\opencode\t76\baseline-prefix\server-bo1_emergency.log` and
`%TEMP%\opencode\t76\final-crash\logs\server.out.log`.

### B. Node counts, all 11 maps (Windows dedicated + pure headed client)

`run76.ps1 -NoTestClient -Client`, then compare `bo1_animtree: ... user=1` on the
server with `bo1_animtree: ... user=0` on the client by file name
(`%TEMP%\opencode\t76\tree-matrix.txt`):

| map | generic_human server | client | mismatches (all trees) |
|---|---:|---:|---:|
| zombie_cod5_prototype | 861 | 861 | 0 |
| zombie_cod5_asylum | 861 | 861 | 0 |
| zombie_cod5_sumpf | 879 | 879 | 0 |
| zombie_cod5_factory | 881 | 881 | 0 |
| zombie_theater | 946 | 946 | 0 |
| zombie_pentagon | 928 | 928 | 0 |
| zombie_cosmodrome | 962 | 962 | 0 |
| zombie_coast | 957 | 957 | 0 |
| zombie_temple | 1007 | 1007 | 0 |
| zombie_moon | 1043 | 1043 | 0 |
| zombietron | 842 | 842 | 0 |

Every tree (10-13 per map, including vehicles, player, dog, zombie_dog and the map
tree) matched; 0 mismatches. The client and server tree *indices* still differ in
order across trees (the instances list their trees in script order), which is why the
wire uses names; within `generic_human` the node order and all leaf indices are now
identical.

### C. Death animation, Windows

A listen host was used for a controlled `bo1_watchkill` capture (the same
`BG_LoadAnim`/game module code path; `-Client` runs the same script instance). On
`zombie_pentagon`, `bo1_testclient_knife` + `bo1_testclient_firerange 80` walks into
the zombie and knifes it at melee range; the harness holds fire and takes 20
back-buffer shots of the death spot. `bo1_watch1_1.jpg` shows the zombie in the death
pose, `bo1_watch1_5.jpg` and `bo1_watch1_12.jpg` show it flat on the floor while
another zombie stands over it. The server logs `bo1_deadactor ... "sc":"death"` with
`anim":"ch_dazed_*_death"` and the anim time advancing 0.11 -> 0.99 in 1-second
samples.

Dedicated-server proof: a Windows dedicated server with the same test client, one
headed pure client spectating it, logs 15 `bo1_deadactor` lines and 0 crashes; the
client log has `bo1_animtree_client: file=generic_human ... nodes=928` (same as the
server) and no unresolved death hash. The sampled spectator frames are close-ups
inside the horde (`%TEMP%\opencode\t76\win-pent-ded2\logs\client-shot-080.png` shows
a body on the floor next to the test client); the clear death-pose evidence is the
controlled `bo1_watchkill` capture above.

### D. 10 players, 5 minutes, zombie_coast, Windows dedicated

`tools\soak10-headed.ps1 -Platform windows -Maps zombie_coast -Minutes 5 -Players 10
-ServerSlots 11 -ServerExtra "... bo1_headless 1 bo1_testclient 1
bo1_testclient_fight 1 bo1_testclient_knife bowie_knife_zm
bo1_testclient_firerange 80 bo1_testclient_god 1"`.

Two complete 5-minute runs were made:

| run | lobby s | windows | god | players | player deaths | zombie deaths | Com_ERROR | asserts | RSS MB | exit |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|
| `soak5` (result `results-t76-5min.txt`) | 133 | 10/10 | 10 | 11/10 | 0 | **39** | 0 | 0 | 433.9/434.3 | 0 |
| `soak5b` (result `results-t76-5min-b.txt`) | 132 | 10/10 | 10 | 11/10 | 0 | **40** | 0 | 0 | 433.9/434.3 | 0 |

Both are PASS lines (`verdict=PASS; ... deaths_engine=0; com_errors=0; crashes=0;
asserts=0; god_on=10; server_exit=0`). Players 11/10: the extra slot is the
server-side test client that produces the zombie deaths; the ten real players are
`/god` and do not fire. The zombie deaths are the server's `bo1_deadactor` lines
(`"sc":"death"`, `anim":"ch_dazed_*_death"`, anim time advancing to ~1.0). Server
`generic_human` 957; the sampled client trees are 957. The second run's window capture
(`%TEMP%\opencode\t76\soak5b-shots\`, 91 frames) sampled the game during the deaths;
the reviewed frames show the spectator's close-up of the horde, not a standing corpse.
The controlled death-pose evidence is section C.

### E. Linux dedicated

The same source built with `tools\wsl-build-dedicated.sh` (ELF 32-bit). With the
server-side test client:

| map | generic_human | seed | zombie deaths | exit |
|---|---:|---:|---:|---:|
| zombie_coast | 957 | 1 of 35 | 0 in 120 s (George blocks the test client) | 0 |
| zombie_pentagon | 928 | 0 of 35 | 13 in 120 s | 0 |
| zombie_theater | 946 | 1 of 35 | 8 in 120 s | 0 |

The Linux server logs the same `bo1_deadactor` death state
(`ch_dazed_a/b/c/d_death`, anim time advancing 0.09 -> 0.99 in 1-second samples), 0
`Com_ERROR`, 0 `BO1_HEADLESS CRASH`, and `bo1_animcmd_pool` at 200 s. A Windows pure
client joined that Linux pentagon server and logged
`bo1_animtree_client: file=generic_human source=0 tree=1 nodes=928` (the server's
`generic_human` is 928); the server recorded 22 dead-actor samples (6 actors:
896/897/898/899/900/877) during the 200 s run. The client's spectator camera was not
aimed at those kills, so the `linux-visual\shots` frames are not used as the
death-pose shot; the renderer is the same Windows client build as the shots above.

## Limitations

- The 10-player run produced its zombie deaths with the server-side test client
  (knife, `firerange 80`), not with the ten real players: those are `/god` and do not
  fire. Player deaths in the harness's `deaths=` column are 0; the zombie deaths are
  counted from `bo1_deadactor`.
- The missing xanim assets remain missing on both realms, so the server log still has
  ~651 `Could not load xanim` lines. The server-only set is empty; the client misses
  699, including `german_shepard_*` and other client-side names.
- Explosive weapons on the dedicated crash in a different path
  (`DynEntSv_GetClosestEntities`); not fixed here and not exercised in the validation.
- The visual death proof is from a `-Client` listen host (same game module); the
  dedicated visual is a spectator-window sample, because a dedicated server has no
  renderer of its own.
- `bo1_animtree_preload 0` on a client disables the seed for diagnostics, which can
  re-create the pruned-tree mismatch; it is not a gameplay setting.
- The detached `ui_gv_reloadSpeedModifier` fix is dedicated-only; `main` compiles the
  UI module and was already fine.

## Evidence

- Baseline crash: `%TEMP%\opencode\t76\baseline-prefix\` (pre-fix exe/PDB from
  `%TEMP%\opencode\t74\run3\exe\`) and `%TEMP%\opencode\t76\final-crash\`.
- Node matrix: `%TEMP%\opencode\t76\tree-matrix.txt`, run logs
  `%TEMP%\opencode\t76\tree-zombie_*\`, client logs
  `build\run\soak-headed\...`.
- 10-player run: `%TEMP%\opencode\t76\soak5\` and `soak5b\`,
  `build\run\soak\results-t76-5min.txt` and `results-t76-5min-b.txt`, server logs
  `server-20261207-003821.log` / `server-20261207-004635.log`; client run folders
  `20261207-003821` / `20261207-004634`; 86 window frames in `soak5b-shots\`.
- Death shots: `%TEMP%\opencode\t76\death-pentagon-falling-listen.jpg`,
  `death-pentagon-down-listen.jpg`, `death-pentagon-down2-listen.jpg`; dedicated
  spectator frame `win-pent-ded2\logs\client-shot-080.png`.
- Linux: `%TEMP%\opencode\t76\linux-coast\server.engine.log`,
  `linux-pent2\server.engine.log`, `linux-theater-final\server.engine.log`; Linux +
  Windows client: `%TEMP%\opencode\t76\linux-visual\server.engine.log`,
  `linux-visual\client\main\console_mp.log`, `linux-visual\shots\` (115 frames).
- Code: `src/bgame/bg_animation.cpp`, `src/bgame/bg_animation.h`,
  `src/cgame_mp/cg_main_mp.cpp`, `src/dedicated/dedicated_null.cpp`.
