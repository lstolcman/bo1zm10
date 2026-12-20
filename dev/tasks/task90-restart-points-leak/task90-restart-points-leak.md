# Task 90 - previous-session points leak on the HUD after map restart

Status: IN PROGRESS

Branch: create from `main` when starting (for example
`task90-restart-points-leak`)

GitHub issue: none

## Goal

After a zombie map restart in the same server/client processes, the in-game
points HUD must show the new session's starting points (500 for 1-4 players at
normal difficulty) and must not start from any player's previous-session score.

A fresh server/client restart already shows 500. The reported failure is that
after a map restart players see different score numbers that appear to leak
from the previous session. The server-side grant/log in the latest local run
showed `kbcoop_points initial captured ... points=500 players=2` and
`task8_headshots ... s=500 | ... s=500` after a game-over R fast restart, so
first confirm whether the reported leak is in the client HUD or server state.

Focus is zombie maps only. Do not change multiplayer maps.

## Context and initial investigation

Owner report (2026-12-20): after a map restart players do not get the fresh
starting money (the 500 seen after a fresh server restart); they see different
score numbers that seem to carry over from the previous session.

Relevant code and evidence:

- `mods/kbcoop/maps/kbcoop/_kbcoop.gsc` `kbcoop_points_init()` clears
  `level.kbcoop_saved_points` and `level.kbcoop_has_record` on every level
  start; `kbcoop_capture_initial_points()` captures the live grant (500 for
  1-4p on medium). `G_InitGame` in `src/game_mp/g_main_mp.cpp` clears
  `g_clients`, so the normal R/fast restart does not carry the server score
  fields over. The latest local server log from a game-over R restart showed
  `kbcoop_points init`, then `initial captured ... points=500 players=2`, then
  both players at `s=500`.
- Client HUD cache: `src/cgame/cg_sp_hud.cpp` has process-global
  `static int s_scoreBarShown[32];` used by `CG_ScoreBarColumnValue()` to
  animate the displayed points toward the real score. It is never zeroed in
  `CG_Init()` (`src/cgame_mp/cg_main_mp.cpp`) or `CG_MapRestart()`
  (`src/cgame_mp/cg_servercmds_mp.cpp`). On a fast restart the client process
  and cgame stay alive (`CG_MapRestart` runs, not `CG_Init`), so the first HUD
  draw after the restart animates from each player's previous-session score
  down to the new 500. Slow frame rates make the old numbers visible longer.
  Fresh client processes have a zero-initialised array, which matches the
  correct-looking fresh-server case.
- `s_zombietronScoreBar` in the same file is cleared by `CG_Init` through
  `CG_SP_ResetZombietronHud()`, but not by `CG_MapRestart()`.
- `CG_MapRestart()` already resets other per-session UI state (game-over
  state, blur, menus, score order); it simply misses the score-bar caches.

Verify the failure first. If the wrong values appear in server evidence
(`task8_headshots`, `kbcoop_points`, or Tab scoreboard from the server) rather
than only on the HUD, record that evidence and follow the server/restart path
instead of stopping at the HUD cache.

## Scope

