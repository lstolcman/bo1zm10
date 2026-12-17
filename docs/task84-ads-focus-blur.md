# Task 84 - right-click gun focus (ADS) blurs the screen; HTA Medium settings has no blur

Status: **DONE** (2026-12-17). Branch `fix/ads-focus-blur` from `main`
(HEAD `d3dcd46`). Engine/client change + docs; full Release `BO1Zombies.exe` rebuilt.

> **Follow-up (2026-12-17):** `r_dof_enable` now defaults to **`0`**
> (disabled), because DOF gives an ultra-minor visual change for about 20-30%
> FPS cost. Normal launches therefore keep the faster INTZ depth path with DOF
> off. Explicit `r_dof_enable 1` (plus `vid_restart`) still selects the
> localized R32F float-Z DOF path. All `r_dof_enable` entries were also removed
> from the HTA launchers (`Run game.hta` Low/Medium,
> `Join server DEBUG.hta` ultralow, `Server Join via IP.hta` Low/Medium), and
> `dist/README.md` was updated; `handoff.md` has the follow-up build details.
> The fix/evidence below describe the original Task 84 commit.

## What happened

- **Normal zombie launch (Play.bat-equivalent, fresh `fs_h`)** on
  `zombie_cod5_prototype`: holding right mouse (ADS / focus) blurred the
  **entire 3D screen** (room, window, weapon, HUD behind the sharp 2D HUD).
  `r_dof_showdebug 1` showed `r_dof_enable = 1`, `r_dof_tweak = 0` and the ADS
  values `viewModelStart 5.00 / viewModelEnd 13.00`, `nearStart 1.00 /
  nearEnd 256.00`, `farStart 2500.00 / farEnd 10000.00`, `nearBlur 6.00 /
  farBlur 0.00`. Release from hip is sharp (`viewModel 0/0`, `near 0/0`,
  `far 5000/5000`).
- **HTA `Run game.hta` with Medium settings** on the same map: ADS raised the
  weapon but the screen stayed sharp. Its command line carries
  `+set r_dof_enable 0`; `r_dof_showdebug 1` showed `r_dof_enable = 0` and all
  DOF values zero.
- Owner guidance: the ADS DOF blur is an intended higher-quality feature, not
  full-screen blur; weak-GPU accounts must be able to disable it (HTA
  Low/Medium or the dvar) and normal launch must not be broken. "No blur at
  all" is safe, localized ADS region blur is better, full-screen blur is a
  no-go; do not delete the feature unless that is the only safe fix.

## Conditions

- Windows 10 build 19044, x86 Release `build/Release/BO1Zombies.exe` (built
  from `d3dcd46` + Task 84 working tree), RTX 3090 driver 32.0.16.1088,
  3840x2160 desktop / `zombie_cod5_prototype` (Nacht der Untoten), solo local
  listen server, no mods on the normal run and the HTA's normal
  `fs_mods kbcoop,task8shots` on HTA runs.
- Normal path: `Play.bat` argument set (`fs_b = build\Release`,
  `fs_cdpath = dist\pluto_t5_full_game`, borderless windowed, `bo1_zombies 1`,
  `logfile 2`), with `fs_h` substituted to an isolated per-run temp home and
  test-harness extras appended (`+devmap zombie_cod5_prototype`, `+set
  bo1_autoquit`, `+set bo1_dvardump 1`, `+set r_dof_showdebug 1`,
  `+set g_inactivity 0`, `+set name T84`, `+set com_maxfps 60`, key binds for
  `screenshotJpeg`).
- HTA path: temp copy of `dist/Run game.hta` whose only edits were an isolated
  `homeDir()` / absolute `DEF_GAME`+`DEF_ASSETS` and an auto-click on the real
  `Run game` button (code under test `qualityPairs()` / `runGame()` /
  `videoPairs()` unchanged). `launcher_game.json` selected the quality preset;
  `Additional command line arguments` held the same harness extras. After-fix
  HTA runs pointed the Game folder box at the fresh `build\Release` build.
- Right mouse was held by SendInput; `F8/F9/F10` were bound to `screenshotJpeg`
  (`hip` / `ads` / `after`). Every run auto-quit normally (`exit 0`), no
  `Com_ERROR`/assert; no game process was left running.

## Root cause

