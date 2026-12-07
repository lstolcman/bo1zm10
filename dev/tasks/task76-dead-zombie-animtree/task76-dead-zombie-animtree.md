# Task 76 - dead zombies stand: server/client animtree mismatch

Status: DONE 2026-12-07

Branch: `69-70-dedicated-server` (after task 74, before task 75)

## Symptom

In a headed 10-player coast game the owner saw a **dead zombie standing** (no
death animation, no fall). The server is healthy; the corpse keeps its idle
pose.

## Evidence (task 74, `zombie_coast`, 10 players)

Server log (`%TEMP%\opencode\t74\run2\zombie_coast\server-*.log`):

```
bo1_animtree: inst=0 user=1 index=1 file=generic_human nodes=956 values=1 animcheck=0
...
Could not load xanim "coverstand_death_left".
Could not load xanim "corner_standr_deathb".
Could not load xanim "corner_standr_deatha".
Could not load xanim "covercrouch_death_3/2/1".
Error: Could not load rawfile "shock/zombie_death.shock".
```

Client log (`build\run\soak\zombie_coast\<n>\main\console_mp.log`):

```
bo1_animtree_client: file=generic_human source=0 tree=1 nodes=957
```

Every other tree matches exactly (multiplayer 809, player 13, zombie_coast 6).
`generic_human` differs by one node.

## Hypothesis

`ParseNode` prunes nodes whose names the loaded scripts do not reference unless
`bComplete` or `gScrAnimGlob[inst].bAnimCheck` is set
(`src/clientscript/cscr_animtree.cpp:1556`). `com_animCheck` defaults to 0
(`src/qcommon/common.cpp:2628`) and is applied to the server script instance
(`common.cpp:3729`). The server therefore builds a *pruned* 956-node
`generic_human` tree while the client builds a 957-node tree. Replicated anim
node indices (server -> client) can then be off by one, so a death animation
index maps to a different node (idle) on the client: the zombie is dead but
stands.

The missing death xanims on the server are the same class of problem: the
server-side tree/asset set does not contain the death anims the client has.

## Third symptom: dedicated server crashes on the first real weapon use

Task 74 run 3 (Windows dedicated): the owner knifed zombies and the server
crashed with `0xC0000005 at 0x004485F9`. Symbolized against the preserved PDB:

```
PM_Weapon_WeaponTimeAdjust+0x329
  <- PM_Weapon+0x594
  <- PmoveSingle+0x1374
  <- Pmove+0x16D
  <- ClientThink_real+0xF68
  <- ClientThink
```

Faulting instruction at `0x004485F9`: `movss xmm1, dword ptr [eax+0x18]` with
`eax = [ui_gv_reloadSpeedModifier]`. The dedicated build defines that global as
**null** (`src/dedicated/dedicated_stubs.cpp:1925-1926`), because the UI module
that registers it (`src/ui_mp/ui_gametype_variants_mp.cpp:910`,
`_Dvar_RegisterFloat("ui_gv_reloadSpeedModifier", 0.0, 0.0, 4.0, 0, ...)`) is
excluded from the dedicated target. `bg_weapons.cpp:2809` dereferences it on the
weapon-state 10..16 branch, so the first reload/weapon use crashes.

Fix: register `ui_gv_reloadSpeedModifier` with the retail default in the
dedicated build (assign the global at init, e.g. from `CL_InitDedicated`), and
audit every other null dvar/global in `dedicated_stubs.cpp` that shared
`bgame`/`game`/`qcommon` code dereferences, registering the ones gameplay needs.
This is dedicated-build-specific; `main` compiles the UI module and does not
have the null.

## What to do

1. Reproduce deterministically: one headed client on `zombie_coast` (or
   `zombie_theater` if it shows the same mismatch), kill a zombie with the
   console (`+set sv_cheats 1`, `damage <ent> ...` or a `god`/`kill` path), and
   observe whether it falls. Capture server+client logs and a screenshot.
