# Task 47 - rare "zombie anim is STILL" on host and joined client

Status: **TO BE STARTED** (2026-11-28).
Repo: `C:\dev\projects\github\bo1zm10`

Source: extracted from the `PLAN.md` entry 47 during the doc-only task
registry migration (2026-11-28). This file is now the authoritative spec;
`PLAN.md` no longer carries task specs or status.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md` and the
"Current state" block of `handoff.md` before editing. Do only this task; the
queue and dependency order are in `dev/tasks/README.md`.

**Task 47 - rare "zombie anim is STILL" on host and joined client**
(**TO BE STARTED**, 2026-11-28). Owner report: rarely a zombie's animation
freezes in place, observed on both the listen-server host and the joined
client. Follow-up to Task 23 (`c5422d5b`: a pure client builds the full
860-node `generic_human` tree) and Task 39 (`3ab4d31`: actor trees built on
freed front-end memory, script-mover index assert). Fix it on the current
tree at the current 24-live cap: do NOT change `zombie_ai_limit`,
`bo1_mod_maxactors`, `mods/spawnrate` or `mods/horde` defaults here (Task 13
deliberately kept the retail 24 cap).

**Leading hypotheses (prove before changing anything):**
1. Anim-command pool exhaustion. `G_StoreAnimCommand`
   (`src/game_sp/g_anim_commands_sp.cpp:202-261`) uses a 1024-slot ring
   (`commands[1025]`, `commandAnimHashes[1025]`, `references[1025]`,
   `deferred[32][1025]` at `:32-37`). When no slot is free it logs
   `G_StoreAnimCommand: T-Pose potential. No available animation slots`
   (`:260`) and returns `-1`; callers still apply XAnim with `cmdIndex = -1`
   (`src/game_sp/g_scr_sp_anim.cpp:109,209`, `src/game/actor_scripted.cpp`),
   so the server pose can stick and no command reaches the client.
   Clear/knob slots stay protected until every client acknowledges
   (`AcknowledgedTime` `:64`, `G_AnimCmdRefCount` `:74`) and are deferred
   when the entity is out of a client's snapshot
   (`SV_SP_WriteAnimCommands:475-493`), so 24 live zombies plus a slow/late
   ack can fill the ring.
2. Client-side drops: an unresolved name hash (`553455173` is already known
   to be in neither tree), `ResolveAnimHash` returning 0
   (`src/cgame_mp/cg_anim_commands.cpp:54-94`), the type-5 `anim == root`
   guard (`:242`), an index-encoded non-leaf landing on a leaf (`:228`),
   the `parsed.count == 1024` overflow (`:318`) or the 4096 ring (`:39`).
3. Task 39's remaining static cases: a zombie script mover with
   `animtreeIndex` gets no tree on a network client; a non-zero dog-tree
   index is unresolved.
4. Tree/asset validity after join (`CG_SP_GetActorAnimsForClient`) or the
   6000-xanim cap.

**Steps:**
1. Build current `main`; record banner/exe hash; re-run the Task 23 control
   (`bo1_animtree_preload 0/1`: 824 -> 860 nodes, `resolved=37/37`).
2. Headless first: dedicated/listen host + pure client on loopback, private
   desktops, separate `fs_h`, `bo1_expectedplayers 1`, `bo1_measure 1`,
   `bo1_measure_animents 1`; confirm a clean baseline (no T-Pose log, no
   `not in this tree`, no assert).
3. Headed reproduction (the owner's flow): adapt
   `%TEMP%\opencode\t39-join.ps1` into
   `%TEMP%\opencode\t47-god-anim-soak.ps1`. Host 800x600,
   `+devmap zombie_pentagon`, `fs_mods "kbcoop task8shots task10lobby"`,
   `net_port 3074`, `sv_maxclients 10`, `bo1_expectedplayers 1`,
   `sv_cheats 1`; wait for `bo1_waitnames: hidden`, +2 s, type literal
   `/god` via SendInput and check the `]/god` echo; +20 s start a client
   and send `/connect 127.0.0.1:3074` in its console (client log-only per
   the one-headed-client rule). Soak **at least 3 minutes** into round 2+
   with the AI cap reached, sampling every 250 ms.
4. Instrument both ends under `bo1_measure` (temporary probes, dvar-gated
   or removed before commit): server in-use/protected/free command counts,
   each `G_StoreAnimCommand` failure with entnum/eType/anim name, deferred
   counts per client, per-entity weighted leaves; client tree pointer/size,
   every skipped command with reason, `bo1_anim_snapshot` read/replay/
   watermark. On a freeze, dump that entity's server and client anim name /
   weight / time and last N commands, aligned on server time. Compare both
   ends to localize which side drops the command.
5. Minimal fix for the confirmed cause. If the pool exhausts, raise all four
   server arrays together and the **matching client caps**
   (`SnapshotCommands.commands/hashes/done[1024]`, the `parsed.count == 1024`
   check and `ring[4096]` in `src/cgame_mp/cg_anim_commands.cpp:28-41`);
   `AnimCommand.index` is not written to the wire
   (`src/qcommon/msg_anim_commands.cpp`) and the save record stays 44 bytes,
   so wire/save layouts are unchanged. Keep a permanent headroom diagnostic.
6. Verify headless first (including a forced-stress variant if exhaustion is
   confirmed: many zombies, multiple rounds, delayed client ack), then
   headed 800x600 with `/god` + join + 3-minute soak. Assert the freeze is
   gone, `resolved=37/37`, no `T-Pose potential`, no `not in this tree`, no
   assert/`Com_ERROR`/new crash folder, exit 0. JPGs at ~30/90/180 s after
   join.
7. **Durable notes for the later more-zombies work:** the docs must record
   the exact symptom, conditions, root cause (`file:line` + log lines), fix,
   before/after numbers, JPG paths and limitations ("the pool is bigger,
   not infinite"). Append a caveat to
   `todos/feature/zombie-live-cap-and-actor-pool.md` (REFERENCE ONLY - do
   not change any `bo1_mod_maxactors`/`spawnrate`/`horde` default and do not
   promote the item): raising the live-AI cap increases anim-command
   traffic and can fail with frozen anims when the pool exhausts; measure
   headroom at 28/32/48/60 live with the new probe before raising the cap.
   Put short pointers in `handoff.md`, `PROGRESS.md` and this entry.

Evidence: `docs/task47-zombie-anim-still.md`, `docs/shots/task47-*.jpg`
(800x600, plus `%TEMP%\opencode` copies), logs under `build\run\task47-*`,
`handoff.md` and `PROGRESS.md` updated; one detailed commit message then
push to origin.

---

## Result / detailed summary (fill after implementation)

Status: **DONE 2026-11-28** for the two proven command-loss defects; **PARTIAL** for the
exact owner report (the freeze itself did not reproduce). Full write-up:
`docs/task47-zombie-anim-still.md`.

- Build `BO1 6a7701b-dirty 2026-11-28T09:55:32Z Release Win32`, 11,618,304 B, SHA-256
  `02E8872FD95913045BD7FA41F016FFA8295B54B42D425F9CB2FC2177F956520F`. One commit on
  `main`, not pushed.
- **Pool exhaustion (hypothesis 1): rejected by measurement.** `bo1_animcmd_pool`
  peak 47 of 1024 records at 17 live actors (round 6, 480 s); 17-31 in shorter runs;
  `protected` 0-2, `deferred` 0; zero `T-Pose potential` / `bo1_animcmd_fail`. The
  1024-record arrays were NOT raised.
- **Cause found (hypothesis 2): the client replay watermark was global.** A zombie's
  transition set (`%body`/`%combatrun` clear + knobs + walk) shares one `startTime`;
  `Replay` dropped any command older than the highest `startTime` applied for *any*
  entity plus the one-tick bump, so a set the client had never applied was lost
  permanently (guest `out_of_order=20` before, including a complete 4-command set for
  ent 854 at `cmdtime=50550 watermark=50551`; 0 after, only re-sent duplicates remain).
  Fixed with `entityTime[MAX_CL_ENTNUM]` per entity; no wire/save/MP change.
- **Second defect (hypothesis 4):** pentagon's client actor tree was 927 against the
  server's 928 (`ai_zombie_quad_jump_down_vent` was not seeded). Added; now 928 = 928
  and `bo1_animtree_check: resolved=38/38`.
- Permanent diagnostic `bo1_animcmd_debug` (default 0): pool headroom, failed stores,
  late deferred sends, client drop reasons, stalled-pose and rate-0 detection.
- Validation: 250 s headless host+client soak (no T-Pose, no stall/lost/rate0, tree
  928/38-38), 180/397/480 s host-only fight soaks (rounds 1-6), two headed 800x600
  `/god` + late-join 200 s soaks (exit 0 both sides, `/god` echoed, host health 100,
  no assert/Com_ERROR/new crash folder), JPGs `docs/shots/task47-god-anim-b-{30,90,180}s.jpg`.
- Limitations: the owner's exact freeze did not reproduce; one unexplained 11.6 s stall
  with **no new server command** for ent 802 (post-fix, not a drop) is recorded for a
  future actor/anim-script task; `bo1_testclient_fight` crashes when a remote player is
  in the world (test harness only, report `20261128-095811`); the known
  `cscr_stringlist.cpp(142)` teardown assert still happens when a headless `-Client`
  host quits with a client attached.