1. `r_dof_enable` (`src/gfx_d3d/r_dvars.cpp:1770`, default `1`, flags
   `0x4001` = archived) enables the engine depth-of-field pass in
   `R_SetDepthOfField` (`src/gfx_d3d/r_scene.cpp:4155`). On zombie maps the
   cgame ADS code `CG_UpdateAdsDof`
   (`src/cgame_mp/cg_view_mp.cpp:5315`) sets the ADS scene near/far values and
   `CG_AddViewWeapon`/`cg_weapons.cpp:2452` sets the viewmodel ADS values from
   the weapon `adsDofStart/adsDofEnd`.
2. Task 51 enabled hardware INTZ depth on modern GPUs (`r_rendertarget.cpp`
   `R_InitIntZRenderTarget_PC` -> `dx.supportsIntZ = 1`). With INTZ,
   `RB_ApplyDepthOfField` (`src/gfx_d3d/rb_postfx.cpp:2681`) selects
   `postFxDofNvIntzMaterial` and the INTZ equations
   (`RB_GetSceneDepthOfFieldEquation` / `RB_GetViewModelDepthOfFieldEquation`).
   That INTZ DOF path is broken in this port:
   - `r_dof_tweak 1` with **INTZ** and viewmodel DOF `2/8` (or ADS `5/13`,
     or even neutral scene near/far) blurs **every pixel** of the screen; the
     same tweak values with `r_allow_intz 0` (R32F float-Z path,
     `postFxDofMaterial`) blur only the intended far/near region.
   - Zeroing the viewmodel DOF (`r_dof_viewModelStart/End 0`) under INTZ makes
     the frame sharp (no blur), even with strong `farBlur 6` scene values;
     setting viewmodel DOF non-zero brings the full-screen blur back. So the
     full-screen ADS blur comes from the INTZ viewmodel/far-blur equation path,
     not from the intended localized scene DOF.
3. Normal launch therefore used `r_dof_enable 1` + INTZ -> full-screen blur on
   ADS. HTA Low and Medium only hid it by passing `+set r_dof_enable 0`, which
   also disables the whole DOF feature (and keeps INTZ active). HTA High with
   a fresh config (`r_dof_enable 1`) hit the same full-screen blur.

## Fix

Keep the DOF feature, but steer the depth-of-field path to the working R32F
float-Z depth path while DOF is enabled, and keep INTZ for DOF-off accounts:

- `src/gfx_d3d/r_rendertarget.cpp`: in `R_InitIntZRenderTarget_PC`, after the
  `r_allow_intz` check, if `r_dof_enable` is currently enabled, skip INTZ and
  log `bo1_intz: disabled because r_dof_enable 1 (depth of field uses the R32F
  float-Z path); set r_dof_enable 0 to enable INTZ`. `supportsIntZ` stays 0,
  so `R_InitRenderTargets_PC` allocates the normal R32F float-Z target and
  the existing float-Z DOF code runs. No INTZ shader or fastfile bytecode was
  touched.
- `src/gfx_d3d/r_scene.cpp`: in `R_SetDepthOfField`, if `dx.supportsIntZ` is
  set (renderer was started with DOF off), clear `viewInfo->dof`. This guards
  a runtime `r_dof_enable 0 -> 1` toggle without a renderer restart: DOF stays
  off instead of falling into the broken full-screen INTZ path; a `vid_restart`
  with `r_dof_enable 1` selects the float-Z DOF path.
- `dist/README.md`: documented `r_dof_enable` (default 1 = localized ADS/target
  DOF through float-Z; Low/Medium pass 0, no blur, INTZ fast path) and how to
  disable it.
- HTA presets were **not** changed: Low/Medium still pass `r_dof_enable 0`
  (cleanly disabled for weak GPUs), High still passes no graphics cvars; normal
  launch defaults are unchanged (`r_dof_enable 1`).

## Before / after dvar + config comparison

`r_dof_enable` is an archived bool (`seta r_dof_enable "1"`/`"0"` written to
`players\config.cfg` on exit). Before-fix configs saved `0` after Medium runs
and `1` after normal launch.

