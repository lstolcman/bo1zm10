# Task 44 - restore mouse/keyboard input in Settings > Game (both menus)

Status: **DONE** (2026-11-28). Spec: `dev/tasks/task44-settings-game-input/task44-settings-game-input.md`.
Build `BO1 76b4ff1-dirty 2026-11-28T06:36:35Z Release Win32`, `build\Release\BO1Zombies.exe`
11,611,136 B, SHA-256 `37399EFC9DA39C2A17DC593B42D5BA23A5751571E44744A8DCC5E5069FEE185F`
(`main` + this fix, not pushed - owner-away policy). One code file changed:
`src/ui/ui_main.cpp` (`UI_BO1PlayerName_PatchMenu`).

## What was wrong

After **Settings > Game** the Game tab drew its rows but nothing in it responded: a hovered
option never turned white, Up/Down did not move the selection and Enter did nothing. Only ESC
worked (it closes menus before `Menu_HandleKey`). It happened in the in-game pause menu
(Esc > Settings > Game) and in the front-end settings (SETTINGS on the interrogation-room TV,
then GAME), i.e. both copies of `options_game`.

The 3D/TV navigation itself was fine: `SETTINGS` on the TV opened `options_new_pc`, and the GAME
tab in it opened the Game page. Everything inside the page was dead.

## Root cause

Task 34's player-name patch builds a UI-hunk **copy** of the `options_game` menuDef
(`src/ui/ui_main.cpp:4143-4151`) and swaps it into `dc->Menus` (`:4382-4391`). The `memcpy`
copied the menuDef, but every stock `itemDef_s` in it kept `item->parent` pointing at the
**stock, never opened** menuDef. The three extra rows were the only items whose `parent` was the
copy.

`Item_SetFocus` (`src/ui/ui_shared.cpp:4011-4027`) is the single place all focus goes through:

```cpp
parent = item->parent;                                   // stock menuDef for every stock row
if (!isFilterWindow && !Window_HasFocus(parent)) {        // true: the stock menu was never opened
    focusedMenu = Menu_GetFocused(dc);                    // the copy (it has the focus flag)
    if (focusedMenu
        && Rect_ContainsPoint(focusedMenu->window.rect, x, y)
        && Rect_ContainsPoint(&parent->window.rect, x, y))
        return 0;                                         // <-- every stock row returned 0
}
```

Menus are laid out with a full-screen menu rect (the grey panel is an item), so the stock
menuDef's rect contains every point on the screen. Every stock item of the copy therefore failed
`Item_SetFocus`:

- hover: `Menu_HandleMouseMove` calls `Item_SetFocus(overItem, dc->cursor)` (`ui_shared.cpp:7656`)
  -> 0, so no white highlight and no `onFocus`;
- Up/Down: `Menu_SetNextCursorItem` walks the items and calls
  `Item_SetFocus(items[i], dc->cursor.x, dc->cursor.y)` (`:4725`) -> 0 for every candidate, wraps,
  restores the old cursor -> the selection does not move (`Menu_SetPrevCursorItem` is the same);
- Enter: the only item that could take focus was the new edit field (`Item_SetFocus` skips the
  guard for it because its parent is the copy), so the cursor sat on `bo1_player_name` and Enter
  started editing that field instead of the visible row.

That also explains the `ui_shared.cpp(817) ret == NULL` assert seen at UI shutdown in the
diagnostic runs: `Item_SetFocus` calls `Menu_ClearFocus(item->parent)` (`:4033`) on the stock
menuDef, i.e. it never cleared the previously focused item of the copy, so two items of the copy
could carry the focus flag when `Menu_ClearFocus` walked it again.

## Evidence (no code change before the diagnosis)

Probes on the running build (`ab3c332-dirty`, Task 43) and the archived pre-fix exe
(`build\run\ingame-diag9\BO1Zombies.exe`, SHA-256 `CAAB821135FCBC9C423D6E7269277CC946FD73978824746927E6A62650D81D90`):

