# Bug - host QUIT does not leave the zombie match (fixed 2026-11-28)

Status: **DONE** (headless logs + headed 800x600 frames; client path confirmed by the owner).

## What happened

On a listen host, `ESC -> QUIT -> YES` at the zombie game-over scoreboard (and during
normal play) ended the match, but the host stayed on the game-over screen with the
`Host ended game` message and no way back. A connected pure client was different: its
QUIT popup runs `exec "disconnect"`, so the client reached the main menu.

The normal zombie-death flow was unchanged: the scoreboard stayed up with
`Press R to restart`, and R restarted the same map (Task 48/48b/48d).

## Conditions

- `BO1Zombies.exe`, Release, `+map zombie_cod5_prototype`, windowed 800x600, listen host
  (`sv_running 1`), 30 fps cap.
- Normal-play test: quit immediately after the intro fade.
- Game-over test: `bo1_gameover_force_at 20000`, then quit after the
  `bo1_gameover: hint shown ...` line.
- Owner client test: host + one connected client; the host ended the game.

## Root cause

The pause-menu QUIT item has conditional actions. For a host (`sv_running 1`) it opens
`popup_coop_host_quit`, not `popup_leavegame_coop` (`bo1_menudump`, run
`build\run\t48e-dump`). Its YES item action is:

```
play "uin_navigation_click" ; play "uin_navigation_submenu_over" ;
close self ; close "pausedmenu" ; scriptMenuResponse "endround" ;
```

There is no `exec "disconnect"`. `scriptMenuResponse "endround"` sends
`cmd mr <serverId> <menuIndex> endround` and the server ends the round, but Task 48's
game-over latch keeps the host on the intermission/scoreboard screen. The client popups
(`popup_coop_client_quit`, `popup_leavegame_coop`) contain `exec "disconnect"` instead,
which is why only the host was stuck.

## Fix

`src/ui/ui_shared.cpp`, `Script_ScriptMenuResponse`: after the `cmd mr ... endround`
line, if the response is `"endround"` and the parent menu is `popup_coop_host_quit` or
`popup_coop_host_quit_clone`, queue:

```
wait 45
disconnect
```

The `cmd mr` still executes first, so the server ends the round and any clients receive
`Host ended game`; after 45 frames (~1.5 s at 30 fps) the host disconnects and
`Com_LoadFrontEnd` queues the SP front end (`maps/frontend.d3dbsp`). The popup name check
keeps `popup_endgame`/`popup_endgame_ranked` and the client popups untouched.

## Validation

| Run | Check | Result |
|---|---|---|
| `build\run\t48e-final-quit` | normal play, ESC -> QUIT -> YES (mouse on YES) | front-end loading screen; log `Com_LoadFrontEnd: queueing "map frontend"`, `CA_DISCONNECTED`, `Server: frontend` |
| `build\run\t48e-final-gameover` | forced game over, then ESC -> QUIT -> YES | `bo1_gameover` latch + `hint shown ... 3002 ms`; `1-scoreboard.png` has the scoreboard and `Press R to restart`; after YES the same front-end load and `CA_DISCONNECTED` |
| owner client test | host ends game with a client connected | client shows `Host ended game` without `Press R` (server is gone); client QUIT -> YES reaches the main menu |
| normal death | zombie kills the player | `GAME OVER` / `You Survived` / scoreboard / `Press R to restart` retained; R path unchanged |

Evidence:

- `docs/shots/task48e-scoreboard-press-r.png` - scoreboard before QUIT (`Press R to restart`).
- `docs/shots/task48e-host-quit-frontend.png` - host after QUIT -> YES, front-end loading
  screen (`MENU_INTEL`).
- Logs: `build\run\t48e-final-quit\main\console_mp.log`,
  `build\run\t48e-final-gameover\main\console_mp.log`.

## Limitations

- A client cannot get `Press R to restart` after the host leaves; the server is gone, so
  the client's only exit is its own QUIT -> YES (works).
- The main menu is the retail 3D TV UI. A modless run shows the interrogation room with
  the menu off-screen; that is the existing camera/lobby issue documented in
  `docs/bug-quit-main-menu.md`, not this change.
- `wait 45` is frame-based: about 1.5 s at 30 fps and about 0.75 s at 60 fps. The server
  command is queued before the wait, so it survives the delay.

## Follow-up 2026-11-28 (Task 48f)

The owner's real path is `ZOMBIES -> ONLINE -> CREATE MATCH`, where
`xblive_privatematch 1` is set and the pause menu opens the host popup (the one that
warns "you will end the game for all players"). That popup is the one whose item runs
`scriptMenuResponse "endround"`; Task 48e queues the deferred `disconnect` for it. The
48e headed runs without the private flag showed the client "Leave Game" popup instead,
so 48f adds the direct host-popup run and fixes the follow-on crash: the private flag
survived the disconnect and `ValidateGameModes` asserted while the front end loaded.
See `docs/task48f-private-match-quit-frontend-assert.md`.
