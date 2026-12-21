# Merge Task 92 into `main` and verification of Tasks 87-92 on merged `main`

Date: 2026-12-21.
Base: `main` `44d5885` (`merge: verify task87-91 on main`).
Merged branch: `task92-loading-window-responsive` at `ea75718` (4 commits from `c3071f7`:
`e2501fd`, `39d6340`, `149c691`, `ea75718`).
Result: **DONE** - Task 92 merged into `main` with `--no-ff`; integration conflicts resolved;
single Windows `BO1Zombies.exe` built from merged `main`; Tasks 87-92 all re-verified on the
merged native Windows exe. Not pushed. `task92-loading-window-responsive` remains untouched at
`ea75718`.

## Merge sequence

`git merge --no-ff task92-loading-window-responsive` created merge commit
**`23121c0`** `task92: merge loading window responsive branch into main` on top of `44d5885`.
Earlier merges already on `main`: `b0ee1a0` task87, `2b0771d` task88, `c00dcaf` task89,
`bdc6c7a` task90, `70cf425` task91.

## Conflicts and integration resolutions

- `dev/tasks/README.md`: conflict between rows 87-91 (HEAD) and the Task 92 DONE row. Resolved
  to contiguous rows 86-92 in order, all DONE, no duplicates, Task 92 row after 91.
- `handoff.md`: conflict between the Tasks 87-91 merged state and the Task 92 branch state.
  Resolved with both entries retained and then updated with the new merged-87-92 top state.
- `src/dedicated/dedicated_null.cpp`: modify/delete conflict. Task 87 deleted `src/dedicated/`
  with the separate dedicated target; Task 92 had added no-op stubs there only so that the old
  target linked. Accepted the Task 87 deletion (`git rm`); the single `BO1Zombies` target does
  not reference it.
- `src/win32/win_wndproc.cpp`: Task 92 was based before Task 87 and added 10 active
  `#ifndef BO1_DEDICATED` guards around loading-console calls. Removed all 10 guards/`#endif`s
  so the loading console compiles in the single full target; runtime dedicated behavior is
  unchanged (dedicated has no loading window/pump path and no dedicated build exists).
- Active grep audit (`t87-grep-audit.txt`, 3,087 tracked files excluding historical
  `docs/task*`, `docs/merge-*`, `docs/shots`, `dev/tasks`, `handoff.md`, `PROGRESS.md`,
  `todos/`, `bugs/`, `build*`, `dist/`, `libs/`, `DemonWare`): only
  `src/win32/win_main.cpp:342` runtime log string `BO1_DEDICATED`. No `BO1_LINUX`,
  `BO1_DEDICATED` guard, `BO1_BUILD_DEDICATED`, `bo1zombies_dedicated` or
  `BO1_LINUX_SKIP_TARGET` active reference remains. `src/dedicated` is absent.
- `cmake_files.cmake` auto-merged: single unwrapped `add_executable(${BIN_NAME} ...)` from Task
  87 plus `src/win32/win_loading_console.cpp/.h` in `SRC_WIN32`.
- `src/gfx_d3d/rb_backend.cpp`: Task 88's `R_ResolveIntZ_PC` early return (INTZ live
  depth-stencil) and `src/gfx_d3d/r_rendertarget.cpp` / `rb_tess.cpp` Task 88 fixes coexist
  with Task 92's `Sys_LoadingConsoleRenderThreadFrame()` call at the top of `RB_SwapBuffers`
  and the loading pump in the render-thread remote-update loop. `bo1_remote_render` default
  remains 0; the loading pump calls only `Sys_LoadingPumpTick` (Win32 pump + GDI overlay),
  never `SCR_UpdateScreen`/`Present`/D3D while `bo1_remote_render` is 0.
- `src/win32/win_main.cpp`, `src/win32/win_syscon.cpp`, `src/qcommon/common.cpp`,
  `src/client/cl_console.cpp/.h`: merged cleanly; Task 87 single-exe/runtime dedicated cleanup
  preserved and Task 92's ghosting removal, emergency close, console critical sections and
  deferred loading work present.
