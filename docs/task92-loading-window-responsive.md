# Task 92 - responsive loading window and free cursor

Status: DONE (2026-12-20); loading console overlay reverted on `main` (2026-12-21)

Branch: `task92-loading-window-responsive`, created from `main` `c3071f7`.
Four commits on the branch (spec/queue, then one commit per stacked step with
the final docs included in commit 3); not pushed. Commit 3 (loading console
overlay) was reverted on `main` per the owner: no console is needed during the
loading screen. The window and cursor fixes from commits 1 and 2 remain.

- `e2501fd` `task92: add task spec and queue entry` (spec + README queue row)
- `39d6340` `task92: responsive loading window, safe close and borderless fullscreen` (commit 1)
- `149c691` `task92: show normal free Windows cursor during map load` (commit 2)
- `ea75718` `task92: usable loading console overlay without D3D Present` (commit 3; reverted on `main`)

## What happened

Owner report: during map loading the headed Windows client could not be
minimized and sometimes stayed unresponsive; one incident left a black
full-screen window in front of Task Manager and the desktop, with Alt+F4 doing
nothing until the process eventually killed itself.

Baseline repro on `main` + `e2501fd` (full `BO1Zombies.exe`, `zombie_coast`,
solo `+devmap` and dedicated `+connect`, 800x600 windowed and HTA-style
`r_fullscreen 1` 1920x1080; evidence `%TEMP%\opencode\task92\baseline-repro\`):

- Windowed and dedicated-join loads: the process was not responding during
  `CL_InitCGame`; a minimize request posted 0.2 s into the load was serviced
  only after the load ended (measured completion 4118 ms after the request on
  the solo windowed run, 6-7 ms after load end). On the full-screen join the
  window was still not iconic after 8000 ms while the load ran.
- The full-screen launch created the exclusive path: style `0x14000000`,
  exstyle `0x8` (`WS_EX_TOPMOST`), client 1920x1080, log
  `Attempting 1920 x 1080 fullscreen with 32 bpp at 60 hz`. Restoring the
  full-screen join window after the load gave a black client (`mean=0
  nonBlack=0/4800`).
- The exact transient black-topmost-covering-Task-Manager incident was **not**
  reproduced deterministically. The structural baseline evidence (exclusive
  `WS_EX_TOPMOST` window, queued minimize/close, unresponsive window thread)
  is recorded instead; no claim is made that the incident itself was replayed.

## Conditions

- Native Windows full `BO1Zombies.exe` Release Win32 (x86), zombie maps only,
  `+set dedicated 1` servers from the same exe.
- Windowed 800x600, HTA borderless full-screen (`r_fullscreen 0 r_borderless 1
  vid_xpos 0 vid_ypos 0`, 1920x1080 monitor) and legacy `r_fullscreen 1`
  launches; solo `+devmap zombie_coast` and dedicated `+connect`.
- Main-thread synchronous map load with the default `bo1_remote_render 0`
  (static loading frame, no D3D `Present`).
- Validation used `%TEMP%\opencode\task92\` only; no Wine/LXC, no
  `bo1_testclient_*`/`bo1_clientCommands`, no `bo1_remote_render 1` and no
  changes to `bugs/` or production servers.

## Root cause

1. **Window owner thread stops pumping.** The render thread owns the game
   window and normally pumps Win32 messages from `RB_SwapBuffers`. With
   `bo1_remote_render 0` the render thread's loading remote-update loop skips
   `SCR_UpdateScreen()` and never reaches that pump. `Win_GetEvent` pumps only
   for a dedicated server, and `Sys_LoadingKeepAlive` dropped headed
   keyboard/char/console events. Window-management messages queued for the
   whole load and input was discarded. `DisableProcessWindowsGhosting` removed
   Windows' ghost/End-now rescue without making the window responsive.
2. **Exclusive full-screen window.** The HTA fullscreen option passed
   `r_fullscreen 1` plus a mode/refresh, selecting the exclusive D3D9
   full-screen window (`WS_POPUP` + `WS_EX_TOPMOST`, display-mode switch). A
   topmost window owned by a stalled message thread could stay above the
   desktop/Task Manager.
3. **No cursor release.** Normal frames hide/re-center the system cursor
   (`IN_*` capture paths, `RB_SwapBuffers` ShowCursor loop); none of that runs
   during the synchronous load, and no render-side input path existed to
   release the cursor.
4. **Restored loading art was discarded.** Minimizing during load discarded the
   D3D9 surface; because no `Present` runs during the static load, restoring
   the window showed a black client or the desktop behind the borderless
   window.

## Fix

### Commit 1 - loading window pump, safe close, borderless full-screen (`39d6340`)

- `src/gfx_d3d/rb_backend.cpp`: extracted the `RB_SwapBuffers` Win32
  `PeekMessageA`/`DispatchMessageA` pump into a shared `Sys_PumpWin32Messages`
  (`win_wndproc.cpp/.h`). The render thread's loading remote-update loop marks
  the explicit loading-pump state (`Sys_LoadingPumpBegin`/`End`) and calls
  `Sys_LoadingPumpTick()` at about 60 Hz when `bo1_remote_render` is 0, without
  `SCR_UpdateScreen`, `Present`, D3D or GPU/resource work. `SCR_UpdateScreen`
  stays gated only by `bo1_remote_render`, so the remote-render path is
  unchanged.
- `src/win32/win_wndproc.cpp/.h`: `MainWndProc` branches to
  `MainWndProcLoading` while loading. Minimize/restore/maximize, activation,
  focus, non-client messages and `WM_CLOSE`/`SC_CLOSE`/`WM_ENDSESSION` are
  handled promptly (`DefWindowProc` for window management, loading-state
  updates without capture/recenter/key-clear); gameplay key/char/mouse/wheel
  events are discarded while loading. Resize/`WM_EXITSIZEMOVE`
  `vid_restart` requests are deferred to `Sys_LoadingPumpDeferredWork` on the
  main thread after the load ends. `WM_CLOSE` during load calls
  `Sys_LoadingPumpCloseNow` (hide window + `TerminateProcess(0)`, logged).
  At pump start a visible/foreground GDI snapshot of the loading frame is
  captured (no D3D readback) and repainted on restore `WM_PAINT`/
  `WM_ERASEBKGND` suppression so a restored window shows the loading art
  instead of black.
- `src/win32/win_main.cpp/.h`: removed the `DisableProcessWindowsGhosting`
  call (Windows ghosting left on; log `bo1_ghosting: enabled ...`), added the
  emergency close helper.
- `src/gfx_d3d/r_init.cpp`, `r_dvars.cpp/.h`: `r_fullscreen 1` now maps to the
  existing desktop borderless full-screen window path (`WS_POPUP` without
  `WS_EX_TOPMOST`, windowed D3D device, no display-mode switch). Normal
  windowed and `r_borderless` behavior are kept. Old exclusive mode is gated
  behind the unsupported developer/test dvar `bo1_exclusive_fullscreen`
  (default 0).
- `dist/Run game.hta`, `dist/Server Join via IP.hta`, `dist/README.md`:
  fullscreen choices emit `r_fullscreen 0 r_borderless 1 vid_xpos 0 vid_ypos 0`
  at native monitor size; resolution choices are disabled with a note while
  fullscreen is selected and stay meaningful for Windowed.

### Follow-up on `main` - borderless fullscreen minimizes on focus loss (ET:Legacy style)

Owner report after the merge: pressing the Windows key or Alt+Tab in the
borderless full-screen client showed the Start menu / taskbar and opened
windows, but the game stayed visible behind them instead of disappearing to
the taskbar. ET:Legacy (SDL fullscreen, `sdl_input.c` `IN_WindowFocusLost`)
minimizes its fullscreen window when it loses focus (`minimize` ->
`SDL_MinimizeWindow`), while normal windowed mode stays on screen.

`src/win32/win_wndproc.cpp` now mirrors that behavior for the desktop
borderless full-screen window only (`R_IsBorderlessWindow()` and `WS_POPUP`;
both the HTA `r_fullscreen 0 r_borderless 1` path and the mapped
`r_fullscreen 1` path): `WM_ACTIVATE` with `WA_INACTIVE` and `WM_KILLFOCUS`
call `ShowWindow(hWnd, SW_MINIMIZE)` in both the normal and the loading-pump
message paths. A reentrancy guard covers the nested messages sent by
`ShowWindow`. Normal windowed mode keeps its existing focus-loss behavior
(release mouse/keys, stay on screen). No other borderless/window behavior was
changed.

Validated on native Windows `BO1Zombies.exe` (`zombie_coast`, evidence
`%TEMP%\opencode\borderless-focus\run3\PASS-FAIL.txt`, 35 PASS / 0 FAIL):
HTA borderless during load (helper focus loss minimizes in 1 ms, not hung,
restore + load completes to `CA_ACTIVE`), in-game real `SendInput` Win key
minimizes in 141-299 ms with Start menu open, real Alt+Tab minimizes in 0 ms,
restore recovers the foreground and remains responsive, mapped
`r_fullscreen 1` minimizes in 45-63 ms, normal windowed does not minimize on
focus loss, all runs exit 0 with 0 `Com_ERROR`/asserts. Build
`build-dist\Release\BO1Zombies.exe` 11,863,552 B SHA-256
`9611EE5FCD426E3973405200778AACF32C9C76638D292F03305E60747272172B`.

### Commit 2 - visible free Windows cursor during load (`149c691`)

- `src/win32/win_input.cpp/.h`: loading cursor hold
  (`Sys_IsLoadingCursorReleased`, `IN_LoadingPumpBegan/Tick/Finished`).
  `Began` releases capture/clip, clears mouse-active state and shows the system
  cursor; `Tick` keeps capture/clip released and forces
  `IN_ShowSystemCursor(true)`; guards in `IN_ActivateMouse`,
  `IN_DeactivateMouse`, `IN_ShowSystemCursor`, `IN_RecenterMouse` and
  `IN_MouseMove` keep the cursor visible/free for the whole hold (including
  per-segment pump restarts). `Finished` runs on the main thread after the
  load: if the window is active, visible, not minimized and foreground it
  restores normal activation/capture; if the load ended minimized/inactive it
  keeps the cursor released until the normal later activation path.
- `src/gfx_d3d/rb_backend.cpp`: `RB_SwapBuffers` skips its ShowCursor
  suppression loop while the loading hold owns the cursor.
- `src/win32/win_wndproc.cpp`: pump begin/tick/deferred work call the cursor
  transitions; pump active/inactive log markers are emitted once per
  startup/load instead of per remote-update segment.
- `src/dedicated/dedicated_null.cpp`: no-op stubs so the dedicated target
  links.

### Commit 3 - loading console overlay (reverted on `main`)

`ea75718` added a GDI-only `~` loading console overlay (`win_loading_console.cpp/.h`,
`MainWndProcLoading` key/char/wheel routing, `Sys_LoadingConsoleRenderThreadFrame`
in `RB_SwapBuffers`, `CRITSECT_CONSOLE` around `Con_Close`/`Con_InitMessageBuffer`
and `extern Console con`). On 2026-12-21 the owner confirmed no console is needed
during the loading screen, and commit `ea75718` was reverted on `main`
(`git revert ea75718`). The overlay sources, cmake entries, hooks and
loading-console-only docs were removed; the commit 1 window/borderless/close
fixes and commit 2 cursor fixes remain.

## Validation

All evidence under `%TEMP%\opencode\task92\`; builds used
`cmake --build build-dist --config Release` via VsDevCmd `-arch=x86`
(`build.bat`), exit 0, no warnings in the final build.

### Builds

| Step | Command/result | `BO1Zombies.exe` size/SHA-256 | Dedicated exe | Banner |
| --- | --- | --- | --- | --- |
| Commit 1 | `build-commit1d.log` exit 0 | 11,856,896 B `120E2707BF7561184E8A40382D22F7AF0FBAC80FACDA492C7825AE65A225C90A` | built | `BO1 e2501fd-dirty 2026-12-20T08:57:49Z Release Win32` |
| Commit 2 | `build-commit2b.log` exit 0 | 11,857,408 B `4ADBB5AFB9548F594CB09908597FB65EB1AD73287C58C5007FE77484B8F2DFED` | stubs linked | `BO1 39d6340-dirty 2026-12-20T09:19:47Z Release Win32` |
| Commit 3 | `build-commit3f.log` exit 0 | 11,866,112 B `61A27F8A9F4C44AD72028C29C67AD4943F3FEF8AE041845936B29014522E71FD` | 5,188,096 B `1AFC3C75B0F01660836832833692FF893646F26D39203FDA13A16E8AA47F8935` | `BO1 149c691-dirty 2026-12-20T09:47:44Z Release Win32` |

The `-dirty` suffix is expected: each exe was built from the branch working
tree before its commit was created. Only the full native Windows exe was
tested; no Wine/LXC, native Linux/ELF, or separate dedicated exe was used per
owner rule.

### Commit 1 (`c1-validate3\`, `c1-regress-101429\`)

- `c1-validate3\PASS-FAIL.txt`: **202 PASS / 0 FAIL** (solo windowed, solo HTA
  borderless, solo legacy `r_fullscreen 1` mapped, join windowed, join HTA
  borderless; minimize/restore at 500/2000/5000/8000 ms into `CL_InitCGame`).
  Minimize latency 18-45 ms, restore 9-28 ms (target <100 ms);
  `IsHungAppWindow=false` and `Responding=true` at every point; held minimize
  stayed iconic; restored client-region loading art matched the pre-minimize
  capture (not black; windowed mean 8.81 pre/post, borderless 27.66/35/30;
  snapshots captured via GDI); no ghost/Not-responding title suffix; solo
  `CL_InitCGame` 10.32-10.35 s to CA_ACTIVE, join 18.59-18.71 s.
- Borderless checks: style `0x94000000` (`WS_POPUP|WS_VISIBLE`), exstyle
  `0x00000000` (no `WS_EX_TOPMOST`), client 1920x1080 at (0,0); logs show
  `Attempting 1920 x 1080 borderless window`, no `fullscreen with 32 bpp`;
  mapped `r_fullscreen 1` logs `borderless: r_fullscreen 1 mapped to desktop
  borderless full-screen`.
- Close during load: solo windowed `WM_CLOSE` exit 0 in 32 ms; solo borderless
  real SendInput Alt+F4 exit 0 in 234 ms; join windowed `WM_CLOSE` exit 0 in
  23 ms; each logged `Task 92: close requested during a map load` and left a
  usable desktop/no ghost.
- Regressions `c1-regress-101429\` **16 PASS / 0 FAIL**: `bo1_testlostdevice`
  1500 + `bo1_testlostdevice_close` 500 simulated loss/WM_CLOSE/recovery exit
  0; dedicated `zombie_coast` server reached map ready and console `WM_CLOSE`
  exited code 0 in 301 ms; two headed windowed clients joined the same
  dedicated server, both minimized/restored during load and reached
  `CA_ACTIVE`, both closed exit 0; no `Com_ERROR`/assert/crash.
- Headless smokes `headless-c1-client`/`headless-c1-server` exit 0.

### Commit 2 (`c2-validate\`)

- `c2-validate\PASS-FAIL.txt`: **81 PASS / 0 FAIL** across solo windowed,
  solo borderless full-screen, join borderless, load-ends-minimized and
  load-ends-inactive runs.
- During load (0.5 s, after minimize/restore, while minimized, with a helper
  window focused, after refocus and at ~8 s): `GetCursorInfo` flags `0x1`
  (`CURSOR_SHOWING`), handle `0x10003` (nonzero, stable); `SendInput` relative
  moves changed `GetCursorPos` by the expected amounts and stayed put after
  420 ms (no snap-back/recenter); minimize during load completed in <200 ms,
  stayed `CURSOR_SHOWING` while minimized and returned visible/free after
  restore/refocus.
- Load ending minimized: at `CA_ACTIVE`+0.9 s still iconic, cursor visible,
  relative move worked (capture not resumed); after restore+focus normal
  capture/hide returned. Load ending inactive (helper window foreground): at
  `CA_ACTIVE`+0.9 s not foreground, cursor visible/free; after focusing the
  game normal capture/hide returned.
- After load active+focused (all runs): cursor flags `0x0` (hidden), relative
  move left it hidden at window center (windowed pos `(408,319)` vs center
  `(408,320)`; borderless `(960,540)`), i.e. normal capture/recenter restored.
  Repeated minimize/restore cycles did not invert/stick ShowCursor count;
  desktop cursor returned `CURSOR_SHOWING` `0x1` after each exit. Pump log
  markers: 2 active / 2 inactive per client (no per-segment spam).
- Headless client `headless-c2-client` and server `headless-c2-server` smokes
  exit 0.

### Commit 3 (`c3-validate\`, `c1-regress-105146\`, `headless-c3-*`) - reverted

Commit 3's overlay validation (98 PASS / 0 FAIL) and the follow-up regression
run against its exe are kept under `%TEMP%\opencode\task92\` as historical
evidence only; the overlay feature itself was reverted on `main` per the owner
and is no longer part of the build. No `SCR_UpdateScreen`/`Present`/D3D call is
made from the loading pump; the solo-windowed run logged default
`bo1_remote_render 0` and the `bo1_loadingpump` markers.

### Honest notes on dedicated close and the black-screen incident

- The early dedicated `+devmap` startup-load `WM_CLOSE` path was observed in
  the harness to stay queued until the load ends (pre-existing
  `win_syscon`/`Sys_LoadingKeepAlive` path, not modified by Task 92); the
  dedicated console close **after map ready** exits code 0 in about 301-304 ms
  with `quitting` logged, and that was re-verified for commit 3.
- The exact black-topmost incident was not deterministically reproduced; the
  before/after evidence is the baseline exclusive `WS_EX_TOPMOST`/queued
  minimize/black restore measurements versus the mapped borderless
  no-topmost path and prompt, non-black minimize/restore in commit 1.

## Files/evidence

- Code (remaining on `main`): `src/win32/win_wndproc.cpp`,
  `src/win32/win_input.cpp/.h`, `src/win32/win_main.cpp/.h`,
  `src/gfx_d3d/rb_backend.cpp`, `src/gfx_d3d/r_init.cpp`,
  `src/gfx_d3d/r_dvars.cpp/.h`, `dist/Run game.hta`,
  `dist/Server Join via IP.hta`, `dist/README.md`. Commit 3's overlay files
  (`src/win32/win_loading_console.cpp/.h`, `cmake_files.cmake` entries,
  `src/client/cl_console.cpp/.h` changes) were removed by the revert.
- Docs/registry: this file,
  `dev/tasks/task92-loading-window-responsive/task92-loading-window-responsive.md`
  (Result filled), `dev/tasks/README.md` Task 92 DONE, `handoff.md` top
  Current state block.
- Evidence root `%TEMP%\opencode\task92\`: `baseline-repro\` (baseline
  harness/logs/PNGs), `c1-validate3\`, `c1-regress-101429\`,
  `headless-c1-client\`, `headless-c1-server\`, `c2-validate\`,
  `headless-c2-client\`, `headless-c2-server\`, `c3-validate\` (98 checks,
  `harness.log`, `PASS-FAIL.txt`, console logs, `solo-loading-output.png`,
  `solo-edit-abcZ.png`, `solo-scroll-*.png`, `join-overlay.png`,
  `borderless-overlay*.png`, `handoff-normal-console-*.png`,
  `c3-*-after-quit.png`, `final-desktop.png`), `c1-regress-105146\`,
  `headless-c3-client\`, `headless-c3-server\`, `build-commit*.log`,
  `c3_validate.ps1` and harness helpers. Earlier intermediate runs
  (`c3-test1`, `c3-test2`) were script-fix passes, not final evidence.

## Limitations

- Only native Windows full `BO1Zombies.exe` on `zombie_coast` was exercised;
  no Wine/LXC, native Linux, separate dedicated exe, bots or full round
  gameplay. Multiplayer maps are out of scope.
- The loading console overlay (commit 3) was reverted on `main`; there is no
  console input/output path during the loading screen.
- The loading-art restore snapshot is a GDI capture taken when the game client
  is visible/foreground at pump start; a load that starts fully behind another
  application has no captured frame to repaint (fallback painted fill).
- `bo1_exclusive_fullscreen 1` keeps the old exclusive display-mode path only
  as an unsupported developer/test switch; normal `r_fullscreen 1` and the
  HTAs map to borderless desktop full-screen.
- Dedicated/headless behavior was intentionally left unchanged; the pre-existing
  dedicated startup-load close queue behavior and the exact original
  black-topmost incident remain as described above.
