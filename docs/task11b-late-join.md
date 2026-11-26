# Task 11b — dedicated-server late join, join window and empty reset (Part A)

**Status (2026-11-26): Part A DONE. Part B (GUID/HWID mid-game restore, cvar on/off,
per identity) is NOT TESTED — it is blocked on Task 18 (points persistence) and must be
run after it.** Task 20 (full build) and Task 21 (packaging) remain on hold.

This task proves the dedicated server can start a clean game for an empty server, give a
joining group a short window, start everyone inside that window in round 1, let later
joiners spectate and spawn next round, never leave a no-GUID late joiner at 0 money, and
never leak a previous game's round or scores into the next game.

## What changed

| area | file | change |
|---|---|---|
| empty-server reset | `src/server_mp/sv_main_mp.cpp` (`SV_EmptyResetCheck`, called from `SV_Frame`) | Dedicated server only: after the last client leaves, wait `bo1_empty_reset_delay_ms` (default 2000), then queue `map <mapname>` through the normal command buffer. The map reload is a fresh level: round 1, `difficulty_init` grant, no old points/kills/headshots. `bo1_empty_reset 0` disables it. Logs `bo1_empty_reset: ...`. |
| first-join window | `mods/task8shots/maps/task8shots/_shots.gsc` (`task8_spawn`) | `bo1_join_freeze_ms` (default **20000**) starts when the first player is in the empty server. If the expected group fills first, retail `all_players_connected` still starts at once; otherwise the window expires and round 1 starts with the connected players. Logs `task8_join_window open/expired/closed/legacy_timeout`. One player alone never deadlocks. |
| expected-size restore | same file | After the window/timeout lowers `bo1_expectedplayers` to the connected count, the code now restores the configured value immediately (`restore_expected`). Without this the next game after an empty reset would start as soon as one client connected and every other player would be a late joiner. |
| no-GUID late-join money | `mods/kbcoop/maps/kbcoop/_kbcoop.gsc` (`kbcoop_apply_join_points`) | New server cvar `bo1_late_join_initial_score`: positive value overrides the late-join grant (`source=initial-cvar`); unset/0/-1 uses the value `difficulty_init` actually captured (`source=initial`, 500 at 1-2 players, 3000 at 9 in these runs); a saved session record still wins (`source=restore`) for Task 8/18. Never grants 0 to a no-record joiner; logs the cvar and value. |
| test evidence | `mods/task11ded/maps/task11ded/_task11ded.gsc` | Test-only `task11b_scores` at every round boundary, `task11b_earn` (one script `DoDamage` kill attributed to a player, exercising the retail kill-score path), spectator-state waiting shot, and a post-spawn scoreboard shot. Inert unless `task11_kill_zombies 1`; normal play stays `fs_mods kbcoop,task8shots`. |

No GUID/HWID persistence was added. `kbcoop_player_key()` is still the display name; Task 18
owns the real identity and the restore cvar.

## Per-scenario results (Part A)

