# Task 82 - Game over reconnect/R restart state and empty-server reset

Status: DONE 2026-12-17

Branch: `fix/gameover-map-state` (continue on the same branch after Task 81;
do not create a new branch)

GitHub issue: https://github.com/lstolcman/bo1zm10/issues/42

## Goal

Make the zombie game-over state reliable across disconnect and reconnect and
replace the Task 48 zero-player dedicated rule. While at least one player stays
connected, the scoreboard and `Press R to restart` stay up indefinitely and any
connected or reconnected player can restart for everyone. Once the last player
disconnects, the normal `bo1_empty_reset` delay (2 seconds) reloads the map
fresh, and the next join starts at round 1 with no scoreboard and no R press.

The captured 2026-12-15 log does not contain the failing reconnect itself. The
first step is a headed 3-client repro. The state-machine defects below are
confirmed, but the exact reported trigger is suspected until the repro runs.

## Context

Reported symptom: after a 3-player zombie game on `zombie_cod5_sumpf` ended,
players disconnected and reconnected, the game-over scoreboard stayed up, and
nobody could use R to restart. The server needed a restart from scratch.

Confirmed state defects:

- Three game-over representations exist:
  - `s_gameOver` in `src/game_sp/g_sp_level_exit.cpp:26`, set by
    `G_SP_SetGameOver(true)` from `ExitLevel` at `src/game_mp/g_main_mp.cpp:2792`.
  - `g_reloading`, set by `missionfailed` at
    `src/game_sp/g_scr_sp_players.cpp:55`; that path does not call
    `G_SP_SetGameOver(true)`.
  - `pm_type == 5`, set by `IntermissionClientEndFrame` at
    `src/game_mp/g_active_mp.cpp:1839` from the GSC session state setter at
    `src/game/g_client_fields.cpp:438`.
- `G_SP_IsGameOver()` at `src/game_sp/g_sp_level_exit.cpp:35` checks only
  `s_gameOver` and `g_reloading`.
- `G_SP_SetGameOver(false)` at `g_sp_level_exit.cpp:48` returns early when
  `s_gameOver` is already false, so a game over from `g_reloading` or
  `pm_type == 5` sends no `M 0` on restart.
- `G_SP_ResetLevelExit()` at `g_sp_level_exit.cpp:95` clears server state on
  every new level without telling clients.
- `SP_QuickRestart` at `src/game_sp/g_sp_loadgame.cpp:379` checks
  `G_SP_IsGameOver()` or scans entities for `pm_type == 5` at lines 389 to 393.
  A reconnecting slot starts as spectator in `ClientConnect` at
  `src/client_mp/g_client_mp.cpp:434` to 437, so the `pm_type == 5` scan can lose
  its only evidence when players reconnect.
- `ClientBegin` at `src/client_mp/g_client_mp.cpp:522` sends `M 1` only when
  `G_SP_IsGameOver()` is true.
- Client `s_bo1GameOver` in `src/cgame_mp/cg_servercmds_mp.cpp:801` is not reset
  by `CG_Init` in `src/cgame_mp/cg_main_mp.cpp:3031`, `CL_RestartCGame` in
  `src/client_mp/cl_cgame_mp.cpp:1234`, or reconnect. Task 81 adds the shared
  client reset; reuse it and extend it if needed.
- `SV_EmptyResetCheck` at `src/server_mp/sv_main_mp.cpp:1575` returns early
  while `G_SP_IsGameOver()` is true. This was Task 48's zero-player dedicated
  rule and is superseded by this task.

2026-12-15 log evidence: real game overs on `zombie_cod5_sumpf` at lines 62008
and 63474 never log `bo1_gameover: server latch set`. Both R restarts at lines
62472 and 64195 succeed. No reconnect appears while the game-over screen is
active. One client times out at line 62522 and rejoins at lines 62532 and 62552
after the first restart. The three clients disconnect at lines 64248 to 64263
after the second restart, and the empty reset runs at line 64269.

## Scope

1. Reproduce first, headed, with 3 clients on `zombie_cod5_sumpf`:
   - Case A: one client exits to the menu and reconnects while the other two
     stay in game over. The reconnected client sees scoreboard and hint; R from
     any client restarts for all.
   - Case B: all 3 disconnect during game over. Wait more than 2 seconds, then
     join with one client. Expect fresh round 1, no scoreboard, no R press.
   - Case C: all 3 disconnect during game over and one rejoins inside the
     2-second grace. Expect the active game over and working R.
   - Use `bo1_gameover_force` if the real end-game path does not reproduce the
     failure on demand.
