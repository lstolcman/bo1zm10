# Task 43 - skip the boot "Press Any Key" splash by default

Status: **DONE** (2026-11-28). Build `BO1 ab3c332-dirty 2026-11-28T05:51:07Z Release Win32`.
Full write-up: `docs/task43-skip-press-any-key.md`.
Repo: `C:\dev\projects\github\bo1zm10`

Source: extracted from the `PLAN.md` entry 43 during the doc-only task
registry migration (2026-11-28). This file is now the authoritative spec;
`PLAN.md` no longer carries task specs or status.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md` and the
"Current state" block of `handoff.md` before editing. Do only this task; the
queue and dependency order are in `dev/tasks/README.md`.

**Task 43 - skip the boot "Press Any Key" splash by default** (**TO BE
STARTED**, 2026-11-28). Owner report: when the game loads it shows a
"Press Any Key" screen; it should open the main menu immediately, with a
cfg variable to keep the splash for anyone who wants it.

Mechanism: the SP front end's `main.menu` `onOpen` runs
`openMenuOnDvar "ui_skipMainLockout" 0 "main_lockout"` /
`openMenuOnDvar "ui_skipMainLockout" 1 "main_text"`. `ui_skipMainLockout`
is registered in `Com_Init` at `src/qcommon/common.cpp:2215` with default
0. `Com_SPFrontEndSkipSplash()` (`:611`) sets it to 1, but only on the
level-end paths (`Com_Shutdown` `:625`, `Com_CheckFrontEndAfterError`
`:3439`, `Com_Error` cleanup `:3553`); boot is deliberately left at 0
(`docs/bug-quit-main-menu.md:42-43`, `PROGRESS.md:842`).

New dvar: **`bo1_skip_press_any_key`** (bool, default **1**, snake case
with the `bo1_` prefix, no archive flag). Register it in
`Com_InitDvars()` next to `bo1_zombies` (`common.cpp:2364`), i.e. before
`config.cfg` is executed at `:2032` (`Com_StartupConfigs` ->
`Com_ExecStartupConfigs`, which calls `Cbuf_Execute`). It is not
auto-saved; the opt-out is one line in `players\config.cfg`:
`set bo1_skip_press_any_key "0"` (or `+set bo1_skip_press_any_key 0` on
the command line). **Do not use `ui_skipMainLockout` itself as the cfg
knob**: it is registered at `:2215`, after config.cfg runs at `:2032`, so
a `set ui_skipMainLockout 0` in cfg would be ignored.

Code: after registering `ui_skipMainLockout` (`:2215-2216`), when
`bo1_zombies` is enabled and this is not a dedicated server, set it from
`bo1_skip_press_any_key->current.enabled` (1 = skip = open `main_text`
immediately, 0 = keep the splash) with a null guard on the new dvar, and
log one permanent `bo1_frontend:` line so headless runs can assert which
path was taken. Leave the `Com_SPFrontEndSkipSplash()` level-end calls
unchanged: quitting a game must still land on the main menu even when
the boot splash is kept. MP (`bo1_zombies 0`), dedicated, and the boot
`+connect` path (which skips the front end entirely) must be unaffected.
Update the now-stale "boot unchanged" comments in `common.cpp:605-610`
and `docs/bug-quit-main-menu.md:42-43` / `PROGRESS.md:842`.

Verification (headless first, then headed): bare headless launch (no
`+devmap`) with autoquit must log the new line, `Server: frontend`,
`dec20_Enabled 1`, `bo1_openmainmenu: builtin 'main'`, and
`bo1_menu: UI_SetActiveMenu(...) top 'main_text'` with no `main_lockout`,
exit 0, no `Com_ERROR`/assert. Repeat with
`+set bo1_skip_press_any_key 0`: the splash path stays as before
(`ui_skipMainLockout 0`). Headed 800x600: a bare launch shows
CAMPAIGN/MULTIPLAYER/ZOMBIES/SETTINGS/QUIT before any key press, and
`set bo1_skip_press_any_key "0"` in config.cfg restores the splash.
Regression-check `+devmap zombie_cod5_prototype`, QUIT -> main menu,
a boot `+connect`, and the MP path. Evidence:
`docs/task43-skip-press-any-key.md`, `docs/shots/task43-*.jpg` (800x600,
plus `%TEMP%\opencode` copies), logs under `build\run\task43-*`,
`handoff.md` updated; one detailed commit message then push to origin.

---

## Result / detailed summary (fill after implementation)

Status: **DONE** (2026-11-28).

- **Change:** `src/qcommon/common.cpp` - new `bo1_skip_press_any_key` (bool, default 1,
  flags 0) registered in `Com_InitDvars` after `bo1_zombies` (`:2391`, before
  config.cfg at `:2034`); in `Com_Init` after `ui_skipMainLockout` (`:2219-2234`),
  zombies-gated and not dedicated, it sets `ui_skipMainLockout` from it and logs
  `bo1_frontend: boot splash skipped -> main_text (...)` or
  `... kept -> main_lockout (...)`. `Com_SPFrontEndSkipSplash` and its level-end
  calls are unchanged. Stale "boot keeps the splash" comments fixed in
  `common.cpp:606-612`, `docs/bug-quit-main-menu.md`, `PROGRESS.md`.
- **Validation:** headless A/B (`build\run\task43-hl-skip` top `main_text`,
  `build\run\task43-hl-noskip` top `main_lockout`, both exit 0, no `Com_ERROR`);
  headed 800x600 with no key press - menu on the TV in
  `docs/shots/task43-default-t22s.jpg`, splash in `docs/shots/task43-noskip-t22s.jpg`;
  boot `+connect`, MP (`+devmap mp_array`) and dedicated runs exit 0 with no
  `bo1_frontend` line; `+devmap zombie_cod5_prototype` + QUIT still hits the known
  Task 48 `map_rotate -> Server: mp_array` path (unchanged, recorded in the doc).
- **Finding:** the cfg opt-out is one boot only - the exit-time config rewrite drops
  non-archive dvars (`dvar_cmds.cpp:482`); `+set bo1_skip_press_any_key 0` is durable.
- **Branch:** `main`, commit `task43: skip the boot "Press Any Key" splash by default`,
  not pushed (Task 42 policy: the QUIT item is still open).