| # | scenario | run / host log | server state and timing | round | score source / value | window | result |
|---|---|---|---|---|---|---|---|
| 1 | game with earned points, empty server, reset | `t11b-reset-055603` | 1 client; round 1; `task11b_earn ... before=500 after=550 kills=1`; client autoquit; `bo1_empty_reset: empty for 2000 ms; restarting 'zombie_cod5_prototype'` | game 1 rn=1; game 2 rn=1 n=2 | game 2 `s=500` both (not the earned 550); `initial captured points=500 players=2` | 20000 ms | **PASS** |
| 2 | one player, ~20 s window, no deadlock | `t11b-reset-055603` (and `t11b-solo-055255`) | `task8_join_window open t=15900 n=1/10 freeze_ms=20000` -> `expired t=35900 ... flag=0`; `task8_round start_of_round t=46150 rn=1 n=1` | rn=1 n=1 | `task11b_scores ... Player 1 s=500`; `kbcoop_points initial captured ... points=500 players=1` | 20000 ms (exact 20,000 ms) | **PASS** |
| 3 | 2 players inside the window | `t11b-two-055941` | both clients launched 0.9 s apart; `open t=17700 n=1/10`, `expired t=37700 n=2/10`; `task8_round t=47950 rn=1 n=2 unfrozen=2` | rn=1 n=2 | `s=500` Player 1 and 2 | 20000 ms | **PASS** |
| 4 | joins after round 1 -> spectator -> next round | `t11b-two-055941` | Player 3 connected at `t=97450`; `late_join ... ss=spectator ... score=0`; no mid-round spawn; `end_of_round t=117950 rn=1 ec=0`; `late_spawn t=117950 ... ss=playing ... score=500`; `start_of_round t=130450 rn=2 n=3` | rn=1 -> rn=2 n=3 | `kbcoop_points apply ... source=initial points=500` | 20000 ms | **PASS** |
| 5a | no-GUID late join gets the captured initial money | `t11b-two-055941` | same as #4 | rn=2 n=3 | `source=initial points=500 cvar=0`; not 0 | 20000 ms | **PASS** |
| 5b | cvar override changes the amount | `t11b-cvar-060239` | same shape, server started with `+set bo1_late_join_initial_score 1234`; `late_join t=97600`; `late_spawn t=118600 ... score=1234`; round 2 n=3 | rn=1 -> rn=2 | `kbcoop_points apply t=97900 ... source=initial-cvar points=1234 cvar=1234`; round-2 score `Player 3 s=1234`, Players 1/2 `s=500` | 20000 ms | **PASS** |
| 6 | GUID/HWID mid-game restore, cvar on/off, per identity | — | — | — | — | — | **NOT TESTED — Part B, after Task 18** |
| 7 | empty again -> next game initial scores, not the previous game's | `t11b-reset-055603` | after the 1p game (500 -> 550 earned) the last player leaves; `bo1_empty_reset` restarts; new 2p game `start_of_round t=167150 rn=1 n=2` and `s=500/500`; a second earned kill is also `before=500 after=550` | rn=1 n=2 (new level) | `s=500` both; `initial captured points=500 players=2` | 20000 ms | **PASS** |
| 8a | repeat at 2 players | `t11b-two-055941` | window/late/score as #3-#5 | rn=1 n=2, rn=2 n=3 | `s=500`, `source=initial` | 20000 ms | **PASS** |
| 8b | repeat at 10 players (9 + late 10th) | `t11b-ten-060921` | `open t=22850 n=1/9 freeze_ms=120000`; `closed t=36950 n=9/9 flag=1` (retail group filled); `start_of_round t=47200 rn=1 n=9`; Player 10 late at `t=66950` spectator; `end_of_round t=87200`; `late_spawn ... score=3000`; `start_of_round t=99700 rn=2 n=10` | rn=1 n=9 -> rn=2 n=10 | `source=initial points=3000 cvar=0`; all ten rows `s=3000` | 120000 ms (configured; 20 s default needs more time than 10 renderer clients take on one PC) | **PASS** |
| 8c | empty reset after 10 players | `t11b-ten-062023` | all ten clients stopped; `bo1_empty_reset: empty for 2000 ms; restarting 'zombie_cod5_prototype'`; a fresh map loaded (`task8_spawn begin` after the reset) | new level, round 1 pending | fresh map (no old score table logged) | 120000 ms | **PASS** (reset); the fresh 2p round after it did not start in this run because one client load flaked |

The JPG `docs/shots/task11b-late-join.jpg` (800x600, **119,500 B**) is from the
`t11b-ten-060921` late joiner: the **10-row scoreboard** (`Player 1`..`Player 10`, 3000
points) over the Nacht spectator view, with **`SPECTATING` / `Player 2` / `Press SPACE for
3rd person view`** — the running-game late-join state, before the next round. Working copy:
`%TEMP%\opencode\task11b-late-join.jpg`.

## Exact evidence lines

### Empty reset + earned points + fresh initial scores (`t11b-reset-055603`)

