# Task 14c — minimize button on the CoD window

Status: **DONE (2026-11-26)**, commit `edf53a2`. The normal 800x600 windowed
game window now has a **minimize** button next to the close X. Borderless and
exclusive fullscreen, the close path and the 800x600 client size are unchanged.

Follow-up (2026-11-26, commit `3847095`): the **resize path**
(`R_ResizeWindow`, `src/gfx_d3d/r_init.cpp:796-801`) now also sets
`WS_MINIMIZEBOX`, so the button also survives `vid_restart` / a video-setting
change. Before the follow-up that branch re-applied `0x00C80000` and the button
disappeared until the game was restarted.

## Change

File: `src/gfx_d3d/r_init.cpp`, `R_CreateWindow`, the normal-window `else`
branch (`:1795` before the edit; `:1795-1797` after it). One style expression:

```cpp
// Task 14c: WS_MINIMIZEBOX adds the minimize button to the windowed title bar
// (0x10C80000 -> 0x10CA0000); the borderless and fullscreen branches above are unchanged.
style = WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
```

- Before: `281542656` = `0x10C80000` = `WS_VISIBLE | WS_CAPTION | WS_SYSMENU`.
- After: `0x10CA0000`, the same bits plus `WS_MINIMIZEBOX` (`0x00020000`).
- `WS_MAXIMIZEBOX` (`0x00010000`) is deliberately **not** added. Windows draws
  the maximize square disabled (visible in the JPG); a click does nothing.
- Only the windowed branch changed. The borderless branch
  (`style = WS_POPUP | WS_VISIBLE`, `:1772`) and the fullscreen branch
  (`style = 0x80000000`, `exStyle = 8`, `:1782-1783`) are byte-identical to
  before. No handler was added.

Why nothing else is needed:

- `MainWndProc` forwards `WM_SYSCOMMAND` (0x0112) except `61760` to
  `DefWindowProcA` (`src/win32/win_wndproc.cpp:323-329`). `DefWindowProc`
  handles `SC_MINIMIZE` (0xF020) and `SC_RESTORE` (0xF120). The title-bar
  minimize click and the test's posted message take the same path.
- `WM_ACTIVATE` (0x0006) calls `VID_AppActivate(wParam, HIWORD(wParam))`
  (`win_wndproc.cpp:443-445`, body `:499-511`): `g_wv.isMinimized` gets the
  minimized flag, `activeApp` goes false, input is deactivated. `WinMain`
  then takes the `g_wv.isMinimized` branch and adds a 5 ms sleep per frame
  (`src/win32/win_main.cpp:2502-2508`). This is the same path as Alt+Tab
  (minimize is reported as an iconic activation), so no new focus code is
  needed.
- `WM_CLOSE` (0x0010) is unchanged: `Sys_SetQuitRequested()` +
  `Cbuf_AddText("quit\n")` (`win_wndproc.cpp:460-464`). The close test below
  confirms it still exits 0.
- `WM_SYSCOMMAND/SC_MINIMIZE` to `DefWindowProc` is exactly how the close
  button's sibling minimize button behaves; no custom button, menu or
  non-client paint code is involved.

## Follow-up — the resize path (`R_ResizeWindow`)

The first Task 14c change only fixed window **creation**. Changing a video
setting re-applies the style through a second code path, so the button vanished
after `vid_restart` until the game restarted.

File: `src/gfx_d3d/r_init.cpp`, `R_ResizeWindow`, the normal-window `else` branch
(`:796-801`). One style expression:

```cpp
// Task 14c follow-up: keep the minimize button after vid_restart / a video-setting change, the
// same normal-window style R_CreateWindow uses (0x00C80000 -> 0x00CA0000).
style = 13107200 | WS_MINIMIZEBOX;
```

- Before: `13107200` = `0x00C80000` = `WS_CAPTION | WS_SYSMENU`.
- After: `0x00CA0000`, the same bits plus `WS_MINIMIZEBOX` (`0x00020000`).
- The borderless (`style = WS_POPUP`, `:789`) and fullscreen
  (`style = 0x80000000`, `exStyle = 8`, `:793-794`) branches in this function are
  unchanged, and `R_CreateWindow` was not touched again.

