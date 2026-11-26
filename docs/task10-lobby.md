# Task 10 — SP front-end lobby with 10 players

**Status: DONE (2026-11-26).** The SP front end now opens, hosts a LAN lobby on the
`frontend` level, lists **all connected players** (10 in the evidence run) and starts
the zombie map while keeping the clients connected.

**2026-11-26 follow-up (bug fix):** the script part was replaced again. The stripped
`frontend_player_connect` below skipped the front-end camera (`Start3DCinematic`,
`dec20_Enabled`, `frontend_amb`, the vision), and because the main menu is a 3D UI
drawn on the interrogation-room TV, the menu was invisible after quitting a game
(the "stuck in the room with the chair" bug). `task10lobby` now ships the **stock
retail `frontend.gsc`** plus only the `task10_lobby_watch` thread; the engine
commands (`bo1_lobbylist`, `bo1_lobbystart`) and the lobby list are unchanged. See
`docs/bug-quit-main-menu.md`.

**Evidence JPG:** `docs/shots/task10-lobby-10players.jpg` — 800×600, 77,820 bytes.
It shows the `LOBBY` window with `Player 1`, `Player 2`, `Player 3`, `Player 4`,
`Player 5`, `Player 6`, `Player 7`, `Player 10`, `Player 8`, `Player 9` (names are in
connect/slot order, not numeric order). A working copy is also in
`%TEMP%\opencode\task10-lobby-10players.jpg`.

## Why the stock SP front end was black and had no lobby

1. **`wait_for_first_player` is not registered in this port.** The retail
   `maps/frontend.gsc` calls it in `frontend_player_connect`, `set_default_vision` and
   `level_load_fade`. The GSC thread dies on the unknown function before
   `get_players()[0] OpenMainMenu("main")`; the local client reaches `CA_ACTIVE` with
   the UI key catcher off, so `UI_Refresh` never paints a menu and the screen stays
   black (only the world and the build text render).
2. **The stock chair/cinematic path asserts once it runs.** After the menu call, the
   retail `Start3DCinematic` / `frontend_anim` / `frontend_amb` path links the player
   to the interrogation chair; this port asserts at
   `g_utils_mp.cpp(982): ent->flags & FL_SUPPORTS_LINKTO`.
3. **The 16-font retail pool is too small for 10 front-end clients.** Each client
   that loads the `frontend` level loads the UI fonts; the 10-client run hit
   `Exceeded limit of 16 'font' assets` and the affected clients dropped. Raising
   `POOLSIZE_FONT` to 32 fixed the 10-client load.
4. **There is no LAN party backend.** The retail zombies lobby is the Xbox Live /
   System Link party UI (`menu_xboxlive_privatelobby`, `menu_players`). Steam/DW
   party transport is not ported, so the stock lobby list has nothing to show. The
   port has its own listen server, so the lobby is built from the **connected
   clients** instead.

## What was changed

### Mod (new `.iwd`) — the only game-data file users copy

`mods/task10lobby/task10lobby.iwd` (new IWD/zip, 8,721 bytes) contains exactly one
file:

```
maps/frontend.gsc
```

It is a copy of the retail `frontend.gsc` with these changes:

* a local `task10_wait_for_first_player()` replaces the missing
  `wait_for_first_player()` builtin (waits for `get_players().size > 0`);
* `frontend_player_connect` opens `main` **first**, retrying until `openmainmenu`
  returns 1 (the server gate is `client->sess.connected == CON_CONNECTED`);
* ~~the chair / 3D-cinematic / `takeallweapons` / `frontend_anim` part is skipped (it
  asserts in this port) — the 2D menu does not need it;~~ **reverted 2026-11-26:**
  the stock camera/vision/`frontend_amb`/`Start3DCinematic` setup is required for
  the 3D TV main menu to be visible after a level ends; the mod now keeps the
  stock `frontend_player_connect` (see `docs/bug-quit-main-menu.md`);
* `task10_lobby_watch()` writes the current player names to the `task10_players`
  dvar and can open the lobby list on request.

The mod folder also keeps the source at `mods/task10lobby/maps/frontend.gsc` for
development. The `.iwd` is the distributable.

### Engine (patched `BO1Zombies.exe`)

