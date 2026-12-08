# Task 79 - Moon human-zombie move wedge (`script=move`, `vel=0`)

Status: DONE for the human-zombie move wedge (2026-12-08, stock Windows).

Builds:

- final engine build `2026-12-08 19:09:59` (`ed481f1-dirty` + the new file):
  `BO1Zombies.exe` SHA256 `8AACEEE91FC61B6BC91BDA856B063219D8D53AFA6257D514D88B0E48DA4574C0`;
  `bo1zombies_dedicated.exe` SHA256 `51608047E3FFD05D2E97240B4B6E87DEE6B0777208C6295B0C02D22205EADB38`.
- diagnosis builds: `18:07:46` and `19:00:38` (`ed481f1-dirty`); the 19:00 build is the
  one that skipped the velocity-2.3 actor-block case below. The final build removes
  only that speed gate plus comments/unused fields.

## Symptom (frozen Phase 2 evidence)

Moon (`zombie_moon`), stock Windows, 10 headed `/god`, 8 in-world minutes. Seven human
zombies sat in `script=move` with `vel=0` and a fixed origin for 4..45 s while their
animations kept advancing (`ai_zombie_sprint_v1/v2`, `ai_zombie_fast_sprint_01`).
`bo1_animstall` was 0 because the anim time advanced; `bo1_pathdebug` and `pathfail`
were 0 because every actor had a valid path. The longest, e=670, stayed 45 s at
`13987.7,-13950.3,-666.9`, 30 units from Player1 at `13965.7,-13971.2,-667.8`, with
the dog e=667 standing 10 units away at `13987.8,-13960.0,-665.9`.

## Diagnosis (reproduced)

Two 8-minute cells with 10 headed `/god`, `bo1_actorsnap_ms 250`, `bo1_pathdebug 1`,
`bo1_animcmd_debug 1`, `bo1_movewedge_ms 250`, `bo1_moveunstick 0`:

```
bo1_movewedge: e=700 model=c_zom_moon_militarypolice_body_bloat script=move
  anim=ai_zombie_sprint_v1 t=0.83 vel=0.3 origin=13877.7,-14040.5,-679.9
  held=2000 state=1 sub=100 am=1 mm=3 path=1 len=2 end=0
  final=13947.3,-13995.3,-677.8 goal=13947.3,-13995.3,-677.8 gr=32.0 gs=0
  look=0.71,0.71,0.00 fnext=37.3 p0=-1:13947.3,-13995.3,-677.8
  p1=1034:13911.7,-14006.4,-679.9 lnext=0 nstart=0
  close=-1 cdist=-1.0 pile=0 enemy=1 edist=83.0
  box=5.0,5.0,0.0 nd=1708 npos=13889.2,-14119.3,-679.9 ndist=79.6
  hit=9 stuck=0 gnd=0
bo1_moveprobe: e=700 dir=0.71,0.71 movehit=1/9 frac=0.00 start=1
  floors=-9999.0,-9999.0,-9999.0,-9999.0 next=-1 lineent=-1
```

The same choke appears at `13913.0,-14044.4,-679.9` in every run: final goal is
Player1 at `13947.3,-13995.3,-677.8`, path length 2, next path point is node 1034 at
`13911.7,-14006.4,-679.9`; the stationary Player9 body is at
`13897.6,-14017.7,-679.875`. `Physics.iHitEntnum` is 9 (Player9), and
`Actor_UpdateAnglesAndDelta`'s `AI_ANIM_MOVE_CODE` branch is zeroing the move while
`pCloseEnt`/dodge do not fire:

- `Actor_UpdatePlayerPush` only sets `pCloseEnt` when the player's 10%-velocity box
  `SV_EntityContact`s the actor. A stationary player has zero velocity, so the push
  box is not used.
- `Actor_GetTeamMoveStatus` only considers sentients whose velocity makes a dodge
  meaningful; a stationary player is not a dodge target.
- The player and actor 30x30x48/72 boxes can overlap on a corner even when their
  centres are 30+ units apart. The actor pushes into the stationary box with a valid
  path and a running anim, and the origin does not change.

The `floors=-9999` probe is not a hole; every forward floor probe is `startsolid` on
the player body. The path is valid on the graph but physically blocked by a body. A
second, shorter variant in the 19:00 build had `close=724 cdist=31.4 hit=724 vel=2.3`
(the actor-block variant; see Limitations).

The Phase 2 e=670 spot fits the same class: `z=-666.9` is 1 unit above Player1's
`-667.8` (the same raised platform, not a drop), Player1 is its goal, and dog e=667
sat 10 units away. It is a body block, not a low-gravity step/ledge or a goal
above/below the actor.

## Fix (engine, human zombie only except the shared frame call)

- `src/game_sp/g_sp_movewedge.cpp` (new) and `src/game_sp/g_sp_movewedge.h`.
- Registered with `G_SP_MoveWedgeRegister()` and called at the end of `G_RunFrame`
  from `src/game_mp/g_main_mp.cpp` (after `G_SP_AnimStallServerFrame`).
