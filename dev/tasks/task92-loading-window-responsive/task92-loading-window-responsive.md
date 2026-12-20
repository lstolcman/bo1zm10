# Task 92 - responsive window, free cursor and usable console during map loading

Status: IN PROGRESS

Branch: create from `main` when starting (for example
`task92-loading-window-responsive`), with all three commits stacked on that one
branch

GitHub issue: none

## Goal

Map loading in a headed client must never freeze the window, the desktop or the
mouse, and full-screen must not be able to trap the user in a black topmost
window. The intended behavior follows ET:Legacy's desktop-fullscreen + always
running event-pump design:

1. **Commit 1 - responsive loading window and borderless full-screen:** while a
   map loads, the window keeps pumping window-management messages so
   minimize/restore, taskbar, Win+D, Alt+Tab, close and Alt+F4 work promptly;
   `r_fullscreen 1` uses the borderless desktop-full-screen windowed path, not
   exclusive D3D display-mode ownership; normal full-screen launches cannot
   produce a topmost black screen that hides Task Manager or the desktop.
2. **Commit 2 - normal Windows cursor during load:** during the load the mouse
   capture/clip is released, the cursor is not hidden or re-centered, and the
   normal Windows cursor is visible and moves freely at desktop speed over the
   loading screen. Capture is restored only after the load finishes while the
   window is active and focused; minimize/focus loss keeps it released.
3. **Commit 3 - console during load:** pressing `~` / Shift+`~` during a map
   load opens a usable in-game-style console overlay showing live output,
   accepting typing and scrolling, and closing again; it does not call D3D
   `Present` or otherwise reintroduce the issue #11 driver stall.

Focus is headed zombie clients. Dedicated/headless behavior stays unchanged.

## Owner report and agreed decisions (2026-12-20)

Owner report:

- During map loading, minimize cannot work; everything is stuck, and sometimes
  minimizing cannot happen at all. Minimizing should always be possible and
  work seamlessly and fast.
- One incident produced a black screen where Windows could not be reached:
  Ctrl+Alt+Delete worked, but clicking Task Manager did not show it and the
  BO1Zombies black screen stayed in front. Alt+F4 did nothing; the mouse was
  visible and moving but the game appeared focused. After a couple of tries the
  process killed itself.

Agreed decisions:

- Use the ET:Legacy model: full-screen is desktop borderless full-screen, and
  the window message pump never stops during loading. Focus loss/minimize
  releases game mouse input instead of holding the cursor.
- Map full-screen / existing `r_fullscreen 1` to the borderless windowed path.
- Keep the work as **three stacked commits on one branch** in the order above:
  commit 1 window/full-screen, commit 2 cursor, commit 3 loading console.
  Commit 1 is an allowed intermediate where the loading window responds but the
  cursor is still hidden/re-centered; do not ship or validate commit 1 as the
  final cursor behavior.
- Console during load was confirmed as in scope for commit 3 on the same branch.
- Do not re-enable `bo1_remote_render 1` or add a continuous render/Present path
  during load: both the previous load-ghosting and issue #11 work deliberately
  keep the loading frame static to avoid the NVIDIA `Present` driver stall.

Related prior investigation: session
`ses_d6efdd79fffeSAfWDjapVPvlG4` ("Map loading blocks console") found the same
loading-path cause: the synchronous main-thread load, `bo1_remote_render 0`, no
Win32 pump for a headed client, dropped input in `Sys_LoadingKeepAlive`, and
disabled Windows ghosting. It proposed making the console usable during loading;
that work is commit 3 here. Its finding does not need to be re-investigated from
scratch, but reproduce the owner-visible behavior before editing.

## Root cause (code trace; confirm with headed repro first)

