# Task 48 — zombie game over: scoreboard, Press R, same-map restart, no next map

Status: **DONE** (2026-11-28). Branch `main`, one commit, **not pushed**.

## Owner decisions applied

- Wait for R indefinitely: both auto-transitions are suppressed; no timeout restarts the map.
- `bo1_gameover_hint_delay_ms` default **3000**; exact hint text `"Press R to restart"`.
- `bo1_mod_quickrestart` defaults **ON** (dvar can still disable it; the hint and R then stop).
- Dedicated server implemented and verified, including game over with zero players and a
  later joiner who sees the scoreboard + hint and restarts for everyone.
  **Superseded by Task 82 (2026-12-17):** a zero-player dedicated server no longer holds
  game over forever; the normal 2-second empty reset now reloads the map fresh and the next
  join starts at round 1 with no scoreboard/hint. The scoreboard still waits indefinitely
  while at least one player stays connected.

## What happened

After a zombie map's game over the SP continuation timer (`g_spLevelExit.loadGameTime`, set by
`missionfailed` to `g_deathDelay + 1000` ≈ 5000 ms) queued `loadgame_continue`, and the GSC
`end_game` -> `exitlevel` path called `ExitLevel`, which queued `map_rotate`. The MP playlist
then executed `map mp_array` (team select) instead of leaving the scoreboard up. The R key was
also client-local: `CL_ModQuickRestartKey` called `SP_QuickRestart` in the client, which reached
`SP_LoadGameContinue_f` with its `Dvar_ResetDvars` / `cl_paused` side effects and did nothing at
all on a pure client. The hint dvar `bo1_mod_quickrestart` defaulted off (only the HTA launcher
set it), and the hint was drawn immediately at the first intermission frame.

## Root cause / fix (file:line)

- `src/game_sp/g_sp_level_exit.{h,cpp}`: new server-side game-over latch `s_gameOver` with
  `G_SP_IsGameOver()` (also true during `g_reloading`), `G_SP_SetGameOver()` which broadcasts
  reliable command `M 1`/`M 0`, `G_SP_SendGameOverToClient()` for joiners, and the diagnostic
  `bo1_gameover_force`. `G_SP_CheckLevelExit` clears both deadlines and logs
  `bo1_gameover: suppressed loadgame_continue ... (waiting for R)` instead of queueing the
  restart. The latch is cleared at level init and on restart.
- `src/game_mp/g_main_mp.cpp` `ExitLevel`: in zombies, sets the latch, logs
  `ExitLevel: waiting for R (no map_rotate)` and returns before `Cbuf_AddText("map_rotate")`
  and the `CON_CONNECTING` loop. Non-zombie exits keep retail behavior.
- `src/server_mp/sv_ccmds_mp.cpp` `SV_MapRotate_f`: backstop returns with
  `bo1_gameover: map_rotate suppressed (waiting for R, no mp_array)` before playlist logic.
  `bo1_quickrestart` is registered next to `fast_restart` as a client forwarder + server handler.
  Setting `sv_mapRotation` to the current map was rejected: it auto-restarts and the hint is
  never seen.
- `src/server_mp/sv_main_mp.cpp` `SV_EmptyResetCheck`: skipped the Task 11b empty-dedicated-server
  map reset while the game-over latch was set, otherwise a zero-player dedicated server reloaded
  the map before a joiner could see the scoreboard. **Task 82 removed that early return** so game
  over does not block the normal 2-second empty reset; the wait-for-R policy while any player is
  connected is unchanged.
- `src/game_sp/g_sp_loadgame.cpp`: `bo1_mod_quickrestart` default true; `SP_QuickRestart` uses
  the latch, no longer calls `SP_LoadGameContinue_f`, and its restart goes through
  `SP_TemporaryReloadMap(true)` — same map via `fast_restart`, no `Dvar_ResetDvars`, no
  `cl_paused` write from the game module. Logs `bo1_quickrestart: restarting <map>`.
- `src/client/cl_keys.cpp` + `src/game_mp/g_cmds_mp.cpp`: R (`+reload`) queues a reliable
  `bo1_quickrestart` server command via `CL_AddReliableCommand`; `ClientCommand` handles that
  name before its `pm_type == 5` gate, so a pure client / joined player can restart an
  intermission game and the server executes it for everyone. The client-only
  `bo1_quickrestart_key` command exists for headless verification of the same network path.
