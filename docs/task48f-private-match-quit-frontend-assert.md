# Bug - private-match QUIT crashes while the main menu loads (fixed 2026-11-28)

Status: **DONE** (headless before/after + headed 800x600 frames; `main` not pushed).

## What happened

The owner played `ZOMBIES -> ONLINE -> CREATE MATCH`, then in game chose
`ESC -> QUIT ->` the "Are you sure you want to quit? If you quit, you will end the game
for all players." popup. The main-menu loader appeared, then the game asserted:

```
assert: C:\projects_pc\cod\codsrc\src\qcommon\com_gamemodes.cpp(52):
        onlinegame && onlinegame->current.enabled
Assert_MyHandler <- ValidateGameModes <- CL_ParseServerMessage
```

Crash report `C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps\20261128-165657-9bafa1b-client`
(build `9bafa1b`, `build\Release2`, map `frontend`, gametype `tdm`, level time 550 ms,
`xblive_privatematch 1`).

## Conditions

- Release `9bafa1b`, `build\Release2`, listen-server host, one local player.
- Online private-match state (`xblive_privatematch 1`; `onlinegame 1` while the match
  runs), started from the menu or with `+set xblive_privatematch 1 +map`.
- QUIT accepted after Task 48e; the host front end starts loading (`Com_LoadFrontEnd`,
  `Server: frontend`, `LOADING... maps/frontend.d3dbsp`).
- 1 player on the scoreboard/normal play, 800x600 windowed, 30 fps cap.

## Root cause

- Task 48e makes the host QUIT popup run `scriptMenuResponse "endround"` and then
  `wait 45; disconnect`. The disconnect path reaches `Com_LoadFrontEnd_SP`, which sets
  `onlinegame 0` because the SP front end is not a network session.
- `CL_Disconnect` clears only `onlinegame`; the private-match flag
  `xblive_privatematch 1` survives (it is set by the CREATE MATCH menu action and mirrored
  by `CG_ParseServerInfo`).
- The front-end level runs as a local listen server. When its config strings reach the
  local client, `CL_ParseServerMessage -> CCS_LoadConstantConfigStrings ->
  ValidateGameModes` checks the stock invariant "a private/wager/basic-training flag
  requires onlinegame". The process is now `xblive_privatematch 1` + `onlinegame 0`, so
  the assert fires before the menu can be shown. The old Task 35 decision table
  deliberately left `xblive_*` untouched, so this is a state left over from the private
  match, not a bad front-end load.

Pre-fix repro (`build\run\t48f-repro`): `+set xblive_privatematch 1 +map ...`, then
`disconnect` 12 s after `CA_ACTIVE`; log line 20898 `bo1_onlinegame: offline (SP front
end)`, line 20961 `Server: frontend`, line 30870 the same `com_gamemodes.cpp(52)` assert,
exit code 3.

## Fix

`src/qcommon/common.cpp`, `Com_LoadFrontEnd_SP`: before the front end sets
`onlinegame 0`, reset the session's game-mode flags (the retail SP front end resets the
game-mode dvars on the way back to the menu):

```cpp
if ( any xblive_privatematch / basictraining / theater / wagermatch / clanmatch is set )
    Com_Printf(16, "bo1_onlinegame: reset stale game mode flags for the SP front end ...");
Com_GameMode_ResetGameModes();          // clears xblive_privatematch and the others
Com_GameMode_SetOnlineSession(false, "SP front end");
```

The reset is after the existing early return, so a front-end server that is already
running (the offline private lobby) keeps its `xblive_privatematch 1` and the lobby
expressions still work. It runs before `map frontend`, so the front-end server never
publishes the stale private flag and the local client's `CG_ParseServerInfo` cannot set
it again.

## Validation

| Run | Check | Result |
|---|---|---|
| `t48f-repro` (before) | headless client, `xblive_privatematch 1` + `map`, `disconnect` at 12 s | exit 3; `ValidateGameModes` assert at `com_gamemodes.cpp(52)`; crash report reproduced |
| `t48f-fix-1` (after) | identical headless run | exit 0; log `bo1_onlinegame: reset stale game mode flags for the SP front end (private 1 ...)`, `dvar set xblive_privatematch 0`, `offline (SP front end)`, `Server: frontend`; no assert, no crash report |
| headed `t48f-headed-quit` (after) | 800x600 headed, `xblive_privatematch 1` + `map`, real SendInput ESC -> QUIT -> QUIT confirmation | host popup shown (`11-popup2`), front-end loading screen (`12-after-quit2`), main menu (`CAMPAIGN / MULTIPLAYER / ZOMBIES / SETTINGS / QUIT`) visible in `15-late.png`; no assert, no crash. The harness ended at its 240 s cap with the game idle at the menu, so it reports timeout rather than exit 0. |
| Task 48e regression | host QUIT during normal play and at the game-over scoreboard | unchanged; the same front-end load path now also clears the private flag. Normal death still shows the scoreboard and `Press R to restart`. |

Evidence:

- `docs/shots/task48f-host-quit-confirm.png` - private-match host QUIT popup.
- `docs/shots/task48f-frontend-loading.png` - MENU_INTEL loading screen after QUIT.
- `docs/shots/task48f-main-menu.png` - main menu on the interrogation-room TV after the load.
- Logs: `%TEMP%\opencode\t48f-repro-before.log`, `t48f-fix-1.log`,
  `t48f-headed-quit-run1.log`.
- Crash report: `C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps\20261128-165657-9bafa1b-client`.

## Limitations

- A pure client's supervisor path is covered by the same `Com_LoadFrontEnd_SP` reset but
  was not separately run in this task; the earlier client QUIT test reached the menu.
- The front-end menu is the retail 3D TV UI and can take a long time to become visible on
  a modless headed run (the frame in `task48f-main-menu.png` was captured after the
  loading settled). That is the existing front-end presentation behavior, not this crash.
- `Com_GameMode_ResetGameModes` clears only the `xblive_*` session flags; `onlinegame`
  remains owned by `Com_GameMode_SetOnlineSession`, and a running front-end lobby keeps
  its flag.