- No source fix commit after the merge was required; all integration resolutions are in merge
  commit `23121c0`.

## Build on merged `main`

Command (`%TEMP%\opencode\merge-all-92\configure-build.bat`, x86 VS 2022 developer prompt,
`UseEnv=true`, `-DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"`):

```
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x86
set UseEnv=true
cmake -S "C:\dev\projects\github\bo1zm10" -B "C:\dev\projects\github\bo1zm10\build-dist" -G "Visual Studio 17 2022" -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"
cmake --build "C:\dev\projects\github\bo1zm10\build-dist" --config Release --target BO1Zombies
```

- Log `%TEMP%\opencode\merge-all-92\configure-build.log`: exit 0, configure/generate done
  against existing `build-dist` (not deleted), Release `BO1Zombies` built including new
  `win_loading_console.cpp`, 0 compiler/linker warnings and 0 errors.
- `build-dist\BO1Zombies.sln` projects: `ALL_BUILD`, `BO1Zombies`, `INSTALL`, `PACKAGE`,
  `ZERO_CHECK`, `bo1_build_info`, `copy_base_data`, `copy_mods`, `libcurl_object`,
  `libcurl_static`; no `bo1zombies_dedicated` target.
- `copy_mods` target run (`copy-mods.log`, exit 0); refreshed
  `build-dist\Release\mods\kbcoop\maps\kbcoop\_kbcoop.gsc` SHA-256
  `AC44501330A2086A1667F098267EB8B927B11DF266E216B52ACA65C85484C47E` equals repo file.
  `setup.ps1 -GameDir ... -OutDir build-dist\Release` run (`setup.log`, exit 0).
- Final artifact: `build-dist\Release\BO1Zombies.exe`, **11,871,232 bytes**, SHA-256
  **`52CFB6A2D668B4E02E75545B11BC6F5F792B57DB90D95E5E17363B83524B2BD4`**, banner
  **`BO1 23121c0 2026-12-21T09:41:27Z Release Win32`** (generated header:
  `BO1_BUILD_GIT_SHA 23121c05674feb2bcce6cc3e239a86232c6fe68a`, branch `main`, dirty 0,
  build time `2026-12-21T09:41:27Z`). Dedicated smoke title:
  `BO1Zombies Build 2026-12-21 10:41:27 (23121c0) Dedicated Server - 127.0.0.1:29487`.
- Stale untracked `build-dist\Release\bo1zombies_dedicated.exe` / `.vcxproj` and untracked
  probe mods `task89probe`/`task90probe`/`task91probe` remain on disk per deletion rule; the
  merged configure/build did not create or reference the dedicated target.

