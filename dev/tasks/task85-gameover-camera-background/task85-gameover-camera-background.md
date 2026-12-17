# Task 85 - game-over scoreboard background shows underground/noclip-like camera view

Status: TO BE STARTED 2026-12-17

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

To be filled by the Task 85 worker after validation.
