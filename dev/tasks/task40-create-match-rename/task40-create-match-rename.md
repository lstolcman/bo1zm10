# Task 40 - headed private-match rename ("PRIVATE MATCH" -> "CREATE MATCH")

Status: **DONE** 2026-11-28 (plan recorded 2026-11-28; implementation started 2026-11-28).

## 1. Goal

Launch the game headed with the owner's command line, walk the main menu to
Zombies -> Online -> Private Match, and rename the private-match entry to
"CREATE MATCH". Verify the result on screen and in the log.

This is the menu-created private-match host path that Task 38/39 could not drive
unattended ("the menu private match cannot be driven without a human",
`docs/task39-client-actor-anims-after-join.md:120-124`). Real SendInput key
events replace the human.

## 2. Launch command (owner's line)

```
.\BO1Zombies.exe +set fs_b "<run folder>" +set fs_h "<run folder>" +set fs_cdpath "C:\dev\projects\github\pluto_t5_full_game" +set fs_mods "kbcoop task8shots task10lobby"
```

`fs_b`/`fs_h` are the implementing agent's choice (the owner wrote "fs_b and
fs_b of your choice", read as `fs_b` and `fs_h`). `fs_cdpath` and `fs_mods` stay
exactly as given. No `+devmap`: the run starts at the splash / "Press Any Key".

## 3. Plan