2. Make the server game-over state canonical. Set one latch from all real
   triggers (`missionfailed`, `exitlevel`/`ExitLevel`, and the GSC
   intermission/session-state transition). Drive `G_SP_IsGameOver()`,
   `SP_QuickRestart`, `M 1`/`M 0` broadcasts, joiner sync, `map_rotate`
   suppression, and empty-reset behavior from that latch. Keep `pm_type == 5`
   only as a fallback.
3. Broadcast `M 0` on every transition out of game over, including restarts
   that started from `missionfailed`. Ensure the shared client reset clears
   game-over UI on cgame init, same-map restart, and reconnect.
4. Change `SV_EmptyResetCheck` so game over does not block the normal 2-second
   empty reset. Once the last player leaves, reload the map fresh and start
   round 1 for the next join. Keep the wait-for-R-forever rule while at least
   one player remains connected.
5. Update `docs/task48-gameover-r-restart.md` and the Task 48 tests for the new
   empty-server rule. Note the superseded zero-player dedicated behavior.
6. Write `docs/task82-gameover-reconnect-empty.md` with repro before/after,
   root cause, validation, evidence, and limitations.
7. Fill the result section, mark the Task 82 row in `dev/tasks/README.md` DONE,
   and update the top `Current state` block of `handoff.md`.
8. Commit only this task's files on `fix/gameover-map-state` with the detailed
   AGENTS.md commit format. Do not push.

## Validation

- Rebuild Release Windows client and dedicated server, plus WSL Linux dedicated
  per `COMPILING.md` (Task 81 changes are already on this branch).
- Headed Windows clients only. Run on Windows stock `BO1Zombies.exe +set dedicated 1`
  and on WSL Linux dedicated. Do not test LXC.
- Run Cases A, B, and C above on `zombie_cod5_sumpf` with 3 headed clients and
  record logs and screenshots.
- Regression checks:
  - Task 81 map fix still passes a game-over RCON `map` case with 3 clients.
  - Normal game-over R restart with all players connected still waits for R,
    clears the scoreboard, and starts round 1.
  - Listen-host CREATE MATCH smoke for game-over/reconnect/restart behavior.
