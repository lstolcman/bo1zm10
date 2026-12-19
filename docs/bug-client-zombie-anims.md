# Bug - remote client zombies play the wrong animations (walk while breaching, all alike)

Reported 2026-11-27 while testing the headed join fix: the host animated its zombies
correctly, but on the joined client the actors moved without the right animations. The user
described "animation frozen", then "one zombie moves as supposed, the second is frozen", then
"when breaching through window, both animations were broken", and finally "incorrect anims
used - when breaching a wall the anim is walking instead of breaching".

Actor *positions* and network snapshots were correct the whole time: instrumented client
probes showed `#339` moving `(1327.5,-771.0,36.0)` -> `(1094.7,-657.7,10.0)` over 2 s with
`cg`/`sv` times advancing.

## Root cause

Two defects, both on the client side of the actor animation path.

1. **A pure client had no actor anim tree.** `G_SP_GetActorAnims()` (`g_actorAnimsSP`) is set
   by `G_SP_FindActorAnimTree()` at the *game server's* level start, so a client that is not a
   listen server gets `NULL`. The old fallback was `cgameGlob->bgs.animData->generic_human`,
   which is the MP **player body** anim tree (`BG_FindAnimTree("multiplayer")`, 809 anims:
   `pf_*`, `f_firing_*`, `crew_bike_*`). Zombies were therefore drawn with player animations.
2. **Snapshot anim commands carried a tree index, and the trees differ.** SP stores and sends
   animation commands (`G_StoreAnimCommand`, `SV_SP_WriteAnimCommands`) with `command.anim` as
   an index into the *server's* `generic_human` anim tree, and the client applied that index to
   its own tree. The client's cgame script set is smaller than the server game's script set, so
   the trees are not the same size (measured: host 860 entries, client 824). The same index
   names a different animation:

   | index | server tree | client tree |
   |---|---|---|
   | 238 | `ai_zombie_boardtear_l_4` | `ai_zombie_door_tear_left` |
   | 249 | `ai_zombie_taunts_4` | `crew_bike_m72_lean_left_armed` |
   | 807 | `ai_zombie_walk_v9` | `f_firing_v9` |
   | 809 | `ai_zombie_walk_v6` | `f_firing_v7` |

   That is exactly the reported symptom: a zombie at a window played a walk/player pose, and
   different actors ended up sharing whichever animation the shifted index pointed at.

## Fix

| file | change |
|---|---|
| `src/cgame_mp/cg_main_mp.cpp` | `CGScr_LoadClientScripts_SP` now fetches the client actor animtree with `Scr_FindAnimTree(SCRIPTINSTANCE_CLIENT, "generic_human")` (the SP call at 0x004BD6F0) while `animtree_loading` is still set, and stores it with `CG_SP_SetClientActorAnims`. `CG_LoadAnimTreeInstances` uses it when `G_SP_GetActorAnims()` is NULL; the MP `bgs.animData` tree is now only the last resort. |
| `src/cgame_mp/cg_actors_mp.cpp` | `CG_SP_GetActorClientAnims` prefers the captured client actor anim tree, then the MP tree. |
| `src/qcommon/msg_anim_commands.{h,cpp}` | the command wire record carries `AnimCommandNameHash(name)` (FNV-1a 32-bit) instead of the 11-bit tree index. `AnimCommand` itself is unchanged (44-byte SP save layout). |
| `src/game_sp/g_anim_commands_sp.cpp` | hashes are stored next to the command records (parallel array, not in the save), written in place of the index; lazily re-derived at send time for restored save records. |
| `src/cgame_mp/cg_anim_commands.cpp` | the client resolves the hash against its own tree (direct-mapped cache, name scan on miss) and applies the resolved index; commands whose name is not in the client tree are skipped and logged once. |

## Validation

Build `build\Release\BO1Zombies.exe` 11,569,664 B, Release Win32 (2026-11-27 02:13), copied
into package `2026-11-26-16-43-48-0b329ed` in place.

Host `+devmap zombie_cod5_prototype` on UDP 3094 and a headed pure client with
`+connect 127.0.0.1:3094`, separate home folders, `+set bo1_measure 1` for the probes.

