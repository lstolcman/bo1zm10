# Task 24 — window title is the BO1 build identity

**DONE 2026-11-27.** The game window and the taskbar entry are titled

```
BO1Zombies Build YYYY-MM-DD HH:MM:SS (<short>)
BO1Zombies Build YYYY-MM-DD HH:MM:SS (<short>-dirty)   # tracked files modified at build time
```

with the **local** build time (24-hour clock, one space between date and time),
`BO1_BUILD_GIT_SHORT` (7 characters) and `-dirty` only when
`BO1_BUILD_GIT_DIRTY` is 1. Before this task the title was the retail literal
`Call of Duty` from `Com_GetBuildOfficialNameR()`.

## Exact strings observed

| build | source tree | title (GetWindowTextA == GetWindowTextW) |
|---|---|---|
| clean | commit `8087fd2`, nothing modified | `BO1Zombies Build 2026-11-27 05:15:18 (8087fd2)` |
| dirty | commit `8087fd2`, tracked files modified | `BO1Zombies Build 2026-11-27 05:25:20 (8087fd2-dirty)` |
| clean rebuild (launch tests) | commit `ed4e86b`, nothing modified | `BO1Zombies Build 2026-11-27 05:28:37 (ed4e86b)` |

Generated header for the clean build (`build/generated/bo1_build_info.h`), which
the `bo1_buildinfo` console command prints:

```
bo1_buildinfo: BO1 8087fd2 2026-11-27T04:15:18Z Release Win32
  git short:  8087fd2 (clean: no tracked modifications)
  built utc:  2026-11-27T04:15:18Z
  built local: 2026-11-27T05:15:18+0100
```

The title time is exactly `built local`'s first 19 characters with the `T` at
index 10 replaced by a space (`2026-11-27T05:15:18` -> `2026-11-27 05:15:18`),
produced by a dedicated macro `BO1_BUILD_DATE_TITLE`
(`string(TIMESTAMP ... "%Y-%m-%d %H:%M:%S")` in `cmake/build_info.cmake`), so
the runtime never slices the string.

## How it works

- `cmake/build_info.cmake` — new `BO1_BI_DATE_TITLE`
  (`string(TIMESTAMP BO1_BI_DATE_TITLE "%Y-%m-%d %H:%M:%S")`, local time),
  exported with the other `BO1_BI_*` values from `bo1_build_info_collect()`.
- `cmake/bo1_build_info.h.in` — emits `BO1_BUILD_DATE_TITLE`.
  (Since the incremental-build change of 2026-12-04 the wall-clock macros are
  emitted by `cmake/bo1_build_time.h.in` instead; `bo1_build_info.h` keeps the
  git identity, so an unchanged rebuild only recompiles the two files that
  include the time header.)
- `src/universal/com_buildinfo.cpp` — `Com_GetBO1WindowTitle()`, a static
  128-byte buffer (same pattern as `Com_GetBO1BuildInfo()`), formats
  `"BO1Zombies Build %s (%s%s)"` with `BO1_BUILD_DATE_TITLE`,
  `BO1_BUILD_GIT_SHORT` and `"-dirty"` when `BO1_BUILD_GIT_DIRTY` is 1.
  Declared in `src/universal/com_buildinfo.h`.
- `src/gfx_d3d/r_init.cpp` (`R_CreateWindow`) — passes the string to
  `CreateWindowExA(exStyle, "CoDBlackOps", ...)` in place of
  `Com_GetBuildOfficialNameR()` and logs
  `bo1_windowtitle: "<title>"` once per created window.

`Com_GetBuildOfficialNameR()` is untouched (still `"Call of Duty"`); nothing
else in `src/` calls it, so localization, crash-report text and the dedicated
console are unaffected. The dedicated console (`win_syscon.cpp`) uses its own
class `CoD Black Ops WinConsole` and its own title.

`vid_restart` and the `r_borderless` / `r_fullscreen` switches do **not**
re-create the HWND in this engine: `R_ResizeWindow` re-styles and resizes the
same window (verified: one `bo1_windowtitle:` line for the whole run, the
style/size changed through 0x14CA0000 windowed -> 0x94000000 borderless ->
0x14000000 fullscreen -> 0x94CA0000 windowed). The title is therefore constant
by construction; no `SetWindowText` is needed.

## Commands used

```
# build (VS BuildTools only; COMPILING.md troubleshooting)
call VsDevCmd.bat -arch=x86 -host_arch=x64
cmake --build build --config Release -- /p:UseEnv=true

# headless (private desktop, hidden client; real HWND title is read by the harness)
powershell -NoProfile -File tools\headless.ps1 -Zombies -Client -ClientMode 800x600 `
  -Commands "+devmap zombie_cod5_prototype" -AutoQuitMs 45000

# headed (visible 800x600 window on the user's desktop, title-bar JPG)
powershell -NoProfile -File %TEMP%\opencode\task24-title.ps1 -Tag t24-clean3 `
  -Expect "BO1Zombies Build 2026-11-27 05:15:18 (8087fd2)" -TestModes
```