- Save evidence under `%TEMP%\opencode\task82\` and quote exact PASS/FAIL lines.
  Do not claim a run you did not observe.

## Acceptance

- Case A: reconnected client sees the current scoreboard/hint, R works for all.
- Case B: after all leave and the 2-second empty reset, the next join is fresh
  round 1 with no game-over UI and no R press.
- Case C: reconnect inside the 2-second grace sees game over and R works.
- One canonical server latch drives all game-over checks and broadcasts; no
  transition out of game over leaves a client scoreboard behind.
- Windows stock dedicated and WSL dedicated headed runs pass, plus the
  listen-host smoke and Task 81 regression case.
- Task 48 docs/tests updated; `docs/task82-gameover-reconnect-empty.md`, filled
  result section, DONE registry row, and handoff update present.
- Working tree contains no unrelated changes; `bugs/` stays untouched and
  untracked.

## Out of scope

- Task 81 RCON `map` state reset (already on the branch; do not rewrite it unless
  a regression requires touching it).
- Task 83 dedicated `net_port` bind failure.
- Automatic `map_rotate` or `loadgame_continue`.
- Changing the wait-for-R policy while at least one player stays connected.
- `todos/` files, parked tasks, pushing, or rewriting history.

---

## Result / detailed summary

**DONE (2026-12-17), branch `fix/gameover-map-state` (not pushed).** Full write-up:
`docs/task82-gameover-reconnect-empty.md`.

- Repro before fix (headed 3 clients, `zombie_cod5_sumpf`, Windows stock `+set dedicated 1`):
  Case B failed with no `bo1_empty_reset` while the game-over latch was set, rejoin saw
  flag1/scoreboard/hint and no fresh round; Case C had the same blocked empty timer; Case A
  passed with the forced diagnostic because it set the old latch. Exact pre-fix logs under
  `%TEMP%\opencode\task82\repro-win-caseB\` and `repro-win-caseC\`.
- Canonical latch (`src/game_sp/g_sp_level_exit.{h,cpp}`): set from `missionfailed`
  (`g_scr_sp_players.cpp`), `ExitLevel` (already), and the GSC `sessionstate = "intermission"`
  transition (`g_client_fields.cpp`), plus `bo1_gameover_force` (exact spelling confirmed).
  `G_SP_IsGameOver()` returns the latch; `SP_QuickRestart` keeps `pm_type == 5` only as a
  fallback. `G_SP_SetGameOver(false)` always broadcasts reliable `M 0`; `G_SP_ResetLevelExit`
  also broadcasts/logs `M 0` when it clears a set latch. `map_rotate` suppression, joiner
  sync and empty-reset behaviour all follow the latch.
- Reconnect state (`g_client_mp.cpp`, `g_client_fields.cpp`): a client entering while the
  latch is set is put into `SESS_STATE_INTERMISSION`, and script attempts to set
  playing/dead/spectator are held at intermission while the latch is set, so a reconnected
  client is not a live pistol player under the scoreboard (pre-fix screenshot vs post-fix
  `caseA-reconnected-state-c1.png`). Task 81's shared `CG_BO1ResetGameOverState` remains the
  single cgame UI reset.
- `SV_EmptyResetCheck` (`src/server_mp/sv_main_mp.cpp`): removed the Task 48 game-over early
  return; after the last client leaves the normal 2-second reset reloads the map fresh; while
  any client stays connected wait-for-R-forever is unchanged. Task 48 docs/spec updated to
  mark the zero-player dedicated rule superseded.
- Validation (headed Windows clients, zombie maps only): final runs all PASS — Windows stock
  `t82-win-caseA-final3` 15/15, `t82-win-caseB-final` 8/8, `t82-win-caseC-final4` 14/14,
  `t82-win-rconmap-final` 7/7, `t82-win-rrestart-final` 9/9, `t82-win-listen-final` 16/16,
  `t82-win-extra-final2` 18/18; Wine 10 LXC `t82-wine-caseA-final3` 15/15,
  `t82-wine-caseB-final` 8/8, `t82-wine-caseC-final` 14/14, `t82-wine-rconmap-final` 7/7,
  `t82-wine-rrestart-final` 9/9, `t82-wine-extra-final` 18/18. Case C rejoin measured
  217 ms (Windows) / 733 ms (Wine) from empty-log observation, before the 2 s reset. All
  final server logs 0 `bo1_quickrestart: the game is not over`, 0 `Com_ERROR`, 0 `Bad rcon`,
  0 asserts. Evidence `%TEMP%\opencode\task82\`, harness `82.ps1`. All command input lines
  used `/` through the game client console (`/rcon ...`, `/disconnect`, `/connect`); a probe
  showed raw server console/RCON reject `/status`, so every server command was routed via
  client console `/rcon`.
- Owner observations: `bo1_gameover_force` underground/broken view underneath the scoreboard
  is pre-existing (`CG_CalcViewValues` `pm_type == 5` uses `ps->origin` without view height;
  same on Task 48 and unmodified Task 81 screenshots) and not a Task 82 latch bug; no camera
  change. Reconnected client live-player view fixed as above; non-reconnected clients' view
  unchanged before/after reconnect.
- Crash `20261217-114851-913cafd-dirty-client`: assert `win_localize.cpp(140) localization.language`
  in `Win_GetLanguage` from `DB_LoadXAssets` during startup (0x80000003 at 0x00B274E8). Report
  command line has no harness args and default dvars; our harness client1 kept running and
  passed; the crashing process was a separate no-args/wrong-cwd launch that could not resolve
  `localization.txt`. Pre-existing startup issue, not Task 82 and not the earlier fastfile DB
  crash `20261217-102023` (`DB_LinkXAssetEntry`/material null at 0x006D694F). One-off/not
  reproduced in harness runs; recorded in the write-up, no fix.
- Files: `src/game_sp/g_sp_level_exit.{h,cpp}`, `src/game_sp/g_scr_sp_players.cpp`,
  `src/game/g_client_fields.cpp`, `src/client_mp/g_client_mp.cpp`,
  `src/server_mp/sv_main_mp.cpp`, `docs/task82-gameover-reconnect-empty.md`,
  `docs/task48-gameover-r-restart.md`, Task 48 spec follow-up, Task 82 spec Result,
  `dev/tasks/README.md`, `handoff.md`.
- Limitations: forced `bo1_gameover_force` used for deterministic cases (natural game over
  observed on Wine confirms latch); intermission camera not changed; listen smoke native
  Windows only; crash root cause not fixed.
