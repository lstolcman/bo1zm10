# Task 84 - right-click gun focus (ADS) blurs the screen; HTA Medium settings has no blur

Status: TO BE STARTED 2026-12-17

Branch: `fix/ads-focus-blur` (create from `main`)

## Goal

Right-clicking to focus (aim down sights, ADS) a gun blurs the screen in a
normal zombie game launch. Launching the same game from the HTA script
`Run Game` with `Medium settings` shows no blur on right-click focus. Investigate
the difference and fix the ADS focus behavior so it is consistent across launch
paths and settings presets, or confirm and document the intended behavior if the
blur is a normal effect and the HTA Medium settings path is wrong.

Focus is zombie maps only. Do not change multiplayer maps.

## Context

Owner report (2026-12-17):

> When you run game, and focus a gun (right click), the screen blurs. When tried
> to run it using HTA script Run Game, used 'Medium settings' there is no blur.
> Add it as a task to queue.

Known starting points to check:

- Normal launch path vs the HTA script `Run Game` path, including which config
  files, command-line arguments, dvars and graphics presets each path loads and
  saves.
- The `Medium settings` preset values compared with the normal-launch defaults,
  especially depth of field, post-processing, motion blur, antialiasing, texture
  and renderer quality dvars.
- The ADS / focus handling code in the client game and renderer that enables or
  disables the blur effect when the player holds right-click.

## Scope

- Reproduce both launch paths and capture the active dvars/configs, logs and
  screenshots for each.
- Identify whether the screen blur is intended ADS depth-of-field /
  post-processing or a misconfigured default in one of the launch paths.
- Fix the difference in the appropriate config, launcher or engine path so the
  blur behavior is consistent and intentional. Keep the change scoped to the
  zombie maps and ADS focus behavior.
- Record the before/after dvar/config comparison and screenshots.
- Write `docs/task84-ads-focus-blur.md` with what happened, conditions, root
  cause, fix, validation, files/evidence, and limitations.
- Fill the result section below, mark the Task 84 row in `dev/tasks/README.md`
  DONE, and update the top `Current state` block of `handoff.md`.
- Commit only this task's files with the detailed AGENTS.md commit format. Do
  not push.

## Validation

- Rebuild the affected target per `COMPILING.md` if engine/client code changes.
- Reproduce before and after on a zombie map from both a normal launch and the
  HTA script `Run Game` with `Medium settings`; capture screenshots and logs
  under `%TEMP%\opencode\task84\`.
- Compare the active dvars and config files between the two launch paths before
  and after the fix. Confirm the blur is present or absent consistently as
  intended.
- Check that other HTA settings presets (Low, High, etc.) and normal-launch
  defaults remain sane and were not unintentionally altered.
- Record exact PASS/FAIL results in the write-up. Do not claim a run you did not
  observe.

## Acceptance

- Root cause of the blur difference between normal launch and HTA `Run Game`
  `Medium settings` is identified and documented.
- ADS focus blur behavior on zombie maps is consistent with the intended
  behavior across both launch paths and settings presets.
- Other settings presets remain sane.
- `docs/task84-ads-focus-blur.md`, filled result section, DONE registry row,
  and `handoff.md` state update are present.
- Working tree contains no unrelated changes; `bugs/` stays untouched and
  untracked.

## Out of scope

- Multiplayer maps.
- Unrelated visual or rendering changes outside the ADS focus blur.
- `todos/` files, parked tasks, pushing, or rewriting history.

---

## Result / detailed summary

To be filled by the Task 84 worker after validation.