| Run | Launch / preset | `r_dof_enable` | renderer path | ADS `r_dof_showdebug` | ADS screenshot |
|---|---|---|---|---|---|
| before normal | Play.bat-equiv, fresh fs_h | 1 (default) | INTZ (`supportsIntZ=1 path=INTZ`) | vm 5/13, near 1/256, far 2500/10000, blur 6/0 | **full-screen blur**, 474,493 B |
| before HTA Medium | `Run game.hta`, medium | 0 (command line) | INTZ | all DOF values 0 | sharp / no blur, 1,790,676 B |
| after normal | Play.bat-equiv, fresh fs_h | 1 (default) | float-Z (`bo1_intz: disabled because r_dof_enable 1`) | vm 5/13, near 1/256, far 2500/10000, blur 6/0 | **localized blur** (weapon/foreground soft, room/window sharp), 1,348,155 B |
| after HTA Medium | `Run game.hta`, medium | 0 (command line) | INTZ (`path=INTZ`) | all DOF values 0 | sharp / no blur, 1,768,101 B |
| after HTA High | `Run game.hta`, high (fresh config) | 1 (config default) | float-Z | vm 5/13, near 1/256, far 2500/10000, blur 6/0 | localized blur, 1,344,187 B |
| after HTA Low | `Run game.hta`, low | 0 (command line) | INTZ | all DOF values 0; `r_picmip 3`, `r_normalMap Flat`, `fx_draw 0`, `r_fog 0`, `sm_enable 0` | sharp / no blur, 1,072,079 B |

Diagnostics proving the path split:

- `diag-intz-tweak`: baseline build, INTZ + `/r_dof_tweak 1` (tweak defaults
  `near 10/60`, `far 1000/7000`, `nearBlur 6`, `farBlur 1.8`,
  `viewModel 2/8`) -> whole screen blurred (`game-hip.jpg` 503,032 B).
- `diag-floatz-strong`: baseline build, `+set r_allow_intz 0` (float-Z) +
  `/r_dof_tweak 1`, `near 5/10`, `far 100/300`, `farBlur 6` -> only far
  background blurred, foreground sharp (`game-hip.jpg` 1,180,543 B). Same
  settings with INTZ and `viewModel 0/0` (`diag-intz-scene`) stayed sharp.
- `diag-intz-neutral`: INTZ + viewmodel `2/8`, neutral scene -> full-screen
  blur; `diag-intz-novm`: viewmodel `0/0` -> sharp. Confirms the INTZ
  viewmodel equation term is what blurs everything.

## How to control / disable DOF

- **Disable**: select HTA **Low** or **Medium** (both pass
  `+set r_dof_enable 0`), or add `+set r_dof_enable 0` to a normal launch, or
  set `seta r_dof_enable "0"` in `Documents\BO1Zombies\players\config.cfg`
  (HTA fs_h) / `build\Release\players\config.cfg` (Play.bat fs_h). Disabling
  DOF also keeps the faster INTZ depth path (`bo1_intz ... path=INTZ`) for
  weak GPUs.
- **Enable** (default): keep `r_dof_enable 1` (normal launch, HTA High/fresh
  config). The renderer logs `bo1_intz: disabled because r_dof_enable 1
  (depth of field uses the R32F float-Z path)` and uses the localized float-Z
  DOF. Changing `r_dof_enable` from 0 to 1 in an already-running INTZ session
  requires `vid_restart` (without it DOF stays off by design).
- `r_dof_tweak 1` (cheats/console) can still force custom DOF values for
  testing on the float-Z path; it works as before when DOF is enabled at
  renderer start.

## Validation commands / results

All logs/configs/meta are under `%TEMP%\opencode\task84\<run>\collected\`.
Harness: `%TEMP%\opencode\task84\run-test.ps1`.

- Build: `cmake -S . -B build -G "Visual Studio 17 2022"
  -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"`,
  `cmake --build build --config Release` (VS 2022 x86, `UseEnv=true`) ->
  exit 0; `build\Release\BO1Zombies.exe` 11,837,440 B SHA-256
  `6008EA2E3C24648BB51F164BB0C5F7344E397A24C9EDF5964CA8BCABEE3080AF`
  (build info `d3dcd46-dirty`, branch `fix/ads-focus-blur`).
- `before-normal-2` (Play.bat-equivalent, fresh fs_h): FAIL as expected before
  fix: ADS full-screen blur; `bo1_intz ... supportsIntZ=1 path=INTZ`,
  `r_dof_enable 1`.
