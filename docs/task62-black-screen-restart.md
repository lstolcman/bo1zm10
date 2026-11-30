# Task 62 — game over, R restart: the restarted level starts with the clients that are already in

Status: **DONE** (2026-11-30). Branch `main`, one commit, **not pushed**.

Owner notes promoted (reference only, not edited):
`todos/bugs/server-black-screen-after-gameover-restart.md`,
`todos/bugs/gameover-r-restart-black-screen.md`.

## What happened

After a zombie game over, one player presses R (Task 48: `bo1_quickrestart` →
`fast_restart`). The server reloads the same map with every client still connected
(`==== ShutdownGame (0) ====` → `------- Game Initialization -------`), and then every
client sits on a **black frame**: no world, no HUD beyond a sliver of the spectator
overlay. The owner's log (`Documents\BO1ZombiesServer\bug server failed black screeen\`)
stops 45 s after the restart with nine players `CS_ACTIVE` but parked in the pre-round
spectator state:

```
t=201800  task8_round arm t=201800            (no start_of_round afterwards)
t=201800  task8_spawn begin t=201800 structs=4 func=task8_spawn
t=201800  task8_probe ... n=0 rn=-1
t=201800  task8_wait t=201800 n=0/1 flag=0 window=-1 freeze_ms=120000
t=201900  task8_join_window open t=201900 n=9/1 freeze_ms=120000
t=201950  kbcoop_join_mode t=201950 n=9 mode=1 path=normal
t=211850  task8_probe ... ss=spectator o=(0, 0, 8.125) h=0 al=0
t=206800..246800  task8_wait ... n=9/1 flag=0 window=201900 freeze_ms=120000
```

## Conditions

- Dedicated host from `dist\Server Host.hta` with **Dedicated server** ticked, which adds
  `+set bo1_join_freeze_ms 120000` (`dist/Server Host.hta:668`); minimum players 1
  (`bo1_expectedplayers 1`); `sv_maxclients 10`; `bo1_late_join_mode 1`;
  `zombie_cod5_prototype`; nine clients on one machine, 640x480, ultra-low.
- Owner build `BO1 14c5f83-dirty ... Debug Win32`; the control here ran the Task 61
  Release `dist\game` exe, SHA-256 `DDEF4AB6...B7E1F1`, version
  `cd70545...-dirty`.
- Reproduced control (`build\run\t62-ctl2`): dedicated, `bo1_join_freeze_ms 120000`,
  `bo1_expectedplayers 1`, six clients joined mid-round with `path=immediate`, `/god`
  on during join, off before the deaths, then R on client 3.

## Root cause

A `fast_restart` keeps the server-side clients. `SV_MapRestart`
(`src/server_mp/sv_ccmds_mp.cpp:64-131`) keeps each slot's `header.state`, clears only
`connectState`, then runs `SV_RestartGameProgs` (the new `G_InitGame`, which starts the
level scripts **synchronously** through `Scr_SP_StartLevelMain`,
`src/game_mp/g_main_mp.cpp:1154-1160`) and only afterwards `SV_ReconnectClients`
(`sv_ccmds_mp.cpp:36-61`), which calls `ClientConnect` + `SV_ClientEnterWorld`
(`ClientBegin`) for every `CS_ACTIVE` slot. So the clients never reconnect from the
network, and at `task8_spawn` arm time they are not visible yet: the owner's log shows
`n=0` at `task8_spawn begin` **and** in the control here, then `n=9` at the first 50 ms
poll. The old assumption "players are visible at arm time on a restart" is wrong.

