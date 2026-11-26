# Task 13 — snapshot/bandwidth, zombie scaling and the 6/8/10 Tab layout

**Status: DONE (2026-11-26).** A 10-player dedicated run reached **round 6** with the
scaled zombie budget, held the **24-live AI cap**, and showed that the cap throttles
rather than starves the round budget. The snapshot stays far below its 1024-entity cap
and the per-client compressed snapshot is small; there is no `BO1_SNAPFULL`, no
`SV_ArchiveSnapshot` overflow, no client timeout, no `BO1_HEADLESS ASSERT` and no
`Com_ERROR:`. The 6-, 8- and 10-row Tab scoreboards all render completely at 800x600,
with the correct points/kills/headshots columns and the existing four-colour repeat.
The AI limit stays at **24** (retail; also reached at 4/6/8 players); the reasoning is
in "AI limit decision" below. No engine gameplay change was needed.

Evidence JPGs (all 800x600, committed):

| JPG | bytes | shows |
|---|---|---|
| `docs/shots/task13-10p-scaling.jpg` | 144,665 | 10-player round 6 at the live cap: all 10 Tab rows and the optional zinfo counter **24 zombies alive / 88 left this round**, a zombie in the foreground |
| `docs/shots/task13-10p-scoreboard.jpg` | 128,804 | all 10 rows, `Player 1` 3100 points / 1 kill / 1 headshot (the scripted headshot), `Player 2`-`Player 10` 3000 / 0 / 0; zinfo off for a clean row-layout shot |
| `docs/shots/task13-8p-scoreboard.jpg` | 121,338 | all 8 rows, same score line, zinfo off |
| `docs/shots/task13-6p-scoreboard.jpg` | 114,137 | all 6 rows, same score line, zinfo off |

Working copies: `%TEMP%\opencode\task13-10p-scaling.jpg`,
`task13-10p-scoreboard.jpg`, `task13-8p-scoreboard.jpg`,
`task13-6p-scoreboard.jpg`.

## Method and runs

All evidence runs use the dedicated server + pure-client path from Tasks 11/12:

```
tools\headless.ps1 -Zombies ... -RunDir build\run\t13-<tag>-host
  -Commands "+set fs_mods kbcoop,task8shots,task13scale,zinfo
             +set sv_maxclients 10 +set bo1_expectedplayers <N>
             +set task8_final 1 +set task8_invuln 1 +set task8_probe_ms 5000
             +set task8_connect_timeout_ms 180000
             +set task13_kill_zombies 1 +set bo1_mod_svprof 1
             +set bo1_autoquit <ms> +exec task13-<tag>"
```

- **Map:** Nacht der Untoten (`zombie_cod5_prototype`), the Task 7/8/11/12 map.
- **Clients:** Player 1 is the 800x600 / 30 fps shot client; the other players are
  640x480 / 10 fps pure clients, as in Task 12. Player 2 is also 800x600 in the
  10-player run (the cap shot is taken there).
- **Test-only `mods/task13scale`** (not loaded in normal play): logs `task13_round`
  at `start_of_round` + 1 s (`budget = level.zombie_total + get_enemy_count()`, the
  live AI limit, the retail `zombie_max_ai`/`zombie_ai_per_player`, and the same
  formula read back as `expected`), logs `task13_scores` (points/kills/headshots),
  and with `task13_kill_zombies 1` empties rounds with script `DoDamage` so a passive
  test can reach round 6. It holds the cap round at `level.zombie_ai_limit`, takes
  the cap screenshot, kills for 20 s and records how far `level.zombie_total` fell.
  Normal play stays `fs_mods kbcoop,task8shots`.
- **`mods/zinfo`** (optional, also not normal play) draws the Tab
  `zombies alive` / `left this round` counter. It is off for the clean row-layout
  shots and on for the cap shot.
- **Shots:** `task13scale` pushes `+scores; screenshotJpeg <name>; -scores` through
  `bo1_clientCommands` (the Task 9/11 mechanism). One list per client process, so the
  10-player round-1 shot goes to Player 1 and the round-6 cap shot to Player 2; the
  cap client's list repeats 20 harmless `-back` entries to pass the commands it has
  already run.
