# Task 45 - shorten and reposition the front-end version text

Status: **DONE** (2026-11-28).
Repo: `C:\dev\projects\github\bo1zm10`

Source: extracted from the `PLAN.md` entry 45 during the doc-only task
registry migration (2026-11-28). This file is now the authoritative spec;
`PLAN.md` no longer carries task specs or status.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md` and the
"Current state" block of `handoff.md` before editing. Do only this task; the
queue and dependency order are in `dev/tasks/README.md`.

**Task 45 - shorten and reposition the front-end version text** (**TO BE
STARTED**, 2026-11-28). Owner report: on the front-end menus (ZOMBIES ->
ONLINE -> PRIVATE MATCH and the lobby below it) a **blue build line** is
drawn across the bottom of the screen. It is too long (clipped at the left
edge, runs almost to the right edge) and overlaps the bottom menu buttons.
Owner wants it (1) **centered**, (2) **shortened**, and (3) **moved a bit
lower** so it clears the PRIVATE MATCH button.

**Where it comes from:** the line is the `version` dvar, built in
`src/qcommon/common.cpp:2103-2115`. The zombies branch (`:2104-2113`)
currently sets it to
`Call of Duty Singleplayer - Ship COD_T5_S SP build 7.0.152 CL(966072) CODPCAB-V64 CEG Thu Sep 01 16:06:17 2011 win-x86 | port build BO1 <sha> <UTC> <config> <arch>`.
The `7.0.152 ...` part is a hardcoded retail SP identity at `:2109-2110`;
the `| port build ...` tail is appended by Task 16c through
`Com_GetBO1BuildInfo()` (`src/universal/com_buildinfo.cpp:65-72`).
It is drawn by a menu text item whose `dvar` is `version`; the generic
renderer resolves it at `src/ui/ui_shared.cpp:10504-10509`
(`Dvar_GetVariantString(item->dvar)`), with position/alignment from the
compiled menu asset. Visibility is controlled by the stock menu-script
dvar `ui_version_show` (`main_text`/`main_sp` set 0, `ingameoptions` sets
1, `menu_xboxlive` leaves it on) — no C++ registration exists for it.
`docs/task16c-build-info.md:113` confirms nothing parses `version` for
protocol/version checks, so changing its text is display-only.

Owner's exact replacement (drop the `Call of Duty Singleplayer - Ship `
prefix, the ` CODPCAB-V64 CEG Thu Sep 01 16:06:17 2011` machine/time and
the ` win-x86` suffix):

    COD_T5_S SP build 7.0.152 CL(966072) | port build BO1 <sha> <UTC> <config> <arch>

Steps:
1. **Discover the exact menu item first (no code change).** Headless run
   with `+set bo1_menudump "*"` and grep the log for `dvar 'version'`
   (the dumper in `src/win32/win_main.cpp:735-789` prints each item's
   menu name, index, rect, style, dvar and text). Record the owning menu,
   item index, `rect x/y/w/h`, `horzAlign`/`vertAlign`,
   `textAlignMode`/`textalignx`/`textaligny`, `textscale`, `foreColor`,
   and which front-end menus contain it. Capture a before JPG at 800x600
   of ZOMBIES -> ONLINE -> PRIVATE MATCH.
2. **Shorten the string.** Edit only the zombies branch at
   `src/qcommon/common.cpp:2108-2112`:

       Com_sprintf(spBuildVersion, sizeof(spBuildVersion), "%s.%s.%d CL(%d)", "7", "0", 152, 966072);
       Dvar_SetString((dvar_s *)version, va("%s build %s | port build %s", "COD_T5_S SP",
           spBuildVersion, Com_GetBO1BuildInfo()));

   Leave the MP branch (`:2115`), `Com_GetBuildVersion()`, `bo1_version`,
   `bo1_buildinfo` and the window title untouched: full build identity
   stays in logs/crash reports. Do **not** add a separate short dvar —
   the shortened `version` is what the item already reads.
3. **Center it and move it lower.** Centering/shortening alone does not
   fix the overlap, so patch the loaded menuDef at runtime following the
   proven Task 31/32 approach (this T5 toolchain cannot unlink menu
   assets). Add `UI_BO1VersionText_PatchMenus` in `src/ui/ui_main.cpp`,
   called from the existing menu-load patch point, and apply it to both
   `UI_GetInfo(0)->uiDC` and `cgDC`: for every item whose `dvar` is
   `version`, set a full-width centered rect / `textAlignMode` and
   increase `rect.y`/`textaligny` by a measured delta (~16-24 virtual
   units) so the line clears the bottom buttons. Guard with a
   `bo1_version_ui` dvar (default 1) and add a `bo1_versionui_dump`
   diagnostic line for headless assertions.
4. **Doc fix.** Update `docs/task16c-build-info.md:111-112` and `:117-118`:
   they still quote the old long `version` example and the "Press Any Key"
   full-line JPG note; make them match the new shorter value.
5. **Verify headless first, then headed 800x600.** Headless: `version`
   prints exactly the owner's string, `bo1_version` / `bo1_buildinfo`
   unchanged, dump shows the centered/lowered rect, exit 0, no
   `Com_ERROR`/assert. Headed: drive ZOMBIES -> ONLINE -> PRIVATE MATCH
   with automated real input; JPGs must show the short line centered
   below the buttons, menu navigation unaffected.

Evidence: `docs/task45-version-text-ui.md`, `docs/shots/task45-*.jpg`
(800x600, plus `%TEMP%\opencode` copies), logs under `build\run\task45-*`,
`handoff.md` updated; one detailed commit message then push to origin.

---

## Result / detailed summary (fill after implementation)

Status: **DONE** (2026-11-28). Full write-up: `docs/task45-version-text-ui.md`.

- **Discovery changed the plan:** `bo1_menudump "*"` dumped 223 menus and found **no** item
  with `dvar 'version'`. The line is `CG_DrawVersion` (`src/cgame/cg_draw_debug.cpp:1408`), not
  a menuDef, so the spec's `UI_BO1VersionText_PatchMenus` menu patch had nothing to patch. The
  equivalent fix was made in `CG_DrawVersion`; the required `bo1_version_ui` (default 1) and
  `bo1_versionui_dump` controls were kept.
- `version` = `COD_T5_S SP build 7.0.152 CL(966072) | port build BO1 <sha> <UTC> <config> <arch>`;
  `bo1_version` / `bo1_buildinfo` / window title unchanged.
- Centred with `horzAlign` 7 and drawn 12 virtual units lower than stock; at 800x600 the text
  rows are 567-575 and the bottom buttons start at 578 (2 px gap, no clipping).
- Verified headless (exit 0, no assert) and headed 800x600 (real SendInput, same navigation,
  `bo1_version_ui 1` vs `0` A/B). Evidence in `docs/shots/task45-*.jpg`, logs
  `build\run\task45-*` and `%TEMP%\opencode\t45-*`.
