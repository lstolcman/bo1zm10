# Task 39 - the client crash after a successful join (actor anim trees on freed memory)

Status: **fixed 2026-11-27**, Release Win32, build `BO1 c48df21-dirty` + this change.
Reported by the owner after the Task 38 console-connect fix: `/connect 192.168.1.21`
reached the map, the progress bar finished, and the client crashed
(`crashdumps\20261127-215321-4b51506-dirty-client`,
`20261127-220335-c48df21-dirty-client`). `/connect 127.0.0.1` crashed the same way.

## 1. Symptom

- Client: bare owner command (no local server), console `/connect <host>`, host is a
  zombie listen server with 0 joined players.
- The map loads (`CL_InitCGame: 10.3 s`) and the client stays alive for a moment, then
  dies with `0xC0000005`, access `read at 0x0000000B`.
- Crash report stack (PDB):
  `0x0083D35E` (`_snprintf_s+0xBE` in the report's nearest-symbol resolution) <-
  `0x0083DA99` <- `CG_ResetEntity+0x948` (`0x0061ACF8`) <- `CG_SetNextSnap+0x15F7` <-
  `CG_ProcessSnapshots` <- `CG_DrawActiveFrame` <- `SCR_UpdateFrame`.
- Maps: `zombie_theater` and `zombie_pentagon`; it also reproduced on
  `zombie_cod5_prototype`, so it is not map specific.

## 2. Conditions

- Windows 10/11 x64, MSVC 19.44 x86, Release, 800x600 windowed.
- Host: `+set bo1_zombies 1 +set net_ip 0.0.0.0 +set net_port 3074
  +set sv_maxclients 10 +set com_maxclients 10 +set bo1_expectedplayers 1
  +set fs_mods "kbcoop task8shots task10lobby" +devmap zombie_pentagon`, `/god` typed
  2 s after the `bo1_waitnames: hidden` line, client started 30 s later.
- Client: the owner's command, no `developer`, no local server, `/connect` in the
  console (`/` is stripped by `cl_keys.cpp:519`).
- Also reproduced with the Task 38 reproduction harness on `127.0.0.1`.

## 3. Root cause 1 - the client built actor trees on the freed front-end anim tree

The SP front end is itself a listen server, so `G_SP_FindActorAnimTree()`
(`src/game_sp/g_sp_levelstart.cpp:462`) sets `g_actorAnimsSP` to the front-end
`generic_human`. On this client that is the **same allocation** the client script
instance retrieves (measured 2554 nodes; `CScr_RetrieveAnimTree` returns the server's
tree).

Joining kills the local front-end server (Task 38) and `CGScr_LoadClientScripts_SP`
reloads the client scripts for the joined map: it frees the front-end anim trees and
captures the new `generic_human` (`bo1_animtree_client: generic_human source=0 tree=1
nodes=927`).

`CG_LoadAnimTreeInstances` still preferred `G_SP_GetActorAnims()` on a client without a
local server, so every actor / actor corpse `pXAnimTree` slot was created from the
**freed** front-end anims. `CG_Entity_AddDObj`/`CG_GetAnimations` had the same
preference.

Instrumented values (temporary `BO1_ANIMDBG` lines, removed):

```
setclientanims anims=0DA41CA0 size=2554        (front end)
setclientanims anims=0DA40000 size=860         (joined map, front-end tree freed)
bad anims ... anims=0DA41CA0 dbgName=0000000B size=96421772 names=0000000B
```

A reused hunk word (0x0B) in the freed `XAnim_s` made `XAnimGetAnimNodeName`
(`src/xanim/xanim.cpp:1178`, inlined in `ResolveAnimHash`,
`src/cgame_mp/cg_anim_commands.cpp:54`) read `[0x0B]`. Path: `CG_ResetEntity` case
`ET_ACTOR` (0x11) -> `CG_ResetActorEntity` (inlined) -> `CG_SP_ReplayEntityAnimCommands`
-> `Replay` -> `ResolveAnimHash(tree->anims, hash)`.

## 4. Root cause 2 - script movers resolved an index in the freed server realm

With root cause 1 fixed the client reached the map, then asserted:

```
BO1_HEADLESS ASSERT: cscr_animtree.cpp(1979): index not in [1, gScrAnimPub[inst].xanim_num[SCR_XANIM_CLIENT]]
    10 not in [1, 0]
frame 1 CG_GetAnimations+0x26D
frame 2 CG_PreProcess_GetDObj+0x2A9
frame 3 CG_ScriptMover_GetDObj+0xDD
```

`CG_GetAnimations` (ET_SCRIPTMOVER, zombie mode) called
`Scr_GetClientAnims(index, SCRIPTINSTANCE_SERVER)` on a network client. `CG_Init` calls
`Scr_FreeScripts(SCRIPTINSTANCE_SERVER, 1)` after `CG_LoadAnimTrees` when there is no
local server (`src/cgame_mp/cg_main_mp.cpp:3206`), which zeroes both
`gScrAnimPub[SERVER].xanim_num[]` lists (`src/clientscript/cscr_main.cpp:708-710`).
The server's index 10 is a `.atr` index in the *server* script set; the client's own
list has a different order (Pentagon measured: `dog` and `zombie_cymbal_monkey` are
swapped), so even with bounds it cannot be mapped by number.

## 5. Fix

| file | change |
|---|---|
| `src/cgame_mp/cg_actors_mp.cpp` | new `CG_SP_GetActorAnimsForClient()`: `G_SP_GetActorAnims()` only while `com_sv_running`, otherwise the client script instance's captured `generic_human`. Used by `CG_SP_GetActorClientAnims` (animtreeIndex 0) and the other call sites. |
| `src/cgame_mp/cg_actors_mp.h` | declaration |
| `src/cgame_mp/cg_main_mp.cpp` | `CG_LoadAnimTreeInstances` takes `CG_SP_GetActorAnimsForClient()` for the actor/corpse tree bank |
| `src/cgame_mp/cg_ents_mp.cpp` | `CG_GetAnimations` uses it for `ET_ACTOR`/`ET_ACTOR_CORPSE`; for a zombie script mover on a network client it returns 0 (no anim tree, like plain MP) instead of asserting on the freed server list |

A network client therefore builds every actor tree from the tree it just loaded for the
map (`bo1_actoranims: size 927` on Pentagon), not from the front-end allocation.

## 6. Validation

Headed 800x600, host + owner client, `/god` 2 s after the waiting dialog hid, client
started 30 s later (`%TEMP%\opencode\t39-join.ps1`).

- `/connect 127.0.0.1` (`build\run\t39f-*`): joined, `CL_InitCGame: 10.30 s`, client
  alive after 45 s and 60 s; a 95 s run (`t39e-*`) also stayed up. Screenshot
  `build\run\t39f-client-45.png`.
- `/connect 192.168.1.21` (`build\run\t39g-*`): `192.168.1.21 resolved to
  192.168.1.21:3074`, challenge/connect response, `CL_InitCGame: 10.27 s`, client alive
  after 70 s. Screenshot `build\run\t39g-client-40.png`.
- No crash report was produced by any of these runs (the crashdump folder gained no
  directory).
- Client log: `bo1_actoranims: size 927` (was `96421772` before the fix).
- The same client previously crashed at `0x0083D35E` within ~15 s of the map load.

## 7. Files

- `src/cgame_mp/cg_actors_mp.cpp`, `cg_actors_mp.h`, `cg_ents_mp.cpp`,
  `cg_main_mp.cpp`.
- This document.

## 8. Not covered / open

- The host in these runs is a headed `+devmap` listen server, not the owner's
  menu-created private match: the menu cannot be driven without a human. The client
  side is the same either way.
- `CG_SP_GetActorClientAnims` still resolves a non-zero `es.animtreeIndex` (a dog's own
  tree) through `Scr_GetClientAnims(..., SCRIPTINSTANCE_SERVER)`; that path was not
  exercised by these maps and is unchanged.
- Zombie script movers that carry an `animtreeIndex` now get no anim tree on a network
  client; they render static instead of asserting. Mapping the index by name would need
  a wire change.
- The `is missing TECHNIQUE_BUILD_FLOAT_Z(1), using TECHNIQUE_NONE(255)` warning is
  unrelated and pre-existing: the D3D9 device has no INTZ (`r_rendertarget.cpp` TODO), so
  the depth prepass runs in float-z mode and decal materials without a build-floatz
  technique are skipped with a warning, on the host too.
