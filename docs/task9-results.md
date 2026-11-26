# Task 9 — every zombie map with 10 players (DONE 2026-11-26)

Task 9 tests every zombie zone in the install with **10 players joining** and
records one 800x600 JPG per map showing the 10-player state. All runs were
unattended (no user input) and used `mods/task8shots` for the spawn override,
infinite life and the evidence probes.

## Method

- **10 players per map.** The Nacht pilot used a headless listen-server host
  (`User 1` + `Player 2`..`Player 10` + 9 headless pure clients). Asylum, sumpf
  and the remaining zones used a **dedicated server + 10 headless pure
  clients** (`Player 1`..`Player 10`): the listen-server host's local client
  hangs at `LOADING... game media` on the two WAO ports asylum/sumpf, while the
  dedicated server and pure clients load them normally.
- **Spawn layout.** `level.Player_Spawn_func` is the task8shots override with a
  safe `i % structs` wrap: `User 1`/`Player 1` alone on spawn struct 0, the
  other nine ringed 3/3/3 over structs 1-3. Asylum has 8 spawn structs, so the
  last five stay unused (`counts=1/3/3/3/0/0/0/0`); the other maps use four.
- **Stacked-player safety.** `EnableInvulnerability()` (ps.otherFlags bit 1) is
  re-applied every 50 ms and
  `level.player_intersection_tracker_override` disables the retail
  anti-body-stack kill. The engine's player push separates the stacks.
- **Connect wait.** `task8_connect_timeout_ms 120000` gives the 10 clients time
  to load before the spawn/round; the launcher watchdog restarts a client that
  stalls in its load (once per run).
- **Screenshot.** The 800x600 client holds `+scores` and takes
  `screenshotJpeg task9_<zone>` **4.5 s after `start_of_round`**, then a clean
  `task9_<zone>_play` shot at 9.5 s (back-buffer screenshots,
  `R_TakeHeadlessClientScreenshot`). In dedicated mode the server pushes
  `bo1_clientCommands` to `Player 1` with `SetClientDvar` at the round start;
  a server-side `SetDvar` would only change the server process.
- The other nine clients run at 640x480 / 10 fps with three 0.6 s `+forward`
  presses after CA_ACTIVE. All launcher files are temp-only
  (`%TEMP%\opencode\task9-run.ps1`, `task9-sweep*.ps1`); the generated
  `build\Release\main\task9-*.cfg` files are build-only and not committed.

## Per-map results

| # | zone | map | players | task8_spawn | start_of_round | JPG (800x600) | notes |
|---|---|---|---|---|---|---|---|
| 1 | `zombie_cod5_prototype` | Nacht der Untoten | 10/10 | t=28750 n=10 c=1/3/3/3 | t=39000 rn=1 n=10 | `task9-zombie_cod5_prototype.jpg` 115,921 B | listen host pilot; 0 Com_ERROR/assert; 10 known `_gameskill` errors |
| 2 | `zombie_cod5_asylum` | Verrueckt | 10/10 | t=128250 n=10 c=1/3/3/3/0/0/0/0 | t=138500 rn=1 n=10 | `task9-zombie_cod5_asylum.jpg` 106,032 B | dedicated; Player 8 watchdog restart; 7 known errors |
| 3 | `zombie_cod5_sumpf` | Shi No Numa | 10/10 | t=124150 n=10 c=1/3/3/3 | t=134400 rn=1 n=10 | `task9-zombie_cod5_sumpf.jpg` 152,474 B | dedicated; Player 6 watchdog restart; 7 known errors |
| 4 | `zombie_cod5_factory` | Der Riese | 10/10 | t=43550 n=10 c=1/3/3/3 | t=53800 rn=1 n=10 | `task9-zombie_cod5_factory.jpg` 174,125 B | dedicated; one client "Server Disconnected" on exit; 10 script errors |
| 5 | `zombie_pentagon` | Five | 10/10 | t=51650 n=10 c=1/3/3/3 | t=61900 rn=1 n=10 | `task9-zombie_pentagon.jpg` 159,064 B | dedicated; one client "Server Disconnected" on exit; 6 script errors |
| 6 | `zombie_theater` | Kino der Toten | 10/10 | t=50350 n=10 c=1/3/3/3 | t=60600 rn=1 n=10 | `task9-zombie_theater.jpg` 152,343 B | dedicated; one client "Server Disconnected" on exit; 10 script errors |
| 7 | `zombie_moon` | Moon | 10/10 | t=45850 n=10 c=1/3/3/3 | t=50800 rn=1 n=10 | `task9-zombie_moon.jpg` 182,712 B | dedicated; 18,643 known `cscr_animtree.cpp(1979)` asserts on the screenshot client; 140 script errors (dog anims); no crash |
| 8 | `zombie_cosmodrome` | Ascension | 10/10 | t=139950 n=10 c=1/3/3/3 | t=157750 rn=1 n=10 | `task9-zombie_cosmodrome.jpg` 159,796 B | dedicated; Player 6 watchdog restart; 12 script errors |
| 9 | `zombie_coast` | Call of the Dead | 10/10 | t=45750 n=10 c=1/3/3/3 | t=56000 rn=1 n=10 | `task9-zombie_coast.jpg` 124,544 B | dedicated; one client "Server Disconnected" on exit; 16 script errors |
| 10 | `zombie_temple` | Shangri-La | 10/10 | t=50150 n=10 c=1/3/3/3 | t=60350 rn=1 n=10 | `task9-zombie_temple.jpg` 249,725 B | dedicated; one client "Server Disconnected" on exit; 14 script errors |
| 11 | `zombietron` | Dead Ops Arcade | 10/10 in-game | none — no `_zombiemode` hook | none — no `start_of_round` | `task9-zombietron.jpg` 217,148 B | loads as DOA (top-down arena), not a normal zombie map; 19 `bo1_death` in ~90 s; 115 known script errors |