- Before (old tree/index): client probes printed `pf_alert_idle` then `f_firing_v9` at index
  807 while the host printed `ai_zombie_walk_v9`; a breaching zombie played a walk pose.
- After (name hashes): host `t=90779` and client `t=90762` print the same names, weights and
  times for the same entities, e.g. `ai_zombie_attack_v2:1.00:0.095` (host) vs
  `ai_zombie_attack_v2:1.00:0.092` (client), `ai_zombie_walk_v6:1.00:0.858/0.861`.
- Package exe run: client joins, plays, no asserts; the only remaining client log is
  `bo1_animcmd: anim name hash <n> not in this tree (size 824), command skipped` for the
  anims listed below.

## Follow-up: the board-tear pose was lost again (fixed 2026-11-27)

After the name-hash wire above, the planks still had no hand animation, on the host as well as on
the client. A Release22-style build (the tree immediately before this commit) animated the tear
correctly, so this was a regression from the name-hash change.

Root cause: `animscripted` on an actor clears `%body` before it starts the scripted animation
(`G_ScriptedAnim_Begin_SP` -> `FUN_007d4ff0` -> `G_StoreAnimCommand` type 2). `%body` is a
non-leaf node, and `XAnimGetAnimName` returns `""` for every non-leaf node, so the wire carried
`AnimCommandNameHash("")`; no tree contains that name, the client skipped the clear, and the
board-tear anim blended with the walk/idle pose that was never cleared.

Fix, step 1: the anim field became 1 bit plus either the 32-bit name hash (leaf) or the 11-bit
tree index (non-leaf). That restored `%body` (index 3) on the host and on the client, and the
planks animated on both. It exposed a second layout difference: the client's index 775 is the
`ai_zombie_walk_v3` leaf, while the host's 775 is the `%combatrun` group (index 739 on the
client). The receiver guard (an index must land on a non-leaf) skipped the client's `%combatrun`
clear/knob commands, so the walk knobs lost their parent and walking broke; the pre-fix package,
which sent hash("") for every group, skipped them on the host too (the "walking broken on both"
report).

Fix, step 2 (final): always build `XAnim_s::debugAnimNames` (`g_anim_debugNodeNames`, no longer
gated on `com_developer`) and add `XAnimGetAnimNodeName`, which returns the leaf's xanim asset
name or the non-leaf's `.atr` group name. The wire hashes/scans that name, so both trees resolve
`%body` and `%combatrun` by name; the index encoding stays only as a fallback for a nameless
node. `G_StoreAnimCommand` and the lazy save re-derive both use the node name.

Validation: `bo1_measure 1`, host + joined client. The host logs
`bo1_animcmd_hit ... anim=775 name=combatrun` (type 1 and type 5); the client logs
`anim=739 name=combatrun` for the same command. `bo1_animcmd_index` is 0 on both, and the only
skipped names are the known 36 (`traverse_v1/v2`, `idle_base`, `idle_v1`). Planks still animate
on both; both processes stay responsive.

Open: the client's window *lean* (the `window_melee` /
`ai_zombie_window_attack_arm_*_out` reach-through, not the tear) still looks wrong on the client
while the host is right. The small "shift back"/clipping during the lean exists on both builds
(including the package build), so it predates this fix and was left for later.

## Limitations / open issues

- **The client tree was missing 36 anims that exist on the host** - **fixed 2026-11-27, Task 23**
  (see the section at the end). The client tree is now 860 nodes, identical by name to the
  server's; every one of the 34 host-only leaves resolves with its `XAnimParts`.
- **The client's window lean is still wrong** (reported 2026-11-27, open): the
  `window_melee` / `ai_zombie_window_attack_arm_*_out` reach-through is right on the host but not
  on a joined client. The tear/plank animation itself is now correct on both (see the follow-up
  above).
- The wire format changed, so demo files recorded before this build no longer parse, and both
  ends must run the same build.
- Only loopback LAN was tested.