| probe | result |
|---|---|
| `bo1_menudump "options_graphics options_game"` | `options_graphics` 181 items, `options_game` 101 items (98 stock + 3). One instance each - no duplicate menuDef. |
| `bo1_menuaction options_new_pc 37` (the GAME tab; its action is `... close self ; open options_game ;`) | stack `0 'options_game' dyn 0x6 animating 0` - the copy is opened, focused and **not** blocked by `Menu_HandleKey`'s `0xE2000`/animating guard. The guard is not the cause. |
| `bo1_uimouse state` right after the Game page opened | `menu 'options_game' item 85 'bo1_player_name'` - the cursor was stranded on the new edit field, the only focusable item. |
| `ui_ignoreMousePos` / `ui_prevTextEntryBox` | `0` / `-1` - the text-entry branch of `Menu_SetNextCursorItem` is not involved. |
| `bo1_uikey 155` then `bo1_uimouse state` | item 85 -> 85 (Down does nothing), wherever the cursor was (also with the cursor in the screen corner). |
| hover, real `SetCursorPos` to the SUBTITLES row | frame shows no white; `bo1_uimouse state` still item 85. |
| `bo1_itemkey options_game 67 154` | `focus 1` - `Item_SetFocus` succeeds when it is called with the item's *menu-local* rect centre, which lies outside the menu rect, so the rect test passes; with the real cursor (inside) it fails. |
| `SETTINGS` on the TV | `main_text` item 10, action `... execnow set next_menu_name options_new_pc ; open blackout_3d_tv ;`; the same `options_new_pc` container and the same item 37 = GAME as in game. |

A/B by exe (same flow, same coordinates, real SendInput keys + real `SetCursorPos`):

| flow | pre-fix exe (`ab3c332`) | fixed build |
|---|---|---|
| in-game | `task44-ingame-broken2-03/04/06/08`: Game page opens, no white row anywhere, hover/Up/Down/Enter do nothing, PLAYER NAME turns orange (the stranded field) | `task44-ingame-fix-03/04/05/06/08`: GAME tab white, hover on SUBTITLES / ENABLE CONSOLE turns the row white with `◀ NO ▶`, Down moves to PLAYER NAME, Enter toggles ENABLE CONSOLE YES -> NO |
| front end | `task44-front-broken2-03/04/06`: same dead page (no white row, PLAYER NAME orange after Down) | `task44-front-fix2-03/04/05/06`: GAME tab white, hover on SUBTITLES white, Down to ENABLE CONSOLE white, Enter toggles YES -> NO |

The `bo1_playername_menu 0` fallback was not needed: the cause was in the copy, not in the row.
With the toggle off the menu is not copied at all and would have "hidden" the bug, but the row
is kept (spec).

## Fix

One block in `UI_BO1PlayerName_PatchMenu` (`src/ui/ui_main.cpp`, after the item array is built):
the copy now **owns its items**. Each item of the new array is cloned into the UI hunk
(`memcpy` of the itemDef) and `owned->parent = menu`; the array then holds the clones, so
`Item_SetFocus`, `Menu_ClearFocus`, the paint paths and `Menu_GetItemIndex` all see the copy as
the parent. The stock menuDef's items are left untouched, like its item array, for the DB
walker.

Not chosen (log showed they were not needed): clearing `0xE2000`/`0x20000`/`0x80000` or
`animInfo->animating` (the stack printed `dyn 0x6 animating 0`), stale-focus cleanup in
`Menus_Open`, `ui_ignoreMousePos` reset. No fastfile rebuild; no change to the name/userinfo
path.

## Validation

Build: `%TEMP%\opencode\t44-build.log` (0 errors; only the pre-existing main-branch warnings).

### Headless (log-only, `tools\headless.ps1 -Client`, `zombie_cod5_prototype`)

| run | decisive log | result |
|---|---|---|
| `build\run\task44-hl-fix1` (open `options_new_pc`, `bo1_menuaction ... 37`) | `bo1_uimouse: state ... menu 'options_game' item 8` (a stock row; pre-fix: item 85), `bo1_uimouse: stack 0 'options_game' dyn 0x6 ... animating 0`, patch line `inserted 3 items at 83` | exit 0, no assert |
| `build\run\task44-hl-nameregress` (`bo1_playername_test T44Check` on the fixed copy) | `bo1_playername_test: focus 1 typed 'T44Check' -> dvar 'T44Check' editing 0` and `bo1_playername: 'T44Check' -> 'T44Check' (unchanged)` | name row/edit/commit path still works, exit 0 |
| `build\run\task44-hl-leftopen` (Game page left open at autoquit) | `exit code 0x0 (quit normally)`; **no** `ui_shared.cpp(817)` assert | the two-focused-items state is gone |

