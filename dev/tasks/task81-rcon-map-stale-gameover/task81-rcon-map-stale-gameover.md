# Task 81 - RCON `map` leaves clients on a stale game-over scoreboard

Status: TO BE STARTED 2026-12-16

Branch: `fix/gameover-map-state` (create from `main`; shared branch with Task 82)

GitHub issue: https://github.com/lstolcman/bo1zm10/issues/41

## Goal

Fix the confirmed RCON `map <mapname>` failure where connected clients reload
the new map behind a stuck game-over scoreboard and `Press R to restart` hint.
The server logs `bo1_quickrestart: the game is not over`, because the new level
is no longer in game over. R cannot clear the screen and the only recovery is a
manual server restart.

The fix must also cover `map` during normal play, while a client is still
loading, and repeated rapid `map` commands. Any real loading hang that remains
after the game-over state reset belongs in this task if it is in the same map
change path. Split it out only if the cause is clearly independent.

## Context

Confirmed 2026-12-15 log sequence (client names redacted):

- `bo1_gameover: server latch set (waiting for R, no map_rotate)` at line 57806.
- RCON map load starts at line 57807, `Server: zombie_cod5_sumpf`.
- Clients go to `CS_CLIENTLOADING` at lines 58134 and 58147.
- After the new level starts, `bo1_quickrestart: the game is not over` repeats
  12 times at lines 58204 to 58215.
- More RCON map commands follow at lines 58216 and 58595; clients disconnect
  without reaching a clean round.

Confirmed code path:

- `src/server_mp/sv_ccmds_mp.cpp:438` `SV_Map_f` calls `SV_SpawnServer` in
  `src/server_mp/sv_init_mp.cpp:516`.
- `src/game_sp/g_sp_level_exit.cpp:95` `G_SP_ResetLevelExit` clears `s_gameOver`
  and `g_reloading` for the new level without notifying connected clients.
- Only `SV_ReconnectClients` in `src/server_mp/sv_ccmds_mp.cpp:36` sends the
  reliable `B`/`n` restart command, and only `fast_restart` runs it. A full map
  load sends no `M 0` and no `B`/`n`.
- Client flag `s_bo1GameOver` in `src/cgame_mp/cg_servercmds_mp.cpp:801` is only
  changed by server command `M` at line 1038 and by `CG_MapRestart` at line 545.
  `CG_Init` in `src/cgame_mp/cg_main_mp.cpp:3031`, `CL_RestartCGame` in
  `src/client_mp/cl_cgame_mp.cpp:1234`, and reconnect do not reset it.
- `src/cgame_mp/cg_draw_mp.cpp:462` draws the intermission while
  `ps->pm_type == 5 || CG_BO1IsGameOver(localClientNum)`.
- The hint latch and caption cache in `src/cgame/cg_sp_hud.cpp:1239` also
  persist across map reload and same-map cgame restart.
- The client handles `loadingnewmap` at `src/client_mp/cl_main_mp.cpp:2575` and
  reloads through `CL_SetupForNewServerMap` at line 2614.

## Scope

- Reset all client game-over UI state (`s_bo1GameOver`, the hint latch, and
  cached captions) on every cgame init, same-map cgame restart, and connection
  teardown or reconnect. Make the reset a shared helper that Task 82 can reuse
  and extend.
- Clear or broadcast the server game-over state on every level start so
  connected clients reload with clean state. Keep `M 1` for joiners while the
  server is actually in game over. Do not change the wait-for-R policy, the
  `missionfailed`/empty-reset canonical latch work, or the Task 48 zero-player
  rule here; those belong to Task 82.
- Verify RCON `map` during game over, during normal play, while one client is
  still loading, and repeated rapid `map` commands. If loading hangs remain
  inside the map-change path, fix them here. Record any independent bug as a
  follow-up in the task result instead of silently expanding scope.
- Add a listen-host CREATE MATCH smoke test for the map reload path.
- Write `docs/task81-rcon-map-stale-gameover.md` with what happened, conditions,
  root cause, fix, validation, files/evidence, and limitations.
- Fill the result section below, mark the Task 81 row in `dev/tasks/README.md`
  DONE with the evidence doc, and update the top `Current state` block of
  `handoff.md` with the commit, build, and evidence paths.
- Commit only this task's files with the detailed AGENTS.md commit format. Do
  not push.

## Validation

- Build the Release Windows client and dedicated server, plus the WSL Linux
  dedicated server, per `COMPILING.md`.
- Headed Windows clients only. Use Windows stock `BO1Zombies.exe +set dedicated 1`
  first, then the WSL Linux dedicated server. Do not test LXC.
- Required map cases on both server types:
  1. 3 clients in zombie game over on `zombie_cod5_sumpf`, RCON
     `map zombie_cod5_factory`: clients load into a clean fresh round, no
     game-over scoreboard or hint, no R press needed.
  2. 3 clients in normal play, RCON `map` to another map: clean fresh round.
  3. RCON `map` while a client is still loading, and repeated rapid `map`
     commands: either a clean fresh round or a clean error, never a stuck screen.
- Listen-host CREATE MATCH smoke: map reload/reconnect leaves a clean client UI.
- Capture logs and screenshots under `%TEMP%\opencode\task81\` and record the
  exact PASS/FAIL lines in the write-up. Do not claim a run you did not observe.
- Regression: normal `fast_restart` via game-over R still clears the game-over
  screen and starts a fresh round.

## Acceptance

- No stale game-over scoreboard or hint after any tested RCON `map` path.
- Server log has no `bo1_quickrestart: the game is not over` from clients stuck
  on the new level.
- Client game-over UI state resets on every cgame init, same-map restart, and
  reconnect.
- Windows stock dedicated and WSL dedicated headed runs pass the required cases,
  plus the listen-host smoke.
- `docs/task81-rcon-map-stale-gameover.md`, filled result section, DONE registry
  row, and `handoff.md` state update are present.
- Working tree contains no unrelated changes; `bugs/` stays untouched and
  untracked.

## Out of scope

- Task 82 canonical game-over latch, `missionfailed` M 0 handling, and
  empty-server reset policy.
- Task 83 dedicated `net_port` bind failure.
- Listen-host `/map_restart` hang while a client loads (open issue #7).
- `todos/` files, parked tasks, pushing, or rewriting history.

---

## Result / detailed summary

To be filled by the Task 81 worker after validation.