1. **Isolated run folder.** Use
   `C:\dev\projects\github\bo1zm10\build\run\create-match\`. Copy
   `build\Release\BO1Zombies.exe`, the engine DLLs and `mods\` (`kbcoop`,
   `task8shots`, `task10lobby`) into it. Nothing under
   `pluto_t5_full_game` or `build\Release` is changed or deleted.
2. **Launch headed** with the command in section 2, default 800x600 windowed.
   Wait for the `CoDBlackOps` window and the front end (first load ~24 s).
3. **Drive the UI unattended.** Reuse the SendInput + `AttachThreadInput`
   pattern from `%TEMP%\opencode\bo1-private-input.ps1`: find the visible
   `CoDBlackOps` window, focus it (`ShowWindow`/`BringWindowToTop`/
   `SetForegroundWindow`/`SetActiveWindow`/`SetFocus` with a thread attach),
   then send real VK events with ~110 ms hold and ~900 ms settle per key.
   Key sequence (already verified in that helper):
   - `Enter` - dismiss "Press Any Key"
   - `Down, Down, Enter` - Zombies
   - `Enter` - Online
   - `Down, Enter` - Private Match
4. **Rename step.** See section 4 - the exact target needs one confirmation.
5. **Evidence.** See section 5.

## 4. Rename step - open point

The stock `menu_xboxlive_privatelobby` has **no rename-name field**: the menu
dump (`%TEMP%\opencode\t10-menudump.log:38206+`, 55 items) contains Start Match,
Settings, lobby chat, the party list and the friends/invite rows, but no edit
field for a match name.

Reading taken for this plan: **rename the visible button label** on Zombies ->
Online from `PRIVATE MATCH` to `CREATE MATCH`. Both localization keys exist in
this build (`MENU_PRIVATE_MATCH`, `MPUI_CREATE_MATCH_CAPS`; the dump marks them
as redundant localize assets). Implementation would be a small UI override
next to the existing menu patches in `src/ui/ui_shared.cpp`, then a Release
rebuild, then a fresh run of steps 1-3 to screenshot the Online menu showing
`CREATE MATCH` and to confirm the lobby still opens.

If the owner meant typing a name into a specific field instead, name that
field before implementing; do not guess. Record the decision here before
editing code.

### 4.1 Decision (recorded 2026-11-28, before any code change)

**Target confirmed: the visible button label.** Task 40 renames the `PRIVATE
MATCH` entry on Zombies -> Online to `CREATE MATCH`. The stock
`menu_xboxlive` asset of this build has no match-name edit field (section 4
above, 55 items in `%TEMP%\opencode\t10-menudump.log:38206+`), so "rename" cannot
mean editing a name in the lobby. No name field is added and the lobby menu
(`menu_xboxlive_privatelobby`) keeps its stock name and contents.

Implementation shape: a narrow runtime override of the item's localization key,
like the existing Task 31/34 menu patches - find the `menu_xboxlive` item whose
text is `@MENU_PRIVATE_MATCH` and point it at `@MPUI_CREATE_MATCH_CAPS`. The `@`
prefix is kept so the normal `Item_Text_Paint` localization path still runs
(`ui_shared.cpp:9058-9059`). The pointer is a literal in the exe, so a menu
mark/clone on a fastfile unload cannot follow a freed heap string (unlike the
Task 34 item-array problem); the menuDef itself is not copied or rebuilt.
`MPUI_CREATE_MATCH_CAPS` is the shipped `CAPS` variant of `CREATE MATCH`; the
rendered text is verified by screenshot.

## 5. Validation / evidence

- Screenshots (PNG or JPG, 800x600): splash dismissed, Online menu showing the
  renamed label, and the private-match lobby it opens.
- `console_mp.log`: `onlinegame 1`, `xblive_privatematch 1`,
  `open menu_xboxlive_privatelobby`, no `Com_ERROR`, no assert.
- Build banner / exe size and SHA-256 in the result section.
- Copy the shots to `%TEMP%\opencode\` for quick review and record all paths.
- Close the game with WM_CLOSE and record the exit code (0 expected), or leave
  it running if the owner asks.

## 6. Risks / limitations

- Focus delivery is the main risk: a background listen server throttles the
  front end, so re-focus before every step and verify the foreground HWND.
- A stock menu asset cannot be unlinked (Task 31 finding), so the label change
  must be a runtime UI patch, not a fastfile rebuild.
- This covers the host/menu side only; no joiner or dedicated server is part
  of this task.

---

## Result / detailed summary (fill after implementation)

Status: **DONE** (2026-11-28). Full write-up: `docs/task40-create-match-rename.md`.

**Decision (recorded before code, section 4.1):** rename the visible button
label on Zombies -> Online only. No match-name field is added (the stock
`menu_xboxlive_privatelobby` has none) and the lobby menu/title is unchanged.

**Build.** `BO1 bb8052d-dirty 2026-11-28T03:23:50Z Release Win32`;
`build\Release\BO1Zombies.exe` 11,610,112 B, SHA-256
`0EC4A384FAE9430391348C00A31EE264E26824C1741A144A0B92E613C3C7C9E3`
(before: Task 37 `0AA6F152...B034EB`, 11,609,088 B). No warning on the added
lines; the log's 1508 C warnings + 101 `LNK4099` lines come from the 11 units
rebuilt because `bo1_build_info.h` changed (pre-existing classes, Task 41's
scope).

**What changed.** `src/ui/ui_shared.cpp`: `BO1_CreateMatchItemText()` (returns
`textDef->text` or the evaluated text expression, only for
`Item_IsTextDefType` items) and `BO1_CreateMatchRename()`, called from
`Menus_Open()` next to `BO1_OfflinePrivateLobby_RepointList()`. For the
`menu_xboxlive` items whose key is `@MPUI_CUSTOM_MATCH_CAPS` it sets
`textDef->text = "@MPUI_CREATE_MATCH_CAPS"`.

**Root finding.** The row's label key is `@MPUI_CUSTOM_MATCH_CAPS` (renders
"PRIVATE MATCH"), not `@MENU_PRIVATE_MATCH` as section 4 guessed; it lives in a
text expression, not `textDef->text`; and the drawn label is the type 3 button
item, whose `typeData` union must be tested with `Item_IsTextDefType` (a
`type != 1` test plus an unguarded diagnostic dump crashed on a type 18 row -
report `20261128-041641-bb8052d-dirty-client`, self-inflicted and fixed here,
not a ledger signature).

**Validation.** Run folder `build\run\create-match\` (exe + engine DLLs +
`mods\{kbcoop,task8shots,task10lobby}`), owner's launch line plus `logfile 2`,
`r_fullscreen 0`, `r_customMode 800x600`. Real SendInput with
`AttachThreadInput` focus, re-focused and foreground-checked before every key:
`Enter`; `Down, Down, Enter`; `Enter`; `Down, Enter` (six runs: one stock, two
wrong-key builds, the final build twice).

- Screenshots 800x600 (800x600 client area, 816x639 with the frame):
  `docs/shots/task40-online-before.jpg` (stock `PRIVATE MATCH`),
  `task40-online-create-match.jpg` (`CREATE MATCH`),
  `task40-private-lobby.jpg` (the lobby it opens: `START MATCH`,
  `CHANGE MAP`, `Lobby Chat`, `Kino der Toten`), `task40-main-menu.jpg`.
  Review copies in `%TEMP%\opencode\t40-*.png`; all stage PNGs in
  `%TEMP%\opencode\t40\`.
- Log (`%TEMP%\opencode\t40\final-console_mp.log`, run copy
  `build\run\create-match\main\console_mp.log`): `dvar set onlinegame 1`
  (20643), four `bo1_create_match: menu_xboxlive item 24/25/36/37 ...
  PRIVATE MATCH -> CREATE MATCH` (20661-20664), `dvar set
  xblive_privatematch 1` (20685), `Menus_Open: offline private lobby lists
  feeder 7` (20688); no `Com_ERROR`, no assert. `open
  menu_xboxlive_privatelobby` is not printed by this build - the lobby
  evidence is the `Menus_Open` line plus the screenshot.
- `WM_CLOSE` -> exit code **0**; the known `cscr_stringlist.cpp(142)` teardown
  assert did not fire (unchanged, not fixed).
- Crash folders: newest before the runs
  `20261128-035332-fd14841-dirty-client`; no new report in the final three
  runs. The one new report is the self-inflicted diagnostic crash above.

**Not covered.** Host/menu side only (no joiner, dedicated server or match
start); lobby title and the row's hint text stay stock; controller path not
exercised; the run-folder exe triggers the Windows Firewall prompt on each
launch and the driver cancels it (no rule added).
