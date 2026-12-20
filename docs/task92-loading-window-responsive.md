# Task 92 - responsive loading window, free cursor and usable console

Status: DONE (2026-12-20)

Branch: `task92-loading-window-responsive`, created from `main` `c3071f7`.
Four commits on the branch (spec/queue, then one commit per stacked step with
the final docs included in commit 3); not pushed.

- `e2501fd` `task92: add task spec and queue entry` (spec + README queue row)
- `39d6340` `task92: responsive loading window, safe close and borderless fullscreen` (commit 1)
- `149c691` `task92: show normal free Windows cursor during map load` (commit 2)
- commit 3 `task92: usable loading console overlay without D3D Present` (loading console overlay, this write-up, filled spec Result, README DONE row, `handoff.md` top state)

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
3. **No cursor release or loading console.** Normal frames hide/re-center the
   system cursor (`IN_*` capture paths, `RB_SwapBuffers` ShowCursor loop); none
   of that runs during the synchronous load, and no render-side input path
   existed to release the cursor or accept console input.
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
  events are discarded while the console is closed. Resize/`WM_EXITSIZEMOVE`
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

### Commit 3 - usable loading console overlay without `Present`

- `src/win32/win_loading_console.cpp/.h` (new; added to `SRC_WIN32` in
  `cmake_files.cmake`): GDI-only `BO1LoadingConsoleOverlay` `WS_CHILD` window
  over the game client. It renders the existing console output buffer
  (`con.consoleWindow`, lines with `^` color codes), input line and caret in a
  double-buffered GDI backbuffer; it never calls `SCR_UpdateScreen`,
  `SCR_UpdateFrame`, D3D or `Present`.
- Input while loading: `~`/Shift+`~` (VK_OEM_3) toggles the overlay, Esc
  closes it, and gameplay input stays discarded while it is closed. When open
  it supports typing, Left/Right (and Ctrl word movement), Delete, Backspace,
  Home/End cursor, Ctrl+A/Ctrl+E, Enter, Up/Down history, Page Up/Down,
  Home/End output top/bottom, mouse wheel, Ctrl+V clipboard paste off the
  normal clipboard helper, and ignores Tab (no render-thread autocomplete).
  Output/input/scroll state is read and written under `CRITSECT_CONSOLE`.
  The backtick/tilde composed character is dropped so keyboard layouts where
  it arrives late as a dead-key char cannot type `~` into the field.
- Commands: Enter echoes `]command` immediately to console output/log
  (`Com_Printf(0, "]%s\n", raw)`), strips a leading `/` or `\` for the queued
  command, and stores normal commands in a loading-side FIFO. `quit`/`/quit`
  immediately calls the commit 1 `Sys_LoadingPumpCloseNow` close path. Queued
  commands are flushed to `Con_Restricted_AddBuf` on the main thread in
  `Sys_LoadingConsoleOnMainFrame()` from `Sys_LoadingPumpDeferredWork()` after
  the load ends, preserving order.
- Overlay/window lifecycle: the child follows the owner client size; it is
  hidden on owner minimize/focus loss/inactivation and shown again with the
  same state when restored/refocused. If the overlay is still open when the
  load ends, the main thread sets console key catcher 1 (`Key_AddCatcher(0,1)`)
  and the render thread destroys the GDI child in `RB_SwapBuffers` before the
  next normal Present (`Sys_LoadingConsoleRenderThreadFrame`); the field,
  output and scroll state already hold the shared console state, so the normal
  in-game console opens with the draft preserved and no duplicate output or
  stuck key catcher.
- `src/win32/win_wndproc.cpp`: loading `WndProc` routes `WM_KEYDOWN`, `WM_CHAR`,
  `WM_MOUSEWHEEL`/`MSH_MOUSEWHEEL` and owner size/activation/focus messages to
  the overlay while keeping all gameplay handling discarded.
- `src/gfx_d3d/rb_backend.cpp`: calls `Sys_LoadingConsoleRenderThreadFrame()`
  at the top of `RB_SwapBuffers` (normal Present path only).
- `src/client/cl_console.cpp/.h`: `Con_Close` and `Con_InitMessageBuffer` take
  `CRITSECT_CONSOLE`; `extern Console con;` exposed for the overlay snapshot.
  The dedicated build keeps the new calls behind `#ifndef BO1_DEDICATED`; no
  dedicated behavior change.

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

### Commit 3 (`c3-validate\`, `c1-regress-105146\`, `headless-c3-*`)

