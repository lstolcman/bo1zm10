# Bug — headed launch shows "Press Any Key", then a black screen with no main menu (fixed 2026-11-26)

**Reported:** a hand-typed launch from `build\Release`

```
BO1Zombies.exe +set fs_basepath "...\build\Release" +set fs_homepath "...\build\Release"
  +set fs_cdpath "...\pluto_t5_full_game" +set fs_mods "kbcoop task8shots task10lobby"
```

loads, shows `Press Any Key`, and after the key press shows a black screen with
no main menu.

## Reproduction (before the fix)

The process rendered the `Press Any Key` frame at about 5-9 s, then a black
frame from about 9.4 s on. It was still black at 75 s. The console log ended
after the engine's fallback line and no menu/camera setup was ever logged:

```
bo1_frontend: no menu on the SP front end for 2500 ms; opening 'main'
            dvar set ui_skipMainLockout 1
```

The deciding lines in a good boot are `dvar set dec20_Enabled 1` followed by
`bo1_openmainmenu: builtin 'main'`; neither appeared.

A temporary script probe (`build\Release\mods\t10dbg`, not committed) in
`maps/frontend.gsc` showed:

```
dvar set t10_dbg2 waiting          <- frontend_player_connect is in wait_for_first_player
dvar set t10_dbg_all 0             <- get_players("all") is empty at that moment
dvar set t10_dbg_ncon 0            <- server getnumconnectedplayers
dvar set t10_dbg_nexp 4            <- server getnumexpectedplayers
dvar set t10_dbg_flag 0            <- level flag all_players_connected
...
dvar set t10_dbg_all 1             <- the client is connected later
dvar set t10_dbg_ncon 1
dvar set t10_dbg_health 0          <- but the player was never spawned
dvar set t10_dbg_spawned 0
```

## Root cause

`bo1_expectedplayers` is the stand-in for retail's `Party_CountMembers`
(`src/qcommon/common.cpp`, registered with default **4**).
`G_f_getnumexpectedplayers` (`src/game_sp/g_scr_sp_players.cpp`) returned that
value on **every** SP level, including the SP front end.

The retail front-end spawn chain then waits for the party that never joins the
front end:

1. `_callbackglobal::spawnPlayer` calls `synchronize_players`, which returns
   only when `getnumconnectedplayers() == getnumexpectedplayers()` or the
   `all_players_connected` flag is set.
2. `_load_common::all_players_connected` sets that flag when the same two
   numbers match and the expected count is non-zero.
3. A single local client becomes `connected = 1` but `expected = 4`, so the flag
   never sets and `spawnPlayer` never reaches `self Spawn(...)` or
   `self notify("spawned_player")`.
4. `frontend_player_connect()` (`mods/task10lobby/maps/frontend.gsc`, stock
   retail script) is waiting in `wait_for_first_player()` for
   `first_player_ready`, which `_callbackglobal::first_player_connect` only
   sends after `spawned_player`. The camera (`Start3DCinematic`) and the menu
   (`OpenMainMenu("main")`) are never reached.

The engine fallback (`CL_BO1FrontEndMenuWatch`) opens `main` after 2.5 s, but
the front end has no 3D camera and no `dec20_Enabled`, so the screen stays
black. The same deadlock also blocked a **solo map** started with the default
party size: `bo1_waitnames` stayed visible and `CG_BO1IsHudDrawn` never became
true (the client stayed at `pm_type 4`, unspawned).

Why the launcher/tests did not see it: they pass `+set bo1_expectedplayers 1`
(or 6/8/10), so `spawnPlayer`'s two counts matched. The Task 21 launcher sets it
from `-Players`; `Play.bat` and a hand-typed line do not.

## Fix

1. **`src/game_sp/g_scr_sp_players.cpp`** — `G_f_getnumexpectedplayers` handles
   `SP_IsFrontendMap()` first and returns the front end's own client count
   (`svs.clients[i].header.state > CS_ZOMBIE`, minimum 1). `bo1_expectedplayers`
   is still the party/round size on real maps. A `-Players 4` or `10` launcher
   can therefore bring up the front end without waiting for the party there.
2. **`src/qcommon/common.cpp`** — `bo1_expectedplayers` default **4 -> 1**.
   A bare launch and `Play.bat` are solo; the launchers and test cfgs set the
   party size explicitly (4 for the retail co-op lobby, 6/8/10 for the tested
   co-op runs). With 4, a solo run waited for three players that never joined.

## Validation

| run | build | input | result |
|---|---|---|---|
| `black-repro` (headed, before fix) | old `48ec673` | reported line, no `bo1_expectedplayers` | black from 9.4 s to 75 s; no `dec20_Enabled`, no `bo1_openmainmenu`; probe `nexp 4`, `ncon 1`, flag 0 |
| `fix1` (headed) | front-end fix | same line + `+set bo1_expectedplayers 1` | `Press Any Key` at 19 s, key at 20 s, main menu at 24.8 s (`CAMPAIGN/MULTIPLAYER/ZOMBIES/SETTINGS/QUIT`); `dec20_Enabled 1`, `bo1_openmainmenu` |
| `fix2` (headed) | front-end fix only (default was still 4) | **reported line exactly**, no `bo1_expectedplayers` | same menu at 27.9 s (`dec20_Enabled 1`, `bo1_openmainmenu`) — the front-end fix alone is enough with the old default |
| headless front end | front-end fix | `bo1_expectedplayers 4` (default at the time) | `dec20_Enabled 1`, `bo1_openmainmenu`, exit 0 |
| headless map | front-end fix | `+set bo1_expectedplayers 1 +devmap zombie_cod5_prototype` | `Server: zombie_cod5_prototype`, `bo1_waitnames: hidden`, autoquit exit 0 |
| headless map | front-end fix only | `+devmap zombie_cod5_prototype`, default 4 | `bo1_waitnames: shown`, no `hidden`, no spawn — the second reason for the default change |
| `solo1` (headed) | both changes | reported line + `+devmap zombie_cod5_prototype`, default 1 | in-game Nacht der Untoten (round chalk, 500 points, pistol), `bo1_waitnames: hidden t=14443 conn=10 hud=1` |

No `Com_ERROR`, `BO1_HEADLESS ASSERT`, `0xC0000005`, or Application Error in
any run. Build: `build\Release\BO1Zombies.exe` 11,564,032 B; the final clean
rebuild is commit `3179c0b`, banner
`BO1 3179c0b 2026-11-26T22:21:38Z Release Win32`.

## Evidence JPGs (800x600)

- `docs/shots/bug-frontend-black-screen-before.jpg` — the reported black frame
  (version line only).
- `docs/shots/bug-frontend-black-screen-splash.jpg` — the fixed boot's
  `Press Any Key` frame over the interrogation room.
- `docs/shots/bug-frontend-black-screen-after.jpg` — the fixed main menu on the
  interrogation-room TV.
- `docs/shots/bug-frontend-black-screen-solo.jpg` — solo Nacht der Untoten with
  the default party size (1).

Raw frames/logs: `%TEMP%\opencode\black-repro\`, `fix1\`, `fix2\`, `solo1\`;
the probe mod is `%TEMP%\opencode\t10dbg-mod`.

## Limitations

- `bo1_expectedplayers` is still the co-op party size; a launcher that wants 4
  or 10 players must set it (the distribution launcher does). With the default
  1, a bare 4-player host would start a 1-player round and late joiners would
  be spectators.
- The front-end count uses the server's client headers; a future multi-client
  front end (not supported now) would count them.
- The probe mod and run folders are test artifacts, not shipped.
