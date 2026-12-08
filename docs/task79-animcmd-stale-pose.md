# Task 79 - client actor pose hold (`bo1_animcmd_stall`) on Moon/Temple

Status: IN PROGRESS (2026-12-08, stock Windows client + stock Windows server).

Build: `BO1Zombies.exe` banner `2026-12-08 20:32:26` (`d1a1814-dirty`),
SHA256 `BA4B957BCCE2E5E4A6369F83BB3BF74AEDB91B71E9D8E13E04929F06AA280467`;
`bo1zombies_dedicated.exe` (built `2026-12-08 20:32:39`) SHA256
`F4AED8ACF1C80531ABCCE150B43602B815FBC7ADD73849256B56021D908F6CA7`.
All runs use the stock server (`BO1Zombies.exe +set dedicated 1`), ten headed
`/god` clients at 12 fps, `bo1_animcmd_debug 1` on the clients and the server,
`bo1_animstall_ms 500` on the server; no windowplayer.

## Symptom

Phase 2 logged `bo1_animcmd_stall` on every client (Moon 323 lines, max
7.55 s; Temple 425 lines, max 11.95 s; Kino/Pentagon/Coast similar). Two
shapes:

1. **Detector false positive.** The weighted-leaf dump was
   `attack:1.00:1.000, ai_zombie_idle_base:1.00:0.000, ai_zombie_idle_v1:1.00:0.000`.
   The idle leaves sit under the inactive `exposed_modern` branch (goal/current
   weight 0). `XAnimGetWeight` returns the leaf's **own** weight 1 while its
   parent is 0, so the idle leaves never advance and the detector's
   `finished` test never became true. The visible pose was only the finished
   attack end frame (a legitimate one-shot hold).
2. **Genuine stale pose.** A newer `T4 ai_zombie_sprint_v1/v2` (Moon) or
   `T4 ai_zombie_walk_v4` (Temple) command was parsed while the client tree
   still had `ai_zombie_attack_*` at weight 1/time 1.0. The server log for the
   same group is `T1 body`, `T1 combatrun`, `T5 combatrun root=body`,
   `T4 sprint/walk`; the client ring had the group but the tree never took it.

## Root causes

1. `ResolveAnimHash` returned 0 both for "hash not in this tree" and for the
   tree's **root** node (index 0). The only named unresolved hash on the
   Phase 2 cells is FNV-1a("root") = 553455173; every `ClearAnim(%root)`
   type-1 command was counted `unresolved` and skipped. The client lost the
   server's root clear on every script stop.
2. `CG_ResetActorEntity` runs for every actor on every packet-entity pass
   (`CG_AddPacketEntities`, after `CG_SP_ReplayAnimCommands`). It forced
   `ai->dobjDirty = 1`, cleared the actor tree and rebuilt it from only the two
   buffered snapshots. Once the newest sprint/walk group aged out of that
   window, an older attack still in it was applied last and stayed at weight 1.
3. The client runs at 12 fps while the server sends more snapshots per frame.
   `CL_SP_GetAnimCommands` copied only the commands parsed from the snapshot
   being read; commands from intermediate snapshots were parsed into the ring
   but never copied into a batch, so `CG_SP_ReplayAnimCommands` never applied
   them. The server had already acked them and stopped re-sending.

## Fix (client only)

- `src/cgame_mp/cg_anim_commands.cpp`
  - `ResolveAnimHash` returns a distinct `kAnimHashNotFound` sentinel, so
    root (index 0) resolves and `ClearAnim(%root)` applies.
  - The client `bo1_animcmd_stall` signature and stalltree use
    `G_SP_MeasureEffectiveWeight` (share of the final pose), so zero-weight
    inactive branches are ignored; `finished` now means the visible leaves are
    finished. A finished hold is only suppressed when the newest parsed
    positive-weight pose command is the same animation family
    (attack/move/idle/death) that is still visible; a newer sprint/walk that
    did not take over the tree is still reported (`unapplied=1`).
  - `CL_SP_GetAnimCommands` appends every command parsed since the previous
    read (cumulative ring cursor) to a per-client pending list; the frame
    replay drains that list, so commands from intermediate snapshots are not
    lost. Un-appliable entries (no DObj yet, future command) are kept and
    retried instead of being discarded.
  - The actor entity-reset replay merges both buffered lists in startTime
    order (`ReplayEntityMerged`), so a late older attack cannot land after a
    newer body clear.