Retail `_load_common::all_players_connected()` (dump `:2597-2615`) raises the gate only
when `getnumconnectedplayers() == getnumexpectedplayers()`. After the restart the nine
clients are connected but `bo1_expectedplayers` is the launcher's minimum-players value
(1 in the owner's run), so 9 != 1 and retail never raises the flag.

`mods/task8shots/.../_shots.gsc` `task8_spawn` then does the only thing left: it opens
the first-join window on the first player it sees (pre-fix `_shots.gsc:1121-1126`) and
waits the whole `bo1_join_freeze_ms` (120 s). Every client stays in the
pre-round spectator/black state until the window expires, and only then does the
timeout path lower `bo1_expectedplayers`, raise `all_players_connected` and start the
round (pre-fix `_shots.gsc:1159-1189`). That is the owner's black screen; the owner
stopped the server at 45 s, long before the 120 s release.

## Fix

Two small, state-based changes; no shorter freeze, no skipped restart, no lowered
`bo1_expectedplayers`, and the normal first-join window is untouched.

1. **Publish the engine's restart state** — `src/game_mp/g_main_mp.cpp` `G_InitGame`,
   after the not-a-restart dvar reset and before `Scr_SP_StartLevelMain`:
   `bo1_level_restart` (int 0..1, flags 0) is set to `restart`, which is 1 only for
   `SV_RestartGameProgs` (`fast_restart`: the game-over R path, console `fast_restart`)
   and 0 for `SV_InitGameProgs` (first level, empty-server `map` reset, `map`/`devmap`).
   The level scripts can read it on the same frame; a map load with a listen host
   connected is still `restart 0`.
2. **Skip the join window once per restarted level** —
   `mods/task8shots/maps/task8shots/_shots.gsc` `task8_spawn`: when
   `bo1_level_restart != 0`, it waits (bounded 5 s) for the `SV_ReconnectClients` batch
   to appear in `getplayers()`, takes one more 100 ms poll so the whole batch is in,
   logs
   `task8_join_window restart t=... n=.../... freeze_ms=... expected_kept=... skipped=1`,
   raises `all_players_connected` once for this level (`flag_set`, the same call the
   existing timeout path uses at `_shots.gsc:1189`) and skips the strict/join-window
   wait. If no client comes back it logs `task8_join_window restart_empty` and falls
   through to the normal window. The `task8_spawn_timeout` path, the strict gate and
   the placement code are unchanged.

`flag_set` is the same notify-like level flag retail polls; `post_all_players_connected`
→ `difficulty_init` (starting points per player) → `round_start` then run with the
group that is already in, and `task8_round_watch` unfreezes them at `start_of_round`.

## Validation

All runs headed 640x480, `zombie_cod5_prototype` (`t62-mb`: `zombie_theater` via
CREATE MATCH), dedicated except `t62-mb`, `/god` typed as `god` in each client console
(`]god` echo counted per client, on then off) — the console has no `/` command prefix,
`/god` is forwarded verbatim as an unknown command.

| run | what | result |
|---|---|---|
| `t62-ctl2` | **control**, Task 61 exe `DDEF4AB6...B7E1F1`, freeze 120000, 6 clients | `task8_join_window open t=499200 n=6/1 freeze_ms=120000`; probes `t=509150..619150` all `ss=spectator h=0 o=(0,0,8.125)`; `task8_wait ... flag=0 window=499200` every 5 s; black client frame `docs/shots/task62-control-black.jpg`; `task8_join_window expired t=619200`; `task8_round start_of_round t=629450 rn=1 n=6 unfrozen=6 invuln_off=6` — the window release, 121 s after R, then the world (`c-primary-post-restart-round.jpg`). This is the owner's chain and proves the 120 s freeze is the delay. |
| `t62-fix1` | **fixed**, exe `BA9A4E87...EA6EAA`, freeze 120000, 7 clients | `bo1_level_restart 1`; `task8_join_window restart t=293950 n=7/1 freeze_ms=120000 expected_kept=1 skipped=1`; `task8_wait restart ... flag=1 window=-1 skipped=1`; `task8_spawn t=293950 n=7`; `kbcoop_join_mode t=295400 n=7 mode=1 path=normal`; probes `t=303800` all `h=100 ss=playing`; `task8_round start_of_round t=304200 rn=1 n=7 unfrozen=7 invuln_off=7` (~10 s after R, no 120 s window); world/HUD frame `docs/shots/task62-fixed-post-restart.jpg`. |
| `t62-fix20` | fixed, `+set bo1_join_freeze_ms 20000`, 7 clients | same chain: `task8_join_window restart t=294650 n=7/1 freeze_ms=20000 ... skipped=1`; `start_of_round t=304900 n=7`; probes `t=304500` all `ss=playing h=100`. |
| `t62-mb` | fixed, **non-dedicated** listen host via CREATE MATCH (no `bo1_join_freeze_ms`, default 20000), host + 5 joiners | `task8_join_window restart t=216100 n=6/1 freeze_ms=20000 ... skipped=1`; `start_of_round t=226350 n=6`; probes `t=225950` all `ss=playing h=100`; host JPGs `host-post-restart-early/round/playing.jpg`. |
| `t62-hta` | HTA smoke on the fixed exe | `dist\Server Host.hta` dedicated booted `Server: zombie_cod5_prototype`, `bo1_level_restart "0"`; `dist\Server Join.hta` connected (`CS_CONNECTED → CS_CLIENTLOADING`, `CL_InitCGame 6.37 s`) and the server started round 1 with it (`task8_join_window open t=21450 n=1/1` → `closed`; `start_of_round t=31750 n=1`; `task8_probe ... ss=playing h=100`). Known: the host never logs the `CS_CLIENTLOADING to CS_ACTIVE` string (the probe/round is the world-entry evidence); `launcher_server.json` restored. |
| fresh-join check | fixed `t62-fix1` level 1 and `t62-hta` | `bo1_level_restart 0`; the normal window still opens and closes on the first active client (`task8_join_window open t=16000 n=1/1` → `closed ... flag=1`); `bo1_expectedplayers` stays `1`; no `task8_spawn_timeout` lowering. |

- No `Com_ERROR` in any host or client log of the four runs; no `ASSERT`; no new
  crash-report folder (`Documents\BO1Zombies\crashdumps` newest is
  `20261130-054323-adf3293-dirty-client`, before these runs). The remaining
  `script runtime error` lines are the known `_zombiemode.gsc` stats/leaderboard
  (5741/5761/5896) and `_gameskill` game-over classes.
- Exe/stage: Release rebuilt with `dist\_COMPILE_RELEASE.bat` from an x86 VS 2022
  prompt (git on `PATH` for `version.txt`); `dist\game` exe
  `BA9A4E8715488E5F27B6B924FA02E01FD83E875735592246F567590F16EA6EAA`,
  `version.txt` `d646acc27313dc9c05d4b0f0afb88a83142fd489-dirty` (Release).

## Evidence paths

- Logs: `%TEMP%\opencode\t62-{ctl2,fix1,fix20,mb,hta}-*`; run folders
  `build\run\t62-{ctl,ctl1,ctl2,fix1,fix20,mb,hta}` (per-client `main\console_mp.log`
  and JPGs); harnesses `%TEMP%\opencode\t62-{restart,hta,modeb}.ps1`.
- Tracked JPGs: `docs/shots/task62-control-black.jpg` (control, +8 s after R: pure
  black client frame), `docs/shots/task62-fixed-post-restart.jpg` (fixed, +8 s after R:
  world + HUD, players already respawned).
- Control JPGs: `build\run\t62-ctl2\c-primary-post-restart-early.jpg` (black),
  `c-primary-post-restart-round.jpg` (world after the 120 s release). Fixed:
  `build\run\t62-fix1\c-primary-post-restart-{early,round,playing}.jpg`.

## Owner input during the run: the `_gameskill.gsc(577)` client Error dialog

Mid-run the owner attached `dev/bugs/errrr.png` (2026-11-30 09:34:58; kept
untouched and **not staged**): a headed `d646acc-dirty` client dialog
`server script runtime error ... maps/_gameskill.gsc(577) setsaveddvar("player_deathInvulnerableTime", int([[ difficulty_func ]](...)))`.

- **Classification: known pre-existing retail difficulty path, not the black-screen
  cause.** `_gameskill.gsc:572/573` (`player_damageMultiplier`) and `:577/578`
  (`player_deathInvulnerableTime`) call `[[ difficulty_func ]]`, which is undefined in
  this port (called from `common_scripts/utility.gsc:1391`); documented in
  `docs/task54-balanced-spawn-placement.md:145-146` and
  `docs/task55-strict-wait.md:148-149` as 6-12 lines per real round start on unmodified
  HEAD. Neither Task 61's reveal/CONN gate nor this task touches it.
- **It is present in both the control and the fixed runs here.** The raw
  `script runtime error` lines at `maps/_gameskill.gsc` line 573 and 578 occur 3+3
  times in `t62-ctl2` (Task 61 control exe), `t62-fix1`, `t62-fix20` and `t62-mb`.
  On a **dedicated** server they stay in the server log; a pure client gets no dialog.
  On the **non-dedicated** Mode B host the same errors also set the client
  `com_errorMessage` (`t62-mb` host log line 32231 `maps/_gameskill.gsc(572)`, line
  32271 `maps/_gameskill.gsc(577) setsaveddvar("player_deathInvulnerableTime" ...)`),
  and the modal Error dialog is visible in
  `build\run\t62-mb\host-post-restart-round.jpg` — the same dialog as the owner's
  screenshot.
- **Non-fatal and did not block the run.** The server catches the exception
  (`caught script exception`) and continues; the same log keeps logging
  `task8_probe ... ss=playing`. The Mode B run still pressed R
  (`host R forward: True`), logged `task8_join_window restart t=216100 ...` and
  `start_of_round t=226350 rn=1 n=6`, and the probes were `ss=playing h=100`. The
  dialog stayed on the host window in the later JPGs; no dismissal was needed and no
  restart evidence depends on it (the fixed acceptance JPG is from the dedicated
  client, which never shows the dialog).
- **No regression against Task 60:** the same class is already in the Task 61 control
  exe log (`t62-ctl2`, 573/578) and in the unmodified-HEAD runs cited by Task 54.
  Task 62 changes no `_gameskill` or difficulty code; this stays a documented
  pre-existing issue and is out of scope.

## Limitations / leftovers

- The report is intermittent only in how many clients are in the game: this machine's
  known client-load stall (`CL_InitCGame` finishes, then never `CS_ACTIVE`) cost one or
  two clients per run; the harness killed a stalled client and continued. The reproduced
  group was 6-7 clients, not the owner's 9; the mechanism and the fix do not depend on
  the count (the restart carries every slot that reached `CON_CONNECTED`).
- The restarted level takes ~10 s from `task8_spawn begin` to `start_of_round` on this
  machine (the map re-init `Hitch`/asset reload); before the fix the same point was
  reached only after `bo1_join_freeze_ms`. The clients draw the world once the round
  starts; the `+8 s` fixed JPG already shows the world because the spawn happens before
  `start_of_round`.
- `bo1_restart_full 1` (a full `map` reload instead of `fast_restart`) still takes the
  normal join window: `restart = 0` there and the clients are reconnected from scratch.
- The `bo1_level_restart` dvar is published for every `G_InitGame` (harmless in MP); it
  is 1 only on `SV_RestartGameProgs`, so a console `fast_restart` mid-level also skips
  the window with the clients that are in, which is the intended state.
- No fix for the client-load stall or the owner's Debug-build rawfile errors
  (`shock/zombie_death.shock`); unrelated to this state bug.