| file | change | why |
|---|---|---|
| `src/database/db_registry.cpp` | `POOLSIZE_FONT` 16 → 32 | 10 clients loading the front-end UI fonts no longer hit `Exceeded limit of 16 'font' assets` |
| `src/win32/win_main.cpp` | new client command `bo1_lobbylist` | repoints the stock `menu_players/players_list` listbox at feeder 7 (`UI_BuildPlayerList`: every connected client, `com_maxclients` slots), lays it out as 10 name rows, hides the Recent Players tab bar, retitles the window `LOBBY`, and opens it over the main menu |
| `src/win32/win_main.cpp` | `bo1_menudump` prints listbox `special` (feeder), `maxRows`, `rowCount`, `columns`, `elementHeight` | identifies the stock listboxes; used to find that `menu_players` is feeder 50 |
| `src/server_mp/sv_ccmds_mp.cpp` | new server command `bo1_lobbystart <map>` | sets the ROM `mapname` dvar internally and calls `SV_MapRestart`, which calls `SV_ReconnectClients`; the 10 clients reload the new map instead of being dropped by `map` |
| `src/game_sp/g_scr_sp_entity.cpp` | `openmainmenu` logs the menu name and `sess.connected` | diagnosis and evidence |
| `src/game_mp/g_scr_main_mp.cpp` | `GScr_GetScriptMenuIndex` logs a missing menu before `Scr_Error` | diagnosis of missing script menus |

`bo1_lobbylist` is a host-side command. It does not modify a fastfile; the stock
`menu_players` menu asset is used as-is. The listbox still refreshes every 3 s from
`UI_BuildPlayerList`, so late joiners appear automatically.

## The flow

1. **Host** starts the patched exe with `bo1_zombies 1`, `sv_maxclients 10`,
   `com_maxclients 10`, `fs_mods task10lobby`. The SP front end loads the `frontend`
   level and opens `main`.
2. **Clients** start with `bo1_pureclient 1` and `+connect <host>:3074`. They load
   the `frontend` level and join the host's listen server.
3. **Host** runs `bo1_lobbylist` (console, F9 bind, or the launcher's scheduled
   `bo1_clientCommands`). The listbox shows every connected client; the evidence run
   had 10. The host's `task10_players` dvar contains the same list.
4. **Host** runs `bo1_lobbystart zombie_cod5_prototype` (or another zombie map). The
   server spawns the map and `SV_ReconnectClients` reconnects all clients. They load
   the zombie map and reach `CA_ACTIVE`; Task 9's 10-player in-game path then applies
   (spawn override/infinite life from `mods/task8shots` if the host also loads it).

## Distribution layout (relative paths only)

