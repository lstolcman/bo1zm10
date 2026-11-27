# Task 34 — player-name cursor, main-menu rename messages, and the map-load/quit crash

**Status: fixed and user-verified (2026-11-27).** The cursor now blinks in the paused in-game
Options > Game, the main menu applies the name once on commit instead of per keystroke, and
both the solo-map load and Quit → main menu no longer crash.

## Symptoms

1. In game (Esc > Settings > Game), clicking the Player Name field showed no `_` cursor, or a
   frozen one. Before commit `e3a8561` it happened to show.
2. In the main menu (front end), editing the name produced background messages such as
   “Player changed name to …” and “username needs to be longer than 4” for every keystroke.
3. Picking a zombie solo map from the main menu crashed during/after the loading screen.
4. Quit → Quit from the pause menu crashed while returning to the main menu.
5. Afterwards, the main-menu Player Name row disappeared.

## Root causes

- **Frozen cursor.** `RB_DrawCursor` blinks on `CL_ScaledMilliseconds() / 256`. SP advances
  `cls.realtime` only while not paused; a pause moves the elapsed time to `cl_pausedRealtime`.
  In the pause menu the blink clock was therefore frozen, usually in the hidden half.
- **Message spam.** `CL_CheckUserinfo` ran on every frame, and the field writes the `name` dvar
  on every key. In the front end the game is not paused, so every keystroke sent a userinfo and
  the server renamed the player. In-game the Task 31 pause guard already held it back.
- **Crashes.** The Task 31/32 row was written into the `options_game` **fastfile menu asset**:
  `menu->items`/`itemCount` were replaced with an array in the UI hunk. The database reads that
  menu again on a fastfile unload/reload (`Mark_menuDef_t`, `DB_DynamicCloneMenu`) after the
  hunk is gone, and followed a freed `0x0E9...` pointer. `Menus_Close`/`UI_CloseAll` could also
  hold the hunk item array at shutdown.
- **Row disappeared from the main menu.** The front end and the in-game Game tab load different
  `options_game` instances (`ui/menus.txt` vs `ui/ingame_options.txt`). Patching only the latter
  left the front-end copy stock.

## Fix

- `src/client_mp/cl_main_mp.cpp`: `CL_ScaledMilliseconds()` returns `cls.realtime +
  cl_pausedRealtime`, so the blink keeps running while paused.
- `src/client_mp/cl_main_mp.cpp`, `src/qcommon/common.cpp`: `CL_CheckUserinfo` and the
  end-of-frame `dvar_modifiedFlags` clear hold the USERINFO bit while
  `UI_BO1PlayerName_IsEditing()` (the `name` field is being edited). The existing
  `CL_BO1ApplyPlayerName` commit sends one sanitized update on Enter/Esc/click.
- `src/ui/ui_main.cpp`: `UI_BO1PlayerName_PatchMenu` now builds a **UI-hunk copy of the
  menuDef** and installs the copy in `dc->Menus`; the fastfile asset keeps its stock
  `items`/`itemCount`. The copy is built for every freshly loaded menu list (`ui/ingame.txt`,
  `ui/menus.txt`, `ui/patch_menus.txt`, `ui/ingame_options.txt`), so the main-menu and in-game
  rows both exist.
- `src/ui/ui_main.cpp`, `src/qcommon/common.cpp`, `src/database/db_registry.cpp`: before the UI
  hunk is freed, `UI_BO1PlayerName_ForgetCopies()` puts the stock asset pointer back into
  `dc->Menus` (pointer swap only, no dereference of the hunk copy), so `Menus_CloseAll`/
  `UI_CloseAll` never sees a freed hunk menu.
- `src/ui/ui_shared.cpp`: the cursor stays the stock `_` (`|` was tried and reverted at the
  user's request); only the blink clock changed.

## Validation

- Headed 800x600 harness, in-game: quit -> `Server: frontend`, no `BO1_HEADLESS CRASH`, the
  front-end log lines load. Tried before/after: `build\run\t34-quit2` (crash),
  `t34-quit4`/`t34-quit5` (no crash).
- User, 800x600 window: solo map load works, `_` blinks and the name edits, main-menu row is
  visible, Quit lands on the main menu, and the 16:18/16:22 crash reports are not reproduced.
- Main-menu log during name edits shows only the commit lines
  (`bo1_playername: '331' -> 'Player' …`), no per-key server rename.

## Limitations

- The exact 1 s front-end menu transition the user mentioned is not changed here; it is not the
  submenu open (no openFade/openSlide on `options_game`/`main_text`) or the selection
  highlight (moves immediately).
- The menuDef copy is a shallow copy; stock item `parent` pointers still point at the fastfile
  asset. `focusfirst`, Down/Up, mouse focus and paint use the copy's item array; no stock
  `options_game` item is a text field, so this is not exercised further.