```
dvar set task8_join_window open t=15900 n=1/10 freeze_ms=20000
dvar set task8_join_window expired t=35900 opened=15900 n=1/10 freeze_ms=20000 flag=0
dvar set task8_spawn_timeout t=35900 expected=10 n=1 ... window_start=15900 freeze_ms=20000 restore_expected=10
dvar set task8_spawn_timeout restored_expected t=35900 value=10 n=1
dvar set task11b_scores ... event=start_of_round rn=1 n=1 | Player 1 s=500 k=0 hs=0
dvar set task8_round start_of_round t=46150 rn=1 n=1 unfrozen=1
dvar set task11b_earn t=51650 player=Player 1 result=kill before=500 after=550 kills=1
bo1_empty_reset: server is empty; restarting in 2000 ms
bo1_empty_reset: empty for 2000 ms; restarting 'zombie_cod5_prototype' for a fresh game
dvar set task8_join_window open t=136900 n=1/10 freeze_ms=20000
dvar set task8_join_window expired t=156900 opened=136900 n=2/10 freeze_ms=20000 flag=0
dvar set task11b_scores ... event=start_of_round rn=1 n=2 | Player 1 s=500 k=0 hs=0 | Player 2 s=500 k=0 hs=0
dvar set task8_round start_of_round t=167150 rn=1 n=2 unfrozen=2
```

### One player, 20 s window (`t11b-solo-055255`)

```
dvar set task8_join_window open t=15950 n=1/10 freeze_ms=20000
dvar set task8_join_window expired t=35950 opened=15950 n=1/10 freeze_ms=20000 flag=0
dvar set task8_round start_of_round t=46200 rn=1 n=1 unfrozen=1
dvar set task11b_scores ... event=start_of_round rn=1 n=1 | Player 1 s=500 k=0 hs=0
```

### Two inside the window, late joiner, next round (`t11b-two-055941`)

```
dvar set task8_join_window open t=17700 n=1/10 freeze_ms=20000
dvar set task8_join_window expired t=37700 opened=17700 n=2/10 freeze_ms=20000 flag=0
dvar set task8_round start_of_round t=47950 rn=1 n=2 unfrozen=2
dvar set task11_status late_join t=97450 player=Player 3 ss=spectator h=100 o=(0, 304, 1.125) score=0
dvar set kbcoop_points apply t=97900 player=Player 3 key=Player 3 source=initial points=500 cvar=0
dvar set task11_status end_of_round t=117950 rn=1 ec=0
dvar set task11_status late_spawn t=117950 player=Player 3 ss=playing h=100 al=1 score=500
dvar set task8_round start_of_round t=130450 rn=2 n=3 unfrozen=3
```

### Cvar override (`t11b-cvar-060239`)

```
dvar set kbcoop_points apply t=97900 player=Player 3 key=Player 3 source=initial-cvar points=1234 cvar=1234
dvar set task11_status late_spawn t=118600 player=Player 3 ss=playing h=100 al=1 score=1234
dvar set task11b_scores ... event=start_of_round rn=2 n=3 | Player 1 s=500 ... | Player 2 s=500 ... | Player 3 s=1234 ...
```

### Ten players (`t11b-ten-060921`)

```
dvar set task8_join_window open t=22850 n=1/9 freeze_ms=120000
dvar set task8_join_window closed t=36950 opened=22850 n=9/9 freeze_ms=120000 flag=1
dvar set task11b_scores ... event=start_of_round rn=1 n=9 | Player 1 s=3000 ... | Player 9 s=3000
dvar set task8_round start_of_round t=47200 rn=1 n=9 unfrozen=9
dvar set kbcoop_points initial captured t=37450 points=3000 players=9
dvar set task11_status late_join t=66950 player=Player 10 ss=spectator h=100 ... score=0
dvar set kbcoop_points apply t=67400 player=Player 10 key=Player 10 source=initial points=3000 cvar=0
dvar set task11_status late_spawn t=87200 player=Player 10 ss=playing h=100 al=1 score=3000
dvar set task8_round start_of_round t=99700 rn=2 n=10 unfrozen=10
```

## Investigation: what the server did before the fix

`SV_Frame` only advances the server frame; nothing restarted the map when the last client
left. The zombie level's GSC, round, `level.kbcoop_started` and the score fields stayed in
memory, so the next connect was a late joiner in the old game. The control attempt
`t11b-control-061619` set `bo1_empty_reset 0`, ran two players to round 1, stopped both,
and connected a third client into the **same level**: no `bo1_empty_reset` line, no new
`task8_spawn`/`start_of_round rn=1`, and no new `kbcoop_points initial captured`. The
third client's own load flaked before the late-join grant, but the server-side absence of
a reset is visible in that log. With `bo1_empty_reset 1` (default), every tested run logs
`bo1_empty_reset: empty for 2000 ms; restarting ...` and the next game starts at round 1
with the fresh initial score.

