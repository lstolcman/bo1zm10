# Native LAN sessions, `onlinegame` semantics, and Steam removal (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records an option that can be added later. It is **not** a task, not a
> bug, and not part of any task set. When running the project task list (`PLAN.md`,
> `PROGRESS.md`, `handoff.md`), skip `todos/`. Do not change the `onlinegame` dvar,
> the LAN/connect paths, the Steam linkage or the package DLL list because of this
> file.
>
> This is an extension of the current direct-`connect` host/join model and the
> Task 35 `onlinegame` patch; it records the longer-term native-LAN and no-Steam
> direction, not an immediate fix.
>
> Promote an item from here into a real task only after an explicit user decision.

Date: 2026-11-27

## Why this exists

The port currently works as a **manual direct-`connect` game**:

- a host runs a listen/dedicated server and friends type its IP (or use
  `Join Game.bat`), and
- the zombies front end fakes the online menu offline, with `onlinegame` and
  `xblive_privatematch` acting as UI state.

That is enough to play, but it is not a native LAN model. The user asked to
record the missing pieces as a future option: proper `onlinegame` semantics,
a real LAN session/browser, and the possibility of removing Steam entirely.

The immediate crash fix is **Task 35**
(`dev/tasks/task35-onlinegame-session/task35-onlinegame-session.md`). This todo
must not be implemented as part of Task 35 or Task 36.

## Current behavior / evidence

### `onlinegame`

- Registration: headed client `false`, dedicated server `true`
  (`src/qcommon/common.cpp:2406-2440`). `onlinegame` is the stock "this process
  is an online game with stats, custom classes, unlocks" dvar.
- The stock invariant checked by `ValidateGameModes`
  (`src/qcommon/com_gamemodes.cpp:118`, retail line 52): a private match
  (`xblive_privatematch`) requires `onlinegame`.
- The only place the port raises it for a headed host is the offline
  ZOMBIES -> ONLINE action (`src/ui/ui_shared.cpp:2996`:
  `setDvar onlinegame "1"`). A `+connect` client skips it; `CG_ParseServerInfo`
  copies `xblive_privatematch 1` from the host
  (`src/cgame_mp/cg_servercmds_mp.cpp:115-123`) and the client asserts
  (crash `20261127-165840`, Task 35).
- Consumers: `sv_cheats` (`src/server_mp/sv_ccmds_mp.cpp:390-400`), pause
  (`src/client_mp/cl_main_mp.cpp:3976`), sound pause
  (`src/client_mp/cl_scrn_mp.cpp:517`), demo headers
  (`src/demo/demo_common.cpp:756`), and UI expressions. A wrong value changes
  more than the assert.
- The stock solo levels menu already sets `onlinegame 0`
  (`main_online/online_button2` action); the private lobby sets
  `xblive_privatematch 1` and Start Match uses `xpartygo` ->
  `SV_MapRestart` (see the menu dump `%TEMP%\opencode\t10-menudump.log`).
- Task 35's decision table is the intended immediate semantic model:
  front end 0, solo 0, online/private host 1, console-created server 1, remote
  join 1, disconnect 0. This todo is the extension after that.

### LAN / System Link

- Current join is **direct IP**: `CL_Connect_f` (`connect <ip>[:port]`,
  `src/client_mp/cl_main_pc_mp.cpp:356`) and `CL_Connect` from the browser path
  (`:236`). `Join Game.bat` is just `+wait 300 +connect`.
- The stock Zombies online menu has **no Server Browser entry**; that is the
  MP/System Link path (handoff.md, "Offline private match lobby" section).
- `GAMEMODE_SYSTEMLINK` currently returns 0
  (`src/qcommon/com_gamemodes.cpp:41-43`); the offline online action forces
  `systemlink 0` (`src/ui/ui_shared.cpp:2996`).
- The LAN list plumbing exists but is not discovery: `LAN_AddServer` /
  `LAN_GetServerCount` / `LAN_GetServerInfo` read the `serverInfo_t` arrays
  (`src/client_mp/cl_ui_pc_mp.cpp:6-120`); `CL_GetServerList` switches on
  unranked/ranked/wager/favorite/friends/recent
  (`src/client_mp/cl_main_mp.cpp:4882-4935`). Entries come from favorites,
  recents, invites or DemonWare, not from a LAN broadcast.