1. **Window owner thread stops pumping during a map load.** The renderer creates
   the game window on the render thread (`R_BeginRegistrationInternal` via
   `RB_RenderThread`; `src/gfx_d3d/r_init.cpp`, `src/gfx_d3d/rb_backend.cpp`).
   Normally the render thread pumps Win32 messages from `RB_SwapBuffers`
   (`src/gfx_d3d/rb_backend.cpp:5334-5341`). A client map load runs
   synchronously on the main thread through `LoadMapLoadscreen`,
   `CL_ShutdownAll`, `CL_InitCGame` (`src/client_mp/cl_main_mp.cpp:1970-1993`,
   `src/client_mp/cl_cgame_mp.cpp:1103-1178`). With `bo1_remote_render 0`
   (default in `src/qcommon/common.cpp:2465`), the render thread's
   remote-screen-update loop (`rb_backend.cpp:5932-5963`) skips
   `SCR_UpdateScreen()` and therefore never reaches its message pump. For a
   headed client, `Win_GetEvent` pumps Win32 messages only for a dedicated
   server (`src/win32/win_main.cpp:1848`), and `Sys_LoadingKeepAlive`
   (`win_main.cpp:1792-1827`) drops headed key/char/console events. So during
   the whole load the window handles no messages: minimize/restore, taskbar
   actions, Alt+F4, close and focus changes sit queued (often executing only
   after the load ends), and input can feel stuck. `DisableProcessWindowsGhosting`
   (`win_main.cpp:182-190`, written once in `WinMain`; see
   `docs/bug-loading-ghost-window.md`) removes Windows' visual ghost/End-now
   rescue, leaving the window looking dead until the load finishes.

2. **The full-screen launch path uses exclusive D3D9 full-screen.** Default
   "Not windowed (fullscreen)" in `dist/Run game.hta:240-243` and
   `dist/Server Join via IP.hta:237-240` passes `r_fullscreen 1` plus a mode and
   refresh rate. `R_SetWndParms` / `R_CreateWindow` / `R_ResizeWindow`
   (`src/gfx_d3d/r_init.cpp`) create an exclusive full-screen device/window
   (`Windowed = 0`, `WS_POPUP` with `WS_EX_TOPMOST`, style `0x80000000`).
   While the window thread is wedged in the load, a topmost exclusive
   full-screen window cannot complete a desktop switch/minimize; device loss is
   only handled in `RB_SwapBuffers`' lost-device loop (`rb_backend.cpp:5358-5433`),
   which is not running, so the screen stays black/topmost and Task Manager can
   launch behind it while Alt+F4 stays queued. Once the load unblocks/queued
   close requests are processed, the process exits ("killed itself"). Related
   `docs/bug-minimize-fullscreen-model-lighting.md` shows a race when
   minimizing exclusive full-screen during join/load releases device assets
   while load workers still use them.

3. **No loading console or free desktop cursor.** The loading frame is static
   (`bo1_remote_render 0`) and no render-side input path exists. The normal
   frame path hides/re-centers the system cursor via the ShowCursor loop in
   `RB_SwapBuffers` and `IN_*` mouse handling (`src/win32/win_input.cpp`), and
   `MainWndProc` re-centers on moves (`case 0x3` at
   `src/win32/win_wndproc.cpp:434-456`). Without an explicit loading-state
   release, making the window respond alone would still leave the cursor
   hidden/re-centered during load.

## Scope

One branch, three commits in order. Each commit must build and have its own
validation; do not squash them.

### Commit 1 - loading message pump, borderless full-screen, safe close

- Extract the existing `PeekMessageA`/`DispatchMessageA` pump from
  `RB_SwapBuffers` into one shared helper and call it from the render thread's
  loading remote-update loop (`rb_backend.cpp:5932-5963`) at about 60 Hz even
  when `bo1_remote_render` is `0`. The pump must **not** call
  `SCR_UpdateScreen()`, `Present()`, cgame/UI init, or GPU/resource work. Keep
  the static loading art.
- Add an explicit loading-pump state checked by `MainWndProc` (`src/win32/win_wndproc.cpp`)
  so only safe window-management messages are processed while the main thread
  is mid-load:
  - let `DefWindowProc` handle `SC_MINIMIZE`, `SC_MAXIMIZE`, `SC_RESTORE`,
    activation/focus changes and normal non-client behavior promptly;
  - update minimized/active state without grabbing/clipping/hiding the cursor
    or touching game input state while loading;
  - discard gameplay key/char/mouse/wheel events when the loading console is
    closed so no stale input sticks after the load;
  - keep Alt+F4 / `WM_CLOSE` working: closing during a load must restore/hide the
    window and exit promptly through the existing emergency `TerminateProcess`
    style path, because the main thread cannot safely run `Com_Quit_f` mid-load;
  - defer normal-window resize/maximize/`WM_EXITSIZEMOVE` `vid_restart` requests
    until the load ends; never call `Cbuf_AddText` from the render thread during
    a load;
  - prevent background erase/black repaint on restore so the loading frame
    returns, not a black client; audit `WM_PAINT`/`WM_ERASEBKGND`/restore
    behavior if it does.