- `src/cgame/cg_sp_hud.cpp`: `bo1_gameover_hint_delay_ms` (default 3000); one latch per local
  client on the first intermission frame; scoreboard from frame 0, exact hint text only after
  the delay. Task 49's `CG_SP_DrawScreenFade` / `bo1_loading_header` /
  `bo1_loadscreen_debug` overlay is untouched.
- `src/cgame_mp/cg_servercmds_mp.{h,cpp}` + `cg_draw_mp.cpp`: reliable `M 1` latches a client
  game-over flag (and initialises the score fade); `CG_Draw2DInternal` draws the intermission
  when `pm_type == 5 || gameOverFlag`, which covers kbcoop joiners spawned as spectators.
  `CG_MapRestart` clears the flag.
- `src/client_mp/g_client_mp.cpp` `ClientBegin`: sends `M 1` to a client that joins after the
  latch was set (the original broadcast missed it).

### Test switches (off by default)

- `bo1_gameover_force 1` — force game over on the running zombie level.
- `bo1_gameover_force_at <level.ms>` — same, scheduled by level time.
- `bo1_gameover_restart_at <Sys_Milliseconds absolute>` — scheduled `bo1_quickrestart`.
  The absolute value is required because `fast_restart` keeps `level.time` running.

## Validation

Final build: banner below was recorded after the last rebuild, exe
`11,623,936 B`, SHA-256
`CAA7BB4073DE25CC0D964B94EF2D17A9CCE5178D8431B7FF95354056AE5F38DF`,
banner `BO1 47e5c41-dirty 2026-11-28T11:59:39Z Release Win32`. Incremental Release build
`%TEMP%\opencode\t48-build-h.log`: exit 0; no new warning on any added line (only the
pre-existing header C4359/C4369/libvpx LNK4099 and warnings from recompiled files).

All commands were run exactly as recorded in the logs under `build\run\task48-*`.

| case | command / run | result |
|---|---|---|
| solo headless, final code | `tools/headless.ps1 -Zombies -Client -ClientMode 800x600 -RunDir build\run\task48-headless-final -Commands "+set bo1_gameover_force_at 15000 +set bo1_gameover_restart_at 165000 +devmap zombie_cod5_prototype" -ShotsAtMs "19000 22000 25000" -AutoQuitMs 40000` | exit 0; latch set, intermission frame, hint after 3002 ms, no `map_rotate`, no `map mp_array` execution, no `loadgame_continue`; JPG scoreboard/hint 800x600 |
| 2p host + pure client, final code | `build\run\task48-2p-final-{host,client}`: host `+set bo1_gameover_force_at 18000 +devmap zombie_cod5_prototype`; client `+set bo1_clientCommands 9000:bo1_quickrestart_key +connect 127.0.0.1:29060` | both exit 0; host latch + hint (3003 ms), joiner got flag + hint (3009 ms), client reliable command → host `bo1_quickrestart: restarting zombie_cod5_prototype` → `loadgame: TEMPORARY fast map restart` → `fast_restart`, same map, all flags cleared |
| dedicated + one joiner, final code | `build\run\task48-ded4-{server,client}`: dedicated `+set bo1_gameover_force_at 12000 +devmap zombie_cod5_prototype`, zero players; client joins with `bo1_clientCommands 8000:bo1_quickrestart_key` | both exit 0; latch set with 0 players, no `bo1_empty_reset` while latched, joining client sent flag + intermission frame + hint (3029 ms), reliable R → server restart `zombie_cod5_prototype` → `fast_restart`, flag 0 for all; no `mp_array`. **Task 82 test update:** zero-player game over now resets after 2 s; a rejoin inside the 2 s grace still sees game over and R works (Task 82 Case C), while after the reset the next join is fresh round 1 (Case B). |
| headed 800x600 | `tools/headed.ps1 -Commands "+set r_mode 800x600 +set r_borderless 0 +set bo1_gameover_force_at 12000 +set bo1_autoquit 55000 +devmap zombie_cod5_prototype" -Mode 800x600` + `%TEMP%\opencode\t48-headed-input.ps1` (SendInput + AppActivate/AttachThreadInput) | exit 0; log `hint shown ... after 3002 ms`, `forwarding R to server`, `restarting zombie_cod5_prototype`, flag 0; three 800x600 JPGs: scoreboard before hint, hint visible, round 1 after R, no MP team select |

