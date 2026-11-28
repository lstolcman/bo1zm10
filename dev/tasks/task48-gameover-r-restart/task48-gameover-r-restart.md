# Task 48 - zombie game over: scoreboard, Press R to restart, same-map restart

Status: **TO BE STARTED** (2026-11-28).
Repo: `C:\dev\projects\github\bo1zm10`

Source: extracted from the `PLAN.md` entry 48 during the doc-only task
registry migration (2026-11-28). This file is now the authoritative spec;
`PLAN.md` no longer carries task specs or status.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md` and the
"Current state" block of `handoff.md` before editing. Do only this task; the
queue and dependency order are in `dev/tasks/README.md`.

**Task 48 - zombie game over: scoreboard, "Press R to restart", same-map
restart, no next map** (**TO BE STARTED**, 2026-11-28). Owner report: after a
zombie map is game over the scoreboard shows, but the ported game-over path
waits ~5 s and then runs the MP rotation into `mp_array` (a "next map").
Wanted: scoreboard, a ~3 s wait, then the "Press R to restart" hint; R
restarts the SAME map with the same settings and **no next map is ever
executed** (the private match lobby has only one game). Must work in zombie
solo and zombie online (private match co-op), and be future-proof for a
dedicated server, including a server with no players where a joining player
sees the scoreboard + hint and R starts the game.

**Confirmed decisions (owner, 2026-11-28):** wait for R indefinitely
(suppress the auto-restart); hint-delay dvar default **3000 ms** (not 5000);
keep the existing text `"Press R to restart"`; `bo1_mod_quickrestart`
**default on**; implement and verify the dedicated-server case (a real
dedicated path exists: `+set dedicated 1` / `tools/headless.ps1` without
`-Client`). `bo1_expectedplayers` defaults to **1**
(`src/qcommon/common.cpp:2377`), so one joining player is enough to see the
hint and restart.

**Current code (read-only findings):**
- `src/cgame/cg_sp_hud.cpp:1206-1238` `CG_SP_DrawIntermission` already draws
  the scoreboard and the hint, but only when `bo1_mod_quickrestart` is
  enabled (dvar defaults off; only `tools/mod-launcher.hta:135,194` sets it).
  Called from `src/cgame_mp/cg_draw_mp.cpp:451-461` on `pm_type == 5`;
  shown immediately, no delay gate.
- `src/client/cl_keys.cpp:1845-1857,2153-2154` routes a `+reload` key after
  game over to `SP_QuickRestart`.
- `src/game_sp/g_sp_loadgame.cpp:363-427`: `SP_QuickRestart` checks dvar +
  `G_SP_IsSPLevel()` (true for every zombie level, dedicated/online included,
  `src/qcommon/common.cpp:365-370`) + `sv_running` + game over (`g_reloading`
  or any client `pm_type 5`), then `SP_LoadGameContinue_f` ->
  `SP_TemporaryReloadMap` (`:101-141`) -> `fast_restart` (same map, keeps
  zones) or `devmap/map` if `bo1_restart_full 1`. `bo1_quickrestart` is
  registered local-only, so R on a pure client is not server-authoritative.
- `src/game_sp/g_scr_sp_players.cpp:44-69` `missionfailed` sets
  `g_deathDelay` 4000 + 1000 = ~5000 ms;
  `src/game_sp/g_sp_level_exit.cpp:117-121` fires `loadgame_continue` ->
  same-map auto-restart.
- `src/game_mp/g_main_mp.cpp:2723-2734` `ExitLevel` (GSC `end_game` ->
  `exitlevel()`) queues `map_rotate`; `src/server_mp/sv_ccmds_mp.cpp:515-639`
  `SV_MapRotate_f` uses playlist rotation -> `map mp_array` (MP team
  select). This is the unwanted "next map".
- `src/server_mp/sv_ccmds_mp.cpp:245-246` shows the client+server command
  registration pattern (`fast_restart`) used to forward R to the server.

**Steps:**
1. Default `bo1_mod_quickrestart` on (`g_sp_loadgame.cpp:367`), still gated
   to zombies, dvar can disable it. Keep the hint text unchanged.
2. Suppress both auto-transitions in zombie game-over state:
   `G_SP_CheckLevelExit` (`g_sp_level_exit.cpp:117-121`) does not queue
   `loadgame_continue` from `g_spLevelExit.loadGameTime` (clear the deadline,
   log); `ExitLevel` (`g_main_mp.cpp:2723`) skips
   `Cbuf_AddText("map_rotate")` and the `CON_CONNECTING` loop and logs
   `waiting for R (no map_rotate)`; backstop in `SV_MapRotate_f`
   (`sv_ccmds_mp.cpp:515`) logs and returns before playlist logic. No
   `mp_array` at game over. Reject "set `sv_mapRotation` to the current
   map": that auto-restarts and the hint would never be seen.
3. Add dvar `bo1_gameover_hint_delay_ms` default **3000**; in
   `CG_SP_DrawIntermission` latch the first intermission frame per local
   client and draw the hint only after the delay (scoreboard from frame 0).
4. Make R server-authoritative: register `bo1_quickrestart` as a server
   command (same pattern as `fast_restart`, `sv_ccmds_mp.cpp:245-246`) and
   change `CL_ModQuickRestartKey` (`cl_keys.cpp:1847`) to forward the request
   to the server instead of running client-local `SP_LoadGameContinue_f`
   with its `Dvar_ResetDvars`/`cl_paused` side effects. Same map, same
   settings.
5. Dedicated server: keep the server loaded in intermission; verify a late
   joiner. kbcoop calls `spawnSpectator()` for a joiner after
   `level.kbcoop_started` (`mods/kbcoop/maps/kbcoop/_kbcoop.gsc:56-74`), so
   they may not be `pm_type 5` and would miss the screen; first try to put
   them into intermission server-side, and if that is not clean, network a
   "game over" flag to clients (reliable server command handled in
   `src/cgame_mp/cg_servercmds_mp.cpp`) and let `CG_Draw2DInternal` draw the
   intermission when `pm_type == 5 || gameOverFlag`, initializing the score
   fade for that case. With `bo1_expectedplayers 1` one joined player sees
   the hint and R starts the game for everyone.

**Verification (headless first, then headed 800x600):** solo, 2p host+pure
client, and dedicated+client. Force game over with the existing replay/
`missionfailed` probe or a new diagnostic `bo1_gameover_force 1`. Assert in
logs: no `map_rotate`/`map mp_array`, the "waiting for R" lines, hint only
after 3000 ms, R -> `bo1_quickrestart: restarting <map>` -> `fast_restart` ->
`Server: <same map>` -> `start_of_round rn=1`. Dedicated case: game over with
zero players -> one client joins -> scoreboard + hint -> R restarts for all.
Headed JPGs: scoreboard before the hint, hint visible after 3 s, round 1
after R, and no MP team-select screen. Incremental Release build; record
banner and check for new warnings.

Evidence: `docs/task48-gameover-r-restart.md`, `docs/shots/task48-*.jpg`
(800x600, plus `%TEMP%\opencode` copies), logs under `build\run\task48-*`,
`handoff.md` and `PROGRESS.md` updated; one detailed commit message then
push to origin.

---

## Result / detailed summary (fill after implementation)

Status: **TO BE STARTED**.