# Task 40 - headed private match renamed to "CREATE MATCH"

Status: **DONE** (2026-11-28). Build `BO1 bb8052d-dirty 2026-11-28T03:23:50Z Release Win32`,
`build\Release\BO1Zombies.exe` 11,610,112 B, SHA-256
`0EC4A384FAE9430391348C00A31EE264E26824C1741A144A0B92E613C3C7C9E3`.
Base: `main` = `bb8052d` (Task 37), branch `main`, not pushed.

## 1. What was asked and what "rename" means

The owner asked to rename the private-match entry on Zombies -> Online to
"CREATE MATCH". The spec's open point (section 4) was whether that means a
match-name edit field. It does not: the stock `menu_xboxlive_privatelobby`
asset of this build has no name field (55 items in
`%TEMP%\opencode\t10-menudump.log:38206+`), and the lobby is a separate menu
with its own title. The decision recorded in the spec before any code change
(`task40-create-match-rename.md` section 4.1) was therefore: **rename the
visible button label on the Online menu only**. No name field is added, and the
lobby menu keeps its stock name, title and contents.

Result on screen (`docs/shots/task40-online-create-match.jpg`):

```
ONLINE
  FIND MATCH
  CREATE MATCH        <- was PRIVATE MATCH
  LEADERBOARDS
  ZOMBIES SOUNDTRACK
```

## 2. Conditions

- Windows 10 19044, x86 Release, MSVC 19.44, headed 800x600 windowed.
- Owner's launch line, exactly as given in spec section 2, plus the windowed/log
  flags every headed task uses:

  ```
  .\BO1Zombies.exe +set fs_b "C:\dev\projects\github\bo1zm10\build\run\create-match"
    +set fs_h "C:\dev\projects\github\bo1zm10\build\run\create-match"
    +set fs_cdpath "C:\dev\projects\github\pluto_t5_full_game"
    +set fs_mods "kbcoop task8shots task10lobby"
    +set logfile 2 +set r_fullscreen 0 +set r_customMode 800x600
  ```

- No `+devmap`: the run starts at the splash, so the menu is the real front end
  (`bo1_zombies` default 1).