- `src/cgame_mp/cg_actors_mp.cpp`
  - `CG_ResetActorEntity` no longer forces `dobjDirty` or clears/replays the
    tree every frame. `CG_UpdateActorDObj` still rebuilds on a model/tree
    change; the tree is cleared and replayed only when the DObj/tree is new or
    replaced. The existing per-entity replay watermark applies new commands to
    the persistent tree.

## Validation

| cell | build | in-world | client `bo1_animcmd_stall` | max held | unresolved | out_of_order | server `bo1_animstall` | result |
|---|---|---|---:|---:|---:|---:|---:|---|
| Moon before (phase 2) | 2026-12-08 earlier | 8 min | 323 | 7.55 s | 553455173/root | 0-18 | 0 | stale attack class present |
| Moon diag (before fix) | 19:36 | 3 min | 98 | 6.6 s | 1134 | 0 | 0 | 8 sprint/attack, 90 finished-hold false positives |
| Moon after | 20:32 | 3 min | **0** | - | **0** | **0** | **0** | PASS; 10/10, 0 deaths/Com_ERROR/asserts, exit 0 |
| Temple before (phase 2) | 2026-12-08 earlier | 8 min | 425 | 11.95 s | root | - | 0 | `T4 walk_v4` vs attack class |
| Temple after | 20:32 | 3 min | **0** | - | **0** | **16** | **0** | PASS; 10/10, 0 deaths/Com_ERROR/asserts, exit 0 |

Moon after (`moon-fix6-20261208-203316`): ten headed `/god` clients,
lobby 131 s, 3.0 in-world minutes, 21 max zombies, 0 player deaths,
0 Com_ERROR, 0 server/client asserts, exit 0; server `bo1_animstall` 0,
client `bo1_animcmd_drops unresolved=0 out_of_order=0` on all ten clients,
`bo1_animcmd_watch actors=20 weighted=20`; audit `verdict=PASS`, ping
25/30.9/39 ms, 0/40 rows at 999, interrupted 0, animtree 1043/1043.

Temple after (`temple-fix6-20261208-204030`): lobby 133 s, 3.0 in-world
minutes, 19 max zombies, 0 deaths/Com_ERROR/asserts, exit 0; server
`bo1_animstall` 0, client stalls 0, unresolved 0, out_of_order 16 (re-sent
window duplicates, no `bo1_animcmd_lost` lines), animtree 1007/1007, ping
26/31.5/38 ms, 0/40 rows at 999; audit `verdict=PASS`.

The only remaining hash misses are known dog-tree names (size 62), not root.

Before (Moon phase 2 8-minute cell): 323 client stall lines, max 7.55 s,
`unresolved` dominated by 553455173/root. Before (Moon 3-minute diag): 98
stall lines, 8 with a newer sprint (genuine), 90 finished-hold false
positives; 1134 unresolved root commands.

## Limitations

- The detector reports a real finished one-shot held while a newer move
  command of a different family is pending; same-family variant regressions
  (e.g. an older attack variant after a newer attack) are treated as an
  intended held end pose.
- The entity-reset rebuild uses the two buffered snapshots; a brand-new tree
  can only be populated from what the server still re-sends, as before.
- The pending replay list keeps commands that could not be applied yet
  (`no_dobj`); 140 such entries were retried on Moon during spawn/visibility
  changes, with no stalls.

