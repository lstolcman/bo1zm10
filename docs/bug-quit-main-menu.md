# Bug — Quit from a zombie game does not return to the main menu (fixed 2026-11-26)

**Reported:** "when i am in game zombie and click quit, it should go to main
menu of game, and it does not - it stuck in some map with a chair in the front".

**Expected:** pause menu -> QUIT -> confirm -> the main menu (CAMPAIGN /
MULTIPLAYER / ZOMBIES / SETTINGS / QUIT on the interrogation-room TV).

**Actual (before):** the game returns to the SP front-end level
(`frontend`, the interrogation room). The boot splash `main_lockout`
("Press Any Key") is shown first; after a key press `main_text` is opened, but
the room is dark / the chair is in front and no menu is visible. The player is
stuck.

## Root cause (two independent parts)

1. **The return path never skipped the boot splash.** The SP front end is a
   level. `main.menu`'s `onOpen` script is
   `openMenuOnDvar "ui_skipMainLockout" 0 "main_lockout"` /
   `openMenuOnDvar "ui_skipMainLockout" 1 "main_text"` (`bo1_menudump`, run
   `t10lobby-new`). `ui_skipMainLockout` is only set to 1 by the main menu's own
   buttons and back to 0 by the splash. A player who joined a game directly
   (`+devmap`, the normal launcher) never touched the menu, so quitting showed
   the boot splash instead of the menu. The port registered the dvar
   (`common.cpp`) but no engine return path set it.
2. **The Task 10 lobby mod removed the front-end camera setup.** The main menu
   is a **3D UI drawn on the TV model** in the interrogation room. The mod's
   `mods/task10lobby/maps/frontend.gsc` replaced `main()` and
   `frontend_player_connect()` with a stripped version that skipped
   `Start3DCinematic("frontend",1,1)`, `SetDvar("dec20_Enabled",1)`,
   `maps\frontend_amb::main()` and `set_default_vision()`. Without that camera,
   `main_text` is off-screen: the dump still says
   `bo1_menu: UI_SetActiveMenu(1) = 1, top 'main_text'`, but the screen shows the
   dark room / the chair (JPG below). This is the user's exact state: the
   distribution's `fs_mods` includes `task10lobby`.

## Fix

- `src/qcommon/common.cpp`: new `Com_SPFrontEndSkipSplash()` sets
  `ui_skipMainLockout 1` on a return from a level — in `Com_Shutdown`, in the
  `Com_Error` cleanup path (`Com_Frame`) and in `Com_CheckFrontEndAfterError`.
  Boot (`Com_StartHunkUsers` with no level behind it) is left to
  `bo1_skip_press_any_key` (Task 43): the default 1 sets `ui_skipMainLockout 1`
  in `Com_Init` so the first launch opens `main_text` directly, and
  `set bo1_skip_press_any_key "0"` restores the retail "Press Any Key" splash.
  The level-end path above is unchanged and still forces the menu when the
  splash is kept.
- `src/client_mp/cl_main_mp.cpp`: new `CL_BO1FrontEndMenuWatch()` (called from
  `CL_Frame`). If the SP front end is active (`Com_IsSPFrontEndRunning`), the
  local client is `CA_ACTIVE` and no menu has been open for 2500 ms, it opens
  `main` from the engine. This covers the front-end script dying on a builtin
  or missing the first-player wait; a menu the script opened normally keeps
  `UI_GetTopActiveMenuName()` set and the watch does nothing.
- `mods/task10lobby/maps/frontend.gsc` and `task10lobby.iwd`: the stock retail
  `frontend.gsc` (dumped read-only from `zone/Common/frontend.ff` with
  OpenAssetTools Unlinker) with one addition, `level thread task10_lobby_watch()`
  (the `task10_players` names and the `task10_lobby_open` list request). The
  stock camera / `frontend_amb` / vision setup is back, so the TV menu is in
  view. The engine-side `bo1_lobbylist`/`bo1_lobbystart` lobby is unchanged.

## Validation (headless client, 800x600, Nacht der Untoten, `+devmap`, `disconnect` at 25 s after CA_ACTIVE)

| run | build / mods | result |
|---|---|---|
| `quitpost-1` | old `fb283f8-dirty`, no mods | "Press Any Key" splash after quit (`bo1_52000.jpg`) — no main menu |
| `beforefix-1` | old, `t10oldfront` (old Task 10 script) | after a key press `main_text` is open but the screen is the dark room, no menu — the reported bug |
| `fixtest-1` | fix build, no mods | quit -> main menu directly (`top 'main_text'`), JPG `bug-quit-main-menu-after-nomod.jpg` |
| `fixtestmod2` | fix build, `task10lobby` (new script) | quit -> main menu directly, `task10_players Player 1`, JPG `bug-quit-main-menu-after.jpg` |
| `lobbytest-1` | fix build, `task10lobby`, boot | splash -> key -> `main_text`; `bo1_lobbylist: feeder 7, maxRows 10, connected players 1`; `menu_players` on top and the LOBBY list renders |
| `finalcheck-1` | **shipped** `build\Release\BO1Zombies.exe` (`7630ce8`), `task10lobby` | quit -> main menu (`top 'main_text'`), banner `BO1 7630ce8 ... Release Win32`, exit 0 — the JPG `bug-quit-main-menu-after.jpg` is this frame |

All runs exited 0, no `Com_ERROR` (only the intentional
`PLATFORM_DISCONNECTED_FROM_SERVER` disconnect), no `BO1_HEADLESS ASSERT`,
no `0xC0000005`, no WerFault; the game install was unchanged. Logs:
`%TEMP%\opencode\{quitpost-1,beforefix-1,fixtest-1,fixtest-mod-2,lobbytest-1,finalcheck-1}.log`.

**Build:** `build\Release\BO1Zombies.exe` **11,563,008 B**, banner
`BO1 7630ce8 2026-11-26T21:06:04Z Release Win32` (the fix commit). The first
runs used `BO1Zombies_fix.exe` (same size, same source); `finalcheck-1` reran
the canonical `BO1Zombies.exe` after the relink.

## Evidence JPGs (800x600)

- `docs/shots/bug-quit-main-menu-before.jpg` — old build + old Task 10 script,
  after QUIT and a key press: dark room, no menu (the bug).
- `docs/shots/bug-quit-main-menu-after.jpg` — fixed build + new
  `task10lobby`: QUIT lands on the main menu.
- `docs/shots/bug-quit-main-menu-after-nomod.jpg` — fixed build without mods:
  same result.

## Limitations

- The main menu is still the retail 3D TV UI; the fallback only covers a
  missing menu, not a broken 3D render.
- The `bo1_pureclient` limitation that was listed here is fixed on 2026-12-03
  (issue #4). A pure client now loads the SP front end on disconnect; see
  `docs/bug-pureclient-disconnect-menu.md`.
- The Task 21 package (`2026-11-26-16-43-48-0b329ed`) predates this fix and
  the new `task10lobby.iwd`; a repackage is needed to ship it.