- Map `r_fullscreen 1` to the borderless windowed full-screen path in
  `src/gfx_d3d/r_init.cpp` (existing `r_borderless` implementation, `WS_POPUP`
  monitor-sized window, D3D windowed device, no display-mode switch, no
  `WS_EX_TOPMOST`). Remove exclusive display-mode ownership from the
  user-facing client path; if the old exclusive path is still needed for a
  historical test, gate it behind an explicit developer/test dvar and document
  it as unsupported for seamless minimize. Keep `r_borderless` behavior and
  normal windowed mode intact.
- Update `dist/Run game.hta` and `dist/Server Join via IP.hta` so the
  "Not windowed (fullscreen)" choice launches desktop borderless full-screen at
  native monitor resolution (`r_fullscreen 0`, `r_borderless 1`, `vid_xpos 0`,
  `vid_ypos 0` or the mapped `r_fullscreen 1` path). Update the HTA
  resolution control/note because borderless currently renders at monitor size
  and ignores `r_mode`/`r_customMode`; keep windowed resolution selection
  meaningful. Check `Play.bat`, `dist/run game.bat` and `tools/mod-launcher.hta`
  (already borderless) need no change.
- Once the loading pump makes the window responsive, stop disabling Windows
  ghosting (remove/retire the `DisableProcessWindowsGhosting` call from
  `WinMain`) so a genuine future hang still gets the Windows ghost window /
  "End now" rescue. Verify normal loads no longer show "Not responding" or a
  ghost because the process stays responsive.
- Add a small log line or state marker only if useful for validation; do not
  spam logs per frame.

### Commit 2 - normal Windows cursor visible and freely movable during load

- While the loading-pump state is active, release mouse capture/clip, stop
  re-centering the cursor, and show the normal Windows system cursor. The
  cursor must be visible and movable at normal desktop speed over the loading
  screen, including when the game remains focused in borderless full-screen.
- Guard the relevant paths: `IN_ActivateMouse` / `IN_DeactivateMouse` /
  `IN_ShowSystemCursor` (`src/win32/win_input.cpp`), the ShowCursor suppression
  loop in `RB_SwapBuffers`, and `IN_RecenterMouse` from `WM_MOVE` / focus
  handling (`MainWndProc case 0x3`, `src/win32/win_wndproc.cpp:434-456`).
  Focus loss/minimize keeps the cursor released and the system cursor visible;
  restore capture only after the load ends and the window is active and
  focused.
- Handle the transition cleanly: if the load ends while minimized/inactive, do
  not re-capture; when the window later regains focus, re-capture through the
  normal activation path. Do not leave `g_showCursor`/ShowCursor reference
  counts inconsistent.
- Expect and document that commit 1 alone still hides/re-centers the cursor;
  commit 2 is the final cursor behavior and must be validated before commit 3.

### Commit 3 - loading console overlay usable with `~`

- While the loading pump is active, `~` / Shift+`~` toggles a loading console
  overlay; gameplay input stays discarded when it is closed. Support the
  normal console interactions needed during load: typing, cursor movement,
  backspace/delete, history Up/Down, Enter, Page Up/Down, top/bottom and
  mouse-wheel scrolling (reuse the new console scrolling code), plus `~`/Esc
  close. Clipboard paste if the normal in-game console supports it.
- Render the console without `SCR_UpdateFrame()`, D3D device calls or
  `Present`, to avoid reviving issue #11. A lightweight owned/child Win32
  overlay window over the game client drawn with GDI/Direct2D text, reading the
  existing console output buffer and input/history/scroll state under
  `CRITSECT_CONSOLE`, is the intended safe path. Reuse console state where safe;
  do not call main-thread-only renderer/cgame/UI paths from the render thread.
