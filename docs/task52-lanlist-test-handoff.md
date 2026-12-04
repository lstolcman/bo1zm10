# Task 52 (test-only) — Find Match: local "Downloading Game Settings" + visible mock server list

Status: **DONE as a headed demo on branch `task52-lanlist-test`; not for main.**
Built: Release Win32, `BO1 fd14841-dirty 2026-11-28`, `build\Release\BO1Zombies.exe`.

## What this is

A gated, headed-only test of the ZOMBIES → ONLINE → FIND MATCH path. It proves the
"Downloading Game Settings" state can complete offline and that something visible follows it:
a list with **3 artificial zombie server entries**.

Nothing here is active unless `bo1_lan_test` is set. `bo1_lan_auto` additionally performs the
menu navigation and click once, unattended.

## Run it

```
powershell -NoProfile -ExecutionPolicy Bypass -File tools/headed.ps1 \
  -Commands "+set bo1_lan_test 1 +set bo1_lan_auto 1" -TimeoutSec 0
```

- `bo1_lan_test` — enables the local settings fetch, the Find Match intercept and the mock rows.
- `bo1_lan_auto` — after ~12 s, closes the splash, opens `menu_xboxlive`, invokes the Find Match
  item once, and waits for the 400 ms download phase.
- Screenshots of the headed window were captured every 3 s to
  `%TEMP%\opencode\lan-shots9\menu_*.jpg`. The post-click screen is committed in
  the repo as `docs/task52-find-match-mock-servers.jpg` (originally
  `menu_007_022120.jpg`) and shows three bright rows: `ZOMBIE TEST 1/2/3`.

## What was implemented

1. `data/main/playlists_mp.info` (new; copied by the `copy_base_data` CMake target).
   The stock `Playlist_ReadFromDisk()` reads this file. It contains `version 1`, a
   `category zombies` (the stock Find Match item runs `SetCategoryFilter zombies`) and
   `playlist 1` with `name english Zombie LAN Test`, `category zombies`, `minparty 1`,
   `maxparty 10`. Note: the playlist block header takes a **numeric** id (`playlistNum =
   atoi(token)`); `playlistCoop <name>` does not create a playlist block.
2. `src/ui/ui_shared.cpp`
   - `BO1_LanTestFetchGameSettings()` calls `LiveStorage_FetchPlaylistsLocal(0)`,
     which parses the local file and sets `LiveStorage_SetHavePlaylists(1)`. This is the
     offline stand-in for the retail DemonWare online WAD fetch.
   - `BO1_LanTest_Frame()` runs from `Sys_AutoQuitFrame()` every frame. After a 400 ms
     delay it closes `popup_gettingdata`, injects the 3 servers, opens the next menu and logs
     each step (`bo1_lantest: ...`).
   - `BO1_LanTestAddServers()` fills `cls.unrankedServers` with 3 `serverInfo_t` rows:
     `ZOMBIE TEST 1/2/3`, maps `zombie_theater`/`zombie_pentagon`/`zombie_cosmodrome`,
     gametype `zom`, clients 1-3 / 10, ping 30/40/50, `dirty = 1`, `gotInfo = 1`,
     `licensetype = 5`. A static guard adds them only once per process.
   - `UI_BO1LanTestFindMatchClick()` intercepts the Find Match item in `menu_xboxlive`
     by detecting the action script `open findgame_category` in its event handler.
3. `src/ui/ui_feeders.cpp` — in test mode, feeder 26/77 count returns 3 and the text feeds
   the mock rows. The stock `findgame_category` listbox uses feeder **77**
   (`UI_FeederItemText_NewPlaylists`), not 26; both are overridden. Column 0 is dim in this
   menu, so the server name is returned in **column 1** and players/ping in columns 2/3.
4. `src/win32/win_main.cpp` — registers `bo1_lan_test` and `bo1_lan_auto`.
5. `src/ui/ui_shared.h` — declares the frame hook and `BO1_LanTest_IsActive()`.

## Findings / why it looks like this

- The popup text is `MENU_DOWNLOADING_GAME_SETTINGS` / `MENU_DOWNLOADING_GAME_SETTINGS_CAPS`
  in `en_code_post_gfx*.ff` / `en_patch*.ff`. It is `popup_gettingdata`, opened by the
  `Playlist_*` getters in `src/ui/ui_playlists.cpp` whenever
  `LiveStorage_DoWeHavePlaylists()` is false. In this build `BO1_LIVE`/`BO1_DW` are off,
  `LiveStorage_FetchOnlineWAD()` returns 0 and `SV_FetchWADDeferred()` is empty, so the popup
  can never resolve on its own.
- **`menu_systemlink` is not loaded in the SP front end** (`Menus_FindByName` returned
  MISSING). There is no stock server-list menu available there, so the 3 real
  `serverInfo_t` entries injected into `cls.unrankedServers` have no listbox to display in.
  The visible rows therefore come from overriding the `findgame_category` listbox feeder,
  not from `UI_FeederItemText_Servers`. This is a test mock, not a working browser.
- Log evidence: `bo1_lantest: game settings loaded (playlists_mp.info)`,
  `... added 3 artificial zombie servers`, `... menu_systemlink MISSING; menu_xboxlive present`,
  `... Find Match -> findgame_category, top 'findgame_category'`.

## Limitations / next work if promoted

- Clicking a mock row does not connect; `UI_FeederSelection_Servers` is not wired to the
  override. No LAN discovery/beacon was added — these are fixed fixtures.
- `findgame_category` is a category/playlist screen; presenting servers there is a visual
  hack. A real product path needs either a loaded server-browser menu in the SP front end
  (fastfile/menu work) or a small custom menu.
- The playlist file has no map entries (the CSV-style `categories` line was rejected by the
  parser in this build); it only exists to satisfy the "game settings" fetch.
- `bo1_lan_auto` is a one-shot demo driver; it is not a general input-automation framework.

## Files changed

- `src/ui/ui_shared.cpp`, `src/ui/ui_shared.h`, `src/ui/ui_feeders.cpp`,
  `src/win32/win_main.cpp`, `data/main/playlists_mp.info`, this document,
  `docs/task52-find-match-mock-servers.jpg`.