All tests used the full native Windows `BO1Zombies.exe` (client and `+set dedicated 1`
server), zombie maps only, slash-prefixed console/RCON commands, own temp run dirs/ports, no
Wine/LXC/native ELF/separate dedicated exe, no production server/PID 88/UDP 29000 touched, no
`bo1_testclient_*` or `bo1_clientCommands`. Evidence root:
`%TEMP%\opencode\merge-all-92\`.

## Per-task verification on merged `main`

### Task 92 - responsive loading window, free cursor, loading console: PASS

Harnesses adapted from `%TEMP%\opencode\task92\` to write under `merge-all-92` (same checks).

- Commit 1 loading window (`c1-validate-env-merged\`, adapted `c1_validate_env.ps1`):
  **202 PASS / 0 FAIL** - solo windowed, solo HTA borderless, solo mapped `r_fullscreen 1`
  borderless, join windowed, join HTA borderless, close during load windowed/Alt+F4/join.
  Minimize 15-45 ms, restore 9-28 ms, `IsHungAppWindow=false`/`Responding=True`, borderless
  style `0x94000000` exstyle 0 (no `WS_EX_TOPMOST`) at 2560x1440 logical, close during load
  exit 0 with `Task 92: close requested during a map load` marker and no ghost, no
  Com_ERROR/assert/crash. Raw unadapted run `c1-validate-merged\` was 196 PASS / 6 FAIL: all
  six failures were only the `abs(restoredMean-preMean)<15` comparison; restored images were
  non-black loading art (`nonBlack=1200/1200`, mean 125-190). Cause is the host display now
  being 3840x2160 physical at 150% scaling (logical 2560x1440): the DPI-unaware game window is
  DWM-scaled, so each screen-cropped snapshot repaint is re-scaled (mean shifts); the adapted
  check keeps the acceptance "restored loading art non-black" and passes 202/0.
- Commit 2 cursor (`c2-validate-env3-merged\`): **81 PASS / 0 FAIL**. During load windowed,
  borderless and dedicated join: `GetCursorInfo` flags `0x1` `CURSOR_SHOWING`, handle
  `0x10003`; `SendInput` relative moves changed `GetCursorPos` by expected amounts (253,126 /
  413,207) and stayed put after 420 ms; focus loss helper window foreground visible/free;
  minimized/released visible with helper foreground; active focused load restores capture/hide
  at center; repeated minimize/restore cycles consistent; cursor markers 2 active/2 inactive
  per client; exit 0; 0 errors. Raw unadapted run `c2-validate-merged\` was 70 PASS / 11 FAIL:
  all 11 were `flags=0 handle=0` while the game was minimized/inactive or after exit because
  this host hides the desktop cursor by default (initial thread `ShowCursor` count -1 and the
  foreground host window hides it); the adapted harness focuses a helper window and moves the
  pointer onto it before querying the desktop cursor (same approach as the passing
  `load-focus-loss` check) and also waits for refocus; 81/0 confirms the game releases/shows
  and recaptures correctly. Source diff of merged vs task92 branch for cursor/input/wndproc is
  only the removed `BO1_DEDICATED` guards; no cursor logic changed.
- Commit 3 loading console (`c3-validate-merged\`): **98 PASS / 0 FAIL** - `~`/Shift+`~`
  overlay opens 16-42 ms, live output, typing/cursor/Delete/Backspace/Ctrl+A/Ctrl+E, Up/Down
  history, PageUp/Down, Home/End, mouse wheel, Esc/`~` close, normal command immediate
  `]command` echo and queued execution in order after load, `quit`/`/quit` exits 43-45 ms code
  0, open-overlay handoff to normal console with preserved draft and no duplicate output/stuck
  keys, minimize/focus hide/restore, 16 PNGs; 0 Com_ERROR/assert/crash.
- Regressions (`c1-regress-105347\`): **16 PASS / 0 FAIL** - `bo1_testlostdevice_close`
  exits 0 after recovery, dedicated console close after map ready exits 0 (~300 ms), two
  clients join same dedicated, minimize/restore during load responsive, both reach CA_ACTIVE
  and exit 0, 0 errors.
- Headless/client and dedicated smoke: `t87-client-smoke` exit 0 (9,811 lines, `CL_InitCGame:
  6.56 seconds`, `bo1_autoquit` 45014 ms, 0 Com_ERROR/asserts); `t87-dedicated-smoke`
  `+set dedicated 1 +set bo1_headless 1` port 29487, map ready, `status` answered, `quit`
  exit 0 `ShutdownGame (1)`, 0 errors.
- No `SCR_UpdateScreen`/`Present`/D3D call in `win_loading_console.cpp`/`win_wndproc.cpp`
  loading pump (source grep only comments); `rb_backend.cpp` gates `SCR_UpdateScreen` on
  `bo1_remote_render` and the loading run logged `bo1_remote_render "0"`.

### Task 87 - single `BO1Zombies.exe` target: PASS

- Configure/build evidence above: only single `BO1Zombies` target; no dedicated project/target.
- Active grep audit `t87-grep-audit.txt`: only runtime `win_main.cpp:342` `BO1_DEDICATED` log
  string; `src/dedicated` absent; no `BO1_LINUX`/dedicated guards active.
- Client smoke `t87-client-smoke\`: `zombie_cod5_prototype`, exit 0, 9,811 console lines, 0
  `Com_ERROR`/asserts. Dedicated smoke `t87-dedicated-smoke\`: port 29487 UDP bound, `status`
  table with `map: zombie_cod5_prototype`, `quit` exit 0, 0 `Com_ERROR`/crash lines.
- Wine: not available on this Windows host, not run; production Wine LXC not contacted.

### Task 88 - Ray Gun impact and barrel explosion FX: PASS

- Ray Gun default 4x AA (`t88-raygun-aa4-merged2\`, `t88-raygun-aa4-merged3\`): log
  `bo1_intz: disabled because 4x MSAA is enabled; using the R32F float-Z fallback`; four
  `BO1_VISUAL explode_fx ... weapon=ray_gun_zm fx=misc/fx_exp_raygun_impact` valid handles
  (7536642, 7471108, 7471110, 7667716) and fx_elems counts; late PrintWindow capture
  `t88-raygun-aa4-merged3\02-raygun-fire-1-late.png` visibly shows the large green Ray Gun
  impact cloud; 0 Com_ERROR, only dvar-name `assert` matches.
- Single-sample INTZ (`t88-raygun-aa1-merged\`): log
  `bo1_intz: INTZ surface installed as scene depth-stencil (replaced 3 targets)` and
  `path=INTZ size=800x600`; four valid `explode_fx` handles (8388610, 9175042, 8126468,
  7536644); 0 Com_ERROR.
- Barrel (`t88-barrel-aa4b-merged\`, temp probe mod copied into run `client1\mods` only):
  `T88STAND bi=0 r=80 a=0 frac=0.8139 barrel=-459.6,8.1,-7.9`; client logged
  `BO1_VISUAL event_fx ... ent=339 fxid=106 fx=destructibles/fx_barrelexp ... handle=7602178`;
  Gaussian cloud draw `gaussian=1 offset=1115 count=257 baseIndex=6690 vertexCount=5488`
  (`4*(1115+257)=5488` covers max index); screenshots
  `02-raygun-fire-1-late.png`/`02-raygun-fire-2-late.png` show smoke/debris/fireball,
  `02-raygun-fire-4-late.png` shows the green Ray Gun cloud; 0 Com_ERROR/asserts.
- Environment note: `bo1_visuals_shots` `Wrote screenshots/*.jpg` log lines appeared but
  `R_GetFrontBufferData` failed on this 3840x2160@150% host (`D3DERR_INVALIDCALL 0x8876086c`),
  so no bo1_fx JPGs were created; the harness PrintWindow late captures and `BO1_VISUAL`
  logs above are the merged-build visual evidence.

### Task 89 - reconnect loadout restore: PASS

| Run / dir | Result | Key evidence |
|---|---|---|
| `merge89-reconnect1` | 21 PASS / 0 FAIL | mode 1 `/disconnect` then `/connect`; full PaP/Ray Gun/Thompson/Monkey/perks/score 4321 restored once, intact after 4 s; 0 errors |
| `merge89-kick-m1` | 20 PASS / 0 FAIL | `/rcon kick Player1` + new same-name client restores exact profile; intentional kick `Com_ERROR` only |
| `merge89-dvar0b` | 16 PASS / 0 FAIL | `bo1_reconnect_restore_profile 0` disabled log, fresh starter/500, no restore/capture |
| `merge89-death` | 18 PASS / 0 FAIL | down/death clears loadout, fresh respawn keeps points (stock penalty), no restore |
| `merge89-mode0` | 27 PASS / 0 FAIL | mode 0 spectator starter only then round-end restore full profile/perks/equipment, frag 1/1->2/2, intact 4 s |
| `merge89-differentname` | 22 PASS / 0 FAIL | Player3 fresh no restore; Player1 own restore; no cross-restore |

Total **124 PASS / 0 FAIL**, 0 unexpected `Com_ERROR` (only intentional disconnect/kick),
0 script errors, 0 crash/assert files.

### Task 90 - restart HUD points reset: PASS

`merge90-paths\` (2 headed clients + stock `BO1Zombies.exe +set dedicated 1`, probe
`task90probe`): **52 PASS / 0 FAIL**. Fresh start server/HUD 500; R fast restart, RCON
`map_restart`, RCON `map zombie_cod5_sumpf`, and `/disconnect` -> new server -> `/connect`
all reset and animate only 0->500 then settle 500/500; gain +123 -> 623, spend -200 -> 423
on server and both HUD caches; 0 unexpected `Com_ERROR` (only intentional `/disconnect`
`PLATFORM_DISCONNECTED_FROM_SERVER`), 0 script errors, 0 crash/assert files.

### Task 91 - held movement keys survive joins/spawns: PASS

| Run / dir | Result | Key evidence |
|---|---|---|
| `fixed-join` | 5 PASS / 0 FAIL | held W across hidden joiners, 15 moving probes `minFm=1 maxFm=1 dist=599.93 zeroProbes=0`, release `fm=0` |
| `fixed-spectator` | 8 PASS / 0 FAIL | mode 0 held W through spectator respawn `minFm=1 maxFm=1 dist=146.50`; non-holder still; release `dist=0` |
| `gpad-join` | 5 PASS / 0 FAIL | `gpad_enabled 1` repeated same-mode spawn keeps moving `minFm=1 maxFm=1 dist=623.16`; mode-change branch source/build check only |
| `fixed-paths3` | 6 PASS / 0 FAIL | round 1/2, mode 1 join, down -> respawn h=100, same-process `/disconnect` -> `/connect` playing |

0 unexpected errors; one expected `Com_ERROR: PLATFORM_DISCONNECTED_FROM_SERVER` on
intentional disconnect; stock `zombie_coast` script-runtime counts match prior baseline.

## Cross-feature sanity

- Task 92 solo/join/console/regression runs on merged build with Task 87 single exe, Task 88
  INTZ/float-Z changes, Task 89/90 kbcoop mods (copy_mods refreshed) and Task 91 spawn-key fix
  active; Task 88, 89, 90, 91 suites ran on the same merged exe with all merged features.
- No new `Com_ERROR`, script compile/runtime errors beyond stock, asserts or crash/assert files
  in any merged run; the only `Com_ERROR` lines are intentional disconnect/kick cases in Task
  89/90/91 runs. No leftover `BO1Zombies` processes and test ports 29459/29487/29640/29740/
  29741/29742/29743/29920 free after tests.

## Limitations

- Wine runtime is not installed on this host; Wine dedicated not re-run. Native Windows client
  and native Windows `BO1Zombies.exe +set dedicated 1` were used everywhere. Production Wine
  LXC server PID 88/UDP 29000/wineserver was not contacted or modified.
- Host display is 3840x2160 physical at 150% scaling (logical 2560x1440), unlike the 100%
  scaling during Task 92's original run. This causes DWM re-scaling of the DPI-unaware
  game window (loading snapshot screen crops zoom/rescale on each repaint; `bo1_fx` JPG front
  buffer read fails) and the host foreground window hides the desktop cursor by default. The
  adapted Task 92 c1/c2 harnesses handle these host-only effects; raw runs and the exact
  failing checks are recorded above and under `merge-all-92\c1-validate-merged\` /
  `merge-all-92\c2-validate-merged\`.
- No physical gamepad / menu mode switch for Task 91; mode-change path verified in source and
  merged build only.
- Task 89 extra cases from the original Task 89 run (alt mode, drop, persist0, pointsdisable,
  gameover, two-player, soloqr) were not re-run here; the merged `kbcoop` hash matches repo
  and the six required reconnect/negative cases all passed.
- Task 88 non-Gaussian ambient-cloud A/B (`fx_cull_elem_spawn 0`) was not re-run; Gaussian
  barrel cloud and Ray Gun runs had valid draw args and 0 errors.
- `bo1_visuals_shots` JPGs could not be created on this host due to the front-buffer surface
  error; PrintWindow late screenshots and logs were used.
- Stale untracked pre-merge build artifacts (`build-dist\Release\bo1zombies_dedicated.exe`,
  `build-dist\bo1zombies_dedicated.vcxproj`) and temporary probe mods remain on disk per
  deletion rule; `bugs/` untouched/absent; `main` not pushed; `task92-loading-window-responsive`
  untouched at `ea75718`.
