# Task 11 — Windows dedicated server + running-game late join

**Status: DONE (2026-11-26).** The port already had a real dedicated-server path: the same
`BO1Zombies.exe` started with `+set dedicated 1` runs **without a renderer, without a local
client and without a game window** (the `bo1_headless` dedicated mode used by Task 9). No new
CMake target or separate executable was needed, so the client executable is unchanged.

The dedicated server was verified with **10/10 clients in a zombie round**, and with a
**9-player game + a 10th client joining mid-round** that spectates and is spawned **when round 1
ends (all zombies killed)**. Evidence JPGs (800x600):

| evidence | path | bytes | shows |
|---|---|---|---|
| dedicated play | `docs/shots/task11-dedicated-play.jpg` | 128,502 | 10-row Tab scoreboard (`Player 1`..`Player 10`, 3000 points), a zombie in the Nacht spawn room, own HUD/ammo — a client playing through the dedicated server |
| late join | `docs/shots/task11-late-join.jpg` | 124,873 | the late joiner's first-person view after the round ended, all 10 scoreboard rows (`Player 10` 3000 points), other players/name tags — spawned after round 1 |

Working copies: `%TEMP%\opencode\task11-dedicated-play.jpg`, `%TEMP%\opencode\task11-late-join.jpg`.

## Dedicated server build / run

The build is the normal Win32 Release build (no engine change for Task 11):

```powershell
$env:UCRTContentRoot = 'C:\Program Files (x86)\Windows Kits\10\'
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

Output: `build\Release\BO1Zombies.exe` (11,480,576 bytes in the evidence build) plus the runtime
DLLs/`localization.txt` copied by `setup.ps1`, and `mods\` copied by the CMake `copy_mods` target.
The incremental Release build after the Task 10 head succeeded (`BO1Zombies.vcxproj ->
...\build\Release\BO1Zombies.exe`, `Copying mods/ to the run folder`).

### Headless dedicated server (used for the evidence; loopback only)

```powershell
tools\headless.ps1 -Zombies -MaxSlots 12 -RunDir build\run\t11-host `
  -Commands "+set fs_mods kbcoop,task8shots +set sv_maxclients 10 +set com_maxclients 10 +set bo1_expectedplayers 10 +set net_port 3074 +set task8_final 1 +set task8_invuln 1 +set task8_connect_timeout_ms 120000 +set bo1_autoquit 200000 +devmap zombie_cod5_prototype" `
  -TimeoutSec 350
```

Without `-Client` the helper starts the **dedicated** path: the exe appends
`+set dedicated 1 +set logfile 2 +set net_ip 127.0.0.1` (`src/win32/win_main.cpp`), creates no
game window, and runs on a private desktop. This is why the evidence clients are local
(`127.0.0.1`); it is the same server code a LAN server runs.

### LAN dedicated server (console window, binds all interfaces)

Run from a complete game folder (the one that contains `main\`, `zone\`, the DLLs and
`localization.txt`), or copy those files beside the exe:

```bat
@echo off
setlocal
cd /d "%~dp0"
set "GAME=%~dp0"
start "BO1 Zombies Dedicated" /min "%GAME%BO1Zombies.exe" ^
 +set bo1_zombies 1 ^
 +set dedicated 1 ^
 +set fs_b "%GAME%" +set fs_h "%GAME%" +set fs_cdpath "%GAME%" ^
 +set net_ip 0.0.0.0 +set net_port 3074 ^
 +set sv_maxclients 10 +set com_maxclients 10 ^
 +set bo1_expectedplayers 10 ^
 +set fs_mods kbcoop,task8shots ^
 +set logfile 2 ^
 +devmap zombie_cod5_prototype