- Detector: every frame, live species 2 (human zombie), `pAnimScriptFunc == move`,
  not scripted/custom, no tag. 3D origin progress over 4 units or horizontal speed
  over 8 resets the timer; a `codeGoal` change over 32 units resets it. No progress
  for 2.2 s is a wedge. `bo1_movewedge_ms N` (default 0) prints the diagnostic once
  per second with `final`, `goal`, path points, lookahead, close/pile handles, enemy,
  nearest pathnode and physics hit.
- Unstick (`bo1_moveunstick`, default 1), after a real 2.2 s of move script with no
  progress:
  1. Prefer a clear attack spot around the actor's **own** target (`enemy`): 24/30/36
     units, 30-degree steps, floor at the target level, free 48-high actor hull and
     a clear line to the target. This is the dog fix's rule; the target is unchanged.
  2. Else a local ring: next path-point direction, a sidestep away from a live
     player/actor body, then the full 30-degree ring. Every candidate is ground
     traced with the actor hull; no destination without a floor and a free hull.
  3. `G_SetOrigin` + `SV_LinkEntity`, zero velocity/wish delta, clear the reciprocal
     `pCloseEnt`/pile handles, `iTeamMoveWaitTime`/`pathWaitTime`, `wDodgeEntity`,
     invalidate the nearest node, clear the path. The next think re-paths from the
     new origin.
  4. `bo1_moveunstick: e=... enemy=... from=... to=... held=... reason=... close=...
     goal=... t=...` is logged for every move; no-op (`<20 u`) and no-clear cases
     log the wedge/probe instead.
- No spawn placement, per-zombie target or group assignment is changed.

## Validation

| cell | build | in-world | max stationary `script=move` | wedge events | unsticks | result |
|---|---|---|---|---|---|---|
| diag3 (unstick off) | 18:07 | 6 min | **25.5 s** (e=699; e=700 23 s) | 2 actors, 48 samples | 0 | PASS harness, wedge reproduced |
| final2 (unstick on) | 19:09 | 8 min | **0 runs >2 s** | 1 actor at 2.0 s | 1 e=751 at held=2200 | PASS |

Final2 details:

- `bo1_moveunstick: e=751 enemy=1 from=13913.0,-14044.4,-679.9
  to=13933.5,-14015.0,-678.9 held=2200 reason=enemyspot close=-1
  goal=13947.3,-13995.3,-677.8 t=531450`.
- After the move e=751 is `script=combat` at the spot and plays
  `ai_zombie_attack_forward_v1` (yaw 55, facing Player1); no second wedge.
- 10 headed `/god`, lobby 131 s, 10/10 windows, 0 deaths, 0 `Com_ERROR`, 0 server
  asserts, 0 client asserts/crashes, server exit 0. `zombies_max=21`,
  `zombie_total=202`, RSS 517.6/519.5/519.5 MB.
- Audit: `animstalls=0`, `stall_live=0`, `stall_dead=0`, `pathfail=0`,
  `comerr=0`, `asserts=0`, `crashes=0`, ping 25/31.1/41 ms, `999=0`,
  `interrupted=0`, `log_mb_min` 0 (audit field; 14.73 MB total / 8 min).
- Distribution (last `task8_zdist_line`, 21 zombies):
  `p1=1 p2=10 p3=5 p4=0 p5=0 p6=1 p7=0 p8=2 p9=1 p10=1 none=0`.
  Per-zombie targeting is still the retail choice; the uneven per-player count is
  the stationary test spread, not a global retarget.

An independent scan of every `bo1_actorsnap` line in final2 (script=move, horizontal
speed <0.5, origin moved <0.5 per 250 ms sample) found **0** stationary runs over 2 s.
The same scan on diag3 found e=699 at 25.5 s.

## Evidence

- Before: `%TEMP%\opencode\t79\moonwedge-diag3\` (server log, RESULT, audit).
- Final: `%TEMP%\opencode\t79\moonwedge-final2\` (server log, client logs, RESULT,
  audit, `zombie_moon\home\main\console_mp.log`).
- Earlier fix cells: `moonwedge-fix2` (2 player-body unsticks) and
  `moonwedge-final` (the 4 s `close=724 vel=2.3` skip that removed the speed gate).

## Limitations

- The exact Phase 2 z=-666.9 e=670 spot was not reproduced in these runs. The same
  class was reproduced at the lower row (`13913.0,-14044.4,-679.9`, Player9 body)
  in the fix cells; Phase 2 e=670 is also 30 units from Player1 and next to dog e=667,
  so it is the same body-block class. The unstick is blocker-agnostic (player or
  actor) and clears both close handles.
- The actor-block variant (`close=724`, `vel=2.3`) was observed in the 19:00 build
  and skipped by its `speed > 1.0` gate. The final build removes that gate, but the
  8-minute final cell only re-caught the player-body variant. The actor variant's
  code path is the same `MoveWedgeState`/`Unstick` path plus a defined
  `pCloseEnt`, and the local ring has a sidestep case for it.
- Windows dedicated was rebuilt, not run. Linux was not built or tested (task scope).
- The audit prints `inworld_min=0` because its own start/end parse does not see the
  harness clock in this stock log; the RESULT/console lines say 8 in-world minutes.
