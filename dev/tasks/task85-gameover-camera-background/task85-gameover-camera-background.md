# Task 85 - game-over scoreboard background shows underground/noclip-like camera view

Status: DONE 2026-12-17

Branch: `fix/gameover-camera` from `fix/gameover-map-state` (after Task 82;
Task 82 branch is not merged into `main`; if Task 82 is merged first, branch
from `main`)

GitHub issue: none yet (optional note)

## Goal

The scoreboard / game-over background should show the intended intermission /
game-over camera view (not an underground, broken, weird mid-map or noclip-like
view, and not a live player body) for all connected and reconnected clients
during natural game over and `bo1_gameover_force`.

Focus is zombie maps only. Do not change multiplayer maps.

## Context

Owner report (2026-12-17): the game-over scoreboard background shows an
underground / weird broken mid-map / noclip-like view under the scoreboard.
This was observed during Task 82 testing with game over and
`/bo1_gameover_force`, and Task 82 did not fix it (pre-existing separate
issue). Add it as Task 85.

Recorded findings from Task 82 (branch `fix/gameover-map-state`, commits
`96a2d68`, `706480b`, NOT merged into `main`):

- With `bo1_gameover_force` or natural game over the scoreboard appears, but
  the background camera looks underground / broken / noclip-like on connected
  clients (including clients that did not reconnect; their background view was
  unchanged before and after reconnect).
- Task 82 fixed the reconnected client showing a live first-person player body
  under the scoreboard by putting rejoining clients into `SESS_STATE_INTERMISSION`
  while the game-over latch is set (`ClientBegin` + GSC sessionstate held at
  intermission). The reconnected-client body fix must be preserved.
- The remaining background camera issue is pre-existing and matched old Task 48
  screenshots and the unmodified Task 81 build.
- Task 82 worker findings: the client enters `pm_type == 5`; the camera path in
  `src/cgame_mp/cg_view_mp.cpp` around line 2327 uses `ps->origin` without a
  view-height offset; alive players remain at spawn positions; apparent
  `pm_type == 5` / intermission camera-origin issue.

## Scope

- Reproduce the scoreboard background camera view before any change, with 3
  headed clients, on natural game over and `/bo1_gameover_force`, for connected
  and reconnected clients.
- Investigate and fix the client camera / intermission view at the
  `cg_view_mp.cpp` `pm_type == 5` path, including view-height / origin handling
  and intermission state. Determine the intended game-over/intermission camera
  behavior and make the background view correct for all clients.
- Preserve Task 82 latch, empty-server reset, wait-for-R, and reconnect
  behavior (including `ClientBegin` + GSC sessionstate held at intermission so
  reconnected clients do not show a live first-person player body).
- Keep the change scoped to zombie maps only.
- Record before/after screenshots and logs.
- Write `docs/task85-gameover-camera-background.md` with what happened,
  conditions, root cause, fix, validation, files/evidence, and limitations.
- Fill the result section below, mark the Task 85 row in `dev/tasks/README.md`
  DONE, and update the top `Current state` block of `handoff.md`.
- Commit only this task's files with the detailed AGENTS.md commit format. Do
  not push.

## Validation

Owner validation rules (these override older spec wording):

- Zombie maps only; no multiplayer maps.
- Use ONLY full `BO1Zombies.exe +set dedicated 1` natively on Windows stock
  and under Wine 10 on Debian 13 LXC `root@192.168.100.113` (SSH keys
  configured).
- Do NOT use WSL, native Linux ELF, or `bo1zombies_dedicated.exe`.
- Always prefix command lines sent to game/server with `/` (e.g. `/rcon ...`,
  `/map_restart`) because unprefixed lines become player chat.
