# Task 79 - soak stability and missing AI animations across the server x map matrix

Status: DONE 2026-12-16 - the owner confirmed the task fixes are complete.

Historical scope note (2026-12-07): **stock Windows only** on the four old-COD
base maps until the window/barricade traverse loop and torso orientation were
fixed; Windows dedicated, Linux dedicated and Phase 2 were paused.

Runs after task 78.

## Background

The owner confirmed knife and gun work (the earlier "weapons don't work" was an
open console / lost focus in the headless-client window). The remaining question
is **missing animations for the attacking AI**: zombies, Hellhounds/dogs,
cymbal monkeys and other scripted actors. The earlier logs already show
`zd_attack_player_late`, `german_shepherd_attack_player_miss(_turnL/R)` and
`ai_contextual_melee_*` missing, so the audit matters.

This task is therefore **soaks + missing-anim audit**, not weapon damage.

## Scope

Three server configs x eleven maps = **33 cells**:

| server | executable |
|---|---|
| stock Windows | `BO1Zombies.exe +set dedicated 1` |
| Windows dedicated | `bo1zombies_dedicated.exe` |
| Linux dedicated (WSL) | `dist/linux/bo1zombies_dedicated` |

**Phase 1 - base maps:** `zombie_cod5_prototype` (Nacht), `zombie_cod5_asylum`
(Verrückt), `zombie_cod5_sumpf` (Shi No Numa), `zombie_cod5_factory`
(Der Riese).

**Phase 2 - the rest:** `zombie_theater`, `zombie_pentagon`,
`zombie_cosmodrome`, `zombie_coast`, `zombie_temple`, `zombie_moon`,
`zombietron`.

Phase 1 first; fix what it finds before Phase 2.

## Testing constraint (owner, 2026-12-07): stock Windows, four old-COD maps

The window/barricade **traverse loop and torso orientation** are not fixed yet.
Until they are:

- Run **only the stock Windows server** (`BO1Zombies.exe +set dedicated 1`).
- Do **not** run the Windows dedicated or Linux dedicated configs.
- Test the four old-COD base maps: Nacht (`zombie_cod5_prototype`), Verrückt
  (`zombie_cod5_asylum`), Shi No Numa (`zombie_cod5_sumpf`), Der Riese
  (`zombie_cod5_factory`).
- The window test must show: the zombie approaches with the **torso facing the
  window**, breaks the planks, completes the traverse/vault, enters, and
  attacks. No `favoriteenemy` 0<->3 flip loop and no 1 s yaw timeout.
- A cell is not PASS while a zombie can loop at a barricade or face away from
  it. The 2026-12-07 2-minute window PASSes are invalid.
- Resume the 33-cell matrix only after the loop/orientation fix is verified on
  all four maps.

## What to prove per cell

1. **Soak stability**: 10 headed clients in `/god`, at least **6 in-world
   minutes**; server responsive (`status`), 0 `Com_ERROR`/assert/crash, exit 0.
2. **Ping**: sample the server scoreboard/`status` ping at least every 60 s;
   min/mean/max and 999 count; **999 must not be the steady state** (lobby-only
   999 is fine if it clears in-world). Count client "Connection interrupted".
3. **Missing-anim audit**: scan server and client logs for
   `Could not load xanim`, `Could not load model`, `Could not load rawfile`,
   animtree node mismatches. For every attacking AI on the map (zombies, dogs,
   cymbal monkeys, other scripted actors) list the actor class, attack/melee
   anim names, and whether each exists on server and client.
4. Capture any reproducible "stall anim" with screenshot + log.

Knife/gun damage, non-god damage and manual weapon testing are **out of scope**
(confirmed working; the issue was console/focus).

## Execution model (context isolation)

