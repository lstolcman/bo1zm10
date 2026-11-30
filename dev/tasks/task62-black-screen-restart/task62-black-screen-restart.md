# Task 62 — after the game-over "Press R" restart, all clients stay on a black screen

**Status: DONE 2026-11-30**

Source notes (reference only, do not edit):

- `todos/bugs/server-black-screen-after-gameover-restart.md` — the owner's failing dedicated
  run and its `console_mp.log` timeline ("server failed black screen").
- `todos/bugs/gameover-r-restart-black-screen.md` — the same owner report from 2026-11-29
  (game over → one player presses R → every client black, nothing drawn).

Owner evidence (read only):
`C:\Users\Ryzen3600\Documents\BO1ZombiesServer\bug server failed black screeen\`
(`console_mp.log` 1,194,521 B, `games_mp.log`, `missingasset.csv`, `players\config.cfg`).

## Goal

After a zombie game over, pressing R (the Task 48 `bo1_quickrestart` → `fast_restart`
path) must reload the round in place for the clients that are already in the game. The
restarted level must start its round immediately with those clients:

- no second join window / no `bo1_join_freeze_ms` wait when the clients survived the fast
  restart;
- `all_players_connected` is raised once for the restarted level, so
  `post_all_players_connected` → `difficulty_init` → `round_start` run and the players leave
  the pre-round spectator/freeze state;
- the clients show the world + HUD (not a black frame) and the probes show
  `ss=playing h=100`;
- the normal first-join window on a fresh server is unchanged (a fresh dedicated server
  still has 0 clients when the level arms and must wait for the group), and
  `bo1_expectedplayers` is not lowered;
- the launcher's `bo1_join_freeze_ms 120000` stays as it is; the fix is state-based, not a
  shorter freeze and not "skip the restart".

## Conditions of the owner's failing run

- Dedicated host from `dist\Server Host.hta` with **Dedicated server** ticked; that tick
  adds `+set bo1_join_freeze_ms 120000` (`dist/Server Host.hta:668`).
- Minimum players 1 → `bo1_expectedplayers 1`; `sv_maxclients 10`, `com_maxclients 10`,
  `bo1_late_join_mode 1`; map `zombie_cod5_prototype`; nine clients (`Ryzen3600`,
  `Player 1`..`Player 9`); one machine, 640x480, ultra-low quality.
- Build: `BO1 14c5f83-dirty 2026-11-30T00:03:15Z Debug Win32` (a Debug build).
- Mods on the search path: `mods/_stack`, `mods/task8shots`, `mods/kbcoop`.

## Owner timeline (from `console_mp.log`)

| time | event |
|---|---|
| t=0 | `task8_wait t=0 n=0/1` — join window armed with `freeze_ms=120000` |
| t=52250 | `task8_round start_of_round t=52250 rn=1 n=1` — round 1 starts with the first client alone |
| t=115150..122100 | the other 8 join mid-round: `kbcoop_join_mode ... mode=1 path=immediate` |
| t=141650..188050 | 8 × `bo1_death: ... enter last stand` — the group goes down |
| t=200050 | `task8_probe ... ss=intermission` for every player |
| t≈201800 | `bo1_quickrestart: restarting zombie_cod5_prototype` → `loadgame: TEMPORARY fast map restart` → `==== ShutdownGame (0) ====` → `------- Game Initialization -------` |
| t=201800 | `task8_round arm t=201800`, `task8_spawn begin t=201800 ...`, `task8_probe ... n=0`, `task8_wait t=201800 n=0/1` |
| t=201900 | `task8_join_window open t=201900 n=9/1 freeze_ms=120000` |
| t=201950 | `kbcoop_join_mode t=201950 n=9 mode=1 path=normal` |
| t=211850 | `task8_probe ... ss=spectator o=(0,0,8.125) h=0 al=0` for all nine |
| t=206800..246800 | `task8_wait ... n=9/1 flag=0 window=201900 freeze_ms=120000` every 5 s |
| t=246850 | last line of the log (owner stopped the server 45 s after the restart) |

No `start_of_round` in the restarted level; no `Com_ERROR`, assert or crash folder. The
clients are `CS_ACTIVE` but parked in the pre-round spectator/freeze state — the black frame.

## Root cause analysis

- The fast restart keeps the server-side clients connected (`SV_MapRestart` keeps
  `header.state`, clears `connectState`; `SV_ReconnectClients` then runs `ClientConnect` +
  `SV_ClientEnterWorld` → `ClientBegin` for every `CS_ACTIVE` slot). The clients never
  reconnect from the network.
- `_zombiemode::main()` threads `task8_spawn` (`level.Player_Spawn_func`) and the retail
  `post_all_players_connected()`. `task8_spawn` runs synchronously inside `G_InitGame`
  (`Scr_SP_StartLevelMain`), *before* `SV_ReconnectClients`: measured `n=0` at
  `task8_spawn begin`, then `n=9` at the first 50 ms poll (`t=201900`). The old "players at
  arm time" assumption is therefore wrong — the log is authoritative.
- On the restart, retail `_load_common::all_players_connected()` compares
  `getnumconnectedplayers()` (9) with `getnumexpectedplayers()` (`bo1_expectedplayers 1`);
  they never match, so the flag is never raised by retail. `task8_spawn` opens its join
  window for the first player it sees and then waits the full `freeze` value
  (`bo1_join_freeze_ms 120000`) before its timeout path lowers `bo1_expectedplayers` and
  raises the flag itself (`_shots.gsc:1159-1189`). During that wait every client stays in
  the spectator/black state.
- A restart needs a state marker: level-time or "players appeared quickly" is not reliable
  (a listen host is already connected while a new match loads, and a full map load after
  boot also continues level time).

## Fix design

1. `src/game_mp/g_main_mp.cpp` `G_InitGame`: publish the engine's restart argument to a
   plain server dvar `bo1_level_restart` (`1` = this level was entered by
   `SV_RestartGameProgs`, i.e. `fast_restart`/R; `0` = full map load / first level),
   registered once with flags 0 and set after the not-a-restart dvar reset, before the
   scripts start.
2. `mods/task8shots/maps/task8shots/_shots.gsc` `task8_spawn`: when
   `bo1_level_restart 1`, wait (bounded ~5 s) for the clients carried over by
   `SV_ReconnectClients` to appear in `getplayers()`, log
   `task8_join_window "restart t=... n=.../... freeze_ms=... skipped=1"`, raise
   `all_players_connected` once for the level, and skip the join window / strict wait.
   `bo1_expectedplayers`, `bo1_join_freeze_ms` and the normal first-join path stay
   untouched. If no client comes back (`restart_empty`), fall through to the normal window.
3. Keep the existing timeout path (flag/lowering/`task8_spawned_watch`) exactly as it is for
   the non-restart cases.

## Reproduction / test protocol (Mode A, the owner's shape)

1. Rebuild/stage Release with `dist\_COMPILE_RELEASE.bat` (x86 VS 2022 developer prompt).
   Record exe SHA-256 and `version.txt`.
2. HTA check: `dist\Server Host.hta` dedicated + one `dist\Server Join.hta` client boot and
   connect.
3. Repro: dedicated host from `Server Host.hta` semantics with **Dedicated** ticked
   (`bo1_join_freeze_ms 120000`), minimum players 1, `zombie_cod5_prototype`, 640x480.
   Host alone first, then 8 joiners mid-round (`bo1_late_join_mode 1`, `path=immediate`);
   `/god` on while they load/join, off before the all-die step; let zombies down everyone;
   wait for `ss=intermission`; press **R** on one client with automated SendInput (real
   key) to forward `bo1_quickrestart`.
4. Control first on the current (pre-fix) exe: reproduce the black screen, capture a client
   JPG during the wait, let it run past 120 s once to see whether the round starts when the
   window expires.
5. Fixed exe, same shape: `task8_join_window restart ...` immediately, `start_of_round` in
   the restarted level, probes `ss=playing h=100`, client JPG shows the world (not black),
   no 120 s wait.
6. A/B: fixed run with `+set bo1_join_freeze_ms 20000` and a non-dedicated host (CREATE
   MATCH, host playing). All must start immediately after R.

## Acceptance

- Control reproduces the owner's chain (or the exact `task8_join_window open ... freeze_ms=120000`
  + all-spectator probes) and the fixed run does not.
- Fixed: restarted level logs `task8_join_window restart ...`, then `start_of_round` with
  the already-active clients; all probes `ss=playing h=100`; a client JPG is the world/HUD,
  not black; no re-opened 120 s window.
- 20000 ms and non-dedicated A/B runs start immediately after R.
- Fresh-server first join unchanged (window still waits for the group; `bo1_expectedplayers`
  not lowered).
- No new `Com_ERROR`/assert/crash folder.
- One commit: spec, GSC fix, engine marker, result doc, tracked JPG(s),
  `dev/tasks/README.md`, `handoff.md`, `PROGRESS.md`.

---

## Result / detailed summary

DONE 2026-11-30. Full write-up: `docs/task62-black-screen-restart.md`.

- **The arm-time assumption in this spec was wrong, and the log proved it.** On the
  restart `task8_spawn begin` and the first `task8_probe` both see `n=0`
  (`t=201800` in the owner's log, and the same in every control here); the nine clients
  appear only at the first 50 ms poll (`n=9` at `t=201900`). `_zombiemode::main()` runs
  synchronously inside `G_InitGame` via `Scr_SP_StartLevelMain`, before
  `SV_ReconnectClients` calls `ClientConnect`/`ClientBegin` for the kept slots. So the
  restart cannot be detected from `getplayers()` at arm time (a fresh server and a
  restart both show 0), and a "players appeared quickly" timer would race a genuine
  first join (a listen host is connected while a new match loads).
- **Fix (state, not timing).** `src/game_mp/g_main_mp.cpp` `G_InitGame` publishes
  `bo1_level_restart` = the engine `restart` argument (1 only for
  `SV_RestartGameProgs`/`fast_restart`, 0 for `SV_InitGameProgs`/full map load) before
  the level scripts start. `mods/task8shots/.../_shots.gsc` `task8_spawn`, when the dvar
  is 1, waits (bounded 5 s) for the reconnected batch, logs
  `task8_join_window restart t=... n=.../... freeze_ms=... expected_kept=... skipped=1`,
  raises `all_players_connected` once (`flag_set`, the same call as the existing timeout
  path), and skips the strict/join-window wait. `bo1_expectedplayers`,
  `bo1_join_freeze_ms`, the normal first-join window and the timeout path are unchanged.
- **Control reproduced the owner exactly** (`t62-ctl2`, Task 61 exe, 120000, 6 clients):
  `task8_join_window open t=499200 n=6/1 freeze_ms=120000`; all probes
  `ss=spectator h=0 o=(0,0,8.125)`; `expired t=619200`; `start_of_round t=629450 n=6` —
  121 s after R. A client JPG during the wait is pure black
  (`docs/shots/task62-control-black.jpg`); the post-expiry JPG is the world.
- **Fixed (`t62-fix1`, exe `BA9A4E87...EA6EAA`, 120000, 7 clients):**
  `bo1_level_restart 1`; `task8_join_window restart t=293950 n=7/1 ...
  expected_kept=1 skipped=1`; `task8_wait restart ... flag=1 window=-1 ... skipped=1`;
  `start_of_round t=304200 rn=1 n=7 unfrozen=7 invuln_off=7`; probes `t=303800` all
  `h=100 ss=playing`; world/HUD JPG `docs/shots/task62-fixed-post-restart.jpg`.
- **A/B:** `t62-fix20` (`bo1_join_freeze_ms 20000`) and `t62-mb` (non-dedicated listen
  host, CREATE MATCH + 5 joiners, default 20000) both log
  `task8_join_window restart ... skipped=1` and `start_of_round n=7`/`n=6` with probes
  `ss=playing h=100`; no 120 s window in either.
- **Fresh join unchanged:** level 1 still logs `task8_join_window open t=16000 n=1/1`
  → `closed ... flag=1` with `bo1_level_restart 0` and `bo1_expectedplayers 1`
  (no lowering, no `task8_spawn_timeout`).
- **HTA:** host booted (`Server: zombie_cod5_prototype`, `bo1_level_restart "0"`);
  join client connected (`CL_InitCGame 6.37 s`) and round 1 started with it
  (`task8_probe ... ss=playing h=100`); the host does not log the
  `CS_CLIENTLOADING to CS_ACTIVE` string (known), `launcher_server.json` restored.
- **No `Com_ERROR`/assert/new crash folder** in any run (crashdumps newest
  `20261130-054323-...`, before these runs). Limitations: the machine's intermittent
  client-load stall cost 1-2 clients per run, so the groups were 6-7 rather than the
  owner's 9; the mechanism is count-independent. A full map reload (`bo1_restart_full 1`)
  still takes the normal window.
- **Owner input during the run (`dev/bugs/errrr.png`, kept untouched/unstaged):** the
  headed client Error dialog `server script runtime error ... maps/_gameskill.gsc(577)
  setsaveddvar("player_deathInvulnerableTime", int([[ difficulty_func ]](...)))` is the
  known pre-existing retail difficulty path (`_gameskill.gsc:572/573` and `:577/578`,
  `difficulty_func` undefined), already documented in Task 54/55. It occurs in the
  control (`t62-ctl2`, Task 61 exe) and the fixed runs (`t62-fix1`/`t62-fix20` raw lines
  573/578; `t62-mb` also sets `com_errorMessage` at 572/577 and shows the modal dialog on
  the listen host, `build\run\t62-mb\host-post-restart-round.jpg`). It is non-fatal: the
  server catches it, the round/probes continue, and Mode B still forwarded R and logged
  `start_of_round t=226350 n=6`. It is not new versus Task 60 and is out of scope.