## Why 120 s for the ten-player window

The default `bo1_join_freeze_ms 20000` was exercised at 1 and 2 players (exact 20,000 ms
gap between the `open` and `expired` lines). Ten renderer clients on this one machine need
longer to load; the ten-player run used the same cvar with 120000 ms. The retail
`all_players_connected` flag still closed the window early when all 9 expected clients
were in (`closed t=36950 n=9/9`), so the longer limit only covers a slow/missing client.
The window is configurable by design; a production server with a smaller group can keep
20 s. A Task 8/9/11-style rerun that needs the old "wait for every client" timer can set
`bo1_join_freeze_ms 0` (legacy `task8_connect_timeout_ms`, restarted on each join) or a
larger value such as `120000`; the default 20 s intentionally starts the round sooner.

## Limitations / notes

- **Part B is not implemented and not tested.** GUID/HWID capture, the
  `bo1_restore_points_on_reconnect` cvar, and per-identity restore need Task 18. A
  reconnect in these runs still uses the Task 8 session record (name-keyed) or the new
  initial-money path; it was not the subject of this task.
- **Client load flakes remain** (the pre-existing Task 7/9 class). `t11b-ten-062023`
  timed out Player 10 in `CS_CLIENTLOADING` (`Timing out client #9(Player 10), state was
  4`), and one `t11b-ten-060536` run had only 8/9 initial clients. The clean late-join
  evidence is `t11b-ten-060921`; the clean empty-reset-after-10 evidence is
  `t11b-ten-062023`. No server assert/`Com_ERROR` occurred in any evidence run.
- **The ten-player run's open/close used 120 s**, not the 20 s default; see above.
- **No separate dedicated executable** was added; the reset is in the existing dedicated
  path (`BO1Zombies.exe +set dedicated 1`, `tools\headless.ps1` without `-Client`).
- **The test mods are test-only.** Normal play keeps `fs_mods kbcoop,task8shots`; the
  round cleaner/evidence in `mods/task11ded` is inert unless `task11_kill_zombies 1`.
- The scripted kill in `task11b_earn` is a test stand-in for a mouse kill: it applies
  `DoDamage` with the player as attacker, and the score change is the retail
  `auto_adjust_enemy_died` path (500 -> 550, kills=1), not a test constant.

## Evidence paths

Host logs (working copies):

- `%TEMP%\opencode\t11b-reset-055603-host.log` — scenarios 1, 2, 7 (1p -> empty reset -> 2p)
- `%TEMP%\opencode\t11b-solo-055255-host.log` — scenario 2 clean
- `%TEMP%\opencode\t11b-two-055941-host.log` — scenarios 3, 4, 5a, 8a
- `%TEMP%\opencode\t11b-cvar-060239-host.log` — scenario 5b
- `%TEMP%\opencode\t11b-ten-060921-host.log` — scenarios 8b (9 + late 10)
- `%TEMP%\opencode\t11b-ten-062023-host.log` — scenario 8c (empty reset after 10)
- `%TEMP%\opencode\t11b-control-061619-host.log` — `bo1_empty_reset 0` control

Client logs: `%TEMP%\opencode\t11b-<tag>-c1.log` ... `-c10.log`; the late-join screenshots are
in `build\run\t11b-<tag>-c<N>\main\screenshots\task11b_late_join*.jpg`.

Committed JPG: `docs/shots/task11b-late-join.jpg` (800x600, 119,500 B), working copy
`%TEMP%\opencode\task11b-late-join.jpg`.

## Files changed

- `src/server_mp/sv_main_mp.cpp` — `SV_EmptyResetCheck`, `bo1_empty_reset`,
  `bo1_empty_reset_delay_ms`, called from `SV_Frame`.
- `mods/task8shots/maps/task8shots/_shots.gsc` — join window, `bo1_join_freeze_ms`,
  `task8_join_window` logging, configured-expected restore.
- `mods/kbcoop/maps/kbcoop/_kbcoop.gsc` — `bo1_late_join_initial_score`, source logging,
  never-0 fallback.
- `mods/task11ded/maps/task11ded/_task11ded.gsc` — Task 11b evidence, waiting/late-join
  screenshots, scripted attributed kill.
- `docs/shots/task11b-late-join.jpg` — 800x600 evidence.
