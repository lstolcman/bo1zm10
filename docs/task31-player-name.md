# Task 31 — Options > Game: player name edit box under "Enable Console"

**Status: DONE (2026-11-27).** Esc > Settings > Game now has a `Player Name:` row directly under
`ENABLE CONSOLE`. The value is an edit field bound to the `name` dvar. Leaving the field applies the
server's own name rule, the userinfo is resent, and the Tab board, overhead names and the lobby list
read the same updated name. The value is archived in `players\config.cfg` and survives a restart.

**Task 32 (2026-11-27) changed the row's look only:** it is now the same three-item shape as the
stock rows — a `PLAYER NAME` label in capitals (no colon) on the darker bar, and the value starting
in the `YES` column. The data path described below is unchanged. See
`docs/task32-player-name-row.md`.

## What the stock menu has

`options_game` comes from the UI fastfile (`code_post_gfx.ff`, loaded through
`ui/ingame_options.txt`), so its item data is not in this repo. The T5 build of OpenAssetTools can
list and dump rawfiles, images and models but has no menu asset dumper for this game, so the stock
`menu` asset cannot be turned into a `.menu` source file and rebuilt. The row was therefore added on
the loaded `menuDef` at runtime (`UI_BO1PlayerName_PatchMenus`, `src/ui/ui_main.cpp`), called at the
end of `UI_LoadIngameMenus` after every menu list is in. This keeps every stock item and its order
unchanged and needs no fastfile rebuild and no new mod.

The dump (`+set bo1_menudump "options_game"`) shows 98 stock items. The Game tab content is a right
column at `x=-75.4664` with rows 19 virtual units apart (`y=-115`, `-96`, `-77` at 640x480 virtual).
The "Enable Console" row is the `monkeytoy` dvar item (0 = console allowed, 1 = restricted); its
show condition is gated on `ui_allowConsole`, the dvar registered in `src/ui/ui_main_pc.cpp:160`
with the description "Show the 'Enable Console' menu item?". In-game the row is the copy at
`y=-96`; a front-end copy sits one row lower (`y=-77`). The new row is the in-game copy's position
plus one row:

```
bo1_playername: menu 'options_game' row 'bo1_player_name' after 'Enable Console'
  (item 82 dvar 'monkeytoy' y -96); new item 83 'bo1_player_name' dvar 'name'
  rect -75.4664 -77 290 17 maxChars 31 text 'Player Name:'
```

The built item is one `ITEM_TYPE_EDITFIELD` (`type 5` / `dataType 5`):