- Reproduce first with headed Windows clients and screenshots/logs under
  `%TEMP%\opencode\task90\`.
- Cover these restart paths:
  - game-over R restart (`bo1_quickrestart` -> `fast_restart`, `CG_MapRestart(0)`);
  - RCON `/rcon map_restart` and explicit `map <name>` reload;
  - leaving to the menu and starting a new match in the same client process
    (`CG_Init` path), where applicable.
- Add a small HUD reset helper in `src/cgame/cg_sp_hud.cpp` / `cg_sp_hud.h`
  that clears `s_scoreBarShown` (and `s_scoreBarRows`) for all client slots.
- Call the helper from both `CG_Init()` and `CG_MapRestart()`.
- Also call `CG_SP_ResetZombietronHud(localClientNum)` from `CG_MapRestart()`
  so the zombietron counters follow the same reset rule.
- Keep the fix client-HUD-only unless the probe shows a server-side score
  leak. Do not change `kbcoop` point grant/restore rules, multiplayer maps, or
  unrelated restart behavior.
- If a server-side leak is confirmed, extend the fix along the confirmed
  `kbcoop`/restart path and document why the HUD reset alone was not enough.
- Keep the normal animation behavior after a fresh start (0 -> actual points)
  unless the owner requires the exact value on the very first frame.
- Write `docs/task90-restart-points-leak.md` with what happened, conditions,
  root cause, fix, validation, files/evidence, and limitations.
- Fill the result section below, mark the Task 90 row in `dev/tasks/README.md`
  DONE, and update the top `Current state` block of `handoff.md`.
- Commit only this task's files with the detailed AGENTS.md commit format. Do
  not push.

## Validation

Owner validation rules:

- Zombie maps only; no multiplayer maps.
- Use full `BO1Zombies.exe` natively on Windows (client and
  `+set dedicated 1` server) and, if needed, under Wine 10 on Debian 13 LXC
  `root@192.168.100.113`. Do NOT use WSL, native Linux ELF, or
  `bo1zombies_dedicated.exe`.
- Always prefix command lines sent to game/server with `/` (for example
  `/rcon ...`, `/disconnect`) because unprefixed lines become player chat.
- Headed Windows clients for visual verification, with screenshots and logs
  under `%TEMP%\opencode\task90\`.
- The LXC has limited RAM; leave the production Wine server on UDP 29000
  untouched. Use own run directories/ports and stop only own test processes.
- Do not use `bo1_testclient_*` or `bo1_clientCommands` on the playable headed
  host.

Test plan:

- **Baseline repro first:** two headed clients (or listen host + joiner) on a
  zombie map; let each player earn different points (for example Player 1
  reaches 1000+, Player 2 stays near 500); finish the game; trigger each
  restart path; screenshot the HUD immediately after the first visible spawn
  HUD and again after the round starts.
- Compare three places for every player: server `task8_headshots` /
  `kbcoop_points initial captured` values, the Tab scoreboard points, and the
  HUD points. Baseline expected failure: server and Tab show 500 while the HUD
  starts at the previous-session number and ticks down.
- **After the fix:** repeat the same runs. On first visible HUD, every player
  shows the new 500 (or the normal fresh 0 -> 500 animation), never a
  previous-session number. Confirm after the round starts all three sources
  agree at 500.
- Check full `map` / `map_restart` and a menu/new-match cycle in the same
  client process for the `CG_Init` reset.
- Negative checks: a fresh server and client start still shows 500/0->500
  normally; normal in-game point gains and spending still update the HUD;
  multiplayer is not touched; no new `Com_ERROR`, assert, or crash folder.
- Record exact PASS/FAIL results and screenshots/logs in the write-up. Do not
  claim a run you did not observe.

## Acceptance

- After every tested zombie map restart path, the HUD points never display a
  previous session's score; players get the fresh 500 (normal animation is
  acceptable) and server, Tab scoreboard, and HUD agree.
- The root cause is either the HUD cache (fixed as above) or, if proven
  server-side, the confirmed server path is fixed and documented.
- `docs/task90-restart-points-leak.md`, filled result section, DONE registry
  row, and `handoff.md` state update are present.
- Working tree contains no unrelated changes; `bugs/` stays untouched and
  untracked.

## Out of scope

- Changing starting-money amounts or difficulty tables.
- Persisting points across server restarts or maps (Task 18 / Task 89 behavior).
- Multiplayer maps and non-zombie modes.
- Task 87 single-exe cleanup, Task 88 explosion FX, Task 89 reconnect restore,
  or other queued/untracked work.

---

## Result / detailed summary

DONE 2026-12-20 on branch `task90-restart-points-leak` (start commit `5b9cd10`,
implementation commit `task90: reset score-bar HUD caches on map restart and CG
init`, not pushed).

- Reproduced first on `main` with two headed Windows clients and a stock
  dedicated `BO1Zombies.exe`: after game-over R fast restart, RCON `map_restart`,
  RCON `map zombie_cod5_sumpf`, and `/disconnect` -> new match `/connect`, the
  server always logged `kbcoop_points initial captured ... points=500 players=2`
  and `task8_headshots ... s=500 | ... s=500` (Tab scoreboard 500 / 500), while
  the client HUD score-bar cache (`s_scoreBarShown`) kept the previous 1234 /
  500 values and animated from them (visible stale HUD numbers 633/476, 653/410,
  893/421 etc. with throttled frames; screenshots and memory samples under
  `%TEMP%\opencode\task90\baseline-paths2\` and `baseline-r-slow1\`).
- Root cause: client-only process statics `s_scoreBarShown[32]` and
  `s_scoreBarRows[32]` (`src/cgame/cg_sp_hud.cpp`) were never reset in
  `CG_Init()` or `CG_MapRestart()`; `CG_MapRestart()` also missed
  `CG_SP_ResetZombietronHud(localClientNum)`. Server points grant/restore was
  correct and unchanged.
- Fix: new `CG_SP_ResetScoreBarHud()` clears both arrays for all slots; called
  from `CG_Init()` (`src/cgame_mp/cg_main_mp.cpp`) and `CG_MapRestart()`
  (`src/cgame_mp/cg_servercmds_mp.cpp`), with `CG_SP_ResetZombietronHud()`
  added to `CG_MapRestart()`. Normal 0 -> actual animation is preserved.
- Validation: fixed build (11,853,824 B, SHA-256 `43FBDC65...8081875D`) ran the
  same 4 paths headed with throttled frames: 52 PASS / 0 FAIL (`fixed-paths`),
  every path animated only from fresh 0 toward 500 (never > 500), settled
  500 / 500 on server, Tab and HUD, fresh start and gain (+123 -> 623) /
  spend (-200 -> 423) HUD updates PASS, 0 unexpected `Com_ERROR`, 0 script
  errors, 0 crash/assert files. Full write-up, evidence paths and limitations:
  `docs/task90-restart-points-leak.md`.
