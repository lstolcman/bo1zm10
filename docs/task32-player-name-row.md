# Task 32 — Options > Game: player name row visual parity (Option A)

**Status: DONE (2026-11-27).** The Task 31 `Player Name:` edit row now looks like the stock
Game-tab rows. The label reads `PLAYER NAME` in capitals with no colon, white on the same darker
bar, and the value starts in the same column as the `YES` of `ENABLE CONSOLE`. Editing still shows
the yellow value and the `_` cursor. The data path from Task 31 (`name` dvar,
`CL_BO1ApplyPlayerName`, sanitize, userinfo, persistence) is unchanged.

## Why only the look changed

`options_game` is a compiled menu asset in the UI fastfile, so the row is built at runtime on the
loaded `menuDef` (`UI_BO1PlayerName_PatchMenus`, `src/ui/ui_main.cpp`, called at the end of
`UI_LoadIngameMenus`). Task 31 built one type 5 edit field with the text `Player Name:` and no
background. Task 32 builds the same stock row shape as the other Game-tab rows: three items.

## The stock row as the template

The in-game `ENABLE CONSOLE` row is the `monkeytoy` dvar item at `y=-96`. The front-end copy of
that row sits one row lower at `y=-77` and is hidden in a level (its `visibleExp` requires
`isingame 0`), so its items are safe visual templates. That copy has, per the `bo1_menudump`
data (`%TEMP%\opencode\t31-items.txt`) and the new `bo1_playername_dump` fields:

| item | type | rect | textDef |
|---|---|---|---|
| bar | 0, style 3, bg `white` | `-75.4664 -77 170 17` | foreColor `0 0 0 0.3` (style 3 tints the bar) |
| label | 1 | `-75.4664 -77 170 17` | `textalignx -10`, `textaligny 0`, `textAlignMode 10`, scale 0.315, foreColor white |
| value | 10 | `-75.4664 -77 290 17` | `textalignx 190`, `textaligny 0`, `textAlignMode 8` (left/vertical only), scale 0.315 |

At 800x600 a 640x480 virtual unit is 1.25 px and x=0 is 400 px.

| geometry | virtual (from item x) | pixels (800x600) |
|---|---|---|
| bar left | `-75.4664` | 305.7 (ink 306) |
| bar right | `+170` = `94.5336` | 518.2 (ink 517) |
| label right | `textalignx -10 + rect.w 170` = `84.5336` | 505.7 (ink 504/505) |
| value left (column) | `+190` = `114.5336` | 543.2 (ink 543/544) |

## What the patch builds

`UI_BO1PlayerName_PatchMenus` inserts three items directly after the `monkeytoy` item (at `-96`),
all at `consoleRow->rect.y + 19` (`-77`) and all with `consoleRow->visibleExp`:

1. `bo1_player_name_bar` — type 0, style 3, the stock `white` material, 170x17, foreColor and
   backColor copied from the stock bar, `dynamicFlags[0] = 0x10004`. It also carries the stock
   items' `decoration` static flag (`0x100000`), so `Item_SetFocus` rejects it: it can never take
   focus from the edit field. No events.
2. `bo1_player_name_label` — type 1, literal `PLAYER NAME`, font/scale/style/`textalignx`/vertical
   mode copied from the stock label, foreColor white, `textExpData` cleared, cached `textRect`
   zeroed so it re-measures. `dvar` is the stock label's empty string: with a dvar,
   `Item_SetTextExtents` applies the horizontal mode (2 = right), so the right edge is
   `rect.x + textalignx + rect.w` and does not depend on the new string's width. Also a
   `decoration`, so it is not focusable.
3. `bo1_player_name` (same name, duplicate guard kept) — type 5, `dvar "name"`, rect
   `-75.4664 -77 290 17` (mouse focus over the whole stock value area), `maxChars 31`, empty
   `onFocus` for the Down/Up path, and the existing `CL_BO1ApplyPlayerName` commit.

The item order is bar, label, value, so the paint order is background then label then value. The
old single-field row is gone; `bo1_playername_menu 0` still leaves the menu unpatched (checked
headless: `bo1_playername_focus: no bo1_player_name item`).

### The value column

The stock value is a type 10 item with `textalignx 190` and horizontal mode 0, so its text starts
190 virtual units right of the item x. The edit field has to do the same, but a text field's paint
path is different: `Item_TextField_Paint` draws the inline label first, then the value 8 units
after the label's measured extents. The field therefore uses a one-space inline label and
`textalignx = 190 - 8 - width(" ") = 179`; at paint time the value starts at
`179 + width(" ") + 8 = 190`, independent of the name's own width. (An empty inline label does not
work: `Item_TextField_Paint` then measures the value itself, and `Item_SetTextExtents` subtracts a
text field's dvar width a second time, which makes the position depend on the name. Right-aligning
the empty field has the same problem: the value's right edge, not its left edge, would land on the
column. `Item_SetScreenCoords` also clears any cached `textRect` width every menu update, so the
cached-rect route is not stable.) The space is blank, so nothing is drawn for the inline label; the
visible label is item 2.

## Evidence

### Headless first

