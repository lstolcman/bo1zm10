# Task 47 — rare "zombie anim is STILL" on host and joined client

Status: **DONE for the two proven command-loss defects, PARTIAL for the exact owner report**
(the freeze itself did not reproduce on demand; see "What is not proven"). Spec:
`dev/tasks/task47-zombie-anim-still/task47-zombie-anim-still.md`.
Build `BO1 6a7701b-dirty 2026-11-28T09:55:32Z Release Win32`, `build\Release\BO1Zombies.exe`
11,618,304 B, SHA-256
`02E8872FD95913045BD7FA41F016FFA8295B54B42D425F9CB2FC2177F956520F`.
Branch `main`, one commit, **not pushed** (owner-away policy).

## Symptom

Owner report (2026-11-28): rarely a zombie's animation freezes in place, seen on the
listen-server host **and** on the joined client. Positions keep updating: the body is
where the server puts it, the pose does not move. Follow-up to Task 23 (client actor
tree 824 -> 860 on Nacht) and Task 39 (actor trees built on freed front-end memory).

## What the report turned out to be, in one line

A zombie's whole animation *transition* (`%body` clear, `%combatrun` clear, the
`%combatrun` knob, the walk knob) is a set of commands with **one** server timestamp.
Any client that had already replayed *any* command for that entity at or after that
timestamp dropped the whole set, permanently. Host and client each drop independently,
but they drop the *same* set in the same conditions (a spawn/PVS transition), so the
same zombie looks frozen on both ends.

## Instrumentation (new, permanent, off by default)

`bo1_animcmd_debug` (bool, default 0, flags 0), registered in `G_InitDvars`
(`src/game_mp/g_main_mp.cpp`) and `CG_RegisterDvars` (`src/cgame_mp/cg_main_mp.cpp`).
No game behaviour changes while it is 0.

Server (`src/game_sp/g_anim_commands_sp.cpp`):

| line | meaning |
|---|---|
| `bo1_animcmd_pool: time T records 1024 used U protected P free F deferred D cursor C` | pool headroom every 5 s of level time (`deferred` sums all 32 client slots, so it can read 1024 after a client has left; while a client is connected it read 0) |
| `bo1_animcmd_fail: time ent eType type anim name used protected deferred` | `G_StoreAnimCommand` found no slot (the `T-Pose potential` path) |
| `bo1_animcmd_late: client ent type name cmdtime now lag` | a command deferred because the entity was outside that client's snapshot is sent now, older than the send window |
| `bo1_animcmd_lowrate: time ent eType type name weight rate` | a goal-weight rate the wire codec would quantize to 0 |

Client (`src/cgame_mp/cg_anim_commands.cpp`):