Decisive log lines (dedicated, `build\run\task48-ded4-server\console-saved.log`):

```
14589: bo1_gameover_force: scheduled at level time 12000
14591: bo1_gameover: server latch set (waiting for R, no map_rotate)
14612: bo1_gameover: sent flag to joining client 1
14632: bo1_quickrestart: restarting zombie_cod5_prototype (...)
14633: bo1_gameover: server latch cleared (waiting for R, no map_rotate)
14635: loadgame: TEMPORARY fast map restart: zombie_cod5_prototype
14636: bo1_timeline: 45483 ms after init; fast_restart: SV_MapRestart(1)
```

Headed log (`build\run\task48-headed5\console-saved.log`):

```
bo1_gameover: intermission frame local client 0 at 22191 ms
bo1_gameover: hint shown local client 0 after 3002 ms (delay 3000)
bo1_quickrestart: forwarding R to server (local client 0)
bo1_quickrestart: restarting zombie_cod5_prototype (...)
loadgame: TEMPORARY fast map restart: zombie_cod5_prototype
bo1_gameover: client 0 got server flag 0
```

### JPGs (800x600, also copied to `%TEMP%\opencode`)

| file | content |
|---|---|
| `docs/shots/task48-headed-scoreboard.jpg` | headed scoreboard with no hint yet |
| `docs/shots/task48-headed-hint.jpg` | headed scoreboard with `Press R to restart` |
| `docs/shots/task48-headed-round1.jpg` | after real R, same map, round 1, no team select |
| `docs/shots/task48-headless-scoreboard.jpg` | headless hidden-client scoreboard before hint |
| `docs/shots/task48-headless-hint.jpg` | headless hidden-client scoreboard with hint |

`start_of_round rn=1` is not printed by this port's log stream; round 1 is established by the
`Round` overlay in `task48-headed-round1.jpg` and the fresh `Game Initialization` / round-start
music lines after `fast_restart` in the dedicated host log. `Server: zombie_cod5_prototype` is
logged at initial map start; a `fast_restart` deliberately re-enters game init without a second
`Server:` line.

## Task 82 supersedes the zero-player dedicated rule (2026-12-17)

Task 82 (`docs/task82-gameover-reconnect-empty.md`) replaced the Task 48 zero-player
dedicated rule. Current behaviour:

- Game over no longer blocks `SV_EmptyResetCheck`: after the last client disconnects, the
  normal `bo1_empty_reset_delay_ms` (2000 ms) reloads the map fresh; the next join starts
  round 1 with no scoreboard and no R press (Task 82 Case B PASS on Windows stock and Wine LXC).
- A rejoin inside the 2-second grace still sees the active game over scoreboard and R works
  (Task 82 Case C PASS on Windows stock and Wine LXC).
- While at least one player remains connected, game over still waits for R indefinitely
  (Task 82 normal R restart regression PASS on both servers).
- The server game-over state is now one canonical latch set by `missionfailed`, `ExitLevel`
  and the GSC intermission session-state transition; reconnect joiner sync also puts the
  joining client into intermission state. The original Task 48 dedicated + one-joiner test
  above describes the superseded behaviour only.

## Crash ledger

Checked `C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps` during the run and after the last
run exited. No new report folders. Latest remains `20261128-115600-5383fe4-dirty-client`
(Task 49's unrelated `nvd3dum.dll` crash); all known signatures unchanged.

## Limitations / leftovers

- The normal QUIT -> main-menu path is still the known separate issue on the `mp_array`
  rotation path (Task 37 `gametype[0]` evidence, Task 43/49 observations). No `map mp_array`
  was executed in any game-over run here, and this task does not claim to fix QUIT.
- `bo1_gameover_restart_at` uses absolute `Sys_Milliseconds` because `fast_restart` keeps
  `level.time` running; it is a test switch, not shipped behavior.
- The client `M` flag is needed only for joiners kbcoop put in spectator mode; players already
  in `pm_type 5` take the normal SP intermission path. Both paths share the same hint latch.
- The Task 41 branch was not merged and `main` was not pushed. `todos/findings.md` remains
  an untracked owner file and was not staged.