- The MP UI server list does use that plumbing:
  `LAN_GetServerInfo(...)` then `CL_Connect(&servers[...])`
  (`src/ui_mp/ui_main_mp.cpp:2511-2528`). The SP front end / zombies UI does
  not expose it.
- The stock menus reference `menu_systemlink_lobby` (the current menu dump shows
  `menu_systemlink_lobbyended`), but the port does not wire a System Link
  browser for zombies.
- `docs/task11-dedicated.md:45` notes the dedicated test uses `127.0.0.1`; it is
  the same server code a LAN server runs. `PLAN.md:235` records "native uses
  direct connect" for the web reference.

### Steam

- `steam_api.lib` is linked unconditionally
  (`CMakeLists.txt:108,142`); `Steam_Init()` runs at startup
  (`src/win32/win_main.cpp:2657`), creating `steam_appid.txt` and setting the
  `SteamAppId` environment.
- `src/win32/win_steam.cpp` contains the Steam client/server ticket code,
  `g_steamInitialized` / `g_steamAPIInitialized`, and the `steam_testkick`
  command. No-Steam fallbacks already exist:
  - `CL_CDKeyValidate` returns true when `!g_steamInitialized`
    (`src/client_mp/cl_main_pc_mp.cpp:342-354`);
  - `Steam_OnClientDropped` returns early when Steam is not initialized;
  - `Steam_CheckClientTicket` returns false without Steam.
- The package still ships `steam_api.dll`, `Steam.dll`, `steamclient.dll`,
  `tier0_s.dll`, `vstdlib_s.dll`
  (`docs/task21-package.md:45`, `build\Release\*.dll`). The game may not start
  if `steam_api.dll` is removed while the import remains.
- `BO1_LIVE` / `BO1_DW` are **not defined**: the offline ONLINE action
  (`ui_shared.cpp:2996`) exists so the stock `menu_xboxlive` screen is
  reachable without Steam/DemonWare. The retail online find-match and
  leaderboards remain DemonWare-backed and are not usable offline.
- `src/live/live_steam*.cpp` and `src/DW/*` are still compiled even though the
  live/DW backends are not active.

## Options

### A. Task 35 only (semantic patch)

Make `onlinegame` correct for the current direct-connect/private-lobby model.
No LAN discovery, no Steam removal.

- Pros: smallest change; fixes the guest assert; matches the current game.
- Cons: friends still need the host IP; the "online" menu is still a fake;
  Steam DLLs remain.
- Use: immediate, queued as Task 35.

### B. Native LAN session layer (no Steam/DW)

Add a real LAN host/browser on top of the existing server code:

1. Host advertises (`heartbeat`/UDP broadcast or a small beacon) on the LAN,
   carrying hostname, map, gametype, players/max, password flag, port.
2. Client listens/browses, fills the existing `serverInfo_t` arrays via
   `LAN_AddServer`/`CL_GetServerList`, and connects through `CL_Connect`.
3. Reuse the stock `menu_systemlink` / `menu_systemlink_lobby` data if it can be
   patched without changing the fastfile; otherwise add a small `bo1_lan` menu
   or a console command.
4. Set `systemlink`/`onlinegame` consistently: a LAN session is a network
   session (`onlinegame 1`), while `systemlink` should reflect the LAN mode
   once `GAMEMODE_SYSTEMLINK` is implemented.
5. Keep direct `connect <ip>` as the fallback.

- Pros: no Steam/DW; true LAN discovery; retains the existing dedicated/listen
  server; friends do not type IPs.
- Cons: new protocol/heartbeat, firewall and broadcast behavior, UI work in the
  SP front end, `systemlink` expressions currently return 0, 10-player
  bandwidth, and possible stock-menu/fastfile edits. The web reference is not a
  native server browser.
- Test: two machines on one LAN, loopback, host/guest with 10 slots, password,
  map change, late join, firewall on/off.

### C. Remove Steam

Make the no-Steam state the only state:

1. Unlink `steam_api.lib` (`CMakeLists.txt:108,142`), remove `Steam_Init` /
   `Steam_PrintInitStatus` calls, and drop `win_steam.cpp` from the build (or
   compile a stub).
2. Remove the ticket path in `CL_CDKeyValidate`, the server ticket checks
   (`Steam_CheckClientTicket`, `Steam_CheckClients`, `Steam_OnClientDropped`),
   `steam_testkick`, and the `live_steam*.cpp` files that are still compiled.
3. Decide server admission: open LAN, optional password (`pswrd`), no Steam
   identity. The current no-Steam path already admits ticketless clients
   (`SV_GetChallenge` comment).
4. Stop shipping `steam_api.dll`, `Steam.dll`, `steamclient.dll`, `tier0_s.dll`,
   `vstdlib_s.dll`; keep `binkw32`, D3DX, VC runtime, XInput.
5. Verify the exe has no `steam_api.dll` import (`dumpbin /dependents`), starts
   with the Steam DLLs absent, hosts and joins a LAN/loopback game, and no
   `SteamAPI_*` symbol is reached.

- Pros: no Steam client, no DLLs, smaller package, no auth ambiguity.
- Cons: touches the build, startup, client/server auth, live/DW files and
  packaging; may break `live_steam` references and any profile/stat path that
  assumes a Steam ID; must preserve the no-Steam fallbacks until the last
  reference is gone.
- Note: this is a build/packaging task, not a gameplay toggle.

### D. Hybrid (recommended intermediate)

Keep the current Steam-linked binary and DLLs, add the LAN layer (B), and
leave (C) for a later packaging task once B has proven the game never needs
Steam at runtime.

## Caveats / what to test

- `onlinegame` is not "is this a LAN game"; it is "this session has online
  behavior". A LAN game is still a network session (`onlinegame 1`), but
  `systemlink` is a separate dvar. Do not collapse them.
- `ValidateGameModes` only checks the private/wager/basic flags; a LAN mode
  must keep `xblive_privatematch`/`_basictraining`/`_theater` consistent.
- Removing Steam changes the server admission model; test ticketless clients,
  passworded servers, reconnects, kicks and the `steam_testkick` path removal.
- LAN discovery needs firewall rules and broadcast handling; test loopback
  first, then two machines, then a firewall prompt.
- 10-player LAN: the existing snapshot/bandwidth tests still apply; the LAN
  browser must not add a per-frame stall.
- Keep the direct `connect <ip>` path working in every option.

## Recommendation

1. Land **Task 35** first: fix `onlinegame` for the current model and the guest
   assert.
2. Then evaluate **B** (native LAN browser/beacon) with direct connect as the
   fallback. Reuse `serverInfo_t` / `CL_Connect` / `LAN_AddServer` rather than a
   new transport.
3. Do **C** (Steam removal) only after B proves the game runs without a Steam
   client and the package no longer needs the DLLs; keep the current
   Steam-linked build until then.

## References

- `dev/tasks/task35-onlinegame-session/task35-onlinegame-session.md` (immediate
  semantic fix and test matrix).
- `src/qcommon/com_gamemodes.cpp`, `src/qcommon/common.cpp:2406-2440`.
- `src/cgame_mp/cg_servercmds_mp.cpp:70-124`.
- `src/ui/ui_shared.cpp:2996` (offline ONLINE action).
- `src/client_mp/cl_main_pc_mp.cpp:236-354` (`CL_Connect`, `CL_Connect_f`,
  `CL_CDKeyValidate`).
- `src/client_mp/cl_main_mp.cpp:4882-4935` (`CL_GetServerList`).
- `src/client_mp/cl_ui_pc_mp.cpp` (`LAN_AddServer` / `LAN_GetServerInfo`).
- `src/ui_mp/ui_main_mp.cpp:2511-2528` (MP server-list connect).
- `src/win32/win_steam.cpp`, `src/win32/win_main.cpp:2657`.
- `CMakeLists.txt:108,142` (Steam link), `docs/task21-package.md:45` (DLLs).
- `handoff.md` "Offline private match lobby" section; `PLAN.md:235`;
  `docs/task11-dedicated.md:45`; crash `20261127-165840`.