Do not run 33 cells in one context. A coordinator owns the table and spawns
**one fresh subagent per map**; each child runs that map's three server configs
only, writes result lines and evidence under
`%TEMP%\opencode\t79\<map>\<server>\`, and reports a compact summary. One map =
one subagent; no child handles a second map.

## Per-cell evidence

- RESULT line: platform, map, verdict, in-world minutes, players, ping
  min/mean/max/999 count, interruptions, log MB/min, missing-anim counts/sites,
  errors, server exit.
- Server log, each client's `console_mp.log`/`bo1_emergency.log`, and any
  screenshots.

## Spawn-distribution constraint (owner, non-negotiable)

Player spawn placement stays the task-54 design: players start in **separate
areas** on purpose (1/1, 1/2, 2/2, 2/3, 3/3, ... for more players). Surviving
separately for a while is the point of the map.

- Do **not** group players near the first spawn, filter spawn structs by zone,
  or change the round-robin/balanced placement to hide a pathfinding failure.
- The AI pathfix must work with players spread across disconnected or
  off-graph spots: choose a reachable goal/player (or a reachable point near
  the target), use the nearest pathnode, or a safe direct-chase fallback with
  line-of-sight. Keep spawn placement untouched.
- **Per-zombie targeting must be preserved**: each zombie keeps its own
  intended target (or its own nearest player); only the path to that target
  gets a fallback. A global retarget to the single closest reachable player is
  rejected, because it collapses the separate-survival design. Measure
  zombies-per-player before/after and include the distribution.

## Unattended animation-stall detection

The owner will not be watching. Every cell must detect stalls from logs (and
screenshots), not from a human:

- **Dead actors**: `bo1_deadactor` already logs anim name/time; flag any dead
  actor whose anim time does not advance toward the end (or whose body does not
  fall) across samples.
- **Live actors**: add a debug sampler (dvar-gated, off by default, e.g.
  `bo1_animstall_ms`) that every ~500 ms records each live actor's current
  anim name/time (`DObj`/anim tree) and logs `bo1_animstall: e=<num>
  model=<model> anim=<name> t=<time> held=<ms>` when the same actor's anim time
  is unchanged for more than ~2 s while it is alive, moving or attacking (not a
  scripted hold). Server-side sampling is enough; the client runs the same
  actor anims from snapshots.
- Screenshots at intervals are evidence, not the detector.
- Report the stall count per cell and the affected actor/model/anim; a stall
  class that reproduces is a bug to fix.

## AI assets to audit

- **Zombies**: `zombie_*` actor models, attack/melee anims (`zombie_attack_*`,
  `zd_*` only if the model uses them), death anims (`ch_dazed_*_death`).
- **Hellhounds / zombie dogs**: `german_shepherd_*` models, `zd_attack_player*`,
  `..._miss*`, bite/attack/death anims. Force a dog round or spawn dogs on a
  map that has them (Verrückt, Shi No Numa, Der Riese); note if a config cannot
  spawn them.
- **Cymbal monkeys** (`zombie_cymbal_monkey`): spawn/trigger if the map has
  them; verify the model/anim set.
- **Other attacking AI** on the map: list and audit.

For each missing anim decide: present on both realms (harmless data gap),
server-only, or client-only; and whether it is on a live path for that map.

## Acceptance

- All 33 cells: >=6 in-world minutes, 10 players, ping not stuck at 999, no
  `Com_ERROR`/assert/crash, server exit 0.
- Missing-anim audit for zombies/dogs/monkeys/other AI on every map, with
  server/client classification and live-path assessment.
- Animation stalls detected unattended (sampler + screenshots), counted per
  cell and logged with actor/model/anim; reproducible stalls fixed.
- One fresh subagent per map; the coordinator keeps the table only.
- Any real bug fixed with a detailed commit; harness-only issues documented.
- Evidence under `%TEMP%\opencode\t79\`.

## Out of scope

Knife/gun/non-god damage tests, maps beyond the eleven, the CPU/polling work
(task 78, done).

---

## Result / detailed summary

(filled in after the run)