The temp runner launches `tools\headed.ps1 -Mode 800x600`, reads the title with
`GetWindowTextA`/`GetWindowTextW`, captures the window with `BitBlt`
(PrintWindow fallback), and drives the in-game console by posting
`WM_KEYDOWN`/`WM_CHAR` to the window (no focus, no SendInput, unattended). A
console line must start with `\` (`\vid_restart`), otherwise a connected client
turns it into chat (`Player: vid_restart`) - that is the retail console rule.

## Results

### Headless (private desktop, hidden client)

```
game window (private desktop, allowed) at 2163 ms:
  hidden-desktop hwnd=0xA80790 class='CoDBlackOps'
  title='BO1Zombies Build 2026-11-27 05:12:07 (c5422d5-dirty)'   # pre-commit build
exit code 0x0 (quit normally) after 57 s; visible windows: 0
log: bo1_windowtitle: "BO1Zombies Build 2026-11-27 05:12:07 (c5422d5-dirty)"
```

Clean build, same harness:

```
hidden-desktop hwnd=0xE04B0 class='CoDBlackOps'
  title='BO1Zombies Build 2026-11-27 05:15:18 (8087fd2)'
exit code 0x0 (quit normally) after 52 s
log: bo1_windowtitle: "BO1Zombies Build 2026-11-27 05:15:18 (8087fd2)"
```

No `Com_ERROR`, no assert, no crash; the dedicated/headless path itself is
unchanged (a dedicated server creates no window, so no title line).

### Headed (visible 800x600, single process, `+devmap zombie_cod5_prototype`)

Title read from the real HWND after every state change (`A == W`, `lenA = 46`):

| step | client | style | title |
|---|---|---|---|
| initial launch | 800x600 | 0x14CA0000 windowed | `BO1Zombies Build 2026-11-27 05:15:18 (8087fd2)` |
| `\vid_restart` | 800x600 | 0x14CA0000 | same |
| `\r_borderless 1` | 800x600 | 0x14CA0000 | same |
| `\vid_restart` (borderless) | 1152x864 | 0x94000000 popup, no caption | same |
| `\r_borderless 0` / `\r_fullscreen 1` | 1152x864 | 0x94000000 | same |
| `\vid_restart` (fullscreen) | 1152x864 | 0x14000000 fullscreen | same |
| `\r_fullscreen 0` | 1152x864 | 0x14000000 | same |
| `\vid_restart` (windowed again) | 800x600 | 0x94CA0000 (WS_CAPTION) | same |

`WM_CLOSE` -> game process exited after 2 s, `tools\headed.ps1` reported
`exit code 0 (quit normally)`; the engine log has no `Com_ERROR`, `0xC0000005`
or device-lost line. The `bo1_windowtitle:` line appears once (the HWND is not
re-created) and the title is identical there.

### Launches directly in borderless / fullscreen

Same build, launched with the mode already set (the initial `R_CreateWindow`
branch, not a switch):

| launch | client | title read from the real HWND | close |
|---|---|---|---|
| `+set r_borderless 1` | 1152x864, WS_POPUP | `BO1Zombies Build 2026-11-27 05:28:37 (ed4e86b)` | WM_CLOSE -> exit 0 |
| `+set r_fullscreen 1` | 1152x864 | `BO1Zombies Build 2026-11-27 05:28:37 (ed4e86b)` | WM_CLOSE -> exit 0 |

No `Com_ERROR`/`0xC0000005`/device-lost in either engine log; one
`bo1_windowtitle:` line each, equal to the string read from the HWND.

### Dirty build

Same sequence on a tree with tracked modifications (the docs/PROGRESS/handoff/
PLAN edits), rebuilt without committing (`BO1_BUILD_GIT_DIRTY 1`,
`BO1_BUILD_DATE_LOCAL 2026-11-27T05:25:20+0100`):

- headless hidden client: `hidden-desktop hwnd=0xAF0FD6 class='CoDBlackOps'
  title='BO1Zombies Build 2026-11-27 05:25:20 (8087fd2-dirty)'`,
  `exit code 0x0 (quit normally) after 52 s`, visible windows 0;
  log `bo1_windowtitle: "BO1Zombies Build 2026-11-27 05:25:20 (8087fd2-dirty)"`.
- headed initial window: `BO1Zombies Build 2026-11-27 05:25:20 (8087fd2-dirty)`
  (`lenA = 52`), title-bar JPG captured; all eight vid_restart/borderless/
  fullscreen states read back the identical dirty string, WM_CLOSE exit 0, no
  Com_ERROR.
- `bo1_buildinfo`: `git short: 8087fd2 (dirty: tracked files modified/staged)`,
  `built local: 2026-11-27T05:25:20+0100`.

After the docs commit the tree is clean again and a rebuild shows the clean
form; the short is always the HEAD commit at build time, so the next rebuild
after a commit naturally embeds that commit's short.

## JPGs

- `docs/shots/task24-window-clean.jpg` (816x639, full 800x600 window, title bar)
- `docs/shots/task24-titlebar-clean.jpg` (816x40, title strip)
- `docs/shots/task24-window-dirty.jpg` (816x639, dirty build)
- `docs/shots/task24-titlebar-dirty.jpg` (816x40, dirty title strip)

Copies in `%TEMP%\opencode\`. Captures come from the user's desktop (BitBlt of
the window rect), so the title bar is real window pixels, not a re-render.

## Limitations

- The title is fixed at build time: it shows the build, not the running map,
  player count or mode. No config/arch suffix is in it (by design).
- "Dirty" means tracked modifications only (Task 16c): untracked files do not
  set `-dirty`.
- The short SHA is 7 characters (Task 16c fallback); a repo without git shows
  `unknown` and no `-dirty`.