- `c3-validate\PASS-FAIL.txt`: **98 PASS / 0 FAIL** (six headed runs:
  `c3-solo-windowed`, `c3-solo-borderless`, `c3-join-quit`,
  `c3-join-borderless`, `c3-handoff-open`, `c3-solo-quit-slash`; logs,
  console logs, harness log and 16 PNGs in the same directory).
  - Solo windowed: `~` opened the GDI child in 26-42 ms; overlay state showed
    `rows=33 scroll=591 visible=33 active=591 hash=...`; typing advanced the
    caret, Left/Right/Delete/Backspace/Ctrl+A/Ctrl+E worked, Enter echoed
    `/clientinfo` immediately (active 591 -> 592, hash changed) and executed
    queued `/clientinfo` then `/cmdlist` after load in order
    (`echoClient=7258 echoCmd=7259 loadLine=7264 execClient=7276
    execCmd=7948`); Up/Down history, Page Up/Down (593 -> 560 -> 593), Home
    (scroll=33), End (bottom), mouse wheel up/down, Esc close, Shift+`~`
    reopen (16 ms) and `~` close all passed; normal in-game console opened,
    accepted a typed command and executed it; overlay log markers present
    without spam; client closed exit 0 with no `Com_ERROR`/assert/crash.
  - Solo borderless full-screen: style `0x94000000 ex=0x00000000`, client
    1920x1080 preserved with overlay; Shift+`~` opened in 16 ms, overlay
    showed live loading output (`rows=62 active=564`), typed `/clientinfo`
    echoed and cleared; Page Up/End scrolled; focus loss hid the overlay while
    the cursor stayed `CURSOR_SHOWING` and it returned with draft `keepme`;
    minimize hid it (26 ms) and restore brought it back; Esc closed and the
    loading art returned; queued `/clientinfo` executed after load
    (`loadLine=7265 execClient=7277`), exit 0.
  - Join borderless during a dedicated server load: overlay opened in 16 ms,
    showed output (`rows=62 active=269`), echoed `/clientinfo` (active 269 ->
    270), mouse wheel scrolled (270 -> 267 -> 270), focus loss/minimize hid it
    and restore returned it with draft `draftjoin`, `~` closed it, queued
    `/clientinfo` executed after the join load (`loadLine=9338
    execClient=9362`), exit 0, no server/client errors.
  - Handoff-open: typed draft `/clientinfo` left in the overlay through load
    end; load reached `CA_ACTIVE`, GDI child was destroyed on handoff, the
    normal in-game console opened with the draft and submitted it after load
    (`loadLine=7262 draftSubmit=8018 execClient=8019`), queued `/cmdlist` from
    load executed (`execCmd=7931`), no duplicate output, normal console
    closes/reopens without stuck key catchers, process responsive, exit 0.
  - Quit during load: `quit` on dedicated join exited via the commit 1 close
    path in 43 ms (`c3-join-quit`), `/quit` on solo exited in 45 ms
    (`c3-solo-quit-slash`), both code 0, echo/close marker logged, desktop
    usable (deskMean=29.35, no ghost), server clean.
- Regressions `c1-regress-105146\` **16 PASS / 0 FAIL** against the commit 3
  exe (lost-device close exit 0, dedicated console close after map ready exit
  0 in 304 ms, two-client loaded/closed exit 0); headless client
  `headless-c3-client` and server `headless-c3-server` exit 0 with banner
  `BO1 149c691-dirty 2026-12-20T09:47:44Z Release Win32` and no Steam files
  written.
- No `SCR_UpdateScreen`/`Present`/D3D call is made from the loading pump or
  overlay; the solo-windowed run logged default `bo1_remote_render 0` and the
  `bo1_loadingpump` markers.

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

- Code: `src/win32/win_loading_console.cpp/.h` (new), `cmake_files.cmake`,
  `src/win32/win_wndproc.cpp`, `src/win32/win_input.cpp/.h`,
  `src/win32/win_main.cpp/.h`, `src/gfx_d3d/rb_backend.cpp`,
  `src/gfx_d3d/r_init.cpp`, `src/gfx_d3d/r_dvars.cpp/.h`,
  `src/client/cl_console.cpp/.h`, `src/dedicated/dedicated_null.cpp`,
  `dist/Run game.hta`, `dist/Server Join via IP.hta`, `dist/README.md`.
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
- The loading console overlay is a GDI-only child over the static loading
  frame; it does not render video/animated loading art, adds no autocomplete
  during load, and ignores Tab. Commands typed during load execute only after
  the load finishes (only `quit`/`/quit` acts immediately); commands are
  capped at 64 pending entries x 255 chars.
- The loading-art restore snapshot is a GDI capture taken when the game client
  is visible/foreground at pump start; a load that starts fully behind another
  application has no captured frame to repaint (fallback painted fill).
- `bo1_exclusive_fullscreen 1` keeps the old exclusive display-mode path only
  as an unsupported developer/test switch; normal `r_fullscreen 1` and the
  HTAs map to borderless desktop full-screen.
- Dedicated/headless behavior was intentionally left unchanged; the pre-existing
  dedicated startup-load close queue behavior and the exact original
  black-topmost incident remain as described above.
