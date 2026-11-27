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

Fix: the anim field is 1 bit plus either the 32-bit name hash (leaf) or the 11-bit tree index
(non-leaf). The internal-node indices are the same in both trees (`%body` is index 3), and the
receiver only accepts an index when its own node is also non-leaf. `G_StoreAnimCommand` stores 0
for an empty name; `SV_SP_WriteAnimCommands` re-derives the same for restored saves.

Validation: with `bo1_measure 1` the host and a joined client (tree 824) both log
`bo1_animcmd_index: ... type=2 anim=3` during a tear and stay responsive; the planks animate on
both. The old index-only host build (Release22) and the name-hash host both carry the same
command.

Open: the client's window *lean* (the `window_melee` /
`ai_zombie_window_attack_arm_*_out` reach-through, not the tear) still looks wrong on the client
while the host is right. The small "shift back"/clipping during the lean exists on both builds
(including the package build), so it predates this fix and was left for later.

## Limitations / open issues

- **The client tree is missing 36 anims that exist on the host**: `ai_zombie_spets_roll_*`,
  `ai_zombie_spets_sidestep_*`, `ai_zombie_traverse_v1..v7`, `ai_zombie_traverse_crawl_v1`,
  `ai_zombie_shot_leg_*_crawl`, `bog_melee_*`, `ai_zombie_idle_crawl_*` (and a few more).
  Commands naming them are skipped on the client, so those special melee/traversal/crawl
  animations do not play on a remote client. Both realms resolve the *same* rawfile
  (`animtrees/generic_human.atr`, 282432 bytes; instrumented `Scr_ReadFile_FastFile`), so the
  difference is in how the tree is built from it (measured host 860 nodes vs client 824), not
  a different file. Calling `DB_SyncXAssets()` before `CG_Init` (the server's order) did not
  change the size and was reverted.
- **The client's window lean is still wrong** (reported 2026-11-27, open): the
  `window_melee` / `ai_zombie_window_attack_arm_*_out` reach-through is right on the host but not
  on a joined client. The tear/plank animation itself is now correct on both (see the follow-up
  above).
- The wire format changed, so demo files recorded before this build no longer parse, and both
  ends must run the same build.
- Only loopback LAN was tested.
