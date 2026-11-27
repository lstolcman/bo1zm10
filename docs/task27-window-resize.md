# Task 27 — windowed maximize + mouse resize

Status: **DONE (2026-11-27)**, code commit `task27: ...` (this task).
Requested: *"resize window when window mode, also enable maximize option of window"*.

The normal 800x600 windowed frame can now be **maximized** (title-bar button, double
click on the caption, `WM_SYSCOMMAND SC_MAXIMIZE`) and **resized with the mouse** (thick
frame), and the renderer, back buffer, HUD and viewport follow the real client rect.
Borderless (`WS_POPUP`), exclusive fullscreen (style `0x80000000`, exstyle `8`) and the
800x600 startup are unchanged; Task 14c's minimize button and Task 24's title are kept.

## Styles before/after

Normal windowed branch only. `src/gfx_d3d/r_init.cpp`, `R_CreateWindow` and
`R_ResizeWindow`:

| place | before | after |
|---|---|---|
| `R_CreateWindow` (code style) | `0x10CA0000` = `WS_VISIBLE\|WS_CAPTION\|WS_SYSMENU\|WS_MINIMIZEBOX` | `0x10CF0000` = the same + `WS_MAXIMIZEBOX` `0x00010000` + `WS_THICKFRAME` `0x00040000` |
| `R_ResizeWindow` (code style) | `0x00CA0000` | `0x00CF0000`, plus the window's own `WS_VISIBLE`/`WS_MAXIMIZE` bits |
| measured `GWL_STYLE`, windowed | `0x14CA0000` | `0x14CF0000` (maximized `0x15CF0000`, after restore `0x14CF0000`) |
| measured `GWL_EXSTYLE` | `0x00000100` | `0x00000100` (unchanged) |

`0x04000000` (`WS_CLIPSIBLINGS`) is added by Windows; `0x01000000`
(`WS_MAXIMIZE`) appears while the window is maximized. A headless client's creation
line reads `0x04CF0000` because `win_main.cpp` hides its window (`WS_VISIBLE` off); once
shown it is `0x14CF0000` like the headed one.

The borderless branch (`style = WS_POPUP | WS_VISIBLE`, `:1774`) and the fullscreen
branch (`style = 0x80000000`, `exStyle = 8`) are byte-identical to before, and so is the
`R_ResetDevice` fullscreen/borderless code.

Frame extents are unchanged: with `WS_THICKFRAME` the outer window is still
`client + 16 x client + 39` (8 px sizing border each side, 23 px caption), so the
initial client is still **exactly 800x600** (outer `816x639` at `(60,40)`).

## The resize pipeline

1. `MainWndProc` (`src/win32/win_wndproc.cpp`) now handles:
   - `WM_SIZE` (`0x0005`): `SIZE_MINIMIZED` is ignored; `SIZE_MAXIMIZED`/`SIZE_RESTORED`
     record the real client rect.
   - `WM_ENTERSIZEMOVE` (`0x0231`) / `WM_EXITSIZEMOVE` (`0x0232`): while the user drags
     the frame `WM_SIZE` is ignored (the old back buffer stays, so a drag is not one
     restart per pixel); on release the final client rect is recorded once.
   - `WM_GETMINMAXINFO` (`0x0024`): `ptMinTrackSize` = the outer size of a **640x480**
     client (see "Minimum size" below). `DefWindowProc` runs first for the other fields.
2. `R_WindowOnSize`/`R_WindowOnSizeEnd` (`r_init.cpp`) accept the rect only for the
   normal windowed frame of the renderer's own HWND (`R_WindowCanClientResize`: renderer
   attached, `vidConfig` valid, not borderless, not fullscreen, no resize in flight) and
   return true when the renderer does not already match it. The wndproc then appends
   `vid_restart` to the command buffer - the same call the existing developer fullscreen
   toggle in that wndproc already makes.
3. `R_CheckResizeWindow` also waits when a client resize is pending, so
   `CL_Vid_Restart_f` (`cl_main_mp.cpp`) runs the usual
   `memcpy(cls.vidConfig)` / `CG_InitScreenDimensions` / `CL_SetupViewport` afterwards.