- `before-hta-medium` (`Run game.hta`, medium): PASS before/after: no blur,
  `r_dof_enable 0`, command line contains `+set r_dof_enable 0`.
- `diag-intz-tweak` / `diag-floatz-strong` / `diag-intz-novm`: PASS for
  diagnosis: INTZ DOF full-screen vs float-Z localized; viewmodel zero
  removes the INTZ blur.
- `after-normal-fix` (Play.bat-equivalent, fresh fs_h): PASS: `bo1_intz:
  disabled because r_dof_enable 1 ...`; ADS screenshot localized (gun/hands
  soft, room/window sharp); exit 0; `r_dof_enable 1` written to config.
- `after-hta-medium-fix` (`Run game.hta`, medium, fresh build): PASS: command
  line `+set r_dof_enable 0`, `bo1_intz ... path=INTZ`, ADS sharp/no blur,
  exit 0.
- `after-hta-high-fix` (`Run game.hta`, high, fresh config): PASS: float-Z
  path, `r_dof_enable 1`, ADS localized blur, exit 0.
- `after-hta-low-fix` (`Run game.hta`, low, fresh): PASS: INTZ path,
  `r_dof_enable 0`, low preset dvars unchanged (`r_picmip 3`, `r_normalMap
  Flat`, `fx_draw 0`, `r_fog 0`, `sm_enable 0`), ADS sharp/no blur, exit 0.
- No `Com_ERROR`, asserts or leftover `BO1Zombies`/`mshta` processes in any
  after-fix run (logs end with `bo1_autoquit: ... Quitting.`).

## Files / evidence

- Changed: `src/gfx_d3d/r_rendertarget.cpp`, `src/gfx_d3d/r_scene.cpp`,
  `dist/README.md`, `docs/task84-ads-focus-blur.md`,
  `dev/tasks/task84-ads-focus-blur/task84-ads-focus-blur.md`,
  `dev/tasks/README.md`, `handoff.md`.
- Screenshots (committed): `docs/shots/task84-before-normal-hip.jpg`,
  `task84-before-normal-ads.jpg`, `task84-before-hta-medium-ads.jpg`,
  `task84-diag-intz-tweak-fullblur.jpg`,
  `task84-diag-floatz-strong-localized.jpg`, `task84-after-normal-hip.jpg`,
  `task84-after-normal-ads.jpg`, `task84-after-hta-medium-ads.jpg`,
  `task84-after-hta-high-ads.jpg`.
- Temp runs (`%TEMP%\opencode\task84\`): `before-normal-2`,
  `before-hta-medium`, `after-normal-fix`, `after-hta-medium-fix`,
  `after-hta-high-fix`, `after-hta-low-fix`, `diag-*` (each `collected/` has
  `console_mp.log`, `players-config.cfg`, `meta.txt`, `game-*.jpg`,
  `hta-status.txt`).

## Limitations

- The broken INTZ DOF shader itself (game fastfile `postfx_dof_nv_intz` and
  its viewmodel/far-blur equation inputs) was not repaired; the fix routes
  DOF to the existing working R32F float-Z path instead. With `r_dof_enable 1`
  the Task 51 INTZ performance gain is therefore not used; accounts that
  disable DOF (`r_dof_enable 0`, HTA Low/Medium) still get INTZ.
- Runtime `r_dof_enable 0 -> 1` without `vid_restart` leaves DOF off (guard in
  `R_SetDepthOfField`); restart the renderer to switch to the float-Z DOF path.
- Normal launch was validated with the `Play.bat` argument set and an isolated
  `fs_h` plus harness extras/+devmap, not by menu navigation through the
  retail splash; HTA path was validated with a temp copy of `Run game.hta`
  that preserves `qualityPairs`/`runGame` and patches only the isolated home,
  game-folder path and auto-click.
- Only `zombie_cod5_prototype` was exercised; other zombie maps share the
  same renderer/cgame path, but were not re-run here. No multiplayer map was
  run or changed (the change is renderer-wide only when DOF is enabled; the
  zombie ADS behavior is the reason; MP maps remain on the same DOF code with
  the float-Z path when `r_dof_enable 1`).
- Dedicated server target/source untouched (the default full configure build
  still compiles the existing dedicated target into `build\Release`).