- **Server snapshot counters:** `bo1_mod_svprof 1` prints `BO1_SVPROF` every 5 s
  with `actors`, `snap_ents` (the most entities a snapshot wanted in that window,
  before the 1024 trim), `snap_bytes` (the largest compressed snapshot message) and
  the server frame mean/max in ms. This is the existing L43/L55 probe; no new engine
  probe was added.
- **Runs:** `t13-10p-e` (10 players, rounds 1-6, scoreboard + cap shot),
  `t13-8p-a` (8 players, rounds 1-2 sampled, round 3 ran on to the cap),
  `t13-6p-a` (6 players, the same). The earlier 10-player attempts are recorded under
  "Harness findings", not as game failures.

## Zombie scaling

The retail formula (`_zombiemode.gsc:3141-3175`) is:

```
max = zombie_max_ai 24 + int((players - 1) * 6 * multiplier)
multiplier = max(1, round_number / 5)     // GSC / is FLOAT division
if round_number >= 10: multiplier *= round_number * 0.15
budget = int(max * round_factor)         // r1 .25, r2 .3, r3 .5, r4 .7, r5 .9, r6+ 1.0
```

**Task 12 correction:** `24 + (players-1)*6` = 78 at 10 players is the **round-5**
value (multiplier 1.0). Because GSC `/` is float, round 6 has multiplier **1.2** and
the live 10-player budget is **88**, not 78. The test mod's `expected=` uses the same
formula and printed 88, matching the live `level.zombie_total + ec`. This is not a port
change; it is the retail formula. Round 10 would be `24 + int(54*3.0) = 186` at 10
players (formula only; not run).

### Per-player / per-round budget (formula), with live values in brackets

| players | r1 | r2 | r3 | r4 | r5 | r6 | r7 |
|---|---|---|---|---|---|---|---|
| 4 (baseline, not re-run) | 10 | 12 | 21 | 29 | 37 | 45 | 49 |
| 6 | **13** [live] | **16** [live] | 27 [live cap 24] | 37 | 48 | 60 | 66 |
| 8 | **16** [live] | **19** [live] | 33 [live cap 24] | 46 | 59 | 74 | 82 |
| 10 | **19** [live] | **23** [live] | **39** [live] | **54** [live] | **70** [live] | **88** [live] | 99 |

Live 10-player lines (`t13-10p-e-host.log`):

```
task13_round t=54400 rn=1 n=10 budget=19 zt=18 ec=1 ai_limit=24 max_ai=24 per=6 expected=19
task13_round t=78900 rn=2 n=10 budget=23 zt=22 ec=1 ai_limit=24 max_ai=24 per=6 expected=23
task13_round t=103400 rn=3 n=10 budget=39 zt=38 ec=1 ai_limit=24 max_ai=24 per=6 expected=39
task13_round t=127900 rn=4 n=10 budget=54 zt=53 ec=1 ai_limit=24 max_ai=24 per=6 expected=54
task13_round t=152400 rn=5 n=10 budget=70 zt=69 ec=1 ai_limit=24 max_ai=24 per=6 expected=70
task13_round t=176900 rn=6 n=10 budget=88 zt=87 ec=1 ai_limit=24 max_ai=24 per=6 expected=88
```

6/8-player live lines:

```
t13-6p-a: task13_round t=38900 rn=1 n=6 budget=13 zt=12 ec=1 ...
          task13_round t=63400 rn=2 n=6 budget=16 zt=15 ec=1 ...
          task8_zombies t=130050 rn=3 zt=3 ec=24 n=6        (round 3 budget 27)
t13-8p-a: task13_round t=44900 rn=1 n=8 budget=16 zt=15 ec=1 ...
          task13_round t=69400 rn=2 n=8 budget=19 zt=18 ec=1 ...
          task8_zombies t=140050 rn=3 zt=9 ec=24 n=8        (round 3 budget 33)
```

`level.zombie_total` is the remaining spawn count: at round start `zt + ec` is the
budget; the 10-player r6 line shows `87 + 1 = 88`. The early rounds 1-5 of the
10-player run were sampled for 12 s and then emptied by the test cleaner (so their
`max_ec` in `task13_sample` is not the round peak); the **budget** in the table is the
live value from `start_of_round`. Round 6 is the deep measurement below.