- Commands typed during load: log `]command` to the console output immediately;
  queue normal commands in the existing command buffer so they execute once the
  load finishes and the main loop resumes (do not execute arbitrary commands
  on the render thread mid-load); `quit` keeps the immediate close path from
  commit 1.
- If the overlay is still open when the load completes, hand off cleanly to
  the normal in-game console on the next frame (or close it without leaving
  `keyCatchers`/held keys stuck). Synchronize console buffer handoff around
  `Con_Close`, `Con_InitMessageBuffer` and loading-thread `Com_Printf` writes.
- Minimize/focus loss hides the overlay with the owner window and returns it on
  restore. Dedicated/headless paths and existing Task 83/50 dedicated-load
  close behavior stay unchanged.

### Docs, registry and commit rules

- Write `docs/task92-loading-window-responsive.md` with what happened,
  conditions, root cause, fix, validation (per commit), files/evidence, and
  limitations.
- Fill the result section below, mark the Task 92 row in `dev/tasks/README.md`
  DONE, and update the top `Current state` block of `handoff.md`.
- Commit only this task's files with the detailed AGENTS.md commit format, one
  commit per stacked step. Do not push.

## Validation

Owner validation rules:

- Zombie maps only; no multiplayer maps.
- Use full `BO1Zombies.exe` natively on Windows (client and
  `+set dedicated 1` server) and, if needed, under Wine 10 on Debian 13 LXC
  `root@192.168.100.113`. Do NOT use WSL, native Linux ELF, or
  `bo1zombies_dedicated.exe`.
- Always prefix command lines sent to game/server with `/` (for example
  `/rcon ...`, `/disconnect`) because unprefixed lines become player chat.