`0x00C80000` does not contain `WS_VISIBLE`; the branch is not new, and its
existing `SetWindowPos(..., 0x60)` call (`SWP_FRAMECHANGED|SWP_SHOWWINDOW`)
keeps the window visible. The measured runtime style after the resize is
therefore `0x14CA0000` (Windows adds `WS_CLIPSIBLINGS` `0x04000000`).

Why this path runs on a video-settings change:

- The video menu/console sets a latched graphics dvar (`r_mode` has flags
  `0x21`, `r_dvars.cpp:1398-1403`) and `vid_restart` goes through
  `CL_Vid_Restart_f` (`cl_main_mp.cpp:1638-1646`), which calls
  `R_CheckResizeWindow` (`r_init.cpp:740-756`). A differing latched value sets
  `dx.resizeWindow = 1`.
- The render thread consumes it in `RB_SwapBuffers` (`rb_backend.cpp:5263-5267`)
  and calls `R_ResizeWindow`, which runs `SetWindowLongA(hwnd, -16, style)` on
  the **same** HWND (`:806`).
- A real resolution change is visible in the log as
  `Resizing <w> x <h> window at (<x>, <y>)` (`:836-842`), a line printed only by
  `R_ResizeWindow`.

Style-level before/after for this path:

| | code style | runtime `GWL_STYLE` |
|---|---|---|
| before | `0x00C80000` | `0x14C80000` |
| after | `0x00CA0000` | `0x14CA0000` |

## Style bits before/after

Code-level style passed to `CreateWindowExA`:

| | style | bits |
|---|---|---|
| before | `0x10C80000` | `WS_VISIBLE | WS_CAPTION | WS_SYSMENU` |
| after | `0x10CA0000` | `WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX` |

Measured `GetWindowLongPtr(hwnd, GWL_STYLE)` in a real run:

| run | runtime style | exstyle | client |
|---|---|---|---|
| before (old exe) | `0x14C80000` | `0x00000100` | `800x600` |
| after (fixed exe) | `0x14CA0000` | `0x00000100` | `800x600` |

`0x04000000` (`WS_CLIPSIBLINGS`) and `0x00000100`
(`WS_EX_WINDOWEDGE`) are added by Windows to top-level caption windows; they
are present in both runs and are not from this change. A stand-alone probe
(`CreateWindowExW("STATIC", style 0x10CA0000)` → `GetWindowLongPtr` =
`0x14CA0000`) confirmed the same Windows-added bit. So the effective delta is
exactly `WS_MINIMIZEBOX` (`0x00020000`).

While minimized the style reads `0x34CA0000` (`0x14CA0000 | WS_MINIMIZE
0x20000000`), the client rect is `0x0` and the window rect is
`(-32000,-32000) 160x28`; after restore it is `0x14CA0000`, `800x600`,
`(139,91) 816x639` again.

## Automated test (headed, unattended)

Build: incremental Win32 Release, `cmake --build build --config Release`,
exit code **0**, `build\Release\BO1Zombies.exe` **11,490,816 B**
(2026-11-26 12:56:26; same size as the Task 19 build).

Launch: `tools\headed.ps1 -Mode 800x600` with
`+set bo1_zombies 1 +set bo1_expectedplayers 1 +devmap zombie_cod5_prototype`.
`bo1_expectedplayers 1` is the port's `getnumexpectedplayers` value
(`g_scr_sp_players.cpp:140-171`); without it the stock default is 4 and a solo
client waits forever at `waiting for players to load:`. No other dvar or mod
was used. One visible client, no parallel run. The test harness is
`%TEMP%\opencode\task14c-window.ps1`; it found the window by PID + class
`CoDBlackOps` and drove it with `PostMessage`/`ShowWindow` (no human input).
Screenshots are `PrintWindow(PW_RENDERFULLCONTENT)` captures of the real
window, not engine back-buffer shots and not composites.

Exact transcript lines (`%TEMP%\opencode\task14c-window\t14c-c-transcript.log`):