## Follow-up (Task 23): the 36 host-only zombie anims on a pure client (DONE)

### What was measured

- Both realms parse **the same rawfile**: `animtrees/generic_human.atr`, **282432 bytes**,
  FNV-1a 32-bit hash **e4b8ec4c** in the game-server realm (host, `inst=0 user=1`) and in the
  pure client (`inst=0 user=0`). The copies are byte-identical; the difference is in the parse.
- Host (game server's script set): **860** nodes, **815** leaf names.
  Pure client before the fix: **824** nodes, **781** leaves. Exactly **34 leaf names** differ,
  plus their **2 parent group nodes** = the reported 36 nodes.
- The missing leaves (measured by diffing `bo1_animtree_name` lists, host vs client):
  `ai_zombie_idle_v1`, `ai_zombie_idle_base`, `ai_zombie_idle_crawl`,
  `ai_zombie_idle_crawl_base`, `exposed_idle_alert_v1..v3`,
  `exposed_crouch_idle_alert_v1..v3`, `exposed_crouch_2_stand`, `ai_zombie_traverse_v1..v7`,
  `ai_zombie_traverse_crawl_v1`, `ai_zombie_spets_roll_a/b/c`,
  `ai_zombie_spets_sidestep_left_a/b`, `ai_zombie_spets_sidestep_right_a/b`,
  `ai_zombie_shot_leg_left_2_crawl`, `ai_zombie_shot_leg_right_2_crawl`,
  `bog_melee_r_attack`, `bog_melee_r_defend`, `ai_zombie_boss_idle_a/b`, `ai_zombie_quad_idle`,
  `ai_zombie_quad_idle_2`.

### Root cause

`ParseNode` (`src/clientscript/cscr_animtree.cpp:1538`) sets `bIgnore` for every `.atr` node whose
lower-case name is **not** already in the tree's `names` object, and skips it unless `bComplete`
or `com_animCheck` is set. A pure client has no game server, so the only actor tree it gets is the
one `CGScr_LoadScripts` builds from **cgame's** SP server-script set (`Scr_PrecacheAnimTrees(
SCRIPTINSTANCE_SERVER, ..., user=0)` while `com_sv_running` is false), and `CScr_RetrieveAnimTree`
then returns that same tree for `generic_human`. The 34 AI-only leaves are named only by the
game/AI scripts (animscripts: `zombie_combat`, `zombie_melee`, `zombie_move`, ...), which the game
server loads and cgame does not, so the client parse pruned them. The name-hashed snapshot wire
then had no node to resolve for those names and skipped the commands.

Parsing the `.atr` *complete* (`SetAnimCheck(1)`) was tried and rejected: the file has **7378**
nodes and the client's `XAnimCreate` pass loaded every one of them, hitting
`Com_ERROR: Exceeded limit of 6000 'xanim' assets` before the map could start. Only the 34
missing leaves are needed.

### Fix

| file | change |
|---|---|
| `src/cgame_mp/cg_main_mp.cpp` | On a pure SP client (`!com_sv_running && Com_IsSPLevel()`), `CGScr_LoadScripts` seeds the 34 AI-only leaf names into `generic_human`'s names object (`Scr_EmitAnimationInternal`) immediately before `Scr_PrecacheAnimTrees(SCRIPTINSTANCE_SERVER, ..., user=0)`. `ParseNode` then creates exactly those 34 leaves and their 2 groups: **860 nodes**, same as the server. The seeding is a dvar, `bo1_animtree_preload`, default **1**; a listen server/game server is untouched. |
| `src/cgame_mp/cg_anim_commands.cpp` | A type-5 KnobAll command that names its own root (`anim == root`) is invalid and asserts inside `XAnimSetCompleteGoalWeightKnobAll`; the client now logs `bo1_animcmd_root: ... name=body` under `bo1_measure` and drops it. Only such a command is dropped, the wire is unchanged. The `bo1_measure` hit filter also traces the Task 23 names (`ai_zombie_idle*`, `traverse`, `spets_`, `bog_melee`, `quad_idle`, `exposed_`). |
| `src/clientscript/cscr_animtree.cpp` | `bo1_animtree:` (tree, instance, node/value count, `animCheck`) and `bo1_animtree_client:` (retrieved tree source/index/nodes) log lines. |
| `src/clientscript/cscr_parser.cpp` | `bo1_atr:` hash log for every `.atr` at `developer 1`, and the buffer is written out at `developer 2`. |

The client diagnostics are `bo1_animtree_check 1` (tree size + the 34 names + 3 controls, each
checked for a node **and** `XAnimParts`) and `bo1_animtree_check 2` (every leaf name, for a
host/client name diff).

### Commands and runs (same build both ends)

Headless/log-only (`tools\headless.ps1`): dedicated host
`+set fs_mods "kbcoop task8shots task10lobby" +set net_port 3094 +set bo1_expectedplayers 1
+set bo1_measure 1 +set developer 1 +set bo1_animtree_check 1 +devmap zombie_cod5_prototype`,
pure client `-Client` on the private desktop with `+set bo1_pureclient 1 +wait 3000
+connect 127.0.0.1:3094` and its own `-RunDir`.

Headed: the same map and mods, `+set r_fullscreen 0 +set r_customMode 800x600`, a listen host on
3094 and a pure client on 3095 with separate `fs_homepath` folders; the client window was focused with
`AttachThreadInput`+`SetForegroundWindow`, no user input.

### Results

Before (`bo1_animtree_preload 0`, pure client):

```
bo1_actoranims: size 824
bo1_animtree_check: size=824 pureclient=1
bo1_animtree_check: resolved=3/37
bo1_animtree_check: MISSING name=ai_zombie_idle_v1 (no node)
... 33 more leaves ...
bo1_animcmd: anim name hash <n> not in this tree (size 824), command skipped
```

After (`bo1_animtree_preload 1`, pure client, headless and headed):

```
bo1_animtree_preload: seeded 34 AI-only anim names into generic_human
bo1_actoranims: size 860
bo1_animtree_check: size=860 pureclient=1
bo1_animtree_check: resolved=37/37
```

- The client's `bo1_animtree_name` list is **identical** to the host's: 815 leaves each, 860
  nodes both. No `not in this tree` line for any of the 36 names.
- `resolved=37/37` requires a node **and** a non-null `XAnimParts`, so the new nodes have their
  parts (not a T-pose).
- Runtime hits on the driven client (headless and headed): `ai_zombie_idle_v1` (2),
  `ai_zombie_idle_base` (2), `ai_zombie_idle_v1_delta` (6-33), `ai_zombie_traverse_v1` (3-5) and
  `ai_zombie_traverse_v2` (1-3) applied, plus `combatrun` and boardtear unchanged.
- No `Com_ERROR`, no crash, no assert in the client emergency log. One pre-existing skip remains
  on both host and client: FNV hash `553455173`, a name that is in neither tree (not one of the
  36; present in the same form on the host's 860 tree).
- The type-5 root assert (xanim.cpp retail line 4395, `animIndex != rootIndex`) reproduced on
  long rounds before the guard as `type=5 anim=3 root=3 name=body`; with the guard it is logged
  once as `bo1_animcmd_root: ... name=body` and does not assert.

Screenshots: `docs/shots/task23-client-zombie-window.jpg` (headed pure client rendering the round-1
zombies at the barricade; the tile's zombie is mid reach-through) and
`docs/shots/task23-client-tree-860.jpg` (before/after log lines). Copies are in
`%TEMP%\opencode\`.

### Limitations

- The 34-name list is the AI-only set of this install's shared `animtrees/generic_human.atr`. A mod
  that replaces that `.atr` without those names would now fail the tree load (`anim ... not
  defined`) instead of silently skipping the command.
- Crawl, spets roll/sidestep, shot-leg, bog_melee and boss/quad idle were verified by node presence
  **with parts** (`resolved=37/37`) and by the name-hashed wire, not by forcing each one in a live
  round; idle and traverse were observed as live hits and in the JPG.
- The window lean and the pre-existing "shift back"/clipping remain separate open issues (above).