- Run folder `build\run\create-match\` holds only `BO1Zombies.exe`, the engine
  DLLs and `mods\{kbcoop,task8shots,task10lobby}`. Nothing under
  `pluto_t5_full_game` or `build\Release` was written to.
- Input: real `SendInput` keyboard events with `AttachThreadInput` focus (the
  pattern from `%TEMP%\opencode\bo1-private-input.ps1`), re-focusing and
  checking `GetForegroundWindow() == the game HWND` before every key. The
  sequence, driven six times across the runs below:
  `Enter` (dismiss splash), `Down, Down, Enter` (Zombies), `Enter` (Online),
  `Down, Enter` (the private-match row).

## 3. The asset, and why a key override is enough

`menu_xboxlive` (52 items) is a stock fastfile menu, so it cannot be unlinked or
rebuilt here (Task 31 finding). A menu-open dump of the menu showed the rows
are built from three item types per row: a type 0 `white` highlight bar, a
type 3 button carrying the `onFocus`/`action` scripts, and a type 1 label. The
button that opens the private lobby runs

```
execNow "xblive_privatematch 1" ... ; close self ; open menu_xboxlive_privatelobby ;
```

and its label key is **`@MPUI_CUSTOM_MATCH_CAPS`**, which localizes to
"PRIVATE MATCH" in this build. The two `loc_language` variants of the row
(items 24/25 and 36/37) both carry it. `@MENU_PRIVATE_MATCH` - the key named in
the spec - exists in this build's localize table but is not the key this row
uses (the spec's section 4 note was a guess from the redundant-asset list).

Important detail found the hard way: the label key lives in a **text
expression** (`exp text`), so `textDef->text` is null on these items and the
engine evaluates `textDef->textExpData->textExp` at paint time
(`Item_Text_Paint`, `src/ui/ui_shared.cpp:9090-9100`). Setting `textDef->text`
is still the right override: it wins over the expression, and `@` keeps the
normal localization step.

`typeData` is a **union keyed by `dataType`**, not by `type`: the type 3 button
stores a `focusItemDef_s` inside its `textDef`, and the menu also has type
0/2/18 rows whose `typeData` is not a textDef at all. The engine's own
`Item_IsTextDefType(item)` (`src/ui/ui_utils.cpp:369`) is the safe test; the
first attempt tested `item->type != 1` and a diagnostic dump that skipped that
guard crashed on a type 18 row (see section 6).

## 4. Fix

`src/ui/ui_shared.cpp`, next to the other per-open menu patches:

- `BO1_CreateMatchItemText()` returns the item's text: `textDef->text` if set,
  else the evaluated text expression, but only for `Item_IsTextDefType` items.
- `BO1_CreateMatchRename()` runs when a menu opens, and only for
  `menu_xboxlive`. For every item whose text is `@MPUI_CUSTOM_MATCH_CAPS` it
  sets `item->typeData.textDef->text = "@MPUI_CREATE_MATCH_CAPS"` and logs one
  line. If nothing matched it prints a warning and lists the menu's text keys
  (a bounded, type-safe dump), so a future asset change is diagnosable from a
  log.
- It is called from `Menus_Open()`, next to
  `BO1_OfflinePrivateLobby_RepointList()` (Task 38/39), which is the single
  choke point every open path goes through.

Why this shape:

- The new pointer is a string literal in the exe, so a `menuDef` mark or
  `DB_DynamicCloneMenu` on a fastfile unload cannot follow a freed heap string.
  The menuDef itself is not copied or rebuilt (unlike the Task 34 row, which
  added items) and the stock order, scripts and rects are untouched.
- A fastfile rebuild was rejected: `menu_xboxlive` is stock game data, and
  editing the install is out of scope.
- Matching by key rather than by item index keeps the patch working if the
  asset is re-ordered; the two `loc_language` variants are both handled.
- The lobby (`menu_xboxlive_privatelobby`), its "PRIVATE MATCH" title and the
  row's hint text (`@MPUI_CUSTOM_MATCH_DESC`, "Party Privacy / Search
  Preferences" ticker line) are deliberately unchanged: the owner asked for the
  button label.

## 5. Validation

All runs headed 800x600, same launch line, same key sequence.

| # | Build | Result |
|---|---|---|
| 1 | `0AA6F152` (Task 37, stock) | Online menu shows `PRIVATE MATCH`; lobby opens; exit 0 |
| 2 | first patch, matched `@MENU_PRIVATE_MATCH` | no change on screen; log `has no ... label; not patched` |
| 3 | same, with an item dump | dump crashed (section 6) |
| 4 | key `MPUI_CUSTOM_MATCH_CAPS`, type 1 only | still `PRIVATE MATCH` (the drawn label is the type 3 button) |
| 5 | key + `Item_IsTextDefType` (final) | `CREATE MATCH`, lobby still opens, exit 0 |
| 6 | final build, second confirmation run | same as 5 |

Final run log (`console_mp.log`, 976,642 B):

```
20643:             dvar set onlinegame 1
20658: bo1_offline_online: ZOMBIES -> ONLINE opened without Steam (stock menu_xboxlive)
20661: bo1_create_match: menu_xboxlive item 24 '-' PRIVATE MATCH -> CREATE MATCH
20662: bo1_create_match: menu_xboxlive item 25 '-' PRIVATE MATCH -> CREATE MATCH
20663: bo1_create_match: menu_xboxlive item 36 '-' PRIVATE MATCH -> CREATE MATCH
20664: bo1_create_match: menu_xboxlive item 37 '-' PRIVATE MATCH -> CREATE MATCH
20685:             dvar set xblive_privatematch 1
20688: Menus_Open: offline private lobby lists feeder 7 (connected clients)
```

- No `Com_ERROR`, no assertion, no crash report in the final three runs.
- `open menu_xboxlive_privatelobby` is **not** printed by this build (the
  `open` script command has no log line). The lobby evidence is
  `Menus_Open: offline private lobby lists feeder 7` plus the screenshot.
- The row still opens the private-match lobby: `task40-private-lobby.jpg`
  shows the stock lobby title `PRIVATE MATCH`, `START MATCH`, `CHANGE MAP`,
  `Lobby Chat` and `Kino der Toten`.
- Window closed with `WM_CLOSE`, exit code **0**. The known
  `cscr_stringlist.cpp(142)` teardown assert did not fire in these runs (it is
  pre-existing, not fixed here).
- Build: no warning on the added lines (4300-4600 of `ui_shared.cpp`); the
  build log has 1508 C warnings + 101 `LNK4099` lines from the 11 units rebuilt
  because `bo1_build_info.h` changed (same pre-existing classes as before:
  C4244, C4101, C4359, C4369, C4005, LNK4099). Task 41 owns the warning-free
  build.

## 6. One self-inflicted crash, classified

`crashdumps\20261128-041641-bb8052d-dirty-client` (0xC0000005, `frontend`,
listen-server client, `ucrtbase.dll+0x4D9B6` inside a `Com_Printf`) came from
run 3's diagnostic dump reading `item->typeData.textDef->text` on a type 18 row,
where `typeData` is an `ownerDrawDef_s`, so the "text pointer" was garbage. It
was introduced and fixed inside this task: the final code guards with
`Item_IsTextDefType` before touching `textData`, and no report appeared in the
three runs after that. It is **not** one of the known ledger signatures
(`cscr_stringlist.cpp(142)`, `com_constantconfigstrings.cpp(99)`,
`r_image.cpp(225)`).

Crash folder checks (coordinator watcher is off): newest folder before the first
launch `20261128-035332-fd14841-dirty-client`; one listing while the lobby was
up; one ~15 s after each exit. Retention keeps 20 reports, so this run's report
replaced the oldest one.

## 7. Files / evidence

- `src/ui/ui_shared.cpp` - `BO1_CreateMatchItemText`,
  `BO1_CreateMatchRename`, call in `Menus_Open`.
- `dev/tasks/task40-create-match-rename/task40-create-match-rename.md` -
  decision (4.1) and result.
- `docs/task40-create-match-rename.md` - this write-up.
- `dev/tasks/README.md` - Task 40 moved to section B.
- `docs/shots/task40-online-before.jpg` (stock `PRIVATE MATCH`),
  `task40-online-create-match.jpg` (`CREATE MATCH`),
  `task40-private-lobby.jpg` (lobby it opens), `task40-main-menu.jpg`.
- `%TEMP%\opencode\t40-console_mp-final.log` and
  `%TEMP%\opencode\t40\final-console_mp.log` - the validated log (the run
  folder's own copy was later overwritten by the before-run).
- `%TEMP%\opencode\t40\` - all stage PNGs (`post-*`, `stock-*`), the build logs
  `t40-build-1..5.log`, the driver `t40-run.ps1`, and the extracted crash report
  `t40-crash-041641\`.
- `%TEMP%\opencode\t40-*.png` - the six review copies of the shots.

## 8. Not covered / limitations

- Only the host/menu side: no joiner, no dedicated server, no match start.
- The lobby's own title stays `PRIVATE MATCH` by design (the request was the
  button label). If the owner also wants the lobby header changed, that is a
  separate one-line key override on `menu_xboxlive_privatelobby` and should be
  asked first.
- The row's hint/description text (`@MPUI_CUSTOM_MATCH_DESC`) is unchanged, so
  the ticker still reads `Party Privacy / Search Preferences`.
- The controller path was not exercised; the row's key handler is unaffected by
  a label change.
- The run-folder exe has no firewall rule, so Windows shows the "Windows
  Defender Firewall has blocked some features" prompt on each launch from that
  path. The driver cancels it (no rule is added, no setting changed); a
  screenshot taken before that cancel shows the prompt instead of the menu.