```
window found at 0,3 s: hwnd=0x6D03D6 title='Call of Duty'
style proof: style=0x14CA0000 exstyle=0x00000100 client=800x600 window=(139,91) 816x639 iconic=False visible=True
PASS: WS_MINIMIZEBOX + WS_SYSMENU + WS_CAPTION set on the windowed window
PASS: runtime style 0x14CA0000 as expected (0x04000000 of it is WS_CLIPSIBLINGS, added by Windows)
note: WS_MAXIMIZEBOX is not set (maximize button absent/disabled, allowed)
PASS: client area is 800x600 before any test action
--- minimize/restore #1
PASS: minimize #1: IsIconic true after 109 ms
minimized state: style=0x34CA0000 exstyle=0x00000100 client=0x0 window=(-32000,-32000) 160x28 iconic=True visible=True processAlive=True
PASS: minimize #1: still iconic after 3 s, process alive
PASS: restore #1: not iconic, visible after 0 ms
restored state: style=0x14CA0000 exstyle=0x00000100 client=800x600 window=(139,91) 816x639 iconic=False visible=True cpuDelta=78.1 ms
PASS: restore #1: client area still exactly 800x600
PASS: restore #1: style still 0x14CA0000
PASS: restore #1: iconic=false visible=true
PASS: restore #1: process alive (pid 13652)
PASS: restore #1: CPU time advances (78 ms/s), game is running
PASS: restore #1: two client frames 1 s apart differ (rendering)
--- minimize/restore #2
PASS: minimize #2: IsIconic true after 104 ms
minimized state: style=0x34CA0000 exstyle=0x00000100 client=0x0 window=(-32000,-32000) 160x28 iconic=True visible=True processAlive=True
PASS: minimize #2: still iconic after 3 s, process alive
PASS: restore #2: not iconic, visible after 0 ms
restored state: style=0x14CA0000 exstyle=0x00000100 client=800x600 window=(139,91) 816x639 iconic=False visible=True cpuDelta=125 ms
PASS: restore #2: client area still exactly 800x600
PASS: restore #2: style still 0x14CA0000
PASS: restore #2: iconic=false visible=true
PASS: restore #2: process alive (pid 13652)
PASS: restore #2: CPU time advances (125 ms/s), game is running
PASS: restore #2: two client frames 1 s apart differ (rendering)
--- close path: WM_CLOSE
PASS: close path: game process exited after 1 s
headed: exit code 0 (quit normally) after 26 s; timed out: False
engine log: no Com_ERROR / assert / 0xC0000005 / device-lost / timeout lines
RESULT: PASS
```

- **Minimize:** `PostMessage(hwnd, WM_SYSCOMMAND 0x0112, SC_MINIMIZE 0xF020, 0)`
  → `IsIconic` true in 109 / 104 ms; still iconic after a 3 s hold; process
  alive.
- **Restore:** `ShowWindow(hwnd, SW_RESTORE 9)` → `IsIconic` false, visible;
  client rect exactly `800x600`; style still `0x14CA0000`; CPU time advanced
  78 / 125 ms per second; two client captures 1 s apart differed (the scene is
  rendering). Repeated once, same result.
- **Close:** after the second restore, `PostMessage(hwnd, WM_CLOSE 0x0010, 0, 0)`
  → the process exited after 1 s, `headed.ps1` reported
  `exit code 0 (quit normally) after 26 s; timed out: False`.
- **Engine log:** `%TEMP%\opencode\task14c-window\t14c-c-host.log`, 15,860
  lines / 751,791 B. No `Com_ERROR:`, `BO1_HEADLESS ASSERT`, `0xC0000005`,
  `Device lost`, `Recovering lost device`, `Timing out client` or
  `EXE_TIMEDOUT`. The port has no dedicated minimize log line: `VID_AppActivate`
  only sets `g_wv.isMinimized` (no `Com_Printf`), and `WinMain` only sleeps.
  The proof is `IsIconic`/style/client-rect/CPU/rendering, not a log string.

Before/after title bar (old exe run `t14c-before`, same probe):
`style=0x14C80000`, client `800x600`, and the captured window shows only the
close X; the after run shows minimize + disabled maximize + close X.

## Automated resize test (`vid_restart`, headed, unattended)