### The 24-live cap and the round-6 drain (10 players)

The patch zone calls `SetAILimit(24)` and `round_spawning` waits while
`get_enemy_count() >= level.zombie_ai_limit` (`_zombiemode.gsc:82-87, 3196`). At
10-player round 6 the budget is 88; only 24 may live at once:

```
task13_cap t=212900 rn=6 result=reached ec=24 zt=64 ai_limit=24 time_to_cap_ms=37000
task13_capdrain t=249900 rn=6 zt_start=64 zt_end=52 killed=35 ec=1 drain_ms=20000
task13_clean t=249900 rn=6 killed=1 ec=0 zt=0
```

- The cap is reached **37 s** after `start_of_round`; 64 of the 88 spawns are still
  unspawned.
- During the 20 s drain the cleaner killed 35 zombies; `level.zombie_total` fell
  **64 -> 52** (12 new spawns) while the live count sat at the 24 cap. The spawner
  therefore **keeps consuming the budget at the cap**; the cap is a concurrency
  throttle, not starvation of the round.
- The round is longer and less dense than the 88 total suggests. The test then set
  `level.zombie_total = 0` and killed the live 24 to finish the round; it did not
  wait for all 88 to spawn (that would take about 2 more minutes at the measured
  spawn rate). The drain is the evidence that the remaining budget was still being
  consumed, not discarded by the cap.
- The 6- and 8-player runs reached the same 24 cap in round 3 (`zt=3` at 6p,
  `zt=9` at 8p), so this is retail behavior at every co-op size, not a 10p regression.

## AI limit decision: keep 24

**Decision: keep `level.zombie_ai_limit = 24` and `SetAILimit(24)`; do not raise it in
Task 13.**

Reasons, in order of weight:

1. **It is the retail rule and is not 10p-specific.** 4-player round 4 already has
   budget 29, 6-player round 3 has 27, 8-player round 3 has 33. The 24 cap is reached
   at 4/6/8 players in normal play. Changing it would change the retail balance of
   every co-op size, not just 10 players.
2. **The 32-slot actor pool is shared.** `MAX_ACTORS_RETAIL` is 32
   (`src/game_mp/actor_mp.h:10`); `SpawnActor` refuses when
   `actorCount >= g_spActorLimit` (`src/game/actor_spawner.cpp:124-131`). 24 zombies
   leave 8 slots for dogs, monkeys, the thief and specials. A 32-live cap would fill
   the pool and could refuse a dog/monkey spawn on mixed maps.
3. **The measured cost at 24 is small, and the 24 value leaves a useful WAN margin.**
   At 10 players / 24 live the compressed snapshot is 541-682 B per client at the
   ~20 Hz server rate (about 136 KB/s total, 1.09 Mbps for ten clients); the
   corpse-heavy drain peak is 1,238 B / 258 entities (about 248 KB/s, 1.98 Mbps for
   ten). The retail dedicated cap is `band_dedicated 2048000 / 160 = 12,800 B` per
   server frame (`sv_snapshot_mp.cpp:3463`), about 256 KB/s at 20 Hz: the measured
   corpse peak is already ~97% of that estimate. 32 live would add roughly a third
   and is likely to cross it on a WAN, causing `code_warning_bandwidthlimited` and
   snapshot rate delays. On LAN/loopback the cap is bypassed, but the port's real
   deployment is direct `connect`.
4. **The entity cap is not the constraint.** `snap_ents` peaked at 258 of the 1024
   client snapshot entities (4x headroom); `SV_BO1TrimSnapshot`
   (`sv_snapshot_mp.cpp:2431-2470`) never trimmed (`BO1_SNAPFULL` 0,
   `g_bo1SnapDropped`/`Orphans` 0). The `g_entsInSnapshot=1024`
   (`sv_init_mp.cpp:403`) is a debug dvar, as Task 12 found.
