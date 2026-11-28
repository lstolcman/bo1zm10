# Zombie live cap, actor pool and per-player density (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records an option that can be added later. It is **not** a task, not a
> bug, and not part of any task set. When running the project task list (PLAN.md,
> PROGRESS.md, handoff.md), skip `todos/`. Do not change `zombie_ai_limit`,
> `bo1_mod_maxactors`, `mods/spawnrate` or `mods/horde` defaults because of this
> file; Task 13 deliberately kept the retail 24 cap.
>
> Promote an item from here into a real task only after an explicit user decision.

## Why this exists

A recurring question: does the port scale zombies from 4 to 10 players, and why is
`24` still the number in `SetAILimit(24)` / `zombie_ai_limit 24`? Does the 32-slot
actor pool block more AI? What would 48 or 60 live cost?

Short answer:

- `24` is a **script-level live-AI cap** (zombies alive at the same time), not the
  map total and not the actor pool.
- The **round budget** scales with players and round and is already 88 at 10p
  round 6.
- The **actor pool** is 32 slots (`MAX_ACTORS_RETAIL`); 24 zombies leave 8 slots for
  dogs, monkeys, the thief and specials.
- Above 32 live actors needs `bo1_mod_maxactors`, a matching value on every client,
  and a bandwidth test. It is not blocked by a bug; it is a deliberate limit.

Measured evidence: `docs/task13-scaling.md` (10p dedicated run, rounds 1-6,
snapshot/bandwidth, 6/8/10 Tab layout).

## What the 24 actually is

The patch zone sets it once (`_zombiemode.gsc:82-87`):

```
level.zombie_ai_limit = 24;
SetAILimit( level.zombie_ai_limit );
```

`round_spawning` waits while `get_enemy_count() >= level.zombie_ai_limit`
(`_zombiemode.gsc:3196`). `SetAILimit` is the engine-side actor gate
(`g_scr_sp_entity.cpp:447-454`, 0..`MAX_ACTORS`); the script gate is what throttles
spawning.

So `24` means: at most 24 zombies alive at once. Extra zombies stay in
`level.zombie_total` (the remaining-spawn counter `zt`) and spawn as the live ones
die. Task 13 measured this directly at 10p r6: 24 alive, 64 left, and a 20 s drain
moved `zt` 64 -> 52 while the live count stayed at 24.

## The round budget does scale

Retail formula (`_zombiemode.gsc:3141-3175`):

```
max = zombie_max_ai 24 + int((players - 1) * 6 * multiplier)
multiplier = max(1, round_number / 5)        // float division
if round_number >= 10: multiplier *= round_number * 0.15
budget = int(max * round_factor)             // r1 .25, r2 .3, r3 .5, r4 .7, r5 .9, r6+ 1.0
```

Live values measured in Task 13:

| players | r1 | r2 | r3 | r4 | r5 | r6 | r7 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 4 (baseline, not re-run) | 10 | 12 | 21 | 29 | 37 | 45 | 49 |
| 6 | 13 | 16 | 27 | 37 | 48 | 60 | 66 |
| 8 | 16 | 19 | 33 | 46 | 59 | 74 | 82 |
| 10 | 19 | 23 | 39 | 54 | 70 | 88 | 99 |

The 24-live cap binds at 4p r4, 6p r3, 8p r3 and 10p r3, so it is retail behavior
at every co-op size, not a 10p regression. "24 at 4p, so 48 at 8p and 60 at 10p" is
therefore not retail: 24 is a global concurrency cap, not a per-4-player allowance.
48/60 would be a new design rule ("6 live per player") and carries the costs below.

## The 32-slot actor pool

- `src/game_mp/actor_mp.h:10-11`: `MAX_ACTORS_RETAIL 32`, `MAX_ACTORS_CAP 1024`.
- `src/game/actor_spawner.cpp:124-131`: `SpawnActor` returns 0 when
  `actorCount >= g_spActorLimit`. It refuses the spawn; it does not crash.
- 24 zombies + 8 spare = room for dogs/monkeys/thief. 32 zombies = no spare.
- The real large-horde ceiling is entities, not actors: on Five the map keeps
  ~790 of 1022 entities without zombies, giving ~150-160 live. The spawner refuses
  gracefully when fewer than 32 networked entities are free
  (`actor_spawner.cpp:180-195`, `g_utils_mp.cpp:1659-1667`).

## Costs of 48 or 60 live

Assumes `bo1_mod_maxactors 64`, `horde_max_zombies 48` or `60`, 10 clients.

1. **Slots.** 48 leaves 16 for specials in a 64 pool; 60 leaves 4. Fine on Nacht
   (no specials), not fine on Five/Kino/Ascension dog, monkey or thief rounds.
2. **Every client must use the same `bo1_mod_maxactors`.**
   `actor_mp.h:16-17` derives actor-number and actor-count bit widths from
   `g_maxActors` (5/6 bits at <=32, 8/8 at <=256). The server writes with its value
   (`sv_msg_write.cpp:106`), cgame reads with its own
   (`cg_actor_model_state.cpp:54-65`). A mismatch desyncs the actor-model message.
   Only the listen-server path is proven; dedicated + pure clients above 32 is not.
3. **Do not enable `bo1_mod_netents` with clients.** It is server-only and the client
   side is not ported; `-Client` runs crash (`g_main_mp.cpp:761-765`). Without it,
   entity numbers stay 10-bit and the 32-free-entity guard keeps actors networked.