Goal: run a real video-setting change **after** the window exists, prove
`R_ResizeWindow` re-applies the style on the same HWND, and check the minimize
box + minimize/restore again. One visible client, no parallel game.

Build: incremental Win32 Release, `cmake --build build --config Release`,
exit code **0**; `build\Release\BO1Zombies.exe` **11,490,816 B** at
2026-11-26 13:07:51 (fix build) and 13:27:13 (final rebuild). Both have the same
`.text` SHA256 (`93FFFCDC…F72DBB6B`); the whole-file hash differs only because
the link timestamp/debug directory changes per link.

Harness: `%TEMP%\opencode\task14c-resize.ps1` (a variant of
`task14c-window.ps1` with the same `PrintWindow`/`PostMessage` helpers, plus a
resize wait and per-resize style snapshot). Launch:
`tools\headed.ps1 -Mode 800x600` with

```
+set bo1_zombies 1 +set bo1_expectedplayers 1 +set r_borderless 0
+set r_customMode none +set r_mode 800x600 +set bo1_testclient_realwindow 1
+devmap zombie_cod5_prototype +exec t14c-resize
```

`r_borderless 0` is needed because an earlier borderless run archived
`r_borderless 1` in `build\Release\players\config.cfg`. `r_customMode none`
selects the normal `r_mode` path, so the resize really changes the client size.
The build-output cfg `build\Release\main\t14c-resize.cfg` (not committed) sets:

```
set bo1_clientCommands "30000:r_mode 800x600;32000:vid_restart;40000:r_mode 1024x768;42000:vid_restart;50000:r_mode 800x600;52000:vid_restart"
```

`bo1_clientCommands` runs in a real window only with
`bo1_testclient_realwindow 1` (`win_main.cpp:589-629`); all input is
`PostMessage`/`ShowWindow`, no human. The schedule is robust to the initial
mode: it always ends at 800x600 and always produces at least one 1024x768 and
one 800x600 resize.

Exact transcript lines (`%TEMP%\opencode\task14c-window\t14c-resize-after2-transcript.log`):

```
initial window: style=0x14CA0000 exstyle=0x00000100 client=800x600 window=(0,0) 816x639 iconic=False visible=True
resize #1 log line: Resizing 1024 x 768 window at (0, 0)
after resize #1: style=0x14CA0000 exstyle=0x00000100 client=1024x768 window=(0,0) 1040x807 iconic=False visible=True
PASS: resize #1: WS_MINIMIZEBOX kept after R_ResizeWindow
PASS: resize #1: runtime style 0x14CA0000 as expected
resize #2 log line: Resizing 800 x 600 window at (114, 25)
after resize #2: style=0x14CA0000 exstyle=0x00000100 client=800x600 window=(114,25) 816x639 iconic=False visible=True
PASS: resize #2: WS_MINIMIZEBOX kept after R_ResizeWindow
PASS: resize #2: runtime style 0x14CA0000 as expected
PASS: R_ResizeWindow ran 2 time(s) (log line 'Resizing ... window')
PASS: the window really changed to 1024x768 and back
engine 'Game window successfully created.' lines: 1
PASS: the window was created once: the post-restart style is R_ResizeWindow's SetWindowLongA, not a new CreateWindowExA
client-command: bo1_clientCommands: 30033 ms after CA_ACTIVE; r_mode 800x600
client-command: bo1_clientCommands: 32012 ms after CA_ACTIVE; vid_restart
client-command: bo1_clientCommands: 40031 ms after CA_ACTIVE; r_mode 1024x768
client-command: bo1_clientCommands: 42011 ms after CA_ACTIVE; vid_restart
client-command: bo1_clientCommands: 50007 ms after CA_ACTIVE; r_mode 800x600
client-command: bo1_clientCommands: 52020 ms after CA_ACTIVE; vid_restart
final window: style=0x14CA0000 exstyle=0x00000100 client=800x600 window=(114,25) 816x639 iconic=False visible=True
--- minimize/restore #1 (after the resize path)
PASS: minimize #1: IsIconic true after 107 ms
minimized state: style=0x34CA0000 exstyle=0x00000100 client=0x0 window=(-32000,-32000) 160x28 iconic=True visible=True processAlive=True
PASS: minimize #1: still iconic after 3 s, process alive
restored state: style=0x14CA0000 exstyle=0x00000100 client=800x600 window=(114,25) 816x639 iconic=False visible=True cpuDelta=125 ms
--- minimize/restore #2 (after the resize path)
PASS: minimize #2: IsIconic true after 119 ms
minimized state: style=0x34CA0000 exstyle=0x00000100 client=0x0 window=(-32000,-32000) 160x28 iconic=True visible=True processAlive=True
PASS: minimize #2: still iconic after 3 s, process alive
restored state: style=0x14CA0000 exstyle=0x00000100 client=800x600 window=(114,25) 816x639 iconic=False visible=True cpuDelta=93.8 ms
PASS: headed.ps1 reports exit code 0 (quit normally)
headed: exit code 0 (quit normally) after 88 s; timed out: False
engine log ... (17431 lines, 832487 bytes)
PASS: engine log: no Com_ERROR / assert / 0xC0000005 / device-lost / timeout lines
engine-resize: Resizing 1024 x 768 window at (0, 0)
engine-resize: Resizing 800 x 600 window at (114, 25)
RESULT: PASS
```