5. **Performance:** the server frame mean at 24 live is 4.86-5.31 ms and the max
   8.2-8.6 ms (`BO1_SVPROF`, 20 fps = 50 ms budget); the cap is already comfortably
   handled, so there is no performance need to raise it.

If a later task decides to test a higher cap, the hook must set
`level.zombie_ai_limit` **before `_zombiemode::main`** (line 83 only calls
`SetAILimit` when the variable is undefined), call `SetAILimit(n)` itself, and keep
`bo1_mod_maxactors` at 32 for n <= 32 (above 32 it must be raised; `bo1_mod_netents`
is server-only and not client-ready). `mods/spawnrate` (`spawnrate_max_zombies`) and
`mods/horde` (`horde_max_zombies`) already do this at runtime, so a future test needs
no engine change. Task 13 did **not** run a 32-live comparison because it did not
change the value; the 24 measurement above is the before/after baseline if one is
ever made.

The **Ascension monkey** (`_zombiemode_ai_ape.gsc:280-293,842-848`) and **Five thief**
(`_zombiemode_ai_thief.gsc:1237-1259`) still take their 4-player health/damage branch
only at exactly 4 players; 10p gets the weaker branch. This is a balance-only retail
difference, not a crash; Task 13 deliberately does not change it without a user
balance decision.

## Snapshot and bandwidth at 10 players

`BO1_SVPROF` reports the **largest** snapshot wanted / compressed in each 5 s window,
so the table is a per-window peak, not an average. `actors` is the live actor count.
The first two windows (23,100/23,109 B) are the **initial full/baseline snapshot**
after a client connects, before the round; they are not steady-state gameplay.

| run / phase | live actors | snap_ents (max) | snap_bytes (max) | server frame mean / max |
|---|---|---|---|---|
| 10p r1 (19 budget) | 5 | 209 | 396 B | 3.85 / 6.55 ms |
| 10p r2 (23) | 5 | 218 | 468 B | 3.14 / 5.75 ms |
| 10p r3 (39) | 6 | 224 | 484 B | 3.11 / 5.21 ms |
| 10p r4 (54) | 7 | 222 | 463 B | 3.17 / 6.06 ms |
| 10p r5 (70) | 7 | 228 | 592 B | 3.17 / 5.88 ms |
| **10p r6 at the 24 cap** | **24** | **244** | **682 B** | **4.86-5.31 / 8.2-8.6 ms** |
| **10p r6 drain/corpses** | 12 | **258** | **1,238 B** | 8.91 ms max |
| 8p r3 at the 24 cap | 24 | 237 | 476 B | 4.0 / 5.6 ms |
| 6p r3 at the 24 cap | 24 | 240 | 493 B | 3.3 / 4.7 ms |

Key 10p cap window (20 s at 24 live):

```
level_time 213150 actors 24 snap_ents 237 snap_bytes 682 ms_mean 4.86 ms_max 8.20
level_time 218200 actors 24 snap_ents 239 snap_bytes 541 ms_mean 5.25 ms_max 8.61
level_time 223250 actors 24 snap_ents 242 snap_bytes 588 ms_mean 5.31 ms_max 7.68
level_time 228250 actors 24 snap_ents 244 snap_bytes 545 ms_mean 5.25 ms_max 7.44
level_time 233300 actors 12 snap_ents 258 snap_bytes 1238 ms_mean 4.02 ms_max 8.91  (drain/corpses)
```

Bandwidth estimate (compressed snapshot only, 20 snapshots/s on this server):

- 24 live steady: 541-682 B x 20 = **10.8-13.6 KB/s per client**;
  **108-136 KB/s** for ten clients (0.86-1.09 Mbps).
- Drain/corpse peak 1,238 B x 20 = **24.8 KB/s per client**;
  **248 KB/s** for ten (1.98 Mbps).
- The retail non-LAN budget is 12,800 B per server frame total
  (`band_dedicated 2048000 / 160`), i.e. 1,280 B per client at ten clients. The
  steady 24-live snapshot is about half that; the corpse peak is just under it.
  This is the quantitative reason not to raise the live cap without a WAN test.
- On loopback/LAN the server sends every frame
  (`sv_snapshot_mp.cpp:2764-2780` sets `nextSnapshotTime = svs.time - 1` for
  loopback/LAN); the measured frame rate is ~20/s, so the numbers above are the
  actual local-test rate too.
