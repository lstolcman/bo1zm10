# Task 86 - bottom-right HUD bullet count and available bullets must not disappear

Status: TO BE STARTED 2026-12-17

Branch: `fix/ammo-hud` from `main`

GitHub issue: none yet (optional note)

## Goal

Keep the bottom-right HUD current magazine bullet count and available reserve
ammo visible and correct during zombie gameplay; it must not vanish.

Focus is zombie maps only. Do not change multiplayer maps.

## Context

Owner report (2026-12-17): the bottom-right HUD ammo/bullet counter (current
magazine bullets / available reserve ammo) disappears and should stay visible.

Reproduce the disappearing ammo/bullets HUD element and find the exact cause.
Check relevant game states such as reload, ADS/focus, weapon swap, low ammo,
round transitions, and spectate/game over if relevant.

## Scope

- Reproduce first with headed Windows clients and screenshots/logs under
  `%TEMP%\opencode\task86\`.
- Investigate HUD drawing, cgame logic, config, dvars, and assets that control
  the bottom-right ammo counter.
- Fix the disappearing counter so the current magazine bullet count and
  available reserve ammo stay visible and correct.
- Keep changes scoped to zombie maps only; no multiplayer maps.
- Record before/after screenshots and logs.
- Write `docs/task86-ammo-hud-disappear.md` with what happened, conditions,
  root cause, fix, validation, files/evidence, and limitations.
- Fill the result section below, mark the Task 86 row in `dev/tasks/README.md`
  DONE, and update the top `Current state` block of `handoff.md`.
- Commit only this task's files with the detailed AGENTS.md commit format. Do
  not push.

## Validation

Owner validation rules (these override older spec wording):

- Zombie maps only; no multiplayer maps.
- Use ONLY full `BO1Zombies.exe +set dedicated 1` natively on Windows stock
  and under Wine 10 on Debian 13 LXC `root@192.168.100.113` (SSH keys
  configured) if a server is needed.
- Do NOT use WSL, native Linux ELF, or `bo1zombies_dedicated.exe`.
- Always prefix command lines sent to game/server with `/` (e.g.
  `/rcon ...`, `/disconnect`) because unprefixed lines become player chat.
- Headed Windows clients for visual verification, with screenshots and logs
  under `%TEMP%\opencode\task86\`.
- The LXC has ~3.5 GB RAM temporarily; the production Wine server on UDP
  29000 must stay untouched. Use own test run directories/ports and stop only
  own test processes.

Test plan:

- Rebuild the affected target per `COMPILING.md` if engine/client code changes.
- Reproduce before and after with headed Windows clients, covering the states
  where the bottom-right bullet count / available bullets disappear.
- Record exact PASS/FAIL results in the write-up. Do not claim a run you did
  not observe.

## Acceptance

- The bottom-right HUD current magazine bullet count and available reserve
  ammo stay visible and correct during zombie gameplay and no longer vanish.
- Validation passes on zombie maps with headed Windows clients, screenshots
  and logs recorded.
- `docs/task86-ammo-hud-disappear.md`, filled result section, DONE registry
  row, and `handoff.md` state update are present.
- Working tree contains no unrelated changes; `bugs/` stays untouched and
  untracked.

## Out of scope

- Multiplayer maps.
- Unrelated HUD or visual changes outside the bottom-right ammo/bullet
  counter.
- Task 84 ADS focus blur.
- Task 85 game-over camera background.
- `todos/` files, parked tasks, pushing, or rewriting history.

---

## Result / detailed summary

To be filled by the Task 86 worker after validation.