Every JPG was verified as exactly **800x600** and shows the 10-row Tab
scoreboard, except `zombietron`, which shows the DOA arena and the four corner
HUD panels (Dead Ops Arcade is a 4-player arcade mode; it has no normal zombie
scoreboard).

## Key check — no stacked-player crash

- All ten players were placed on the map's spawn structs on every normal zombie
  map, with three players sharing each of structs 1-3
  (`counts=1/3/3/3`; asylum `1/3/3/3/0/0/0/0` because it has 8 structs).
- The server probe reports all ten `h=100 al=1 ss=playing` after the spawn, and
  the engine push plus the client walks moved players away from the shared
  origins. Maximum `m` (distance from the recorded spawn origin) per map:
  Nacht 268.651, asylum 523.389, sumpf 560.744, factory 259.878, Five 351.498,
  Kino 393.082, Moon 227.875, Ascension 1257.41, Call of the Dead 575.398,
  Shangri-La 353.534 units.
- **No crash related to stacked players**: no `BO1_HEADLESS ASSERT` on any
  server, no host crash, 0 `Com_ERROR:` on every server, and every host and
  client exited 0. The only assert flood is the known non-fatal pure-client
  `cscr_animtree.cpp(1979)` assert on Moon's screenshot client.
- The 6-16 `maps/_gameskill.gsc:573` script runtime errors per map are the
  pre-existing coop difficulty errors already recorded in Task 8. Moon's 140
  errors are the dog animation scripts (`_zombiemode_ai_dogs.gsc`,
  `zombie_dog_*.gsc`) plus the same gameskill errors; the map still ran.

## Known issues / limitations

- The listen-server host hangs at `LOADING... game media` on
  `zombie_cod5_asylum` and `zombie_cod5_sumpf` (host log silent, helper kills at
  its 300 s timeout). A dedicated server loads both zones; that is the recorded
  workaround, not an engine fix.
- Client load flakes remain common at 10 clients: one client per run (asylum,
  sumpf, cosmodrome) or several in the earlier listen-host sweep stalled in
  `CS_CLIENTLOADING`; the watchdog restarted the stalled client and it joined
  before the 120 s spawn timeout. No `task8_spawn_timeout` fired in the final
  dedicated runs.
- `zombietron` never runs `_zombiemode_ffotd` (`task8_hook` absent), so the
  spawn override, infinite life, probes and round-relative screenshots do not
  apply. It is Dead Ops Arcade: top-down, arcade lives, players die and respawn
  (19 `bo1_death` between time 39.5 s and 91.2 s). The 10 clients connected and
  were in-game, but this is not a normal 10-player zombie round.
- Task 20 (full build verification) and Task 21 (packaging) remain on hold and
  were not run.

## Evidence

- JPGs: `docs/shots/task9-<zone>.jpg` (11 files).
- Host logs: `%TEMP%\opencode\task9-<tag>-host.log`, dedicated runs
  `task9-ded-<zone>-host.log`; client logs `task9-<tag>-c1..c10.log`.
- Launcher: `%TEMP%\opencode\task9-run.ps1` (+ `task9-sweep.ps1`,
  `task9-sweep-ded.ps1`). Not committed: it writes per-map cfg files into
  `build\Release\main`.
- `mods/task8shots/maps/task8shots/_shots.gsc`: `task9_final` +
  `task9_schedule_shots()` (local and dedicated/`SetClientDvar` paths).