- **Counter caveat:** `sv.bpsTotalBytes` / `sv.bpsWindow` are only accumulated for
  **non-LAN** clients (`sv_snapshot_mp.cpp:2797` is in the non-LAN branch), so they
  stay 0 on this loopback/LAN test. The estimate above is the measured compressed
  snapshot size x the measured 20 server frames/s, not a socket byte counter; the
  compressed size is still the exact per-snapshot number the server would put on
  the wire.

**No overflow or drop:** `BO1_SNAPFULL` 0, `BO1_FARENT` 0,
`SV_ArchiveSnapshot: ignoring snapshot because it overflowed` 0,
`Timing out client` 0, `BO1_HEADLESS ASSERT` 0, `Com_ERROR:` 0 in `t13-10p-e`.
All 10 clients reached `CA_ACTIVE` and exited 0; no client was kicked. The
1024-entity snapshot array and `SV_BO1TrimSnapshot` had no work to do at 258
entities.

## 6/8/10 Tab scoreboard

The stock board is the fixed `cg_scoreboardHeight` 330 backdrop
(`cg_sp_hud.cpp:63`) with `cg_scoreboardItemHeight` 18 and the zombie row height
`18 + 9 = 27` for the local row / `18 - 3 + 9 = 24` for the others. The clip test is
`rowHeight + y > backdropTop + 330 - 20` (`cg_sp_hud.cpp:969-974`). Ten rows fit
with the last row just above the backdrop's bottom edge; six and eight rows have
more margin.

| players | JPG | rows | result |
|---|---|---|---|
| 6 | `task13-6p-scoreboard.jpg` | Player 1-6 | all visible, no clipping; 3100/1/1 + 3000/0/0 |
| 8 | `task13-8p-scoreboard.jpg` | Player 1-8 | all visible, no clipping; 3100/1/1 + 3000/0/0 |
| 10 | `task13-10p-scoreboard.jpg` | Player 1-10 | all visible, no clipping; Player 10 just above the bottom edge; 3100/1/1 + 3000/0/0 |
| 10, cap | `task13-10p-scaling.jpg` | Player 1-10 | all rows plus zinfo **24 alive / 88 left**; the red HUD score column overlaps the backdrop's right edge, not any row text |

- **Columns:** name, Points, Kills, Headshots. The scripted headshot
  (`task13_earn t=55150 player=Player 1 result=headshot before=3000 after=3100
  k=1 hs=1`) gives Player 1 a real non-zero kills/headshots row in every shot; the
  other rows are the unchanged initial 3000/0/0. This proves the columns are live
  values, not static zeros.
- **Four-colour repeat:** rows cycle the existing `cg_ScoresColor_Gamertag_0..3`
  palette in `clientNum % 4` order — 1 white, 2 blue, 3 yellow, 4 green, 5 white,
  6 blue, 7 yellow, 8 green, 9 white, 10 blue. Every row has a defined colour; no
  blank/uninitialised row. The exact overhead-name/Tab colour identity remains
  Task 17.
- **No HUD overlap:** the stock board's red zombie score column at the right edge
  overlaps the backdrop edge (pre-existing Task 7/12 cosmetic), not the row text.
- **zinfo label fix:** the optional Tab counter's labels ("zombies alive",
  "left this round") were wider than the left margin and covered the first
  characters of rows 1 and 6 at 800x600. `CG_SP_DrawTabInfo`
  (`src/cgame/cg_sp_hud.cpp`) now shrinks the labels like the numbers above; the
  cap JPG shows the whole block in the margin. This changes only the optional
  zinfo overlay (`bo1_mod_tabinfo 1`), not the stock board.
- The clean row-layout shots run with `zinfo 0`; the cap shot turns it on. The
  `task13scale` `task13_zinfo_toggle 1` does this from `start_of_round` and the cap
  trigger.

## No failure at 10 players

