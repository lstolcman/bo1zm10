# Task 47b - zombie animation freeze: wire commands carried another command's name hash

Status: **DONE** (fix + A/B reproduction). Follow-up to Task 47.

Spec: `dev/tasks/task47b-zombie-anim-hash-pairing/task47b-zombie-anim-hash-pairing.md`.
Build `BO1Zombies Build 2026-11-29 16:31:26 (d20474e-dirty)` Release Win32,
`build\Release\BO1Zombies.exe` 11,630,080 B, SHA-256
`CEEAF68356479835946407935A030E827B42E8165B7009B12417DB0B57F31491` (the `-dirty` is
the owner's unstaged `dist/` files, not this code). The exe embeds `d20474e`; the
final commit differs only in this documentation, the source is identical. The
two 15-min A/B runs used the 16:08:20 build (`5f8b2ee-dirty`, same fix); the 16:31
build only adds Task 47b comment labels and diagnostic safety bounds (a `_snprintf_s`
truncation check and a chain depth cap). Branch `main`, one commit, **not pushed**
(owner-away policy).

## Symptom

The owner reported (2026-11-29, image `dev/bugs/zombieanim.png`) that some zombies do
not play their animation and look stuck while the rest of the horde moves. This is the
same visible freeze Task 47 could not reproduce on demand: the entity position keeps
moving, the pose stops.

## What it actually was, in one line

`SV_SP_WriteAnimCommands` built two parallel arrays - `AnimCommand list[]` and
`unsigned int listHashes[]` - then sorted **only** `list` and wrote each command with
`listHashes[i]` at its new index. Every command after a sort permutation was sent
with **another command's animation name hash**. The client resolved that hash against
its own tree and drove the wrong animation leaf, leaving the real walk/traverse chain
at weight 0.

## Mechanism, exactly

The anim command wire record names the animation by `AnimCommandNameHash(name)`
(Task 23), not by tree index. The server stores the hash in the parallel
`commandAnimHashes[1025]` array next to the command pool. At snapshot send time:

1. `list[count] = command[i]` and `listHashes[count] = commandAnimHashes[i]` pair a
   record with its hash while collecting them in pool-index order.
2. `std::sort(list, list + count, ...)` reorders the commands by
   `startTime`, `entnum`, `sequence`. `listHashes` stays in pool order.
3. `MSG_WriteAnimCommand(..., &list[i], listHashes[i])` writes the command with the
   hash that now sits at index `i`, not the hash of the command itself.

Pool-index order is not send order. It usually is close enough for the sort to be a
no-op, which is why most commands were correct. When a spawn/transition stores
commands for several entities in the same frame, the sort moves them past each other
and the pairing breaks. The client then applies, for example, a type-5 walk command
with a traverse/attack hash: the wrong leaf gets weight 1 and the real walk leaf is
never started.

A second, related symptom is the parent group: the misnamed command can land on a
leaf whose parent chain was cleared by a different command, so the parent group stays
at weight 0. `XAnimUpdateTimeAndNotetrack` returns at the 0-weight group and the leaf
stays at time 0 while its own weight reads 1.0 - exactly the state Task 47's stall
detector reported.

This also closes Task 47's open limitation: its unexplained ent 802 stall
(`ai_zombie_walk_attack_v1:1.00:1.000, ai_zombie_walk_v9:1.00:0.000`, no new server
command after t=229700) has the same shape. The walk_attack leaf had weight 1 and a
finished time because a mispaired command named that hash; the real walk leaf stayed
at 0 under a 0-weight group.

## Reproduction (control, broken build)

Two headless listen-host soaks (`tools\headless.ps1 -Zombies -Client`, 800x600,
`bo1_testclient_fight`, `bo1_animcmd_debug 1`, 10-15 min):

- `build\run\t52-fight-diag2a`: 28 `bo1_animcmd_stall` lines over 15 min, first at
  t=224398.
- `build\run\t52-fight-diag2b`: 27 `bo1_animcmd_stall` lines over 15 min, first at
  t=334527.
- Server watchdog `bo1_animcmd_svstall`: **0** in both, i.e. the server tree kept
  animating while the client tree froze.

The decisive pair, `t52-fight-diag2a`, ent 857:

Server store at t=222250 (`bo1_animcmd_store`):

```
time 222250 ent 857 type 1 anim 829 name combatrun ...
time 222250 ent 857 type 5 anim 880 name ai_zombie_walk_v2 root 3 body ...
time 222250 ent 268 type 1 anim 3 name body ...
time 222250 ent 268 type 4 anim 39 name ai_zombie_traverse_v5 ...
```

Client ring for ent 857 at the same timestamp (`bo1_animcmd_stall`):

```
222250:T5:ai_zombie_traverse_v5:rootbody:w1.00:r1.00:f1,222250:T1:body:...
```

Client tree at t=224398:

```
leaf info=227 anim=39 ai_zombie_traverse_v5 weight=1.000 time=0.000 parent=210
info=210 anim=3 body weight=0.000 goal=0.000 ... parent=211
```

Server tree at t=224398:

```
leaf info=209 anim=880 ai_zombie_walk_v2 weight=1.000 time=0.782
  parent 87 combatrun_forward (1.000, time 0.782)
  parent 194 combatrun (1.000) -> 57 walk_and_run_loops (1.000) ->
  parent 214 stand_and_crouch (1.000) -> 213 body (1.000) -> root
```

The server was playing `walk_v2`; the client played `traverse_v5` under a 0-weight
`body`. `bo1_animcmd_store` is emitted from `G_StoreAnimCommand` before the send, so
the server-side record is authoritative.

## Fix

`src/game_sp/g_anim_commands_sp.cpp`: the list element is now the pair

```cpp
struct WireCommand { AnimCommand command; unsigned int hash; };
WireCommand list[1024];
```

filled with `list[count].command = command; list[count].hash = commandAnimHashes[i];`
and sorted as a pair (same comparator). The writer uses
`MSG_WriteAnimCommand(..., &list[i].command, list[i].hash)`.

No wire change, no save change, no client change: `AnimCommand` is still 44 bytes and
the client parser/ring already pair each received command with its received hash
(`CL_SP_ParseAnimCommands` stores `ring[]`/`ringHashes[]` in the same append order).

## Diagnostics added (permanent, off by default)

All under `bo1_animcmd_debug 1`; no behaviour change while 0.

Server (`src/game_sp/g_anim_commands_sp.cpp`):

- `bo1_animcmd_store: time ... ent ... type ... anim ... name ... root ... rootname ...
  stored w/t/r (from w/t/r) flags start seq` - one line per stored actor command, with
  the exact values the client will decode.
- `bo1_animcmd_svstall: t ... ent ... frozen ... moved ... anims ...` - the server tree
  of a live moving actor whose weighted leaf times stop advancing (the counterpart of
  the client detector), followed by `bo1_animcmd_stallleaf`/`bo1_animcmd_chain` lines.

Client (`src/cgame_mp/cg_anim_commands.cpp`):

- `bo1_animcmd_stall` now prints each last command with type, resolved anim name,
  root name, weight, rate and flags (not only `startTime:type`).
- `bo1_animcmd_stallserver` plus server-tree `stallleaf`/`chain` lines on a listen host.
- `bo1_animcmd_chain` dumps every leaf-to-root info node of a stalled tree:
  `weight/goal/goalTime/rate/time/oldTime/cycle/parent/flags`, which is how the
  0-weight `body` parent was found.

`G_SP_ProbeServerAnimStalls()` is called once per server frame from the zombie anim
pass in `src/game_mp/g_main_mp.cpp`; it returns immediately unless the debug dvar is on.

## Validation

### Control (broken build, 2026-11-29T14:57:27Z)

Same harness and flags as the fixed runs, 15 min (`AutoQuitMs 900000`):

| run | client stalls | server `svstall` | `root_equals_anim` drops | first stall |
|---|---:|---:|---:|---:|
| `build\run\t52-fight-diag2a` | 28 | 0 | 40 (log cap) | t=224398 ent 857 |
| `build\run\t52-fight-diag2b` | 27 | 0 | 40 (log cap) | t=334527 ent 270 |

Both controls have the exact signature: client weighted leaf time 0 under a 0-weight
parent, server tree animating, no client command drop for the entity, and
`bo1_animcmd_stallserver` shows a different, moving leaf. The 40 `body/body` type-5
drops are the same mispairing: a command's hash resolved to `body` while its root was
`body`, while the server never stored a body/body command.

### Fixed build

15 min per run, same flags:

| run | client stalls | server `svstall` | `root_equals_anim` drops | result |
|---|---:|---:|---:|---|
| `build\run\t52-fight-diag3a` | **0** | 0 | **0** | exit 0 after 924 s |
| `build\run\t52-fight-diag3b` | **0** | 0 | **0** | exit 0 after 924 s |
| `build\run\t52-fight-final` (5 min smoke, 16:14 exe) | **0** | 0 | **0** | exit 0 after 320 s |
| `build\run\t52-fight-final2` (3 min, pre-amend `b68eeaa` exe) | **0** | 0 | **0** | exit 0 after 199 s |
| `build\run\t52-fight-final3` (3 min, `d20474e` exe, same source as final) | **0** | 0 | **0** | exit 0 after 200 s |
| `build\run\t52-fight-nacht` (5 min, owner's map `zombie_cod5_prototype`) | **0** | 0 | **0** | exit 0 after 315 s |

Full-run client drop counters: diag3a `out_of_order=42 root=0 nonleaf=0 range=0`,
diag3b `out_of_order=7 root=0 nonleaf=0 range=0`; the remaining `out_of_order` are
re-sent duplicates, and the `unresolved` counts (1636/2042) are the known prop/script
models, not zombie anims.

Store-vs-client audit (every `bo1_animcmd_hit` must have a matching
`bo1_animcmd_store` for ent/type/name):

| run | hit commands | no matching store |
|---|---:|---:|
| control `t52-fight-diag2a` | 7000 | 177 |
| control `t52-fight-diag2b` | 5918 | 208 |
| fixed `t52-fight-diag3a` | 2768 | **0** |
| fixed `t52-fight-diag3b` | 3911 | **0** |
| fixed smoke `t52-fight-final` | 365 | **0** |
| fixed smoke `t52-fight-final2` | 145 | **0** |
| fixed smoke `t52-fight-final3` (`d20474e` exe) | 122 | **0** |
| fixed smoke `t52-fight-nacht` (owner's map) | 234 | **0** |

## Files / evidence

- Code: `src/game_sp/g_anim_commands_sp.cpp`, `src/cgame_mp/cg_anim_commands.cpp`,
  `src/game_mp/g_main_mp.cpp`.
- Controls: `build\run\t52-fight-diag2a`, `t52-fight-diag2b` (broken, stalls).
- Fixed: `build\run\t52-fight-diag3a`, `t52-fight-diag3b`.
- Owner image: `dev/bugs/zombieanim.png`.
- Task 47 background: `docs/task47-zombie-anim-still.md`.

## Limitations

- The stall detector still reports harmless cases: any weighted leaf that sits under a
  0-weight group (a leftover leaf from a superseded animation) freezes its own time and
  contributes to the signature. The 0-weight parent in the chain is what distinguishes
  the real freeze; the chain dump now prints it.
- `MSG_WriteAnimCommand` still sends the type-5 `root` as a raw 11-bit tree index for
  roots other than 0/3. Body is index 3 in both trees, and all zombie script roots
  observed are body, so this was not involved here; a future custom-root feature must
  send the root by name too.
- The client still builds its own tree from the cgame script set plus the Task 23/47
  seeds. If a future map names a different set, the name hashes keep working but the
  raw root index rule above remains a caveat.
- Save restore is not covered: `commandAnimHashes` is not part of the 44-byte record,
  and `SV_SP_WriteAnimCommands` re-derives it from `g_entities[ent].pAnimTree`, which is
  NULL for SP actors (their tree is the actor bank slot). Zombie mode does not use the
  SP save path; this needs its own fix if it ever does.