4. **Window crowding.** Retail lets 3 zombies work a barrier. `mods/horde` disables
   the retail 30 s stuck failsafe above 24 and enables its window/unjam fixes
   (`mods/horde/README.md:33, 81-104`). `mods/spawnrate` alone does not.
5. **Client cost.** Above 32, each local client uses a 6 MB skeleton buffer
   (`cl_pose_mp.cpp:9`) and must render 2-2.5x the zombies.
6. **Crash risk.** Actor/entity exhaustion is handled (refuse spawn, drop sounds/fx)
   instead of `Com_Error`. Real risks are the client/server dvar mismatch,
   `bo1_mod_netents`, and a round stalling on refused spawns (soft-lock, not a
   crash).

## Bandwidth

Measured at 24 live, 10 players, 20 snapshots/s:

- 541-682 B per client snapshot -> **108-136 KB/s** total.
- Corpse/drain peak 1,238 B -> **248 KB/s** total.
- Retail dedicated budget: `band_dedicated 2048000 / 160` = 12,800 B per server
  frame (`sv_snapshot_mp.cpp:3463`) ~= **256 KB/s** at 20 Hz, i.e. ~1,280 B/client
  at 10 clients.

Estimate (linear from the measured 24-live line, ~15 B per live zombie per
snapshot; **not measured**):

| live | per client | 10 clients, 20 Hz | vs 256 KB/s |
|---|---:|---:|---|
| 24 (measured) | 541-682 B | 108-136 KB/s | 42-53% |
| 32 (est.) | ~800 B | ~160 KB/s | 63% |
| 48 (est.) | ~1,040 B | ~210 KB/s | 82% |
| 60 (est.) | ~1,220 B | ~245 KB/s | ~96% |
| 24 corpse peak (measured) | 1,238 B | 248 KB/s | 97% |
| 48 corpse peak (est.) | ~1,900 B | ~380 KB/s | over |

Interpretation: 48 looks acceptable in steady state but crosses the budget on
corpse bursts; 60 sits on the budget before corpses. On loopback/LAN the limiter is
bypassed (`sv_snapshot_mp.cpp:2764-2780`), so a single-machine test will not show
it. On a WAN the symptom is `code_warning_bandwidthlimited` and delayed snapshots
(lag), not a crash.

## What can be added later, in order of risk

1. **24 -> 28-30, no engine change, no client changes** (recommended first trial):
   ```
   +set fs_mods horde zinfo +set horde_max_zombies 30
   ```
   or
   ```
   +set fs_mods spawnrate +set spawnrate_max_zombies 30
   ```
   Both clamp to 32 (`horde_engine_max`, `spawnrate`), set `level.zombie_ai_limit`
   and call `SetAILimit` at runtime, keeping 2-4 slots for specials.
2. **32 live**: possible but consumes the whole pool; safe on Nacht, risky on
   maps with dogs/thief.
3. **48-60 live**: needs `+set bo1_mod_maxactors 64` (or 80 with specials) on the
   host **and every client**, a map restart, a horde/entity run and a WAN bandwidth
   check. This is a design/balance change, not a fix.

If the goal is "10p feels like 4p density", the retail-correct lever is the existing
budget scaling. If more simultaneous zombies are genuinely wanted, 28-32 is the
low-risk step; 48-60 should be treated as a new mode with its own measurement task.

## Task 47 caveat: anim-command traffic and frozen anims (2026-11-28)

Raising the live-AI cap increases the traffic on the snapshot anim-command path
(`G_StoreAnimCommand` -> `SV_SP_WriteAnimCommands` -> `CL_SP_ParseAnimCommands` ->
`Replay`). Measured headroom with the new diagnostic (`+set bo1_animcmd_debug 1`, line
`bo1_animcmd_pool`) on `zombie_pentagon`, 1 player, rounds 1-6:

| live actors | anim-command records in use / 1024 | protected |
|---:|---:|---:|
| 6 | 10 | 0-2 |
| 9-10 | 17-21 | 0-2 |
| 17 (r6, 480 s run) | 47 | 2 |

So roughly **2-3 records per live zombie**; the 1024-record ring is not the limit at
retail 24. It is still finite, and a raised cap (28/32/48/60) plus slower client
acknowledgements (`AcknowledgedTime` holds clear/knob records until every client acks,
and records for entities outside a client's snapshot are deferred) is the case to
measure before changing the cap: run the same `bo1_animcmd_pool` probe and check
`used + protected` against 1024 at 28/32/48/60 live, with the client joined. A full
pool logs `G_StoreAnimCommand:  T-Pose potential. No available animation slots` and
`bo1_animcmd_fail`, and the client then holds the previous pose while the server moves
the entity.

Also note: Task 47 found and fixed a client-side loss path (the replay watermark was
global instead of per entity) and a missing pentagon anim name; raising the cap does
not change either.

## Sources

- `docs/task13-scaling.md` - measurements, cap drain, decision to keep 24.
- `docs/task12-risks.md` K2/K3/R11/R23/R26 - snapshot, actor cap, live cap.
- `src/game_mp/actor_mp.h`, `src/game/actor_spawner.cpp`,
  `src/game_mp/g_main_mp.cpp:754-765`, `src/qcommon/sv_msg_write.cpp:91-107`,
  `src/cgame_mp/cg_actor_model_state.cpp:52-67`.
- `mods/horde/README.md`, `mods/spawnrate/README.md`.
- `_zombiemode.gsc:82-87, 3141-3175, 3196` (install GSC).