4. `R_ResizeWindow` (render thread) uses the **pending client rect** instead of
   `r_mode`, sets `vidConfig`/`dx.windows[0]` from it and - because the window already is
   that size - skips its own `SetWindowPos`; `R_ResetDevice` likewise leaves the window
   rect alone (a `SetWindowPos` there would move the window to (0,0) and un-maximize it).
   The device reset recreates the swap chain at the new size, exactly like a resolution
   change.
5. `vidConfig`/back buffer/HUD therefore follow the true client rect. Log evidence:
   `bo1_windowresize: requested WxH client`, `bo1_windowresize: applying WxH client
   rect (user resize|maximized)`, `bo1_windowframe: ... client WxH window ... zoomed N`
   (create/resize/reset) and `bo1_windowsize: vidConfig WxH viewport WxH screen WxH`
   (after `CL_SetupViewport`).

A maximized window stays maximized across an unrelated `vid_restart`: `R_ResizeWindow`
keeps the client rect when `IsZoomed` and preserves `WS_VISIBLE|WS_MAXIMIZE` in the
style it writes. A maximized window is never un-maximized and re-maximized, so the
"re-apply after vid_restart" requirement is met structurally.

## Measured runs (2026-11-27)

Build: incremental Win32 Release from `VsDevCmd -arch=x86`,
`cmake --build build --config Release -- /p:UseEnv=true`, exit 0,
`build\Release\BO1Zombies.exe` **11,582,976 B** at 08:38:16, title
`BO1Zombies Build 2026-11-27 08:38:04 (59e72a4-dirty)`.
Desktop: 1920x1080, work area `(0,0) 1920x1019`.

Harness `%TEMP%\opencode\task27-window.ps1` (a copy of the Task 14c `PrintWindow` /
`PostMessage` / `ShowWindow` harness). Launch:
`tools\headed.ps1 -Mode 800x600` with
`+set bo1_zombies 1 +set bo1_expectedplayers 1 +set r_borderless 0 +set r_customMode none
+set r_mode 800x600 +set vid_xpos 60 +set vid_ypos 40 +devmap zombie_cod5_prototype`
(`r_borderless 0` / `r_customMode none` are forced because earlier runs archived
`r_borderless 1` / a custom mode in `build\Release\players\config.cfg`). One visible
client, no human input. The harness waits for the level (`bo1_waitnames: hidden ...
hud=1`) before it captures, so the JPGs show the real game.

### Headless first (private desktop, per the 2026-11-27 rule)

