# Task 48 - zombie game over: scoreboard, Press R to restart, same-map restart

Status: **DONE** (2026-11-28). Full result below and in
`docs/task48-gameover-r-restart.md`.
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

## Result / detailed summary

Status: **DONE** (2026-11-28). One commit on `main`, **not pushed**.

What happened: zombie game over ran the SP `loadgame_continue` deadline (~5 s) and
`ExitLevel` queued `map_rotate`, which the MP playlist turned into `map mp_array`
(team select). R was client-local (`SP_QuickRestart` -> `SP_LoadGameContinue_f`, with
`Dvar_ResetDvars` / `cl_paused` side effects) and did nothing on a pure client. The
hint dvar defaulted off and drew immediately, with no delay.

Fix: server-side game-over latch (`src/game_sp/g_sp_level_exit.*`) suppresses both
continuations and logs `waiting for R`; `ExitLevel` skips `map_rotate`; `SV_MapRotate_f`
is a backstop that never reaches the playlist while latched. `bo1_mod_quickrestart`
defaults on; `bo1_gameover_hint_delay_ms` defaults 3000 and the exact
`Press R to restart` text is drawn after that delay from the first intermission frame
(scoreboard from frame 0). R now queues a reliable server command
(`bo1_quickrestart`, registered like `fast_restart`) and is handled in
`ClientCommand` before the pm_type 5 gate, so it works on a pure client and restarts
the same map with `fast_restart` and no dvar reset. Dedicated server stays loaded in
intermission (empty-server reset skipped), the latch is replicated as reliable `M 1`
and re-sent to joiners, and `CG_Draw2DInternal` draws intermission for
`pm_type == 5 || gameOverFlag`. Task 49's loading overlay was preserved.

Conditions / validation: incremental Release build
`BO1 47e5c41-dirty 2026-11-28T11:59:39Z Release Win32`, exe 11,623,936 B, SHA-256
`CAA7BB4073DE25CC0D964B94EF2D17A9CCE5178D8431B7FF95354056AE5F38DF`, no new warnings
(`%TEMP%\opencode\t48-build-h.log`). Headless solo (`build\run\task48-headless-final`),
2p host + pure client (`task48-2p-final-*`), dedicated + one joiner
(`task48-ded4-*`) and headed 800x600 with real SendInput R (`task48-headed5`) all
exit 0; logs show the latch, joiner flag, hint after ~3003 ms, no `map_rotate` /
`map mp_array`, `bo1_quickrestart: restarting zombie_cod5_prototype` -> `fast_restart`,
and the flag cleared. JPGs `docs/shots/task48-{headed,headless}-{scoreboard,hint,round1}.jpg`.
Exact commands, log lines, build hash and crash-ledger check are in
`docs/task48-gameover-r-restart.md`.

Limitations: normal QUIT -> main menu remains a separate known issue on the `mp_array`
path (not fixed, not claimed). `start_of_round rn=1` is not printed by this port;
round 1 is evidenced by the headed JPG and fresh game init after `fast_restart`.
`main` not pushed; `todos/findings.md` left untracked.

Follow-up 2026-11-28 (Task 48e): the host QUIT path now queues `disconnect` after the
host popup's `scriptMenuResponse "endround"`, so the host lands on the SP front end; the
client path was already correct, and normal death keeps `Press R to restart`. See
`docs/task48e-quit-host-leave-game.md`.

Follow-up 2026-11-28 (Task 48f): leaving an online private match (`xblive_privatematch 1`)
left the flag set while `Com_LoadFrontEnd_SP` set `onlinegame 0`; the front-end client
then asserted `ValidateGameModes` on the stock private-match invariant. The SP front-end
path now calls `Com_GameMode_ResetGameModes()` before queueing `map frontend`. See
`docs/task48f-private-match-quit-frontend-assert.md`.

Follow-up 2026-12-17 (Task 82): the Task 48 dedicated **zero-player** rule is superseded.
Game over no longer blocks `SV_EmptyResetCheck`; after the last client leaves the normal
2-second empty reset reloads the map fresh and the next join starts round 1 with no
scoreboard/hint. A rejoin inside the 2-second grace still sees game over and R works.
Wait-for-R forever remains while at least one player stays connected. The Task 48
dedicated + one-joiner test (latch held with zero players) is no longer the expected
behaviour; replacement validation is in `docs/task82-gameover-reconnect-empty.md`
(Cases B/C, normal R restart regression on Windows stock and Wine LXC).