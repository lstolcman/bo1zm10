# Task 84 - right-click gun focus (ADS) blurs the screen; HTA Medium settings has no blur

Status: DONE 2026-12-17

Branch: `fix/ads-focus-blur` (created from `main`)

Follow-up 2026-12-17: `r_dof_enable` default changed to `0` (disabled; DOF is
an ultra-minor visual change for about 20-30% FPS cost) and all `r_dof_enable`
entries removed from the HTA launchers, so normal launches keep the INTZ path
with DOF off; explicit `r_dof_enable 1` + `vid_restart` still uses the
localized float-Z DOF path. `dist/README.md`, `docs/task84-ads-focus-blur.md`,
the registry row and `handoff.md` were updated; see `handoff.md` for the
follow-up build details.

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

**DONE** on branch `fix/ads-focus-blur` (full write-up
`docs/task84-ads-focus-blur.md`).

- **What happened / conditions:** On `zombie_cod5_prototype` (solo headed,
  RTX 3090, 3840x2160, Windows 10), normal Play.bat-equivalent launch with
  fresh `fs_h` blurred the whole 3D screen on right-click ADS (`r_dof_enable
  1`, INTZ depth path, ADS DOF values vm 5/13, near 1/256, far 2500/10000).
  HTA `Run game.hta` Medium (`+set r_dof_enable 0`) showed no blur.
- **Root cause:** Task 51 enabled INTZ (`supportsIntZ=1`); the INTZ DOF path
  (`postFxDofNvIntzMaterial` + `RB_GetViewModelDepthOfFieldEquation`) blurs
  every pixel when viewmodel DOF is non-zero, while the R32F float-Z DOF path
  (`r_allow_intz 0` / no INTZ) is localized and correct. HTA Low/Medium only
  hid the bug by switching DOF off (`r_dof_enable 0`).
- **Fix:** `src/gfx_d3d/r_rendertarget.cpp` `R_InitIntZRenderTarget_PC` skips
  INTZ when `r_dof_enable 1`, so the renderer allocates the R32F float-Z
  target and DOF uses the working localized path (permanent
  `bo1_intz: disabled because r_dof_enable 1 ...` line); `r_dof_enable 0`
  (HTA Low/Medium, weak-GPU preset/dvar) keeps INTZ and disables DOF.
  `src/gfx_d3d/r_scene.cpp` `R_SetDepthOfField` clears DOF if the INTZ
  renderer is active (guards a runtime 0->1 toggle without `vid_restart`).
  `dist/README.md` documents `r_dof_enable` and how to disable it. HTA
  presets were not changed (Low/Medium still `r_dof_enable 0`, High no
  overrides).
- **Validation:** Rebuilt full Release `build\Release\BO1Zombies.exe`
  (11,837,440 B, SHA-256 `6008EA2E...3080AF`, exit 0). Headed before/after
  (`%TEMP%\opencode\task84\`): before normal ADS full-screen blur; before HTA
  Medium sharp; after normal float-Z localized ADS blur (gun/foreground soft,
  room sharp); after HTA Medium INTZ + `r_dof_enable 0` sharp; after HTA High
  fresh float-Z localized; after HTA Low INTZ + `r_dof_enable 0` sharp with
  low dvars unchanged; all exit 0, no Com_ERROR/asserts. Diagnostics with
  `r_dof_tweak 1`: INTZ + viewmodel 2/8 full-screen blur; float-Z strong far
  settings localized background blur only; INTZ viewmodel 0/0 no blur.
- **Files/evidence:** `src/gfx_d3d/r_rendertarget.cpp`,
  `src/gfx_d3d/r_scene.cpp`, `dist/README.md`,
  `docs/task84-ads-focus-blur.md`, `docs/shots/task84-*.jpg`; temp runs
  `before-normal-2`, `before-hta-medium`, `after-normal-fix`,
  `after-hta-medium-fix`, `after-hta-high-fix`, `after-hta-low-fix`, `diag-*`.
- **Limitations:** INTZ DOF shader itself is not repaired; with DOF enabled
  the renderer uses float-Z (no Task 51 INTZ FPS gain), while DOF-off accounts
  keep INTZ. Runtime `r_dof_enable 0 -> 1` needs `vid_restart` (DOF stays off
  until then). Normal run used Play.bat arg set + isolated `fs_h` + `+devmap`
  harness; HTA run used a temp copy of `Run game.hta` with isolated home,
  game-folder path and auto-click only. Only `zombie_cod5_prototype` tested;
  no MP map run or changed intentionally.