- The two `Resizing … window` lines are `R_ResizeWindow` only; the single
  `Game window successfully created.` line proves `vid_restart` did **not**
  re-create the window. The post-restart style therefore comes from
  `SetWindowLongA` in `R_ResizeWindow`.
- Client rects after the resizes are exactly `1024x768` and `800x600`; runtime
  style is `0x14CA0000` after both. `IsIconic` false, visible true.
- Both minimize holds (3 s, sampled every 100 ms) keep
  `style=0x34CA0000`, client `0x0`, window `(-32000,-32000) 160x28`; both
  restores return `800x600`, `0x14CA0000`, and the game keeps running
  (CPU 125 / 93.8 ms/s).
- Engine log has no `Com_ERROR:`, `BO1_HEADLESS ASSERT`, `0xC0000005`,
  `Device lost`, `Timing out client` or `EXE_TIMEDOUT`.

### Pre-fix control

The same harness ran against a rebuild with `style = 13107200;` restored (tag
`t14c-resize-before2`, `-PreFix -SkipMinimize`, 2026-11-26 13:24:09,
11,490,816 B). Exact lines:

```
initial window: style=0x14CA0000 ... client=800x600
resize #1 log line: Resizing 1024 x 768 window at (114, 25)
after resize #1: style=0x14C80000 exstyle=0x00000100 client=1024x768 window=(114,25) 1040x807 iconic=False visible=True
PASS: resize #1: WS_MINIMIZEBOX absent after R_ResizeWindow (pre-fix control, as expected)
PASS: resize #1: runtime style 0x14C80000 (pre-fix 0x14C80000)
resize #2 log line: Resizing 800 x 600 window at (114, 25)
after resize #2: style=0x14C80000 exstyle=0x00000100 client=800x600 window=(114,25) 816x639 iconic=False visible=True
PASS: final runtime style 0x14C80000
RESULT: PASS
```

So the test detects the missing `WS_MINIMIZEBOX`: the pre-fix build loses the
bit (`0x14C80000`) on the first resize even though its initial window is
`0x14CA0000`; the fixed build keeps it (`0x14CA0000`) after every resize.

## Evidence JPGs

- `docs/shots/task14c-window-minimize.jpg` — **800x600**, 93,472 B. The game
  client area after the second restore: Nacht der Untoten, first-person view
  with the 500-point / `8 / 24` HUD. Proves the windowed client stayed exactly
  800x600 through minimize/restore. Capture:
  `%TEMP%\opencode\task14c-window\after2-client.png`.
- `docs/shots/task14c-titlebar.jpg` — **816x639** full window, 102,434 B.
  Shows the title bar with the **minimize** dash at the left of the group, the
  disabled **maximize** square, and the close **X**; the 800x600 client below
  is the same restored frame. Capture:
  `%TEMP%\opencode\task14c-window\after2-full.png`.
