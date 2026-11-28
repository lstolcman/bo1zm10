# Task 45 - shorten and reposition the front-end build line

Status: **DONE** (2026-11-28). Spec: `dev/tasks/task45-version-text-ui/task45-version-text-ui.md`.
Build `BO1 f4584d3-dirty 2026-11-28T07:22:52Z Release Win32`, `build\Release\BO1Zombies.exe`
11,612,160 B, SHA-256 `871D80712A8CB16F7183AE623C3BF26A3FE4CA5B3BE7DC5DC8BB551A3214058F`
(`main` + this fix, **not pushed** - owner-away policy).

## What was wrong

On the zombies front end, the blue build line at the bottom of the Online / private-match
screens was wider than the viewable area: it started clipped at the left edge (`ild 7.0.152 ...`)
and ran almost to the right edge across the retail bottom button row (Back / Party Privacy
Preferences / Friends). Text:
`Call of Duty Singleplayer - Ship COD_T5_S SP build 7.0.152 CL(966072) CODPCAB-V64 CEG Thu Sep 01 16:06:17 2011 win-x86 | port build BO1 <sha> <UTC> <config> <arch>`
(~795 virtual units wide at the front end's 0.25 font scale on the 640-unit-wide view, so it
overran both sides; the new string measures 437).

## Discovery: it is not a menu item (no code change before this)

The spec expected a menu text item whose `dvar` is `version`, which a runtime menuDef patch
(Task 31/32/44 style) would move. A headless client run with `+set bo1_menudump "*"` dumps
every loaded menu of both `UI_GetInfo(0)->uiDC` and `cgDC` (`Sys_HeadlessMenuDump`,
`src/win32/win_main.cpp:735-801`). Result (`%TEMP%\opencode\t45-dump1.log`,
`build\run\task45-dump1`):

- 223 menus dumped, including `main_text`, `main_online`, `menu_xboxlive`,
  `menu_xboxlive_privatelobby`, `blackout_3d_tv`, `options_*` and the cgame HUD menus.
- **Zero items with `dvar 'version'`** (`grep "dvar 'version'"` -> no match), no
  `dvarTest 'version'` and no item text referencing it. `ui_version_show` appears only in the
  stock `onOpen` scripts of `main_text`, `main_sp` and `save_load_menu`; no C++ or item uses it.
- The line is painted by **`CG_DrawVersion`** (`src/cgame/cg_draw_debug.cpp:1408`, called from
  `CL_DrawScreen`, `src/client_mp/cl_scrn_mp.cpp:123-124` when `cg_draw2D` and
  `cg_drawVersion` are on). It draws `version->current.string` in `scrPlaceFullUnsafe`,
  bottom-right with `cg_drawVersionX/Y` = 50/18 (`src/cgame_mp/cg_main_mp.cpp:643-645`),
  scale 0.25, colour `0.4 0.7 1.0 0.7` - the blue line. The string is wider than the viewport,
  hence the left clipping.
- `cg_drawVersion` is true in the front end (MP default) and is switched to false when a
  zombies map loads (`CL_UpdateZombiePresentationDefaults`,
  `src/client_mp/cl_main_mp.cpp:4092-4107`), so this is a front-end element and not part of any
  menuDef.

The spec's step 3 (runtime menuDef patch, `UI_BO1VersionText_PatchMenus` in `ui_main.cpp`,
applied to `uiDC` and `cgDC`) was therefore not applicable - there is no item to patch. The
equivalent change was made at the one place that actually draws the line, `CG_DrawVersion`.
The spec's required controls (`bo1_version_ui` default 1, `bo1_versionui_dump` diagnostic) are
kept.

## Fix

1. **Shortened string** (`src/qcommon/common.cpp:2108-2116`, zombies branch only):
   `COD_T5_S SP build 7.0.152 CL(966072) | port build BO1 <sha> <UTC> <config> <arch>`.
   The MP branch (`:2129`), `Com_GetBuildVersion()`, `bo1_version`, `bo1_buildinfo` and the
   window title are untouched, so the full retail identity stays in logs, crash reports and
   `bo1_buildinfo`. No separate short dvar was added.