```

The plain `+set dedicated 1` path was verified from `build\Release` (exit 0 after
`bo1_autoquit 25000`, `Current language: english`, `Server: zombie_cod5_prototype`). It has a
server console window for admin commands (`status`, `say`, `bo1_lobbystart`, `kick`, ...); the
headless wrapper has no window. **Do not add `bo1_headless` to the LAN launcher**: the headless
suffix forces `net_ip 127.0.0.1` last, so LAN clients cannot reach it. Allow
`BO1Zombies.exe` **UDP 3074** in Windows Firewall on the server and client machines.

**Bare-folder trap:** the localization file is read from the **working directory**
(`Win_InitLocalization`, `src/win32/win_localize.cpp:27`). A run folder without
`localization.txt` fails with
`ERROR: Could not find zone '...\(null)\en_code_pre_gfx_mp.ff'`. A complete folder (or the
`tools\headless.ps1` run folder, which copies `localization.txt`) works.

## Lobby / gather and start flow

The dedicated server has no local UI, so the gather is server-side:

1. **Server** starts the zombie map (`devmap zombie_cod5_prototype`). The map's pre-round lobby
   is the SP-lobby gather state; the dedicated server has no front-end menu and does not need one.
2. **Clients** join with `+set bo1_pureclient 1 +wait 300 +connect <server>:3074`.
3. The retail zombie game waits for **`all_players_connected`** inside `difficulty_init`; this
   port's `getnumexpectedplayers` reads **`bo1_expectedplayers`** (server dvar). When the
   expected-th client has connected, the gate fires, the initial points are granted and
   `round_think` starts round 1.
4. **No ready button / no client trigger is needed.** Set `bo1_expectedplayers` to the group size
   (1..32; 10 here) and the round starts when that many are in. A missing client would hold the
   gate; the Task 8 test mod's `task8_connect_timeout_ms` (120 s in the evidence) starts with the
   connected players and logs `task8_spawn_timeout` instead of deadlocking.
5. If an admin wants an explicit start (e.g. a partial group), the server console command
   `bo1_lobbystart <map>` sets `mapname` and calls `SV_MapRestart`, which reconnects the
   connected clients instead of dropping them (Task 10). It was not needed in the evidence run.

**10-player evidence** (`t11-play10-a`, host log `%TEMP%\opencode\t11-play10-a-host.log`):

```
Server: zombie_cod5_prototype
Client 0..9 connecting from 127.0.0.1:29160..30060
Going from CS_FREE to CS_CONNECTED (num 0..9)
Going from CS_CONNECTED to CS_CLIENTLOADING for Player 1 .. Player 10
dvar set task8_spawn task8_spawn t=41350 n=10 structs=4 wraponly=0 counts=1/3/3/3 | s0=Player 1 ... | s9=Player 10 ...
dvar set task8_probe  task8_probe  t=45050 n=10 rn=1 | Player 1 ... h=100 al=1 ss=playing | ... | Player 10 ... h=100 al=1 ss=playing
dvar set task8_probe2 task8_probe2 t=45050 n=10 rn=1 | Player 6 ... | Player 7 ... | Player 8 ... | Player 9 ... | Player 10 ...
dvar set task8_round  start_of_round t=51600 rn=1 n=10 unfrozen=10
dvar set task9_shot   scheduled t=51600 zone=zombie_cod5_prototype client=Player 1 found=1 ...
dvar set task8_zombies task8_zombies t=90050 rn=1 zt=0 ec=19 n=10
bo1_autoquit: 200001 ms after init; sv_running 1, mapname 'zombie_cod5_prototype', level.time 202100. Quitting.
```

There is **no 4-player cap**: all 10 are in `getplayers()`, the spawn table has 10 entries
(`1/3/3/3` over the four Nacht spawn structs), and round 1 has **19 live zombies** (`ec=19`,
the retail 10-player round-1 budget). Zero `BO1_HEADLESS ASSERT`, zero `Com_ERROR:`, host and
all clients exited 0. The 10 `script runtime error` lines are the known
`maps/_gameskill.gsc:573` class from Task 8/9, not a Task 11 regression.

## Late join while a round is running

`mods/kbcoop` implements the running-game join:

- On a connect after the first `start_of_round`, `spawn_client()` places the player on a spawn
  struct, marks `self.kbcoop_late = true` and calls `maps\_zombiemode::spawnSpectator()`; the
  player does **not** spawn mid-round.
- `respawn_late_joiners()` waits for `end_of_round`, and `respawn_between_rounds()` calls
  `level.spawnPlayer` (default `spectator_respawn`) after the round-end respawn. Retail
  `spectators_respawn()` may spawn the spectator first in the same server frame; both paths end
  in a normal `playing` player.
- A first-time late joiner receives the captured initial score from `kbcoop_points`
  (`source=initial`); a reconnect with a session record would use `source=restore` (Task 8/18).
  The value comes from the game (`zombie_score_start_<N>p`), not a constant.

**Late-join evidence** (`t11-late-e`, host log `%TEMP%\opencode\t11-late-e-host.log`):

```
dvar set task8_spawn task8_spawn t=36250 n=9 structs=4 wraponly=0 counts=1/3/3/2 | ...
dvar set kbcoop_points initial captured t=36750 points=3000 players=9
dvar set task11_status start_of_round t=46500 rn=1 n=9 kill=1
dvar set task11_status late_join t=66750 player=Player 10 ss=spectator h=100 o=(72, 496, 1.125) score=0
dvar set kbcoop_points apply t=67200 player=Player 10 key=Player 10 source=initial points=3000
dvar set task11_status kill_wait t=66750 player=Player 10 delay_ms=35000
dvar set task11_status kill_start t=101750 ec=18 zt=0
dvar set task11_status end_of_round t=102500 rn=1 ec=0
dvar set task11_status late_spawn t=102500 player=Player 10 ss=playing h=100 al=1 score=3000 o=(72, 496, 1.125)
dvar set task11_status late_state t=102750 player=Player 10 ss=playing ...
dvar set task11_status late_shot t=102500 player=Player 10 cmd=2500:+scores;4000:screenshotJpeg task11_late_join;...
dvar set task8_round start_of_round t=115000 rn=2 n=10 unfrozen=10
dvar set task8_probe2 task8_probe2 t=180050 n=10 rn=2 | ... | Player 10 e=9 o=(272.795, 496, 0.125) d=200.797 m=200.797 h=100 al=1 ss=playing
bo1_autoquit: 300003 ms after init; sv_running 1, mapname 'zombie_cod5_prototype', level.time 302100. Quitting.
```

Timeline: round 1 starts with 9 players at t=46.5 s; Player 10 connects at t=66.75 s and is
`ss=spectator` (score 0) while the round runs; the round's 18 remaining zombies are killed
(test-only cull, below); `end_of_round` fires at t=102.5 s and Player 10 is `ss=playing` with
**3000 points** in the same server frame; round 2 starts at t=115.0 s with `n=10`. The later
probe shows the late joiner **moved 200.797 units** from its spawn origin (`d=m=200.797`). Zero
`Timing out client`, zero `BO1_HEADLESS ASSERT`, zero `Com_ERROR:`; host and all 10 clients
exited 0. The 6 `script runtime error` lines are the known `_gameskill.gsc` class.

## Test-only round cleaner: `mods/task11ded`

A passive 10-client test never shoots, so the round would never end. `mods/task11ded`
(`_hooks.gsc` + `_task11ded.gsc`) is **test-only** and inert unless `task11_kill_zombies 1`:

- after `start_of_round` it waits for a player with `kbcoop_late`, waits
  `task11_kill_delay_ms` (35 s, time for the late client to load and clearly spectate), then
  kills the remaining axis actors with `zombie DoDamage(zombie.health + 100, origin)` until
  `get_enemy_count()==0` and `level.zombie_total==0`; the retail `round_wait` then raises
  `end_of_round`;
- it logs `task11_status late_join/spectator/kill/end_of_round/late_spawn` and pushes the
  screenshot commands (`bo1_clientCommands`) to the late joiner with `SetClientDvar`.

Normal dedicated play does **not** load `task11ded`; use `fs_mods kbcoop,task8shots`. The 10-player
play run used only `task8shots`' Task 9 scheduler (`task9_final 1`) to take its scoreboard JPG.

## Distribution layout (relative paths only)

Copy the package into the **Black Ops install root** (the folder that already has `main\` and
`zone\`):

```
<Black Ops install>\
  BO1Zombies.exe                 <- build\Release\BO1Zombies.exe (patched, Task 10/11 build)
  BO1Zombies.pdb                 <- optional
  binkw32.dll
  Steam.dll
  steam_api.dll
  steamclient.dll
  tier0_s.dll
  vstdlib_s.dll
  d3dx9_43.dll
  xinput1_3.dll
  msvcp140.dll
  vcruntime140.dll
  localization.txt
  mods\
    kbcoop\                      <- late-join spectator/respawn + initial points
    task8shots\                  <- 10-player spawn wrap, infinite life, evidence probes
  Play Dedicated Server.bat
  Join Dedicated Server.bat