Copy the package into the **Black Ops install root** (the folder that already has
`main\` and `zone\`):

```
<Black Ops install>\
  BO1Zombies.exe                 <- build\Release\BO1Zombies.exe (patched)
  BO1Zombies.pdb                 <- optional
  binkw32.dll
  Steam.dll
  steam_api.dll
  steamclient.dll
  tier0_s.dll
  vstdlib_s.dll
  d3dx9_43.dll
  xinput1_3.dll
  msvcp140.dll
  vcruntime140.dll
  localization.txt
  mods\
    task10lobby\
      task10lobby.iwd            <- the new .iwd (maps/frontend.gsc)
  Play Task 10 Lobby (Host).bat
  Join Task 10 Lobby.bat
```

No absolute path is stored in any file. `%~dp0` is the package/install root at run
time. If the package is kept outside the install, put the install path in a
`gamedir.txt` next to the exe and use `+set fs_cdpath "<contents>"`; the host/client
launchers below show the in-install form.

### Host launcher (`Play Task 10 Lobby (Host).bat`)

```bat
@echo off
setlocal
cd /d "%~dp0"
set "GAME=%~dp0"
start "" "%GAME%BO1Zombies.exe" ^
 +set bo1_zombies 1 ^
 +set fs_b "%GAME%" +set fs_h "%GAME%" +set fs_cdpath "%GAME%" ^
 +set fs_mods task10lobby ^
 +set sv_maxclients 10 +set com_maxclients 10 ^
 +set name "Player 1" ^
 +set net_port 3074 +set net_ip 0.0.0.0 ^
 +set logfile 2 +set r_fullscreen 0 +set r_customMode 800x600 ^
 +bind F9 "bo1_lobbylist" ^
 +set bo1_clientCommands "20000:bo1_lobbylist"
```

### Client launcher (`Join Task 10 Lobby.bat`)

```bat
@echo off
setlocal
cd /d "%~dp0"
set "GAME=%~dp0"
set "HOST=%~1"
if "%HOST%"=="" set "HOST=192.168.1.10"
start "" "%GAME%BO1Zombies.exe" ^
 +set bo1_zombies 1 ^
 +set fs_b "%GAME%" +set fs_h "%GAME%" +set fs_cdpath "%GAME%" ^
 +set fs_mods task10lobby ^
 +set name "Player 2" ^
 +set sv_maxclients 10 +set com_maxclients 10 ^
 +set bo1_pureclient 1 +set bo1_assert_nonfatal 1 ^
 +wait 300 +connect %HOST%:3074
```

Every client needs its own copy of the patched exe and the `mods\task10lobby` folder;
the asset `.iwd`/`zone` files stay in that client's own install. The `name` dvar is
per client (`Player 2`, `Player 3`, ...); the host is `Player 1`.

### `fs_*` choices

| dvar | value | reason |
|---|---|---|
| `fs_b` (basepath) | package/install root | the exe, `mods\` and the stock `main\` are under it |
| `fs_h` (homepath) | package/install root | logs/config/saves stay beside the exe, not in a user profile |
| `fs_cdpath` | package/install root | the stock `main\*.iwd`, `zone\*.ff` and `main\video` are read from the install |
| `fs_game` | **unset** | `fs_mods` is enough; `fs_game` would move config/log output to `mods\task10lobby` |
| `fs_mods` | `task10lobby` | adds `mods\task10lobby` **above** the stock fastfiles, so the `.iwd`'s `maps/frontend.gsc` overrides the retail one; the stock files are never edited |

## Log evidence (run `t10-10pb` and `t10-10trans`, 2026-11-26)

Lobby (10 players connected):

```
bo1_lobbylist: feeder 7, maxRows 10, connected players 10
task10_players "Player 1 Player 2 Player 3 Player 4 Player 5 Player 6 Player 7 Player 10 Player 8 Player 9"
```

Start with 10 (the same host, `bo1_lobbystart`):

```
bo1_lobbystart: mapname 'frontend' -> 'zombie_cod5_prototype' (SV_MapRestart keeps the clients)
Server: zombie_cod5_prototype
Going from CS_CONNECTED to CS_CLIENTLOADING for Player 1 ... Player 10   (all 10 reconnected)
bo1_timeline: 50761 ms after init; connection state 10, sv_running 1, pm_type 4, hud 0, level.time 36750
```

All nine `t10-10trans-c2..c10` client logs contain
`LOADING... maps/zombie_cod5_prototype.d3dbsp` and a
`bo1_timeline ... connection state 10` line; no `Com_ERROR`, no assert, every process
exited 0. The host was still `sv_running 1, mapname 'zombie_cod5_prototype'` at its
autoquit.

## Limitations

* The lobby is a **LAN/connected-client list**, not the retail Steam/Xbox Live party
  lobby. There is no invite/friend transport; clients join with `+connect`.
* The stock `menu_players` window is reused (retitled `LOBBY`, tab bar hidden); it is
  not a new menu asset. T5 menus are compiled into fastfiles and the available
  OpenAssetTools build has no T5 menu loader/dumper, so a new compiled menu asset is
  not practical yet.
* The list is in connect/slot order, not numeric player order (the evidence shows
  `Player 10` before `Player 8`/`Player 9`). The 3 s refresh adds late joiners.
* The front-end clients see the black interrogation room behind the list; the menu
  itself is the evidence. The 3D chair/cinematic path is intentionally skipped
  because it asserts in this port.
* `bo1_lobbystart` keeps the clients connected by using `SV_MapRestart`; a plain
  `map` command still disconnects them (retail behaviour for a full server change).
* The patched exe is required for `bo1_lobbylist`, `bo1_lobbystart` and the larger
  font pool. The `.iwd` alone is not enough.

## Files / evidence

* `mods/task10lobby/task10lobby.iwd` — distributable mod (1 file inside).
* `mods/task10lobby/maps/frontend.gsc` — source of the patched front end.
* `docs/shots/task10-lobby-10players.jpg` — 800×600 evidence JPG.
* `src/database/db_registry.cpp`, `src/win32/win_main.cpp`,
  `src/server_mp/sv_ccmds_mp.cpp`, `src/game_sp/g_scr_sp_entity.cpp`,
  `src/game_mp/g_scr_main_mp.cpp` — engine changes.
* Run logs: `%TEMP%\opencode\t10-10pb-host.log`,
  `%TEMP%\opencode\t10-10trans-host.log`,
  `%TEMP%\opencode\t10-10trans-c2..c10.log`.