`tools\headless.ps1 -Client -ClientMode 800x600` starts a real hidden window on
`WinSta0\bo1_headless`. A window on another desktop cannot be queried or moved
(`GetWindowThreadProcessId`/`GetClientRect` return 0 for it - user32 validates the HWND
against the calling thread's desktop), so the harness starts **itself** with `-Attach`
on that desktop (`CreateProcess` with `STARTUPINFO.lpDesktop`) and reads the worker's
transcript. Exact worker lines (`%TEMP%\opencode\task27-window\t27-headless-w-transcript.log`):

```
initial: style=0x14CF0000 exstyle=0x00000100 client=800x600 window=(60,40) 816x639 iconic=False zoomed=False visible=True frame=16x39
PASS: style bits: WS_MINIMIZEBOX + WS_MAXIMIZEBOX + WS_THICKFRAME + WS_SYSMENU + WS_CAPTION set
PASS: creation log style is the 0xCF0000 frame: bo1_windowframe: created: hwnd 0x001904c0 style 0x04cf0000 ...
maximized: style=0x15CF0000 exstyle=0x00000100 client=1920x996 window=(-8,-8) 1936x1035 iconic=False zoomed=True visible=True
PASS: maximize: IsZoomed true
PASS: maximize: client 1920x996 == monitor work area 1920x1019 minus the 23px caption row
PASS: maximize: engine applied the maximized client rect
PASS: [maximize] HUD/viewport followed: bo1_windowsize: vidConfig 1920x996 viewport 1920x996 screen 1920x996
PASS: restore: client back to exactly 800x600, not zoomed
PASS: resize 1024x768: client is exactly 1024x768      (applied + vidConfig 1024x768)
PASS: resize 1000x700: client is exactly 1000x700      (applied + vidConfig 1000x700)
PASS: drag path: client 1024x700 applied on WM_EXITSIZEMOVE
PASS: undersized guard: the 320x240 request stopped at the 640x480 tracking minimum
PASS: final: client back to exactly 800x600
PASS: minimize: IsIconic true after 114 ms / minimize restore: client 800x600
PASS: close: game process exited after 1 s
RESULT: PASS (t27-headless-w)
```

Parent checks: `worker exit code: 0`, `headless.ps1` exit `0x0 (quit normally) after
41 s`, engine log 17,789 lines / 902,552 B with **7** `bo1_windowresize: applying`
lines, **7** `Resetting W x H window.` device resets, **one**
`Game window successfully created.` line, and no
`Com_ERROR` / `BO1_HEADLESS ASSERT` / `0xC0000005` / device-lost / timeout line.
`RESULT: PASS (t27-headless)`. The private desktop was 1920x1040 in this run; when it
was 1152x864 earlier, a 1280-wide request was clamped by Windows to 1156x720 and the
engine followed that real size - which is why the headless sizes are 1024x768/1000x700
and the headed run does 1280x720.

### Headed (acceptance)

Transcript `%TEMP%\opencode\task27-window\t27-headed-transcript.log`; the exact lines:

```
initial: style=0x14CF0000 exstyle=0x00000100 client=800x600 window=(60,40) 816x639 iconic=False zoomed=False visible=True frame=16x39
PASS: style bits: WS_MINIMIZEBOX + WS_MAXIMIZEBOX + WS_THICKFRAME + WS_SYSMENU + WS_CAPTION set
PASS: runtime style 0x14CF0000 is the complete normal windowed frame (WS_CLIPSIBLINGS included; WS_VISIBLE=True)
PASS: initial client area is exactly 800x600
PASS: creation log style is the 0xCF0000 frame: ... style 0x14cf0000 ... client 800x600 window (60,40) 816x639 zoomed 0
frame: width +16, height +39, caption row 23
map marker at 11,5 s: bo1_waitnames: hidden t=14136 conn=10 hud=1 names='Player'
--- maximize (WM_SYSCOMMAND SC_MAXIMIZE)
monitor work area: (0,0) 1920x1019
maximized: style=0x15CF0000 exstyle=0x00000100 client=1920x996 window=(-8,-8) 1936x1035 iconic=False zoomed=True visible=True frame=16x39
PASS: maximize: IsZoomed true
PASS: maximize: client 1920x996 == monitor work area 1920x1019 minus the 23px caption row (same as a stock sizabled window on this desktop)
PASS: maximize: engine applied the maximized client rect
PASS: [maximize] HUD/viewport followed: bo1_windowsize: vidConfig 1920x996 viewport 1920x996 screen 1920x996
PASS: maximize: engine log reports zoomed 1
PASS: maximize: two client frames 1 s apart differ (rendering at the new size)
--- restore (ShowWindow SW_RESTORE)
restored: style=0x14CF0000 exstyle=0x00000100 client=800x600 window=(60,40) 816x639 iconic=False zoomed=False visible=True
PASS: restore: client back to exactly 800x600, not zoomed
PASS: restore: engine applied the restored 800x600 client rect
PASS: [restore] HUD/viewport followed: bo1_windowsize: vidConfig 800x600 ...
--- SetWindowPos to 1024 x 768
resized: style=0x14CF0000 exstyle=0x00000100 client=1024x768 window=(60,40) 1040x807 iconic=False zoomed=False visible=True
PASS: resize 1024x768: client is exactly 1024x768    (+ applied, vidConfig 1024x768, two frames differ)
--- SetWindowPos to 1280 x 720
resized: ... client=1280x720 window=(60,40) 1296x759 ...
PASS: resize 1280x720: client is exactly 1280x720    (+ applied, vidConfig 1280x720, two frames differ)
--- SetWindowPos to 1120 x 630
PASS: resize 1120x630: client is exactly 1120x630    (+ applied, vidConfig 1120x630, two frames differ)
--- drag path (WM_ENTERSIZEMOVE / WM_EXITSIZEMOVE around SetWindowPos)
during drag: ... client=1120x760 ...
PASS: drag path: WM_SIZE during the drag did not restart the renderer
PASS: drag path: client 1120x760 applied on WM_EXITSIZEMOVE
PASS: [drag 1120x760] HUD/viewport followed: bo1_windowsize: vidConfig 1120x760 ...
--- real mouse drag of the bottom-right corner
note: the real mouse drag did not move the frame (input not delivered to this desktop)
--- minimum tracking size: 640x480
PASS: minimum: 640x480 client applied exactly        (+ vidConfig 640x480, two frames differ)
--- undersized guard: a programmatic 320x240 must stop at the 640x480 tracking minimum
PASS: undersized guard: the 320x240 request stopped at the 640x480 tracking minimum (WM_GETMINMAXINFO, client 640x480)
PASS: undersized guard: process alive, no depth-of-field assert
--- back to 800x600
PASS: final: client back to exactly 800x600           (+ vidConfig 800x600)
--- minimize/restore
PASS: minimize: IsIconic true after 115 ms
PASS: minimize restore: client 800x600, not iconic / style still the 0xCF0000 frame
--- close path: WM_CLOSE
PASS: close: game process exited after 2 s
PASS: host script reports exit code 0 (quit normally)
engine log ... (16656 lines, 792079 bytes)
PASS: engine log: no Com_ERROR / assert / 0xC0000005 / device-lost / timeout lines
PASS: engine log: exactly one window creation (resizes re-used the same HWND)
bo1_windowresize apply lines: 8   (1920x996, 800x600, 1024x768, 1280x720, 1120x630, 1120x760, 640x480, 800x600)
bo1_windowframe lines: 17, bo1_windowsize lines: 8
PASS: engine applied 8 client rects
device resets: 8 (... Resetting 640 x 480 window. | Resetting 800 x 600 window.)
PASS: each client resize reset the device to the new back buffer
RESULT: PASS (t27-headed)
```

`headed.ps1` reported `exit code 0 (quit normally) after 55 s; timed out: False`.

Two frames 1 s apart differ after every size (the harness compares `PrintWindow`
captures), the CPU time advances, and the HUD sits in the corner of the new client rect
in the JPGs, so the HUD/viewport really followed the client - the log line
`bo1_windowsize: vidConfig WxH viewport WxH screen WxH` is the machine-readable proof.

### Maximized client vs. work area

On this desktop a maximized layer window keeps the **caption row on screen**, so the
maximized client is `work area - 23` (`1920x996` vs `1920x1019`), not the work area
itself. That is the platform's behaviour, not the port's: a stock
`System.Windows.Forms.Form` (`Sizable`, `MaximizeBox`) run on the same desktop
(`%TEMP%\opencode\task27-control.ps1`) reports `work area 1152x803`, `maximized client
1152x780` on the 1152x864 desktop. The game window matches that baseline exactly, in
both the headed and the headless run. If the desktop gives the full work area, the
harness accepts `client == work area` too.

## Minimum size: 640x480 (DOF limit)

`WM_GETMINMAXINFO` reports a `640x480` client minimum (outer `656x519`). This is the
smallest retail mode and it is **not** cosmetic: at a 320x240 client a run of the
previous harness crashed the front end with

```
BO1_HEADLESS ASSERT: src\gfx_d3d\rb_postfx.cpp(3928): 0.0f < smallFrac && smallFrac < mediumFrac && mediumFrac < 1.0f
0.68313, 1.09545, 6, 240
BO1_HEADLESS CRASH: exception 0x80000003 ...
```

`RB_GetDepthOfFieldBlurFraction` normalises the blur radius with
`pixelRadiusAtSceneRes * 480 / vidConfig.sceneHeight` and `mediumFrac` reaches 1.0
(`1.09545` with `nearBlur 6`, `sceneHeight 240`). 480 is the reference height, so a
640x480 floor keeps `mediumFrac < 1` for every `nearBlur >= 4`. Two guards exist:

- `ptMinTrackSize` = 640x480 outer size, which Windows also applies to a programmatic
  `SetWindowPos` - the measured 320x240 request stopped at exactly 640x480 and the game
  kept running;
- a belt-and-braces clamp in `R_WindowRequestClientResize` (log
  `bo1_windowresize: clamping WxH client to 640x480`) for a resize that bypasses the
  tracking limits.

## Borderless / fullscreen regression check

`%TEMP%\opencode\task27-modes.ps1`, one run each, no parallel games:

| mode | runtime style | exstyle | client | result |
|---|---|---|---|---|
| `+set r_borderless 1` | `0x94000000` | `0x00000000` | `1920x1080` (monitor) | PASS: no `WS_MAXIMIZEBOX`/`WS_THICKFRAME`, no caption, exstyle 0, client = monitor |
| `+set r_fullscreen 1` | `0x14000000` | `0x00000008` | `1920x1080` | PASS: no `WS_MAXIMIZEBOX`/`WS_THICKFRAME`, exstyle 8 |

Both exit 0 with no `Com_ERROR`/assert/device-lost line - identical to the Task 14c
measurements.

## Evidence JPGs

All are `PrintWindow(PW_RENDERFULLCONTENT)` captures of the real window (scaled down,
quality 82-85); the source PNG/JPGs are in `%TEMP%\opencode\task27-window\` and copies in
`%TEMP%\opencode\`.

- `docs/shots/task27-titlebar.jpg` — **816x639**, 50,381 B. The restored 800x600 window
  with the title bar: minimize dash, **enabled** maximize square (not greyed) and close
  X, the thicker sizing frame, and the Nacht der Untoten frame with the `500` / `7 / 24`
  HUD.
- `docs/shots/task27-maximized.jpg` — **960x498** (from 1920x996), 89,837 B. The
  maximized client: full-size game frame, HUD in the bottom-right corner of the
  maximized rect.
- `docs/shots/task27-1024x768.jpg` — **512x384**, 39,525 B. Game frame + HUD at
  1024x768.
- `docs/shots/task27-1280x720.jpg` — **640x360**, 44,520 B. Game frame + HUD at
  1280x720.
- `docs/shots/task27-640x480.jpg` — **640x480**, 32,700 B. The 640x480 tracking
  minimum: game frame + HUD, nothing clipped.
- `docs/shots/task27-restore-800x600.jpg` — **800x600**, 45,662 B. The restored
  800x600 client (HUD `500`, `7 / 24`).

## Files

- `src/gfx_d3d/r_init.cpp` — `R_WindowCanClientResize`, `R_WindowLogFrame`,
  `R_WindowRequestClientResize`, `R_WindowOnSize`, `R_WindowOnSizeEnd`,
  `R_WindowClientResizePending`, `R_CheckResizeWindow`, `R_ResizeWindow`,
  `R_CreateWindow`, `R_ResetDevice` (Task 27).
- `src/gfx_d3d/r_init.h` — the declarations.
- `src/win32/win_wndproc.cpp` — `s_bo1InSizeMove`, `WM_SIZE`,
  `WM_GETMINMAXINFO`, `WM_ENTERSIZEMOVE`, `WM_EXITSIZEMOVE`.
- `src/client_mp/cl_main_mp.cpp` — one `bo1_windowsize:` line in `CL_Vid_Restart_f`.
- Harnesses (not committed): `%TEMP%\opencode\task27-window.ps1`,
  `task27-modes.ps1`, `task27-control.ps1`, `task27-probe-capture.ps1`.

## Limitations

- The mouse drag was driven with `WM_ENTERSIZEMOVE` + `SetWindowPos` +
  `WM_EXITSIZEMOVE` (the exact messages Windows sends) and with `SetWindowPos` alone;
  a physical `SendInput` drag of the frame corner did not move the window in these
  unattended runs (`SetCursorPos`/`mouse_event` did not connect to the frame), so the
  tracking minimum is proven by the programmatic 320x240 clamp, not by a hand drag.
- A request wider/taller than the desktop is clamped by Windows (`1280x720` became
  `1156x720` on the 1152x864 desktop). The renderer follows the real client; the
  requested size is only reached when the desktop is big enough.
- Resizing is applied on maximize/restore and on drag release, not continuously during
  the drag (the old back buffer is presented stretched until release). That is the
  "apply on release" design from the reference note.
- A maximized window is kept maximized across `vid_restart` instead of being restored
  and re-maximized; a window *re-creation* (fullscreen/borderless switch) still starts
  at the `r_mode` size, un-maximized. The maximized/restored client size is not written
  to `config.cfg` (no dvar is changed), so the next launch is 800x600 again.
- DPI changes (`WM_DPICHANGED`) are still not handled; a maximized window moved to a
  monitor with a different size applies the new client rect only through the next
  `WM_SIZE`.
- The minimum is 640x480, not 320x240, because of the depth-of-field assert; that is
  stricter than the reference note's example.