### Headed 800x600 (real window, PrintWindow client capture)

Automated input only (`%TEMP%\opencode\t44-headed.ps1`: SendInput VK keys, real `SetCursorPos`,
`AttachThreadInput` focus). Both flows: hover a page row -> white, Down/Up move the selection,
Enter changes the option, ESC backs out, `WM_CLOSE` exits 0, no `Com_ERROR`, no assert.

| flow | run / log | frames |
|---|---|---|
| in-game `Esc > Settings > Game` | `build\run\task44-headed-ingame\main\console_mp.log` (from `ingame-fix`; screenshot harness `%TEMP%\opencode\t44-fix-ingame.ps1`) | `docs/shots/task44-ingame-fix-*.jpg` |
| front end `SETTINGS > GAME` | `build\run\task44-headed-front\main\console_mp.log` (from `front-fix2`) | `docs/shots/task44-front-fix2-*.jpg` |
| pre-fix A/B, same flows | `build\run\task44-headed-ingame-broken`, `build\run\task44-headed-front-broken` | `docs/shots/task44-ingame-broken2-*.jpg`, `docs/shots/task44-front-broken2-*.jpg` |

Front-end note: the TV main menu is mouse driven in this port (Down does not move it), so the
front-end run reaches the settings with the real menu action `bo1_menuaction main_text 10`
(`SETTINGS`), then uses real hover/keys exactly like the owner does from there on.

Every capture is the client area (exactly 800x600), JPEG quality 88, and the sampled-colour
check in the harness rejects <12 colours or >=97 % near-white+near-black; the counts are in the
run transcripts (`%TEMP%\opencode\task44-*-run.txt`).

### Crash reports

`C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps` was checked before the first run, mid-way
and after the last run. Three reports are new from this session and all come from the **pre-fix**
diagnostic headless runs that were auto-quit with `options_game` left open:

| report | content |
|---|---|
| `20261128-070251-ab3c332-dirty-client` | `BO1_HEADLESS ASSERT ui_shared.cpp(817): ret == NULL` in `UI_Shutdown` (`Menu_ClearFocus`) |
| `20261128-071000-ab3c332-dirty-client` | same |
| `20261128-072705-ab3c332-dirty-client` | same |

They are the two-focused-items symptom described above (the fix removes it:
`task44-hl-leftopen` leaves the page open and exits 0 with no report). No report was created by
any fixed-build run.

## Files

- `src/ui/ui_main.cpp` - the item-ownership loop in `UI_BO1PlayerName_PatchMenu`.
- `docs/shots/task44-{ingame,front}-{broken2,fix2}-*.jpg` - 18 before/after frames.
- `build\run\task44-headed-{ingame,ingame-broken,front,front-broken}\main\console_mp.log`.
- `build\run\task44-hl-{fix1,nameregress,leftopen}\main\console_mp.log`, plus the diagnostic
  runs `task44-hl-{tabs,itemfocus,ignoremouse,newpc,maintext}`.
- Helpers `%TEMP%\opencode\t44-headed.ps1`, `t44-fix-ingame.ps1`, `t44-front-ab.ps1`,
  `t44-ingame-ab.ps1`, `t44-hl-*.ps1`, build log `t44-build.log`.

## Limitations

- The front-end **main menu** is not keyboard-navigable in this port (Down does not move the TV
  menu); that is stock behaviour here and unrelated. The task's front-end evidence therefore
  enters settings with the menu's own action and then uses real hover/keys.
- The GAME tab is hidden for `loc_language 3` (the stock `options_new_pc` tab item carries
  `visible: "ui_multiplayer" ... "loc_language" dvarint 3 != ...`), so keyboard Down cannot reach
  it in this German/Polish-locale install; the mouse hover can and does. Not changed (stock
  asset data, separate from this bug).
- The fix touches only the `options_game` copy. Other menuDef copies, if any are added later,
  must re-parent their items the same way.