- `docs/shots/task14c-titlebar-vidrestart.jpg` — **816x639** full window,
  98,919 B. Full-window `PrintWindow` capture **after the second
  `vid_restart` resize** (1024x768 -> 800x600) and the second restore: the title
  bar shows the **minimize dash**, the disabled **maximize** square and the
  close **X**; the 800x600 client below is the Nacht der Untoten frame after the
  restart (HUD `770`, `7 / 8`). Capture:
  `%TEMP%\opencode\task14c-window\t14c-resize-after2-after2-full.png`.

All three were read back with an image viewer; the title-bar buttons are visible.
The pre-change capture (only X) is
`%TEMP%\opencode\task14c-window\styleonly-full.png` (not committed).

## Borderless and fullscreen checks

Same harness, one run each, no parallel games.

| mode | command | runtime style | exstyle | client | result |
|---|---|---|---|---|---|
| borderless | `+set r_borderless 1` | `0x94000000` | `0x00000000` | `1920x1080` (monitor) | PASS, no minimize box |
| fullscreen | `+set r_fullscreen 1` | `0x14000000` | `0x00000008` | `1920x1080` | PASS, no minimize box |

- Borderless is still `WS_POPUP | WS_VISIBLE` (`0x90000000`; the measured
  `0x94000000` includes the same Windows-added `0x04000000`), exstyle 0, full
  monitor, no frame/title bar, so no minimize button and no minimize box. The
  engine's own log agrees:
  `borderless: created: style 0x94000000 exstyle 0x00000000 client (0,0) 1920x1080 monitor (0,0) 1920x1080 back buffer 1920x1080 match 1 ...`.
  Exit 0, no `Com_ERROR`/assert.
- Fullscreen used the native 1920x1080 mode (the `r_fullscreen` path follows
  `r_mode`, not `r_customMode`), exstyle 8 (`WS_EX_TOPMOST`), and the unchanged
  fullscreen branch (`style = 0x80000000`). The runtime `GWL_STYLE` is
  `0x14000000` (visible + Windows-added `WS_CLIPSIBLINGS`; the D3D fullscreen
  path does not keep the literal `WS_POPUP` bit). No
  `WS_MINIMIZEBOX`; exit 0, no `Com_ERROR`/assert.
- Transcripts: `%TEMP%\opencode\task14c-window\t14c-borderless2-transcript.log`,
  `...\t14c-fullscreen2-transcript.log`.

## Limitations

- Minimize behaves like Alt+Tab: the window is hidden in the taskbar and the
  engine takes its `g_wv.isMinimized` path (a 5 ms sleep per frame); audio and
  rendering while minimized were not measured, and no audio device was
  checked. Restore returns the same 800x600 frame and the game keeps running.
- The test drives `SC_MINIMIZE` with `PostMessage` (the same system command a
  title-bar click produces) and captures the real window; it does not move a
  physical mouse. The JPG proves the button is drawn.
- Maximize was not added. Windows draws the maximize square disabled because
  `WS_MAXIMIZEBOX` is absent; this is the retail-style window with only
  minimize/close.
- `R_ResizeWindow`'s windowed branch (`src/gfx_d3d/r_init.cpp:796-801`) now
  keeps `WS_MINIMIZEBOX` (`0x00CA0000`), so a `vid_restart` / resolution change
  no longer removes the button. It was exercised twice in one run
  (800x600 -> 1024x768 -> 800x600, two `Resizing … window` lines, one window
  creation) and the pre-fix control lost the bit (`0x14C80000`), so the fix and
  the test are both demonstrated. Fullscreen/borderless **switches** can still
  re-create the window; those modes have no minimize box by design (the mode
  checks above cover their styles), and no fullscreen -> windowed switch was
  exercised here.
- One early exploratory post-fix run (before the 3 s sampled hold was added)
  had the second minimize self-restore after ~1 s of the hold; the style stayed
  `0x14CA0000`. It was not reproduced in the clean run, where both holds stayed
  iconic for the full 3 s; the minimize behavior itself is unchanged by this
  style fix.
- No Task 20 full rebuild; no Task 21 packaging. Task 20/21 stay ON HOLD.