```

No absolute path is stored in a launcher or cfg: `%~dp0` is the install/package root at run time
and `%1` is the server address for the client. `fs_b`/`fs_h`/`fs_cdpath` point at `%~dp0`;
`fs_game` is unset; `fs_mods kbcoop,task8shots` adds only the mod folders above the stock files.

### Client launcher (`Join Dedicated Server.bat`)

```bat
@echo off
setlocal
cd /d "%~dp0"
set "GAME=%~dp0"
set "HOST=%~1"
if "%HOST%"=="" set "HOST=192.168.1.10"
start "" "%GAME%BO1Zombies.exe" ^
 +set bo1_zombies 1 ^
 +set fs_b "%GAME%" +set fs_h "%GAME%" +set fs_cdpath "%GAME%" ^
 +set name "Player 2" ^
 +set bo1_pureclient 1 +set bo1_assert_nonfatal 1 ^
 +wait 300 +connect %HOST%:3074
```

Every client needs its own patched exe and its own install assets; the `name` dvar is per client
(`Player 2`, `Player 3`, ...). The server sets `bo1_expectedplayers` (10 for a full group); a
client that joins after the round starts follows the late-join path.

## Limitations / notes

- **No front-end lobby UI on a dedicated server.** The gather is the map's pre-round lobby plus
  the server's `all_players_connected` gate; `bo1_lobbylist` is a host-client menu and is not
  available on a dedicated server. This is the SP-lobby model without a local player.
- **Late join is round-bound.** A mid-round joiner spectates; it spawns at the next
  `end_of_round` after all zombies are killed. There is no mid-round spawn and no "join next
  round" button.
- **The round cleaner is test-only.** `task11ded` culls zombies to end a round with passive test
  clients; real players kill the zombies normally. Do not ship it as a gameplay mod.
- **Scores:** the late joiner gets the captured initial grant (3000 in this 9/10-player run;
  Task 8 recorded 3200 in a 10-player run on the same map — the game's `zombie_score_start_<N>p`
  value is authoritative). Task 11b owns the empty-server reset, join freeze and GUID restore
  matrix; none of that is implemented here.
- **LAN binding:** the headless wrapper binds `127.0.0.1`; use the plain dedicated launcher with
  `net_ip 0.0.0.0` for real LAN clients. Windows Firewall must allow UDP 3074. The evidence used
  loopback on one machine.
- **Plain dedicated mode needs the full runtime folder** (`localization.txt` + DLLs); a bare
  folder fails at `zone\(null)\en_code_pre_gfx_mp.ff`. The headless run folder copies the files.
- **Client load flakes** remain (Task 7/9 class): one retry had a client crash
  (`0xC0000005`) and a 120 s spawn timeout; the clean evidence run is `t11-late-e`. A crashed
  client does not crash the dedicated server.
- **No Steam/auth:** direct LAN `connect` only, ticketless; no Steam party/anti-cheat.
- Task 20 (full build) and Task 21 (packaging) remain on hold and were not run.

## Files / evidence

- `mods/task11ded/` — test-only late-join round cleaner + screenshot scheduler.
- `docs/shots/task11-dedicated-play.jpg`, `docs/shots/task11-late-join.jpg` — 800x600 JPGs.
- Host logs: `%TEMP%\opencode\t11-play10-a-host.log`, `%TEMP%\opencode\t11-late-e-host.log`;
  client logs `%TEMP%\opencode\t11-play10-a-c1..c10.log`, `%TEMP%\opencode\t11-late-e-c1..c10.log`.
- Launcher (temp-only, not committed): `%TEMP%\opencode\task11-run.ps1`;
  generated server/client cfgs are build-only under `build\Release\main\task11-*`.
- Engine references: `src/win32/win_main.cpp` (`StartingDedicatedServer`, headless dedicated
  suffix), `src/qcommon/common.cpp` (`IsDedicatedServer`, `bo1_expectedplayers`,
  `Com_LoadFrontEnd` skip), `src/server_mp/sv_ccmds_mp.cpp` (`bo1_lobbystart`,
  `SV_MapRestart`), `mods/kbcoop/maps/kbcoop/_kbcoop.gsc`.