`t13-10p-e` (the evidence run): `task8_spawn n=10 structs=4 counts=1/3/3/3`;
`start_of_round rn=1..6 n=10`; all ten players are in `task13_scores` with
3000/3100 and `ss=playing`; all ten clients exit 0; host exit 0. Zero
`Timing out client`, `GAME_DROPPEDFORINACTIVITY`, `BO1_HEADLESS ASSERT`,
`Com_ERROR:`, `Exceeded limit`, `BO1_SNAPFULL`, `BO1_FARENT` and archive overflow.
The only script errors are **6 x `maps/_gameskill.gsc:573/578`**, the known
pre-existing Task 8/9 class. The 6-player run has 4 extra
`animscripts/zombie_utility.gsc:492/519` errors (`zombie_melee`) after its test
clients autoquit at 140 s while zombies were meleeing them — the known Task 9 class,
not a Task 13 regression.

## Harness findings (for Tasks 16/18/19)

1. **Passive clients are kicked for inactivity.** `g_inactivity` is 120 in the
   zombie server; a client with no `forwardmove`/`rightmove`/button usercmd is
   dropped after 120 s (`g_active_mp.cpp:402-425`). The first two 10-player attempts
   (`t13-10p-a`, `t13-10p-b`) lost all ten at `level.time` ~162 s and the Task 11b
   empty reset restarted the map before round 6. `+breath_sprint` pulses did **not**
   reset the timer; `+back` 500 ms pulses every 20 s (forwardmove) did keep the
   clients alive through the cap in `t13-10p-e`. Any long passive test must send an
   input pulse.
2. **One client-load flake.** `t13-10p-d` had Player 4 hang in its map load; the
   round started 9p, the runner's watchdog restarted it, and it returned for round 7.
   This is the known Task 16 `0xC0000005`/hang class. `t13-10p-e` loaded all ten
   cleanly; the runner now watches clients from launch and starts every stalled one
   before the 180 s connect timeout.
3. **The 10p round-6 budget is 88, not 78.** Task 12's 78 is the round-5 value; the
   float multiplier 1.2 at round 6 is the correction. Do not hardcode 78 for
   round 6 in later tests.

## Open / hand-off

- **Task 17 (colours):** the Tab rows use the existing four `Gamertag` colours in
  `clientNum % 4` order; the overhead name is still the team green. The identity
  work (same colour in both places) is unchanged and still Task 17's.
- **Task 18 (GUID/HWID restore):** not touched. The 10p initial 3000 and the Task
  11b late-join/hide-window paths are unchanged.
- **Task 11b Part B:** still pending Task 18; do not claim it passed.
- **Task 16:** the client-load flake above is the known issue; no new fix here.
- **Task 20/21:** untouched, still ON HOLD.
- **Ascension monkey / Five thief 4p health branches:** open balance, not a crash;
  no change.
- **A 32-live test** is not run; the 24-decision above records what it would take.

## Files / evidence

- `mods/task13scale/maps/task13scale/_hooks.gsc`, `_task13scale.gsc` — test-only
  round sampler/cleaner/cap-drain and shot scheduler.
- `src/cgame/cg_sp_hud.cpp` — zinfo label fit in `CG_SP_DrawTabInfo` (only the
  optional test overlay; the stock board is unchanged). Win32 Release rebuild:
  `BO1Zombies.exe` 11,482,112 B.
- JPGs: the four files at the top, 800x600; working copies under
  `%TEMP%\opencode\task13-*.jpg`.
- Host logs: `%TEMP%\opencode\t13-10p-e-host.log`,
  `t13-8p-a-host.log`, `t13-6p-a-host.log`; clients
  `t13-10p-e-c1..c10.log`, `t13-8p-a-c1..c8.log`, `t13-6p-a-c1..c6.log`.
  Live logs: `build\run\t13-t13-10p-e-host\main\console_mp.log` etc.
- Runner (temp-only, not committed): `%TEMP%\opencode\task13-run.ps1`.
- Failed harness attempts: `t13-10p-a`/`t13-10p-b` (inactivity kick; see above),
  `t13-10p-c` (valid 10p data but the old zinfo label overlap and a launcher-killed
  Player 10), `t13-10p-d` (9p from the load flake). Their logs remain under
  `%TEMP%\opencode` but are not evidence.