- Headed Windows clients for visual verification, with screenshots and logs
  under `%TEMP%\opencode\task85\`.
- The LXC has ~3.5 GB RAM temporarily; the production Wine server on UDP
  29000 must stay untouched. Use own test run directories/ports and stop only
  own test processes.

Test plan:

- Rebuild the affected target per `COMPILING.md` if engine/client code changes.
- Reproduce before and after with 3 headed clients on both Windows stock
  dedicated and Wine-on-LXC dedicated, for natural game over and
  `/bo1_gameover_force`, covering connected and reconnected clients, with
  screenshots and logs.
- Run the Task 82 Cases A/B/C and the R restart regression to confirm the
  latch, empty-reset, wait-for-R, and reconnect behavior still pass.
- Record exact PASS/FAIL results in the write-up. Do not claim a run you did not
  observe.

## Acceptance

- Game-over scoreboard background shows the intended intermission/game-over
  camera view (not underground/broken/noclip-like, not a live player body) for
  all connected and reconnected clients during natural game over and
  `bo1_gameover_force`.
- Task 82 latch/empty-reset/wait-for-R/reconnect behavior is preserved.
- Validation passes on Windows stock and Wine-on-LXC dedicated with 3 headed
  clients, plus Task 82 Cases A/B/C and R restart regression.
- `docs/task85-gameover-camera-background.md`, filled result section, DONE
  registry row, and `handoff.md` state update are present.
- Working tree contains no unrelated changes; `bugs/` stays untouched and
  untracked.

## Out of scope

- Multiplayer maps.
- Unrelated camera or visual changes outside the game-over/intermission
  background view.
- Task 81 contract map reset.
- Task 84 ADS focus blur.
- `todos/` files, parked tasks, pushing, or rewriting history.

---

## Result / detailed summary

**DONE (2026-12-17).** Branch `fix/gameover-camera` from `fix/gameover-map-state`
(`96a2d68`/`706480b`), merged with docs-only `main` (`ab11fcd`); full write-up
`docs/task85-gameover-camera-background.md`. All validation used zombie maps only and
full `BO1Zombies.exe +set dedicated 1` on native Windows stock and full Windows exe
under Wine 10 on the Debian 13 LXC (`192.168.100.113`, 3.5 GB RAM, production UDP
29000 untouched). Final Release exe `build-dist\Release\BO1Zombies.exe`,
11,840,512 B, SHA-256 `FA41695B6B6597EC95AB8D2556B0AC3A54FF3935E8EFF855E8D36F04504AE06F`,
banner `BO1 ab11fcd-dirty 2026-12-17T14:32:50Z Release Win32`; same hash verified on
LXC `/opt/bo1zm-wine-server/task85/run/BO1Zombies.exe`.

Root cause: retail natural zombie game over (GSC end screen) moves connected players
onto authored game-over camera origins/angles and `CG_CalcViewValues` (`cg_view_mp.cpp`
`pm_type == 5`) uses `ps->origin` directly as that camera. The Task 48/82
`bo1_gameover_force` diagnostic and Task 82's rejoining-client intermission state leave
a live/spawn **foot** origin in `ps->origin` (sumpf `z=-528.875`, prototype
`z=1.125`, pre-spawn `0`), so the camera sat at floor height and the lower half showed
the under-map/water plane. Fix: `src/game_sp/g_sp_level_exit.{h,cpp}` tracks forced
eye-height mode and per-joiner scripted camera pose, sends reliable `V 1` (foot origin
needs standing eye height) or `V 0` (use scripted pose); `ClientBegin` +
`IntermissionClientEndFrame` sync reconnects onto a connected intermission client's
scripted pose; `cg_servercmds_mp.{h,cpp}` handles `V` and resets it in the Task 81
reset helper; `cg_view_mp.cpp` adds `ps->viewHeightCurrent` (fallback 60) only in
zombie `V 1` mode, leaving scripted cameras unchanged. Task 82 latch/M0/M1/intermission
reconnect/no-live-body/empty-reset/wait-for-R and Task 81 map reset are preserved.

Before (baseline exe SHA-256 `35E3A1D...AA9F09`, banner `ab11fcd 2026-12-17T14:01:11Z`):
3 headed clients on Windows stock and Wine LXC reproduced the under-floor/water-plane
view for `/rcon bo1_gameover_force` connected + reconnected, and the under-floor spawn
view on reconnected natural game over (`t85-before-win-force` 5 PASS/6 FAIL camera;
`t85-before-win-natural2` 6/6; `t85-before-wine-force2` 5/6; `t85-before-wine-natural`
6/6; screenshots under `%TEMP%\opencode\task85\`). After: Windows stock and Wine 10 LXC
all PASS — `t85-final2-win-force` 11/11, `t85-final2-win-natural` 12/12,
`t85-final-win-caseA/B/C` 15/15, 8/8, 14/14, `t85-final-win-rrestart` 9/9,
`t85-final-win-rconmap` 7/7; Wine `t85-final-wine-force` 11/11,
`t85-final-wine-natural` 12/12, `t85-final-wine-caseA/B/C` 15/15, 8/8, 14/14,
`t85-final-wine-rrestart` 9/9, `t85-final-wine-rconmap` 7/7. Camera PASS lines record
`mode=eye eyeHeight=60` (force connected/reconnected) or `mode=scripted eyeHeight=0`
(natural connected, and reconnected synced to a connected scripted pose); screenshots
`force-gameover-c1..3.png`, `force-reconnected-c1..3.png`, `natural-gameover-c1..3.png`,
`natural-reconnected-c1..3.png` reviewed in Windows and Wine final runs. 0 server
`bo1_quickrestart: the game is not over`, 0 server `Com_ERROR`, 0 `Bad rcon`, 0 asserts;
client `Com_ERROR` only intentional `PLATFORM_DISCONNECTED_FROM_SERVER` on `/disconnect`.
Limitations: natural validation on `zombie_cod5_prototype`, force on
`zombie_cod5_sumpf`; listen-host smoke not re-run because owner rule restricts servers
to dedicated mode (Task 81 dedicated RCON map regression ran on both servers). Evidence
root `%TEMP%\opencode\task85\` (harness `85.ps1`).