`tools\headless.ps1` listen host on `zombie_cod5_prototype`, 800x600, `fs_mods "kbcoop task8shots
task10lobby"`, `+set bo1_playername_dump 1` (log `%TEMP%\opencode\t32-headless6.log`,
`t32-headless7.log`, `t32-headless8.log`):

```
bo1_playername: menu 'options_game' after 'Enable Console' (item 82 dvar 'monkeytoy' y -96):
  inserted 3 items at 83, row y -77 (3 items: bar, label, value)
bo1_playername: 1 'bo1_player_name_bar' type 0 style 3 rect -75.4664 -77 170 17 bg 'white'
  fore 0.000 0.000 0.000 0.300
bo1_playername: 2 'bo1_player_name_label' type 1 rect -75.4664 -77 170 17 text 'PLAYER NAME'
  alignx -10 aligny 0 mode 10 scale 0.315 fore 1.000 1.000 1.000 1.000 right 84.5336
bo1_playername: 3 'bo1_player_name' type 5 dvar 'name' rect -75.4664 -77 290 17 maxChars 31
  alignx 179 mode 8 column 190
bo1_playername: stock template y -77 bar 'white' style 3 rect -75.4664 -77 170 17
  fore 0.000 0.000 0.000 0.300 | label '(null)' alignx -10 mode 10 scale 0.315
  text 'ENABLE CONSOLE' right 84.5336 | value dvar 'monkeytoy' alignx 190 mode 8 scale 0.315
  text '0' left 190
```

The new label's right edge and the new value column match the stock template: `84.5336` and `190`.
The stock label text resolves through `MENU_ENABLE_CONSOLE_CAPS` to `ENABLE CONSOLE`.

- `bo1_playername_focus: anchor 'options_game_23' next 'bo1_player_name' itemVisible 1
  windowVisible 1 cursor 0.0 0.0 static 0x0 dyn 0x10006` — Down/Up still reaches the value; the
  bar and label are skipped.
- `bo1_playername_test TestPilot` → `focus 1 typed 'TestPilot' -> dvar 'TestPilot' editing 0`.
- `bo1_playername_pad PadTester` (pad Start = `K_BUTTON_START` 0x0E through `UI_KeyEvent`, run on
  its own) → `focus 1 editing 1 typed 'PadTester' -> dvar 'PadTester'`.
- `bo1_playername_menu 0` → `bo1_playername_focus: no bo1_player_name item`.
- All three headless runs exited 0; no `Application Error`.

### Headed 800x600

The Task 31 harness `%TEMP%\opencode\t31-headed.ps1` was reused (real SendInput keys,
PrintWindow). Steps: Esc, Down, Enter (Settings), Down x4, Enter (GAME, capture), Down x8, capture
(the row focused), Enter, type `task32 name` (capture), Enter, Esc x3. Run folder
`build\run\t32-h2`, exe 11,601,408 B, SHA-256
`84FC5F58084578A5DD0ECCBEEFD909A87A172EDCDFA4D88537A079AE74D0B591`, banner
`BO1 7c7dd16-dirty 2026-11-27T13:27:31Z Release Win32`.

Pixel ink measured from the captures (same scan rows as the stock row):

| row | label ink | value ink |
|---|---|---|
| stock `ENABLE CONSOLE` | 395..504 | 543..565 (`YES`) |
| new `PLAYER NAME` | 419..505 | 544..586 (`Player1`) |

The label right edge is 505 vs 504 and the value starts 544 vs 543, within one pixel. The bar is the
same item geometry (306..517 ink) and the same colour. The label stays white when the row is
focused; the value turns yellow and the edit cursor `_` appears while editing. Enter commits:
`bo1_playername: 'task32 name' -> 'task32 name' (unchanged)`, the server logs
`Player 'task32 name' ...`, `bo1_waitnames ... 'task32 name'`, `task8_headshots ... task32 name`,
and `players\config.cfg` ends with `seta name "task32 name"` (persistence unchanged). No
`Com_ERROR`, focus assert or `Application Error` in the run; `WM_CLOSE` gave exit code 0.

JPGs:

- `docs/shots/task32-player-name-row.jpg` — the Game tab: `ENABLE CONSOLE YES` and the new
  `PLAYER NAME  Player1` row on the same bar (frame `t32-h2_00-03-game.jpg`).
- `docs/shots/task32-editing.jpg` — the row editing `task32 name` with the yellow value and `_`
  (frame `t32-h2_03-06-typed.jpg`).
- `docs/shots/task32-focused.jpg` — the row focused before editing (frame
  `t32-h2_01-04-focused.jpg`).
- Copies: `%TEMP%\opencode\t32-player-name-row.jpg`, `t32-editing.jpg`.

## Limitations / scope

- No focused bar/label duplicates: the user chose Option A, so the yellow value and cursor remain
  the selection/editing cue.
- A long name's painted overflow past the value column is unchanged (`maxPaintChars 31`); the
  value starts at the column and grows right.
- The `bo1_playername_test` and `bo1_playername_pad` commands were run in separate headless
  sessions, as in Task 31; running the pad test after the text test in one session still typed
  nothing (the text test's committed edit leaves that session's key/UI state); this is evidence-
  tool behaviour, not a game path, and both commands pass on their own.
- The overhead/lobby captures and physical gamepad limits from `docs/task31-player-name.md` are
  unchanged; this task touched only the row's look.
