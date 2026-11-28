# Task 49 - loading screen: keep MENU_INTEL header, fix the black background

Status: **DONE** (2026-11-28).
Repo: `C:\dev\projects\github\bo1zm10`

Source: extracted from the `PLAN.md` entry 49 during the doc-only task
registry migration (2026-11-28). This file is now the authoritative spec;
`PLAN.md` no longer carries task specs or status.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md` and the
"Current state" block of `handoff.md` before editing. Do only this task; the
queue and dependency order are in `dev/tasks/README.md`.

**Task 49 - loading screen: keep `MENU_INTEL` header, fix the black background**
(**DONE**, 2026-11-28). Owner report: during a zombie map load the
screen shows the raw key `MENU_INTEL` as the header, often over a black
background. The owner confirmed the header text should stay **exactly
`MENU_INTEL`** (underscore included) — this is not a request to translate or
rename it — and that the black background is the bug to fix.

Root cause: `UI_DrawMapLevelshot` (`src/ui/ui_main.cpp:3838-3889`) opens and
paints the stock MP `connect` menu during `CA_LOADING`. Its header item uses
the localize reference `MENU_INTEL`, which the SP/zombie zones do not have,
so `SEH_SafeTranslateString` returns the key verbatim
(`src/stringed/stringed_hooks.cpp:175-188`). `db_registry.cpp:1429-1436`
already stops the render thread waiting for that missing localize asset
(it deadlocked with the database thread), which is why the raw key is stable
today. The black background has two possible sources: (a)
`UI_SetLoadingScreenMaterial` (`src/ui/ui_shared.cpp:11340-11354`) resolves
`loadscreen_<map>` once at load start, and the connect menu's type-7 art
item (`src/ui/ui_shared.cpp:8631-8648`) draws nothing when that lookup gives
a default/stub, leaving the `SCR_ClearScreen()` black
(`src/client_mp/cl_scrn_mp.cpp:1004-1013`); (b) a genuine black gap after
fastfile progress ends and before the first cgame/world frame — mainline
Task 14b draws only the names panel over it
(`docs/task14b-waiting-list.md:17-32`).

Steps:
1. Reproduce headless first, then headed 800x600: `+devmap
   zombie_cod5_prototype` plus one DLC map. Use `loc_warnings 1` and
   `bo1_menudump connect` to confirm the header item's raw reference, and
   log `sharedUiInfo.loadingScreen`'s material name/default state per
   `CA_LOADING` frame. Record `loading screen still art for ...`, the
   loading-video lines and `bo1_waitnames` so each black interval is
   classified before any code change.
2. Pin the header: in `SE_GetString_FastFile` / `SEH_SafeTranslateString`
   return the literal `"MENU_INTEL"` for that reference **before** the DB
   lookup. Guard with `bo1_loading_header` (default 1) and one
   `bo1_loadingheader:` diagnostic line. This keeps the exact requested
   text even if a zone later supplies a translation, and avoids the
   deadlock-prone missing-asset wait. No menu-asset mutation, no fastfile
   rebuild, no MP comparison run.
3. Fix the background: make `UI_SetLoadingScreenMaterial` remember the
   requested map and retry `loadscreen_<map>` each loading frame (from
   `UI_DrawMapLevelshot` / `Com_UpdateLevelBriefingMaterial`) until a real
   material is found, using the same missing-material test as
   `Com_IsMissingMaterial` (`src/qcommon/common.cpp:2979-2985`); log
   `bo1_loadscreen: <map> resolved ...`. If a map genuinely has no loading
   art, keep black only there and show a short status line so the wait is
   explained. If it is only the post-progress gap, keep a header/status
   visible. Do not merge the heavy `task14-loading-screen` branch.
4. Verify headless first, then headed 800x600 with automated input:
   header prints `MENU_INTEL` exactly, no `WARNING: Could not translate`,
   `loadscreen_<map>` resolves on Nacht and a DLC map, 1p/2p/10p, exit 0,
   no `Com_ERROR`/assert. Headed JPGs of the loading frame (header + art)
   and the first game frame; no black-only frame where art should be and
   no black frame between the last loading frame and the game.
   Regression: MP path (`bo1_zombies 0`), front end, QUIT -> main menu,
   one scripted map load; no device loss.

Evidence: `docs/task49-loading-header-background.md`,
`docs/shots/task49-*.jpg` (800x600, plus `%TEMP%\opencode` copies), logs
under `build\run\task49-*`, `handoff.md` updated; one detailed commit
message then push to origin.

---

## Result / detailed summary (fill after implementation)

Status: **DONE** (2026-11-28). One commit on `main`, **not pushed** (owner-away policy).

What happened: pre-fix headless Nacht (`loc_warnings 1`, `bo1_menudump connect`) showed the
`connect/4` item text `@MENU_INTEL`, **699** `WARNING: Could not translate string "MENU_INTEL"` lines,
and a fully black 8,227 B back-buffer shot at 4 s while the comic loading art was up at 2 s.
Diagnostic-only per-frame logging showed `sharedUiInfo.loadingScreen` already resolved as a real
material (`default=0 missing=0`) on Nacht and on DLC `zombie_pentagon`, so the black interval was the
post-progress gap: the connect menu stops painting at `CA_ACTIVE` and the SP intro fade
(`Fade in ... 1250`) holds the screen black for ~1.25 s.

Fix: (1) `bo1_loading_header` (bool, default 1) and one `bo1_loadingheader:` line pin the literal
`MENU_INTEL` in `SE_GetString_FastFile` / `SEH_StringEd_GetString` / `SEH_SafeTranslateString` before
any DB lookup — no menu asset or fastfile change; (2) `UI_SetLoadingScreenMaterial` remembers the map
and `UI_UpdateLoadingScreenMaterial` retries `loadscreen_<map>` each loading frame with the
`Com_IsMissingMaterial` test, logging `bo1_loadscreen: <map> resolved ...`; (3) `CG_SP_DrawScreenFade`
draws the loading art plus the literal `MENU_INTEL` and `LOADING...` above the intro-fade quad with
`alpha = fade->alpha`, so there is no black-only frame before the game.

Validation: headless 1p Nacht + DLC `zombie_pentagon` (exit 0, 0 `MENU_INTEL` warnings, art resolved,
no black gap shot), 2p and 10p host + headless joiners (all exit 0, 10 names in `bo1_waitnames`),
headed 800x600 Nacht + DLC with real SendInput F12 screenshots (exit 0, header reads exactly
`MENU_INTEL`, first game frame captured), MP path `bo1_zombies 0` and front-end quit (exit 0).
Full evidence: `docs/task49-loading-header-background.md`, `docs/shots/task49-*.jpg`,
`build\run\task49-*`.

Limitations: `zombie_cod5_factory` crashed the hidden headless client in `nvd3dum.dll`
(report `20261128-115600`, not one of the known ledger signatures); two unrelated translation
warnings remain with `loc_warnings 1`; no MP comparison run or fastfile rebuild.