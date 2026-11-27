# Task 14c extension — maximize / mouse-resize the CoD window (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records an option that can be added later. It is **not** a task, not a
> bug, and not part of any task set. When running the project task list (`PLAN.md`,
> `PROGRESS.md`, `handoff.md`), skip `todos/`. Do not change `R_CreateWindow`,
> `R_ResizeWindow`, `MainWndProc`, the window styles or the video defaults because
> of this file.
>
> Task 14c (minimize button) is **DONE**; it deliberately left maximize disabled.
> This file only records the possible next step: a normal windowed game window that
> can be maximized and/or resized with the mouse.
>
> Promote an item from here into a real task only after an explicit user decision.

Date: 2026-11-26

## Why this exists

Task 14c added `WS_MINIMIZEBOX` to the normal 800x600 windowed game window. The
title bar now shows a minimize dash, a **disabled** maximize square and the close X
(`docs/task14c-window.md`). The maximize square is disabled because
`WS_MAXIMIZEBOX` is absent, and the frame cannot be dragged because
`WS_THICKFRAME` is absent.

The requested extension: the normal window should be **maximizable** and/or
**resizable by mouse**, while borderless and exclusive fullscreen stay unchanged.

## Current behavior in the code

Normal window creation, `src/gfx_d3d/r_init.cpp:1787-1800`:

```cpp
exStyle = 0;
// Task 14c: WS_MINIMIZEBOX adds the minimize button to the windowed title bar
// (0x10C80000 -> 0x10CA0000); the borderless and fullscreen branches above are unchanged.
style = WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
```

- `WS_MINIMIZEBOX` = `0x00020000`; the code style is `0x10CA0000`.
- `WS_MAXIMIZEBOX` = `0x00010000` is **not** set.
- `WS_THICKFRAME` (`WS_SIZEBOX`) = `0x00040000` is **not** set.
- `AdjustWindowRectEx(&rc, style, 0, exStyle)` uses the style, so the 800x600
  client is preserved; adding the thick frame will make the outer window larger.

The same normal-window style is re-applied on `vid_restart` in
`R_ResizeWindow` (`src/gfx_d3d/r_init.cpp:796-802`):

```cpp
exStyle = 0;
// Task 14c follow-up: keep the minimize button after vid_restart / a video-setting change, the
// same normal-window style R_CreateWindow uses (0x00C80000 -> 0x00CA0000).
style = 13107200 | WS_MINIMIZEBOX;
```

Both places must stay in sync. If only `R_CreateWindow` is changed, a video-setting
change or `vid_restart` strips the new bits and the window becomes non-resizable
again. `docs/task14c-window.md` still describes the older `13107200` behaviour in its
limitations section; the source comment above is the newer follow-up.

The borderless branch (`style = WS_POPUP | WS_VISIBLE`, `:1774`) and the fullscreen
branch (`style = 0x80000000`, `exStyle = 8`, `:1784-1785`) are separate and should
stay unchanged.

## What happens on a resize or maximize today

`MainWndProc` (`src/win32/win_wndproc.cpp:250-497`) has **no** `WM_SIZE`,
`WM_GETMINMAXINFO`, `WM_ENTERSIZEMOVE` or `WM_EXITSIZEMOVE` case. Those messages go
to `DefWindowProcA` through the default case.

Consequences:

- `WM_SYSCOMMAND` is forwarded to `DefWindowProc` except `61760`
  (`win_wndproc.cpp:323-329`), so a maximize/restore would be handled by Windows.
- But the D3D back buffer and `vidConfig` stay at the original size. The renderer
  does not follow `GetClientRect`; the scene is drawn at the old back-buffer size
  and Windows scales or letterboxes the client area.
- `WM_MOVE` (`case 3`) updates `vid_xpos` / `vid_ypos` from the window position,
  but there is no equivalent size update.
- `R_CheckResizeWindow` (`src/gfx_d3d/r_init.cpp:740-756`) only reacts to latched
  dvars (`r_aspectRatio`, `r_mode`, `r_fullscreen`, `r_aaSamples`,
  `r_displayRefresh`, `r_vsync`, `r_borderless`); it does not watch the window.
- `R_ResizeWindow` (`:758-845`) computes the target size from `R_SetWndParms`
  (`r_mode` or `r_customMode`), stores `vidConfig`, changes the style and calls
  `SetWindowPos` to that size/position. It is the existing `vid_restart` path.
- `CL_Vid_Restart_f` (`src/client_mp/cl_main_mp.cpp:1638-1646`) calls
  `R_CheckResizeWindow`, copies `vidConfig` into `cls.vidConfig`,
  `CG_InitScreenDimensions` and `CL_SetupViewport`. A `vid_restart` therefore
  updates the HUD/viewport as well.

So simply adding `WS_MAXIMIZEBOX | WS_THICKFRAME` makes the title-bar buttons and
the sizing border appear, but the game will not render at the new size until the
renderer/back buffer follows the client rect.

## Possible approaches

### 1. Maximize only (smallest change)

Add `WS_MAXIMIZEBOX` to the normal style in both `R_CreateWindow` and
`R_ResizeWindow`. On `WM_SIZE` with `SIZE_MAXIMIZED`, set the renderer to the
maximized client size and apply a `vid_restart` (or a direct resize helper).

Pros: only one style bit plus a small message handler.
Cons: the frame is still not draggable; maximize/restore needs the back buffer to be
recreated and the maximized state re-applied after `vid_restart`.

### 2. Maximize + mouse resize, apply on release

Add `WS_MAXIMIZEBOX | WS_THICKFRAME` to both styles. Handle:

