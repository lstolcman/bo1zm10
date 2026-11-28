# Task 44 - restore mouse/keyboard input in Settings > Game (both menus)

Status: **DONE** (2026-11-28). Spec: `dev/tasks/task44-settings-game-input/task44-settings-game-input.md`.
Repo: `C:\dev\projects\github\bo1zm10`

Source: extracted from the `PLAN.md` entry 44 during the doc-only task
registry migration (2026-11-28). This file is now the authoritative spec;
`PLAN.md` no longer carries task specs or status.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md` and the
"Current state" block of `handoff.md` before editing. Do only this task; the
queue and dependency order are in `dev/tasks/README.md`.

**Task 44 - restore mouse/keyboard input in Settings > Game (both menus)**
(**TO BE STARTED**, 2026-11-28). Owner report: after selecting Settings and
then Game, mouse no longer selects other options (Voice Chat, Sound, etc.)
and a hovered option no longer turns white. Keyboard Up/Down and Enter are
dead too; **only ESC works**. This happens in **both** the in-game pause
menu (Esc > Settings > Game, Task 31) and the front-end TV menu
(ZOMBIES / SETTINGS / QUIT, Task 42). No build was changed by this report.

Shared cause candidate: both flows load a patched `options_game` menuDef.
`UI_BO1PlayerName_PatchMenuList` patches every freshly loaded menu list,
including the front-end `ui/menus.txt` / `ui/patch_menus.txt` and the
in-game `ui/ingame_options.txt` (`src/ui/ui_main.cpp:4496,4520,4529`). Task 34
made the patch build a UI-hunk **copy** of the menuDef and swap it into
`dc->Menus` (`ui_main.cpp:4140-4151,4382-4390`), so a stale copy or leftover
transient state is plausible. The symptom itself is the signature of the
input guard, not a paint bug:

    // src/ui/ui_shared.cpp:4773, Menu_HandleKey
    if ((Window_GetDynamicFlags(..., &menu->window) & 0xE2000) != 0
        || Menu_ItemsAreAnimating(localClientNum, dc, menu))
        return;                       // all keys ignored

The hover handler has the same `Menu_ItemsAreAnimating` guard and an early
return for a 3D menu / missing visible flag (`ui_shared.cpp:7544-7556`).
ESC still works because `UI_KeyEvent_CancelButtonPressed` closes all menus
before `Menu_HandleKey` is reached (`ui_main.cpp:3680-3681`). Because the
keyboard dies as well, `UI_IsFocusedMenu3D` mouse routing
(`cl_input_mp.cpp:96-126`) is a secondary theory only: a 3D menu still
accepts translated keys. Also check `ui_ignoreMousePos` /
`ui_prevTextEntryBox` (`ui_shared.cpp:4596-4647`, `ui_main_mp.cpp:113-124`),
which can strand Up/Down between text entries.

Steps:
1. Reproduce both flows in a headed 800x600 client with automated input
   (no user needed): splash key > SETTINGS > GAME on the front end; Esc >
   Settings > Game on `zombie_cod5_prototype`. Save the broken frames first.
2. **Headless diagnosis before any code change**, using the existing probes:
   `bo1_openmenu options_game`, `bo1_uimouse stack` (prints each open
   menu's `ui3dWindowId`, `dyn 0x…`, `static 0x…`, `animating` —
   `src/win32/win_main.cpp:1914-1936`), `bo1_uimouse moveitem options_game
   <index>` + `bo1_uimouse state`, `bo1_uikey 154/155/13` (Up/Down/Enter),
   `bo1_itemkey`, `bo1_menudump "options_game"` and
   `bo1_playername_focus`. Identify which guard fires and which
   `options_game` instance is focused vs painted.
3. **A/B to prove causality:** rerun with `bo1_playername_menu 0` (drops the
   row and the menuDef copy without a rebuild) and, if still ambiguous,
   against the archived known-good `build\run\t35-solo\BO1Zombies.exe`
   (`1ed1e7f-dirty`). If the toggle clears it, fix
   `UI_BO1PlayerName_PatchMenu`; otherwise fix the guard or whatever sets
   its stale state, independent of the name row.
4. Minimal fix chosen by the log: clear transient window flags
   (`0xE2000`, `0x20000`, `0x80000`) and any `animInfo->animating` when the
   copy is installed, and make focus/stack/paint use one menuDef instance;
   or clear a stale focused/animating menu when `options_game` opens (next
   to the existing stale-focus cleanup in `Menus_Open`,
   `ui_shared.cpp:4412-4418`); or reset `ui_ignoreMousePos` / give the new
   field `maxCharsGotoNext` if the entry-box path strands the cursor.
   Keep the Player Name row and the `bo1_playername_menu 0` fallback; no
   fastfile rebuild and no change to the name/userinfo path.
5. Verify headless first, then headed 800x600 in **both** flows: hovering a
   Sound / Voice Chat option turns it white, a mouse click and Up/Down/
   Enter switch tabs, ESC exits, no `Com_ERROR`/assert, exit 0. Evidence:
   `docs/task44-settings-game-input.md`, `docs/shots/task44-*.jpg` (800x600,
   plus `%TEMP%\opencode` copies), logs under `build\run\task44-*`,
   `handoff.md` updated; one detailed commit message then push to origin.

---

## Result / detailed summary (fill after implementation)

Status: **DONE** (2026-11-28). Full write-up: `docs/task44-settings-game-input.md`.

- **Cause:** Task 34's `options_game` copy kept the stock items' `parent` pointing at the stock,
  never-opened menuDef. `Item_SetFocus` (`ui_shared.cpp:4011-4027`) refuses focus when
  `item->parent` has no focus flag and its (full-screen) rect contains the point, so hover,
  Up/Down and Enter could not move the selection; the cursor stayed on the new edit field.
  `Menu_HandleKey`'s `0xE2000`/animating guard never fired (`dyn 0x6 animating 0`).
- **Fix:** `UI_BO1PlayerName_PatchMenu` clones every item of the copy and sets
  `owned->parent = menu`, so the copy owns its items (one menuDef instance for focus/stack/paint).
- **Validated:** headless (`task44-hl-fix1/nameregress/leftopen`: cursor on item 8, name
  edit/commit still works, Game page left open exits 0 with no `ui_shared.cpp(817)` assert) and
  headed 800x600 in both flows (`build\run\task44-headed-{ingame,front}`, frames
  `docs/shots/task44-{ingame,front}-fix2-*.jpg` vs the pre-fix `*-broken2-*.jpg`): hover turns the
  row white, Down/Up move, Enter toggles the option, ESC exits, no `Com_ERROR`, exit 0.
- **Limitations:** the fix covers `options_game` only; the front-end TV main menu is mouse-driven
  in this port (not part of this task) and the GAME tab is keyboard-hidden for `loc_language 3`.
- **Commit** on `main`, not pushed (owner-away policy).