- Headed Windows clients for visual/input observations, with screenshots/logs
  under `%TEMP%\opencode\task92\`.
- The LXC has limited RAM; leave the production Wine server on UDP 29000
  untouched. Use own run directories/ports and stop only own test processes.
- Do not use `bo1_testclient_*` or `bo1_clientCommands` on the playable headed
  host.
- Unattended headed runs must automate input (SendInput + AppActivate/
  AttachThreadInput or PostMessage/ShowWindow) and must not wait for the owner
  to move/click/press keys. Use a scripted harness.

Test plan:

- **Baseline repro first (before code changes):** headed client via the HTA
  full-screen path (`r_fullscreen 1`, native/60 Hz or matching the launcher) and
  a borderless/windowed path, on a solo load and a dedicated join. During
  `CL_InitCGame`, try `SC_MINIMIZE` / taskbar minimize / Win+D / Alt+Tab: record
  that the window does not minimize or becomes unresponsive for the load
  duration, `IsHungAppWindow`/`Responding` is false, and queued minimize/restore
  executes late. On the exclusive full-screen path, reproduce the black
  topmost screen / unreachable desktop / hidden Task Manager / queued Alt+F4
  incident if practical; capture logs, timings and screenshots. If the exact
  black-screen incident cannot be reproduced deterministically, record the
  attempt and use the code/structure evidence without claiming a repro you did
  not observe.
- **Commit 1 validation:**
  - On solo load and server join, during several points of `CL_InitCGame`
    (for example ~0.5 s, 2 s, 5 s, 9 s), minimize via the real harness path:
    measure time from minimize request to `IsIconic` true (target fast, well
    under ~100 ms), confirm `IsHungAppWindow` false / process responding, hold
    minimized, restore and confirm the loading art returns (not black), then
    let the load complete to `CA_ACTIVE`. Load duration should remain in line
    with pre-fix (~13 s on this machine; no Present/driver regression).
  - Repeat for normal 800x600 windowed, borderless native, and the HTA
    full-screen path; confirm full-screen has no exclusive display-mode switch
    and no `WS_EX_TOPMOST` trap, and Task Manager/desktop are reachable.
  - Close-during-load: `WM_CLOSE` / Alt+F4 during load exits promptly and leaves
    a usable desktop with no topmost black window. Existing
    `bo1_testlostdevice_close` and dedicated close-during-load behavior still
    pass.
  - Confirm no "(Not responding)" ghost/title suffix appears during a normal
    load after ghosting is re-enabled, because the window pumps messages.
  - Regression: normal in-game minimize/restore, Alt+Tab/focus loss,
    `bo1_testlostdevice` recovery, two-client headed load, dedicated smoke and
    headless client smoke (`tools/headless.ps1 -Client -Zombies`); no
    `Com_ERROR`, asserts, `0xC0000005`, or lost-device hangs.
- **Commit 2 validation:**
  - During load, after the loading pump is active, verify the normal system
    cursor is visible over the loading screen (`GetCursorInfo` flags include
    `CURSOR_SHOWING`, correct handle) and that it moves freely at desktop speed
    (scripted `SendInput` movement changes `GetCursorPos` by the expected
    amounts; it is not hidden or snapped back by recentering). Test in
    borderless full-screen while focused as well as windowed.
  - Verify you can click taskbar/minimize controls or hover window controls
    without the game capturing/hiding the cursor; minimize/focus loss keeps it
    visible/released; after load completes with the window active/focused,
    capture/hide behavior returns to the normal game behavior. If load ends
    while minimized/inactive, capturing only resumes after later focus regain.
  - Regression: normal in-game mouse look/capture, pause/console focus
    transitions, ShowCursor visibility not inverted/stuck after repeated
    load/minimize/restore cycles.
- **Commit 3 validation:**
  - During solo load and server join, press `~` during `CL_InitCGame`: overlay
    opens quickly, shows live loading log lines, accepts typed text,
    backspace/delete/cursor, history Up/Down, Page Up/Down/top/bottom/wheel
    scrolling and closes with `~`/Esc. Screenshots of the overlay and logs.
  - Submit a normal command during load: `]command` appears immediately, the
    command executes after the load completes (verify order in log/output), and
    the load still completes normally. Submit `/quit` (or `quit`) during load:
    exits promptly via the commit 1 close path.
  - Minimize/focus loss with overlay open: no stuck overlay or cursor, restore
    returns loading screen/overlay; load completion hands off to normal in-game
    console without stuck `keyCatchers`/held keys or double console.
  - Confirm no `Present`/D3D `SCR_UpdateFrame` calls occur in the loading path
    and no new NVIDIA driver stall; normal in-game console (open/close,
    scrolling, input), dedicated console during load, headless client/dedicated
    smoke still pass.
- Record exact PASS/FAIL results, commands, timings, logs and screenshot paths
  in the write-up. Do not claim a run you did not observe.

## Acceptance

- During a map load the window can be minimized, restored, switched away from
  and closed promptly; it never hangs until the load ends and never leaves a
  black topmost window hiding the desktop/Task Manager.
- Normal full-screen is desktop borderless full-screen on the windowed device;
  no exclusive display-mode ownership / `WS_EX_TOPMOST` trap in the user-facing
  path. Old `r_fullscreen 1` shortcuts/configs route to the safe path.
- During load the normal Windows cursor is visible and moves freely at desktop
  speed, with capture released until the load ends and the window is active and
  focused.
- `~` opens a usable console during load with live output, input/scroll and
  close; normal commands queue and run after load while quit exits promptly;
  the overlay uses no D3D `Present` during load.
- Three stacked commits on one branch, `docs/task92-loading-window-responsive.md`,
  filled result section, DONE registry row, and `handoff.md` state update are
  present. Each commit builds; working tree contains no unrelated changes;
  `bugs/` and other pending task files stay untouched.

## Out of scope

- Tasks 87-91 or other queued work; stock fastfile/script changes; unrelated
  input/UI key-clear paths and multiplayer maps.
- Re-enabling continuous loading-screen rendering/video (`bo1_remote_render 1`,
  `bo1_loading_video 1`) or fixing the NVIDIA driver itself.
- Adding borderless resolution downscaling/upscaling beyond native monitor
  full-screen; preserving the old exclusive display-mode path as a supported
  seamless-minimize mode.
- Console autocomplete feature expansion beyond existing behavior if it cannot
  be reused safely; arbitrary command execution on the render thread mid-load.

---

## Result / detailed summary

TO BE FILLED after implementation.