2. **Centred and lowered at draw time** (`src/cgame/cg_draw_debug.cpp`, `CG_DrawVersion`):
   - New dvars `bo1_version_ui` (bool, default 1, registered lazily on the first draw, no
     archive flag) and `bo1_versionui_dump` (0/1/2, logs the layout once).
   - The new layout is applied only when `bo1_zombies` is on; the MP half keeps the retail
     bottom-right placement and the stock draw calls (`x`, `y`, shadow `x+1`/`y+1`).
   - Centring: `horzAlign` 7 (midpoint of `realViewableMin/Max`) with `x = -w/2`, so it centres
     in any aspect ratio without hard-coding 640.
   - Lowering: `y = -(h) - (cg_drawVersionY - 12) + 1`, i.e. 12 virtual units closer to the
     bottom than the stock 18. Measured at 800x600: 8 units touched the map label, 16 units
     touched the bottom buttons; 12 sits in the 13 px gap (text rows 567-575, buttons 578-588).
3. **Docs:** `docs/task16c-build-info.md:108-120` no longer quotes the old long `version` value
   or the "Press Any Key full line" JPG note; it documents the short value and the moved
   full identity.

## Validation

### Headless (`build\run\task45-verify3`, log `%TEMP%\opencode\t45-verify3.log`)

- `dvar set version COD_T5_S SP build 7.0.152 CL(966072) | port build BO1 f4584d3-dirty 2026-11-28T07:22:52Z Release Win32`
  - exactly the owner's string.
- `bo1_version "BO1 f4584d3-dirty 2026-11-28T07:22:52Z Release Win32"`; console `bo1_buildinfo`
  prints the same line - both unchanged.
- `bo1_versionui_dump 1`:
  `bo1_versionui: version '...' w 437 h 12 x -218.5 y -17 align 7/3 stock x -487 y -30 offsetY 6 scale 0.25`
  (stock `x -487` = right-aligned off the left edge; now `x -218.5` = centred; `offsetY` 6 vs 18).
- Exit 0; no `Com_ERROR`/assert; `tools\headless.ps1` reports no window, no WerFault, no new
  crash report.
- Before/after JPGs (real 800x600 back buffer, headless): `docs/shots/task45-before-headless-800x600.jpg`
  (old long string, clipped at x=0) and `docs/shots/task45-after-headless-800x600.jpg`.

### Headed 800x600 (real SendInput, `%TEMP%\opencode\t45-headed.ps1`)

Automated navigation: Down, Down, Enter (ZOMBIES) -> Enter (ONLINE) -> Down, Enter (PRIVATE
MATCH), 800x600 windowed, screenshots of the 800x600 client area. Two runs on the same exe:
`bo1_version_ui 1` (new layout) and `0` (stock placement, short string).

| shot | rows (blue text) | centred? | clear of buttons (top 578)? |
|---|---|---|---|
| `task45-before-c-online.jpg` (`bo1_version_ui 0`) | 551-559, x 192-734 (right-aligned) | no | no overlap, but stock bottom-right placement |
| `task45-after-c-online.jpg` (`1`) | 567-575, x 128-670 | yes | 2 px gap |
| `task45-after-d-private.jpg` (`1`) | 567-575, x 128-670 | yes | 2 px gap |

Both runs reached ONLINE and PRIVATE MATCH with the same key sequence, so navigation is
unaffected. All four shots per run passed the sampled-colour check (>= 12 distinct colours,
< 97% near-white, >= 20 bottom blue samples). Logs:
`build\run\task45-headed-{after,before}\main\console_mp.log`.

## Files

- `src/qcommon/common.cpp` - shortened zombies `version`.
- `src/cgame/cg_draw_debug.cpp` - `CG_DrawVersion` centring/lowering, `bo1_version_ui`,
  `bo1_versionui_dump`.
- `docs/task16c-build-info.md` - new short example, moved identity note.
- `docs/task45-version-text-ui.md` (this file), `docs/shots/task45-*.jpg`,
  `dev/tasks/README.md`, `dev/tasks/task45-version-text-ui/task45-version-text-ui.md`,
  `PROGRESS.md`, `handoff.md`.

## Limitations

- The 2 px gap was measured at 800x600 only. Centring uses the viewable midpoint, so it holds
  at any aspect, but the vertical gap depends on the retail safe-area layout; `cg_drawVersionY`
  and `cg_drawVersionX` remain the stock 18/50.
- `bo1_version_ui` has no archive flag: a `+set bo1_version_ui 0` opt-out lasts that launch
  (same behaviour as Task 43's dvar).
- The shortened string is display-only; nothing parses `version` for protocol checks.
- The MP half (`bo1_zombies 0`) keeps the retail long string and placement.