2. Confirm the node-count difference with `com_animCheck 0` vs `1` on the
   dedicated server, early enough to affect map load (a `+set` startup dvar or
   an explicit `SetAnimCheck` before the map loads; if `com_animCheck` is only
   applied in `Com_Frame`, set `bAnimCheck` in `Com_InitDvars`/`Com_Init` for
   the dedicated build).
3. Fix the root cause: make the dedicated server build the **same** complete
   `generic_human` tree as the client (force `bComplete`/`bAnimCheck` for the
   server script instance, or load the missing death xanims), so node indices
   match. Prefer the smallest change; do not silence asserts.
4. Verify:
   - server log `generic_human nodes=957` (same as the client) and no
     `Could not load xanim` for the death anims;
   - a killed zombie plays the death animation/falls, screenshot;
   - a 10-player headed coast run with zombies dying has 0 `Com_ERROR`, no
     standing corpses in the sample screenshots;
   - Windows **and** Linux server builds both match; stock `-dedicated` mode too.
5. Document the mechanism in `docs/task76-dead-zombie-animtree.md`, fill this
   spec's result, update the task 76 row. Commit with the detailed format.

## Acceptance

- Node counts equal between server and client for every animtree, not only
  `generic_human`.
- A dead zombie visibly falls / plays its death animation in a headed client.
- No regression on map load for the 11-map set (short load checks on both
  platforms).

## Out of scope

Task 74/75 configs (this runs between them), other tuning.

---

## Result / detailed summary

**DONE 2026-12-07.** Full write-up: `docs/task76-dead-zombie-animtree.md`.

- **Weapon crash fixed.** `ui_gv_reloadSpeedModifier` was NULL on the dedicated
  build (`dedicated_stubs.cpp:1925`); `PM_Weapon_WeaponTimeAdjust+0x329`
  (`bg_weapons.cpp:2809`) dereferenced it on the reload/knife path. Registered it
  with the retail default (0.0, [0,4], flags 0) plus the other gameplay dvars the
  UI/live modules normally register (`ui_items_no_cost`, `custom_class_mode`,
  `ui_useCustomClassInfo`, `ui_readingSaveDevice`, `r_zombieNameAllowDevList`,
  `xblive_*`, `cg_paused` alias) in `dedicated_null.cpp`. A/B with the preserved
  task-74 exe: pre-fix `0xC0000005 at 0x004485F9`, exit 3; post-fix exit 0, 0
  crashes.
- **Animtree equal.** The pure client seeded 35 AI-only leaves; the server did not,
  so on coast the client carried one extra node (`ai_zombie_quad_jump_down_vent`)
  and 849 of 910 created leaf indices were shifted by one. The list moved to
  `bgame/bg_animation.cpp` (`g_bgActorExtraAnimNames`) and both realms seed it before
  `Scr_PrecacheAnimTrees` (skip names already referenced by the scripts; static
  scratch for the post-parse index writes). All 11 maps now have identical
  server/client node counts for every tree (e.g. coast generic_human 957/957,
  pentagon 928/928, theater 946/946), 0 mismatches in the matrix.
- **Death falls.** A killed zombie plays its death animation and lies on the floor:
  `death-pentagon-falling-listen.jpg`, `death-pentagon-down-listen.jpg`,
  `death-pentagon-down2-listen.jpg`; the server logs `bo1_deadactor` with
  `ch_dazed_*_death` and the anim time advancing. Windows dedicated 10-player
  5-minute coast: two PASS runs, 39 and 40 zombie deaths, 0 player deaths, 0
  `Com_ERROR`, 0 asserts, exit 0. Linux dedicated: coast 957, pentagon 928 (13
  deaths), theater 946 (8 deaths), all exit 0.
- **Limitations:** the missing death xanims (`coverstand_*`, `corner_standr_deatha`,
  `covercrouch_*`, `shock/zombie_death.shock`) are absent from this install on the
  client as well (server-only missing set is empty), so those log lines remain; the
  anims the scripts play on death are present. Explosive weapons expose a separate
  pre-existing dedicated crash (`DynEntSv_GetClosestEntities`), not fixed here and
  avoided in the runs. The zombie deaths in the 10-player runs come from the
  server-side test client; the ten real players are `/god` and do not fire.