- `dvar = "name"`; `text = "Player Name:"`; `maxChars = 31` (the server's 32-byte buffer);
- geometry, forecolor and vertical text alignment from the stock label item at the same x, with the
  label left-aligned at the stock label column (`textalignx 96`) and the value drawn after it by
  `Item_TextField_Paint`;
- `dynamicFlags[0] = 0x10004` (the stock items' "shown" bit 4 plus the 0x10000 color bit; a freshly
  built item starts at 0 and would be invisible and unfocusable);
- an empty `onFocus` event, because `Menu_SetNextCursorItem(..., usedKeyboard=1)` only accepts items
  with an `onFocus`/`leaveFocus` event. Without it Down/Up skipped the row (mouse focus worked);
- `visibleExp` copied from the `monkeytoy` row, so the new row follows the same show/hide conditions
  and does not overlap the front-end copy.

`Item_ValidateTypeData` allocates the `textDef` / `focusItemDef` / `editFieldDef_s` block with the
same sizes the menu parser uses. `Item_Init`, `Item_PostParse` and `Item_InitControls` are the stock
item setup calls. The item array is reallocated (`UI_Alloc` + copy) and the row inserted after the
`monkeytoy` item. `bo1_playername_menu 0` removes the behavior without a rebuild;
`bo1_playername_dump 1|2` logs the row / all rows of `options_game`.

## The dvar / userinfo path

`name` is registered in `src/client_mp/cl_main_mp.cpp:4364` as
`_Dvar_RegisterString("name", "Unknown Soldier", 3u, "Player name")`; the flags are
`ARCHIVE | USERINFO`. The port's no-Steam start-up replaces the refused default with `Player`
(`src/live/live_win.cpp:1165-1176`).

The edit handler (`Item_TextField_HandleKey`) writes the raw text to the dvar on every key. When the
edit ends (Return, Esc, a mouse click, pad Start) `Menu_HandleKey` calls `CL_BO1ApplyPlayerName`,
which sanitizes and writes the dvar. `Dvar_SetVariant` sets `dvar_modifiedFlags |= name->flags`, and
`CL_CheckUserinfo` (`src/client_mp/cl_main_mp.cpp:3406`) builds `Dvar_InfoString(0, 2)` and sends a
reliable `userinfo "..."` to the server; `SV_UpdateUserinfo_f` / `SV_UserinfoChanged` /
`ClientUserinfoChanged` update `cl->name` and `level_bgs.clientinfo[].name`. That is the same path
the console `name` command uses.

One port fix was needed: `CL_CheckUserinfo` deliberately does nothing while `cl_paused` (the Esc
menu pauses the SP game), and `Com_Frame` cleared the userinfo bit unconditionally at the end of
every frame, so a name changed in the pause menu was never sent. `src/qcommon/common.cpp:3711` now
keeps bit 2 pending while `cl_paused` is set; the first unpaused frame sends it and clears the bit.
This is why the Tab board shows the old name until the menu is backed out of, and the new name after.

## Sanitize rules

`CL_BO1SanitizePlayerName` (`src/client_mp/cl_main_mp.cpp`) mirrors the server's own
`SV_SanitizeName(name, clean, 32)` (`src/client_mp/sv_client_mp.cpp:2375`):

- alphanumerics and spaces only; the first kept character must be alphanumeric; at most 31
  characters;
- at least 4 alphanumeric characters, otherwise the server replaces the name with
  `sv_noname <idx>` / `Unknown Soldier <idx>` and sends `EXE_CANNOTUSENAME`. The client uses the
  port's safe default `Player` instead (never blank);
- trailing spaces are trimmed; runs of spaces are kept as typed;
- colour codes are removed before the rule runs: `^` plus the next character is dropped, and `^^`
  (the retail escape) becomes nothing. The edit field itself also rejects a literal `^`
  (`Item_TextField_HandleKey` returns early for key 94), so a player cannot type a colour code into
  the name anyway; the strip covers the console / other sources.

Measured headless (`bo1_playername_test`):

| input | result |
|---|---|
| `abc` (3 alnum) | `Player` |
| `VeryLongName123456789012345678901234567890` | `VeryLongName1234567890123456789` (31) |
| `A!B@C#D` | `ABCD` |
| empty field | `Player` |
| `Spaced Out Name` | `Spaced Out Name` |
| `~1Red~7Dawn` (`~` typed as `^`) | `1Red7Dawn` — the field rejected the carets, see above |

## Headless first

A headless listen host on `zombie_cod5_prototype` (800x600, `fs_mods "kbcoop task8shots task10lobby"`)
proved the data and the binding before any window:

- the row above, no `Menus_Open`/focus assert and no `Unknown cmd`;
- `bo1_playername_focus: anchor 'options_game_23' next 'bo1_player_name' itemVisible 1 windowVisible 1
  cursor 0.0 0.0 static 0x0 dyn 0x10006` — the menu's own next-cursor path reaches the row;
- `bo1_playername_test TestPilot` → `bo1_playername_test: focus 1 typed 'TestPilot' -> dvar
  'TestPilot' editing 0`; the sanitize table above; `bo1_playername: 'abc' -> 'Player' (name dvar set,
  userinfo resent)`;
- pad: `bo1_playername_pad PadTester` → `focus 1 editing 1 typed 'PadTester' -> dvar 'PadTester'`
  (the pad's Start button is `K_BUTTON_START` 0x0E, which `Menu_HandleKey` treats like Enter);
- console: `set name ConsoleName` still works — the server list logged
  `bo1_waitnames: 1 names ... 'ConsoleName'` and `task8_headshots ... ConsoleName`; a later menu edit
  to `FromMenu` also worked.

## Headed (800x600, real SendInput keys, PrintWindow)

`%TEMP%\opencode\t31-headed.ps1` starts a real listen host and sends real keys:
Esc → Down → Enter (Settings) → Down x4 → Enter (GAME) → Down x8 (the Player Name row) → Enter,
End, 7x Backspace, type `task31 name`, Enter, Esc x3, Tab. No real user input is needed.

- `docs/shots/task31-game-menu.jpg` — the Game tab: `ENABLE CONSOLE YES` and
  `Player Name: Player1` directly below it.
- `docs/shots/task31-edited.jpg` — the field focused and being edited (`task31 name` with the cursor).
- `docs/shots/task31-tab.jpg` — after backing out, the Tab board row 1 is `task31 name`; the game also
  printed `Player1 renamed to task31 name`.
- `docs/shots/task31-persisted.jpg` — the same run folder started again **without** `+set name`: the
  Game tab shows `task31 name` from `players\config.cfg` (`seta name "task31 name"`, line 321), and
  the Tab board shows it too.
- `docs/shots/task31-host-tab-client.jpg` — two headed players: the client changed its name to
  `client two`, the host's Tab shows `HostPlayer` and `client two`; the client printed
  `ClientPlayer renamed to client two` (`docs/shots/task31-client-renamed.jpg`).

No `Com_ERROR`, `Unknown cmd`, `Menus_Open`/focus assert or `Application Error` in any of the runs;
the windows exited 0 after `WM_CLOSE`.

## Gamepad

There is no gamepad on the machine, so the pad path was exercised at the UI boundary the pad itself
uses: `CL_GamepadButtonEvent` sends `UI_KeyEvent(..., K_BUTTON_START (0x0E), ...)` for the Start
button, and `Menu_HandleKey` handles key 14 in the same group as Enter. The headless
`bo1_playername_pad` test sent exactly that through `UI_KeyEvent` with the UI catcher on: the edit
began (`editing 1`), the typed characters went in, and Start committed the sanitized name. The row is
also reachable with the pad's DPAD through `Menu_SetNextCursorItem` (the same function the keyboard
Down uses; the onFocus event is what makes it accept the row). A physical pad was not tested.

## Limitations

- The overhead name was not captured: the Tab board and the overhead both read
  `cgameGlob->bgs.clientinfo[client].name` (`cg_scoreboard_mp.cpp:134`, `cg_newDraw_mp.cpp:6063`),
  and the 2p host frame shows the client's character, but this build only draws the overhead text
  when the crosshair is over the player and no such frame was taken.
- The front-end lobby list (`UI_BuildPlayerList`, feeder 7) reads `svs.clients[].name`, the server
  name updated by the same userinfo; the rename was observed on the server (`bo1_waitnames`,
  `task8_headshots`) and on the host's Tab, but the front-end lobby screen itself was not captured.
- The row is text-only, like the stock rows of this menu (no drawn box). It is an edit field with a
  cursor and the focus colour; a style-1 background fill did not render in this menu and was dropped.
  **This limitation no longer applies after Task 32:** the row is now a stock style-3 bar plus a
  separate type 1 label and the type 5 value, so it matches the other Game-tab rows. The focused
  bar/label duplicates were deliberately not added (Option A); the yellow value and cursor are the
  selection cue.
- `maxChars` is 31 because the server's buffer is 32 bytes; names longer than that are truncated at
  the field, and the sanitizer enforces the same limit.
- The test commands (`bo1_playername_test`, `bo1_playername_pad`, `bo1_playername_focus`) are
  evidence tools; normal play never calls them.

## Files

- `src/ui/ui_main.cpp` — `UI_BO1PlayerName_PatchMenus`, the row, the call from `UI_LoadIngameMenus`.
- `src/ui/ui_shared.cpp` — commit on edit end (`Menu_HandleKey`).
- `src/client_mp/cl_main_mp.cpp/.h` — `CL_BO1SanitizePlayerName`, `CL_BO1ApplyPlayerName`.
- `src/qcommon/common.cpp` — keep the userinfo bit while paused.
- `src/win32/win_main.cpp` — the three evidence commands (headless / real-window tests).