| line | meaning |
|---|---|
| `bo1_animcmd_drop: t ent reason type anim name cmdtime watermark` | one command not applied, `reason` = `out_of_order` / `no_dobj` / `no_tree` / `unresolved` / `root_equals_anim` / `index_nonleaf` / `index_range` (first 40 of each) |
| `bo1_animcmd_drops: time read replay watermark out_of_order=.. ..` | the same counters every 10 s |
| `bo1_animcmd_stall: t ent eType frozen moved origin anims lastcmds` | a client actor tree whose weighted leaf times did not advance for >= 1 s (`lastcmds` = the parse ring's last commands for that entity) |
| `bo1_animcmd_lost: t ent cmdtime dropped origin anims` | an `out_of_order` drop for an entity that had never applied any command, and no other command arrived within 2 s |
| `bo1_animcmd_rate0: t ent type anim name weight rate cmdtime` | an applied goal-weight command whose **wire** rate is exactly 0 (a frozen node: `DObjUpdateClientInfo` advances by `frametime * rate`) |
| `bo1_animcmd_watch: t actors weighted drops ooo/unresolved` | 30 s heartbeat so a silent detector can be told from a dead one |

## Build and control

- Build log `%TEMP%\opencode\t47-build-1.log`, exit 0, only the pre-existing header
  C4359 / libC4369 / LNK4099 warnings (`main` has no Task 41 suppression).
- Task 23 control on this build:
  - `zombie_pentagon`, pure client: `bo1_animtree_preload 0` ->
    `bo1_actoranims: size 912`; `bo1_animtree_preload 1` ->
    `bo1_animtree_check: size=928 pureclient=1`, `resolved=38/38`, server tree 928
    (`bo1_actoranims: size 928`).
  - `zombie_cod5_prototype` (the map of the original Task 23 measurement):
    preload 0 -> 824 nodes, `resolved=3/38`; preload 1 -> **861** nodes,
    `resolved=38/38`, server 860. The 35th seed name exists in the shared
    `generic_human.atr` but Nacht's scripts never name it, so the client now carries
    one **extra unused node** on that map (Task 23 measured 860 = 860 with the 34-name
    list). Nothing indexes across realms (the wire is name-hashed), so this is
    harmless; it is the price of one map-independent seed list.

## Hypotheses, one by one

### 1. Anim-command pool exhaustion — REJECTED

The 1024-record ring was never close to full. `bo1_animcmd_pool` peaks:

| run | actors | `used` / 1024 | `protected` | `deferred` | result |
|---|---:|---:|---:|---:|---|
| 200 s soak, host+client, r1-r2 | 9 | 17 | 0 | 0 | no `T-Pose potential` |
| 250 s soak, host+client, r1-r2 | 7 | 31 | 1 | 0 | no `T-Pose potential` |
| 480 s soak, host only, r1-**r6** | 17 | **47** | 2 | 0 | no `T-Pose potential`, no `bo1_animcmd_fail` |
| 397 s soak, host only, r1-r5 | 15 | 41 | 0 | 0 | no `T-Pose potential` |

That is ~2-3 records per live zombie; 24 live would need about 60-70 of 1024. The
spec's fix (raise the four server arrays and the client caps) is therefore **not**
applied: it would only move a limit that was never reached. The headroom probe is kept
so the later more-zombies work can measure 28/32/48/60 live
(`todos/feature/zombie-live-cap-and-actor-pool.md` has the caveat and the numbers).

### 2. Client-side drops — CONFIRMED (two defects, both fixed)

**(a) The replay watermark was global instead of per entity.** `Replay` in
`src/cgame_mp/cg_anim_commands.cpp` dropped a command when
`command.startTime < client.lastTime`, where `lastTime` was the highest `startTime`
applied for **any** entity, and `CG_SP_ReplayAnimCommands` added **+1** after every
pass. A zombie's transition set stored in tick T is re-sent in the next snapshot(s);
if *any* other command had already been applied at T (or the same entity's own set was
applied in the previous pass), every command of the set with `startTime == T` was
dropped as "out of order" and never applied — the entity kept its previous pose.

Evidence, joined client, `/god` headed host, 3-minute soak (build above):

```
bo1_animcmd_drop: t=56741 ent=856 reason=out_of_order type=1 anim=3 name=body cmdtime=56550 watermark=56550
bo1_animcmd_drop: t=56741 ent=856 reason=out_of_order type=1 anim=829 name=combatrun cmdtime=56550 watermark=56550
bo1_animcmd_drop: t=56741 ent=856 reason=out_of_order type=5 anim=829 name=combatrun cmdtime=56550 watermark=56550
bo1_animcmd_drop: t=56741 ent=856 reason=out_of_order type=4 anim=879 name=ai_zombie_walk_v3 cmdtime=56550 watermark=56550
```

Pre-fix (same harness, `zombie_pentagon`, 1 player, 240 s): the joined client counted
`out_of_order=20`, including one complete four-command set for ent 854
(`body` + `combatrun` clear + `combatrun` knob + `ai_zombie_walk_v9` type 4) at
`t=50695 cmdtime=50550 watermark=50551` — the +1 is visible in the log.

**(b) The pure client's actor tree was one node short on pentagon.** The Task 23 seed
list had the 34 leaves Nacht needed; pentagon's scripts also name
`ai_zombie_quad_jump_down_vent`, so the client tree was 927 against the server's 928
(`bo1_animtree_name` dumps diffed name by name: exactly one name in the server's list
and not in the client's). A command for that anim could never resolve on a pure client.
The name is now the 35th entry of `s_clientActorExtraAnimNames`
(`src/cgame_mp/cg_main_mp.cpp`): client 928 nodes = server 928, `resolved=38/38`. On
Nacht the same seed makes the client 861 against the server's 860 (one extra unused
node; see the control results below).

### 3. Task 39's remaining static cases — no evidence

Across every run (`out_of_order`, `index_nonleaf`, `index_range` counters):
`nonleaf=0`, `range=0`. The only `root_equals_anim` drops are the Task 23 type-5
`%body` KnobAll commands that name their own root (anim 3 == root 3), which are
correctly dropped instead of asserting.

### 4. Tree/asset validity after join — checked, one gap fixed (2b)

`bo1_animtree_check: resolved=38/38` needs a node **and** its `XAnimParts`, so the
seeded nodes are playable, not name-only stubs. The only remaining
`not in this tree` hashes are `553455173` and `4170491632`; neither is a
`generic_human` node name (checked by FNV-1a over all 882 created server names), and
they are commands for script models/props whose client DObj uses another `.atr`
(e.g. ent 152). They are not zombie anims.

## Fix

| file | change |
|---|---|
| `src/cgame_mp/cg_anim_commands.cpp` | `ClientCommands` carries `entityTime[MAX_CL_ENTNUM]`. `Replay` compares a command with **its own entity's** watermark and, after each pass, holds every replayed entity one tick ahead (`entityTime[ent] = max(startTime) + 1`) so a re-sent send window is not applied twice. The old global `++client.lastTime` in `CG_SP_ReplayAnimCommands` is gone (`client.lastTime` stays as the informational max). |
| `src/cgame_mp/cg_main_mp.cpp` | `ai_zombie_quad_jump_down_vent` added to `s_clientActorExtraAnimNames`; `bo1_animcmd_debug` registered beside `bo1_animtree_preload`. |
| `src/game_sp/g_anim_commands_sp.cpp` | `bo1_animcmd_debug` diagnostics: pool headroom, store failures with ent/eType/name, late deferred sends, low server rates. No behaviour change. |
| `src/game_mp/g_main_mp.cpp` | `bo1_animcmd_debug` registered (bool, default 0). |

Why this is safe: the per-entity watermark only changes behaviour for commands that
are **newer than everything that entity has replayed** (those are now applied instead
of dropped) and still drops anything older (a re-sent window or a superseded command),
so per-entity ordering, `done[]` de-duplication and the one-tick suppression are
preserved (`cg_anim_commands.cpp`, `Replay`). No wire change: `AnimCommand.index` is
still not written (`src/qcommon/msg_anim_commands.cpp`), the save record stays 44
bytes, and the MP path does not run these functions (`zombiemode` gate).

## Validation

### Headless (`tools\headless.ps1 -Client` listen host + headless pure client, loopback, private desktops)

| run | what | result |
|---|---|---|
| `build\run\task47-ctl0/ctl1` | Task 23 control, preload 0/1 | 912 / 928 nodes |
| `build\run\task47-base2-{host,guest}` | pre-fix, 240 s, `bo1_measure`+`bo1_animcmd_debug` | guest `out_of_order=20` (incl. the 4-command set), host 0 |
| `build\run\task47-fix2-*`, `task47-final1-*`, `task47-ver-*` | post-fix, 250 s | guest `out_of_order=0` (fix2/final1) / 12 duplicate re-sends (ver), host 4 duplicate re-sends, `T-Pose=0`, no `bo1_animcmd_stall`/`lost`/`rate0`, tree 928, `resolved=38/38` |
| `build\run\task47-fight-only`, `task47-fight-long`, `task47-rateprobe` | host-only `bo1_testclient_fight`, rounds 1-6, 180-480 s | pool peak 47/1024, 6 `start_of_round` lines (r1-r6), exit 0, no `T-Pose`, no `bo1_animcmd_fail` |

Post-fix `out_of_order` lines are re-sent duplicates: the same entity had already
applied a command at that timestamp in the previous pass and its pose is animating
(e.g. `bo1_animcmd_lost ... anims ai_zombie_walk_v3:1.00:0.481` in the first headed
build, which is why the loss probe now only watches entities that never applied
anything).

### Headed 800x600, `/god`, late join, 3-minute soak (the owner's flow)

`%TEMP%\opencode\t47-god-anim-still.ps1` (adapted from `t39-join.ps1`/`t41-god-soak.ps1`):
host `+devmap zombie_pentagon`, `fs_mods "kbcoop task8shots task10lobby"`,
`net_port 3074`, `sv_maxclients 10`, `bo1_expectedplayers 1`, `sv_cheats 1`,
800x600; `/god` typed with SendInput after `bo1_waitnames: hidden` +2 s and confirmed by
the `]/god` echo; +20 s a log-only headless client joins `127.0.0.1:3074`, then 200 s
of soak.

- `/god` echo: confirmed on the first attempt.
- Join: client `CL_InitCGame: 15.7-15.9 s`, host `task8_probe ... n=2` ~32 s after the
  client started, host `Going from CS_CONNECTED to CS_CLIENTLOADING` then the round.
- Host (run b, final build): health 100 on every probe (`/god` holds), 0 health drops,
  0 `task8_hurt` lines, 0 `bo1_playerdamage`, no `Com_ERROR`, no assert, exit code 0;
  0 `T-Pose potential`, 0 `bo1_animcmd_fail`, pool `used 31 / protected 0` at t=270 s.
- Client (run b): exit code 0 (its own `/quit` 185 s after `CA_ACTIVE`), no assert, no
  `Com_ERROR`; `bo1_animtree_check: size=928`, `resolved=38/38`; no
  `bo1_animcmd_stall`, no `rate0`, no `lost`; 44 host / 7 client `out_of_order`
  duplicates (re-sent send window, poses animating); the only `not in this tree`
  hashes are the two non-zombie prop hashes above.
- Crashdumps: no new report while running, none 15 s after exit (both runs).

JPGs (`docs\shots\`, 800x600, sampled-colour checked, copies in `%TEMP%\opencode`):
`task47-god-anim-{a,b}-30s.jpg`, `-90s.jpg`, `-180s.jpg`.

## What is not proven, and what is left

- **The reported freeze was not reproduced on demand.** ~40 minutes of headless soak
  (rounds 1-6, up to 17 live actors) and two 3-minute headed `/god` + join soaks
  produced no `bo1_animcmd_stall` on an entity that was moving with a *broken* state
  from a lost command. The fix removes the only proven per-client command-loss path
  and makes the client tree exactly the server's; it cannot be claimed with certainty
  to be the owner's exact freeze.
- **One unexplained stall was observed** in the 480 s host-only run: ent 802 slid
  ~250 units over 11.6 s with `anims ai_zombie_walk_attack_v1:1.00:1.000,
  ai_zombie_walk_v9:1.00:0.000` and **no new server command after `229700`**
  (`bo1_animcmd_stall` t=232321..244992, `lastcmds 229700:5,229700:1,229500:5,229500:1`).
  Nothing was dropped for that entity (`out_of_order=0`, `T-Pose=0`), so this is the
  *server* not storing new commands for an actor it keeps moving — an actor /
  anim-script state question, not the snapshot command transport. It did not recur in
  the later 397 s run. Worth a future task if the owner sees it again.
- The pool is **bigger in headroom than needed at 24, but still finite**; raising the
  live cap must re-measure `used + protected` (caveat appended to
  `todos/feature/zombie-live-cap-and-actor-pool.md`).
- `bo1_animcmd_lost` is a heuristic (an out-of-order drop with no later command within
  2 s for an entity that never applied anything); treat a single line as a candidate.
- Two known crash-ledger entries were reproduced, not caused: the
  `cscr_stringlist.cpp(142)` teardown assert when a headless `-Client` host quits with
  a client still attached (`20261128-102201`, `-102818`, `111034`, `112655`), and one
  new test-harness-only crash `20261128-095811`: `G_SP_HeadlessFightCommand`'s point
  trace reaches a **second (remote) player** entity and dies in
  `CM_PointTraceToEntities_r -> G_DObjCalcPose -> G_PlayerController ->
  BG_Player_DoControllersSetup` (`0xC0000005` at `0x004E0798`). It needs
  `bo1_testclient_fight` on a host with a joined player; a host-only fight run (180 s,
  480 s, 397 s) is clean. Not a shipped-path crash, but it blocks "fight + client"
  soaks until someone maps the player DObj in that trace.
- **New, unrelated assert seen once (needs triage):** report `20261128-111333` is the
  **listen host** on `zombie_cod5_prototype` asserting
  `cg_snapshot_mp.cpp(1210): ci->attachedVehEntNum != 0` in `CG_SetNextSnap` at
  26.5 s level time, immediately after the joining client's gamestate had been
  dropped and resent ("dropped gamestate, resending"). It is a clientinfo/vehicle
  field for a second player, not an anim-command path (this task's changes are client
  anim-command replay and the actor animtree seed), and it did not occur in any
  pentagon run with the same 2-player join. Probably an early-join clientState race
  worth its own task.
- `bo1_animtree_preload` seeding is now 35 names; on maps whose scripts name fewer
  anims the client may create one extra unused node (measured: Nacht 861 against the
  server's 860). Nothing indexes by index across realms (the wire is name-hashed), so
  this is harmless.

## Files / evidence

- Code: `src/cgame_mp/cg_anim_commands.cpp`, `src/cgame_mp/cg_main_mp.cpp`,
  `src/game_sp/g_anim_commands_sp.cpp`, `src/game_mp/g_main_mp.cpp`.
- Docs: this file, `docs/shots/task47-*.jpg`,
  `todos/feature/zombie-live-cap-and-actor-pool.md` (caveat).
- Logs: `build\run\task47-{ctl0,ctl1,nacht0,nacht1,nacht2,base2,fix2,final1,ver,fight-only,fight-long,rateprobe,headed-a,headed-b}-*`,
  `%TEMP%\opencode\t47-*` (build log, harness scripts, run summaries).