- `WM_GETMINMAXINFO`: set a sensible minimum tracking size (for example 320x240)
  so the client never reaches 0x0. `rb_sky.cpp:28-46` asserts
  `vidConfig.displayWidth >= 16` / `displayHeight >= 16`.
- `WM_ENTERSIZEMOVE` / `WM_EXITSIZEMOVE`: during the drag, ignore `WM_SIZE`; on
  release, read `GetClientRect` and apply the new size once.
- `WM_SIZE`: for `SIZE_MAXIMIZED` and `SIZE_RESTORED`, apply the new client size
  (maximize/restore does not produce `WM_EXITSIZEMOVE`).
- Ignore `SIZE_MINIMIZED` and guard with `IsIconic(hWnd)`.

Apply the size either by:

- setting `r_customMode` to `"<clientWidth>x<clientHeight>"` and calling
  `Cbuf_AddText("vid_restart\n")`, or
- adding a direct `R_ResizeWindowToClient(int width, int height)` that recreates
  the D3D device/swap chain and updates `vidConfig` / `cls.vidConfig`, HUD and
  viewport, without changing the dvars.

The `r_customMode` path is the least invasive because `R_SetCustomResolution`
already parses `"WxH"` (`src/gfx_d3d/r_init.cpp:1045-1059`). The direct helper is
cleaner for continuous resizing but touches the renderer/device path.

### 3. Continuous dynamic resize

Handle every `WM_SIZE` and resize the swap chain/back buffer immediately. This is
the smoothest but the riskiest: device reset, render-target recreation, input
scaling and HUD layout must all be safe mid-frame. Not recommended as the first
step.

## Issues to solve

- **Style sync:** add the bits to both `R_CreateWindow` and `R_ResizeWindow`.
  Otherwise `vid_restart` removes them.
- **Window position:** `R_ResizeWindow` uses `vid_xpos` / `vid_ypos` and
  `SetWindowPos`, so a `vid_restart` during/after maximize can move the window back
  to the old position or unmaximize it. Either save the pre-maximize rect and
  re-apply `ShowWindow(SW_MAXIMIZE)`, or bypass `R_ResizeWindow`'s `SetWindowPos`
  for the client-size update.
- **Initial client size:** `AdjustWindowRectEx` with `WS_THICKFRAME` makes the
  outer window larger; the client must stay 800x600 on first launch. Test with
  `GetClientRect`, not the outer rect.
- **Borderless/fullscreen:** only the normal window branch changes. `WS_POPUP`
  borderless and exclusive fullscreen must remain byte-identical.
- **Aspect ratio / scene size:** `R_StoreWindowSettings` sets
  `vidConfig.displayWidth/Height` and `sceneWidth/Height`; `r_aspectRatio auto`
  should follow the new client. Test the HUD and FOV at 16:9 and 4:3 sizes.
- **Input:** `WM_ACTIVATE` calls `VID_AppActivate`; `WM_SYSCOMMAND`/maximize may
  need `IN_RecenterMouse` (the activation path `case 0x7E` already recenters).
- **Config persistence:** a free resize should not permanently write a test
  harness's `r_customMode` into the player's config. Check the existing
  `common.cpp:3634` guard for headless `-Client` saves.
- **DPI / multi-monitor:** `WM_DPICHANGED` is not handled today; not required for
  the basic feature, but moving a maximized window between monitors may change the
  client size.
- **Task 14c doc:** update `docs/task14c-window.md` limitations if this is ever
  implemented; the current text says maximize was deliberately not added.

## Suggested test plan (if promoted)

- Build Win32 Release, run `tools\headed.ps1 -Mode 800x600` with
  `+set bo1_zombies 1 +set bo1_expectedplayers 1 +devmap zombie_cod5_prototype`.
- Use the existing automated window harness
  `%TEMP%\opencode\task14c-window.ps1` (finds the window by PID/class
  `CoDBlackOps`, drives it with `PostMessage`/`ShowWindow`; no human input).
- Maximize: `PostMessage(WM_SYSCOMMAND, SC_MAXIMIZE)` or
  `ShowWindow(SW_MAXIMIZE)`; assert `IsZoomed`, the client rect matches the
  monitor work area, two frames 1 s apart differ, no `Com_ERROR`/assert/device
  lost, and the HUD/viewport match the new size.
- Drag-resize: `SetWindowPos` to a few client sizes (for example 1024x768,
  1280x720); assert the client rect, back buffer and `vidConfig` follow, and the
  game still renders. If `SetWindowPos` does not produce `WM_EXITSIZEMOVE`, test
  the apply path directly or use `SendInput` to drag the border.
- Restore: return to 800x600, assert the client and style are back and the game
  still renders.
- Regressions: `r_borderless 1` and `r_fullscreen 1` unchanged; minimize/restore
  and close still work.
- Evidence: window-style log line, `GetClientRect`, two frame captures, headed
  exit code 0, no WerFault.

## References

- Task 14c doc: `docs/task14c-window.md`
- Window creation: `src/gfx_d3d/r_init.cpp:1736-1830`
- Window resize / style re-apply: `src/gfx_d3d/r_init.cpp:740-845`
- Custom resolution: `src/gfx_d3d/r_init.cpp:1045-1059`
- Window procedure: `src/win32/win_wndproc.cpp:250-497`
- `vid_restart` client path: `src/client_mp/cl_main_mp.cpp:1638-1646`
- Current style bits: `0x10CA0000` =
  `WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX`
- Missing bits: `WS_MAXIMIZEBOX` `0x00010000`, `WS_THICKFRAME` / `WS_SIZEBOX`
  `0x00040000`
