# Task 40 - headed private-match rename ("PRIVATE MATCH" -> "CREATE MATCH")

Status: **TO BE STARTED** (plan recorded 2026-11-28; no code, build or run yet).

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

Status: **TO BE STARTED** (queued 2026-11-28).
