# Task 57 - verify the 10-player spawn-stack report on `zombie_cod5_prototype`

Status: DONE 2026-11-30 (verification-only, no code change). One commit on
`main` (not pushed).
Spec: `dev/tasks/task57-spawn-stack-prototype-10p/task57-spawn-stack-prototype-10p.md`.
Reference note (historical): `todos/bugs/spawn-stack-prototype-10p.md`.
Build: HEAD `4fb5b68`, Release `dist\game\BO1Zombies.exe` (SHA256
`5B8F9270E383847294D0C898D49DAA397D7ECB32BA65820B03932CD79C30770C`,
`version.txt` `build hash: 4fb5b68628b40b43f5dcba93649b3d25e4092929-dirty`).

## Report

Owner report 2026-11-29: on `zombie_cod5_prototype` (Nacht der Untoten) with 10
players, "they spawn near one spawn point", sometimes stuck, with a body
clipped/embedded at the stairs (`dev/bugs/stacked too many players.png`). The
screenshot also shows several overlapping `500` score rows and a green
`Player 1` tag.

The report was filed after Task 54 changed the initial `task8_spawn` placement
to balanced `3/3/2/2` with a 32-unit ring, and after the 2026-11-29 fix that
turns off the retail anti-body-stack kill for more than four players. This task
is the controlled verification the note asked for; no spawner change was made
because the defect did not reproduce.

## Conditions

- Dedicated server, 10 headed clients, 640x480, ultra-low settings, one Windows
  machine, map `zombie_cod5_prototype`.
- Normal play: `task8_final 0`, `task8_invuln 0`, `/god` never used.
- `bo1_expectedplayers 10`, `bo1_join_freeze_ms 120000`; `sv_maxclients` /
  `com_maxclients` 11 to work around the known pre-existing `getplayers()`
  off-by-one (client numbers start at 1; see Limitations of Task 56/57).
- Two independent 10-player runs (A=6, A=7) for the initial `task8_spawn`
  placement, plus one round-end / round-2 run (B2) with the `mods/task11ded`
  cleaner and eight mid-round late joiners (`2 + 8`, `bo1_late_join_mode 0`).
- Harness (temp): `%TEMP%\opencode\t57-headed10p.ps1`, retargeted from the
  Task 54 model to `dist\game` and `dist\pluto_t5_full_game`; per-process run
  folders under `build\run\t57-*` keep each client's own `console_mp.log` and
  JPGs.

## Build and launcher smoke

`dist\_COMPILE_RELEASE.bat` ran from an x86 VS 2022 Developer Command Prompt.
It wiped and recreated `dist\game` from `build-dist\Release`, so the tested exe
is the new Release plus the synced `mods\` (task8shots/kbcoop hashes match the
repo). Build log: `%TEMP%\opencode\t57-compile2.log`.

Real launcher check (owner entry points):

- `dist\Server Host.hta`, Dedicated ticked, map Nacht der Untoten, minimum
  players 10. The launcher started `dist\game\BO1Zombies.exe` and the host log
  shows `Server: zombie_cod5_prototype`, `dvar set bo1_expectedplayers 10`,
  `SV_DirectConnect: 1, 0 -> 899`,
  `Going from CS_FREE to CS_CONNECTED for (num 1 guid 0)` and
  `Going from CS_CONNECTED to CS_CLIENTLOADING for Ryzen3600`.
- `dist\Server Join.hta`, player `Ryzen3600`, 127.0.0.1:3074, windowed 640x480,
  quality low. The launcher status line says
  `Joining 127.0.0.1:3074 as Ryzen3600 (windowed 640x480, quality low).`
  The client log shows `CL_InitCGame: 6.41 seconds` and
  `bo1_waitnames: hidden ... client conn=10 ... names='Ryzen3600'`; the host
  then logs `task8_hurt t=140800 alive Ryzen3600 e=1 0 -> 1 h=100 ss=playing`
  and `task8_headshots ... Ryzen3600 ... s=500`.
- With only one client and `bo1_expectedplayers 10`, the join window expires
  after 120 s and the round starts with that one player. That is the designed
  soft gate (`task8_join_window expired t=140700 opened=20700 n=1/10 ...`,
  `task8_spawn_timeout ... expected=10 n=1 missing=Player 2 ...`), not a
  launcher failure. Host `Documents\BO1ZombiesServer\main\console_mp.log` and
  client `Documents\BO1Zombies\main\console_mp.log` were copied to
  `build\run\t57-hta\host-new.log` / `client-new.log`; launcher screenshots:
  `build\run\t57-hta\host-launcher-before.png`,
  `join-launcher-bottom.png`, `join-launcher-connected.png`.

## Run A6 / A7 - initial 10-player placement (two clean runs)

Tags `t57-a6` and `t57-a7`; run dirs `build\run\t57-a6`, `build\run\t57-a7`;
logs `%TEMP%\opencode\t57-a6-host.log`, `t57-a7-host.log` and
`t57-a6-c1..c10.log`, `t57-a7-c1..c10.log`.

Both runs, in the same order (A6 values shown; A7 differs only in the
timestamps, `unmoved`, and the two `d` values quoted below):

```
dvar set task8_spawn task8_spawn t=48550 n=10 structs=4 wraponly=0 counts=3/3/2/2 fallbacks=0
 | s0=Player 1 e=1 g=0 o=(-2.79753e-06, 392, 1.125) a=(0, 180, 0) h=100 alive=1
 | s1=Player 2 e=2 g=1 o=(72, 464, 1.125) a=(0, 180, 0) h=100 alive=1
 | s2=Player 3 e=3 g=2 o=(-2.79753e-06, 272, 1.125) a=(0, 180, 0) h=100 alive=1
 | s3=Player 4 e=4 g=3 o=(72, 208, 1.125) a=(0, 180, 0) h=100 alive=1
 | s4=Player 5 e=5 g=0 o=(-27.7128, 440, 1.125) a=(0, 300, 0) h=100 alive=1
 | s5=Player 6 e=6 g=1 o=(44.2872, 512, 1.125) a=(0, 300, 0) h=100 alive=1
 | s6=Player 7 e=7 g=2 o=(5.59506e-06, 336, 1.125) a=(0, 360, 0) h=100 alive=1
 | s7=Player 8 e=8 g=3 o=(72, 272, 1.125) a=(0, 360, 0) h=100 alive=1
 | s8=Player 9 e=9 g=0 o=(27.7128, 440, 1.125) a=(0, 420, 0) h=100 alive=1
 | s9=Player 10 e=10 g=1 o=(99.7128, 512, 1.125) a=(0, 420, 0) h=0 alive=0
task8_spawnchk t=56050 after_ms=7500 below_z=none unmoved=10/10   (A6)
task8_spawnchk t=56050 after_ms=7600 below_z=none unmoved=9/10    (A7)
task8_round start_of_round t=58800 rn=1 n=10 unfrozen=10 invuln_off=10
```

`kbcoop_join_mode t=48550 n=10 mode=0 path=normal` in both runs, i.e. all ten
clients were the normal first spawn, not late joiners.

The t=52050 probe pair is the first full in-world sample: all ten players show
`h=100 al=1 ss=playing` at ten distinct, grounded origins (z=1.125). Player 10's
`h=0 alive=0` on the placement line is the tenth client still being in
`CS_CLIENTLOADING` when the join gate closed; it is `h=100 ss=playing` by
t=52050 and never below the spawn z.

The final probe pair at t=98050 (after the held-W window) shows all ten
`h=100 al=1 ss=playing` and all ten moved:

```
A6: Player 1 d=196.853 m=196.853 | Player 2 d=258.584 | Player 3 d=191.859
    Player 4 d=263.859 | Player 5 d=377.548 | Player 6 d=425.286
    Player 7 d=86.8593 | Player 8 d=249.372 | Player 9 d=213.651
    Player 10 d=88.4059
A7: Player 1 d=196.851 | Player 2 d=258.655 | Player 3 d=191.859
    Player 4 d=263.859 | Player 5 d=377.548 | Player 6 d=425.286
    Player 7 d=86.8593 | Player 8 d=249.358 | Player 9 d=213.651
    Player 10 d=88.406
```

Counts (host logs, whole run): `bo1_death 0`, `Timing out client 0`,
`Com_ERROR 0`, `BO1_HEADLESS ASSERT 0`; `task8_hurt` 10-11 (only the
`alive 0 -> 1` spawn transitions; no `h 100 -> ...` damage line).
`task8_spawnwarn ... none fallbacks=0`; the only `Spawner ... is in solid`
lines are the pre-existing retail map spawners at x~2086, not the player
structs. `script runtime error` 6-8 per accepted run (retail
`_gameskill.gsc`/`_zombiemode.gsc` class; see Task 54).

JPGs (640x480, back buffer):
`%TEMP%\opencode\t57-a6-c5-bo1_60000.jpg` shows Players 1, 7, 6 and 3 in one
frame - four separate bodies, readable name tags, feet on the floor;
`t57-a6-c1-bo1_60000.jpg` shows the spawn room/yard with the ten `3000` score
rows; `t57-a7-c1-bo1_60000.jpg` is the same view from the second run. No body
is inside another body, the floor or the stairs in these views. Several ring
players (c6/c7/c8/c10 in A6) spawn with their outward yaw pointed at a nearby
wall/pillar, so their own first-person JPG is a dark wall close-up; that is a
camera-facing artifact, not a stacked origin, and all of them moved when W was
held.

## Run B2 - round-end / round-2 respawn path

Tag `t57-b2`; run dir `build\run\t57-b2`; host log
`%TEMP%\opencode\t57-b2-host.log`. Scenario from
`docs/bug-10p-round2-wounded.md`: `-Players 2 -HostExpected 2`, then eight
`-LatePlayers 8 -LateAfterSec 10` clients with `bo1_late_join_mode 0`, and
`mods/task11ded` `task11_kill_zombies 1` to end round 1.

- Round 1: `task8_spawn t=26450 n=2 counts=1/1/0/0 fallbacks=0` (the two
  initial players; Player 2 `h=0` at placement, `h=100` by the first probe).
- All eight late clients log `kbcoop_join_mode ... mode=0 path=spectator`;
  `task11_status late_join t=69450 player=Player 3 ss=spectator h=100
  o=(72, 240, 1.125)`, `kill_start t=84450 ec=7 zt=0`,
  `end_of_round t=84700 rn=1 ec=0`.
- Round 2: `task8_round start_of_round t=97200 rn=2 n=10 unfrozen=10
  invuln_off=10`. The probe pair at t=98050 (0.85 s after the start) shows ten
  **distinct grounded origins**, all z=1.125, all `h=100 al=1 ss=playing`:

```
Player 1  o=(-21.1585, 400.828, 1.125)  Player 2  o=(60.6793, 466.862, 1.125)
Player 3  o=(56.9478, 242.906, 1.125)   Player 4  o=(28.0694, 433.968, 1.125)
Player 5  o=(71.0606, 495.5, 1.125)     Player 6  o=(15.7131, 307.967, 1.125)
Player 7  o=(87.8371, 234.591, 1.125)   Player 8  o=(-1.04267, 423.493, 1.125)
Player 9  o=(101.23, 502.256, 1.125)    Player 10 o=(-14.9707, 299.221, 1.125)
```

The ten points sit around the four initial spawn structs, consistent with the
engine's player push separating the retail respawn origins within the first
second (the exact retail point for each client is not logged before the push). There is **no
`mod 0 damage` line** (the retail 18-unit anti-stack kill is off for >4
players). The nine `bo1_death` lines in the whole run are all `mod 7` zombie
downs at t=136450-154900, i.e. normal round-2 combat after the 97.2 s respawn,
not a spawn stack and not last stand on spawn. The scoreboard/game-over JPG
`t57-b2-c2-bo1_120000.jpg` (server time ~120 s) shows the `500` score feed and
two players standing at the barrier, the same row pattern as the owner's
screenshot.

## Comparison with the owner screenshot

`dev/bugs/stacked too many players.png` shows eight-plus `500` rows in the
right-hand score feed, a green `Player 1` tag, and a dark limb at the
stair/wall line. The `500` rows are the round-2 respawn score feed (all ten
players get 500; reproduced in the B2 JPG). The limb is consistent with a
player or zombie at a wall/stair, but no current run produced two bodies at one
spawn origin: A6/A7 place ten distinct points at `3/3/2/2`, B2 produces ten
distinct round-2 points, and every measured player could move. The report was
therefore not reproducible on HEAD `4fb5b68`.

## Root cause / conclusion

No current defect was found. What the report most likely captured:

1. the round-2 respawn score feed (ten `500` rows) and a body at the stair
   wall, not a round-1 `task8_spawn` pile; and
2. the outward-facing Task 54 ring, which can point a player's camera at a
   nearby wall/pillar for the first seconds (dark close-up JPGs), without
   stacking bodies or blocking movement.

The Task 54 `3/3/2/2` placement, the `below_z=none` ground check, the
round-start `FreezeControls(false)` path and the `>4`-player anti-stack kill
override are all working on this build. No spawner code was changed.

## Limitations

- With `sv_maxclients 10` the tenth client is `num 10` and `getplayers()` scans
  only slots `0..9` (pre-existing, separate queued item). The 10-player runs
  therefore use `sv_maxclients 11` (and B2 uses 12 for ten clients + the
  late-join sockets) as the documented workaround. The HTA hardcodes 10, so a
  normal HTA 10p game can have the tenth body invisible to GSC probes while
  still playing.
- The tenth client can show `h=0 alive=0` on the `task8_spawn` placement line
  while it is still `CS_CLIENTLOADING`; it is `h=100 ss=playing` at the next
  probe. The join gate closes on connected players, not fully spawned players.
  That is a pre-existing timing artifact, not a stacked/embedded body.
- Ten headed clients plus a dedicated server on one machine is still flaky:
  `t57-a5` formed no round (Player 10 never loaded; the watchdog relaunched it)
  and `t57-b` started round 1 with zero players because Player 1 never
  connected; both are excluded from the accepted evidence. Accepted runs A6,
  A7 and B2 are the clean ones.
- Several ring yaws face a nearby wall (cosmetic camera close-up); the bodies
  stay grounded and all ten moved when W was held. A future wall-clearance
  check on the 32-unit ring could improve the first view but is not needed for
  this report.
- B2's later `mod 7` downs end round 2 early (game over at ~155 s), so the B2
  JPGs at late-client init times show the game-over scoreboard; the round-2
  spawn evidence is the t=98050-108050 probes.
- `script runtime error` 6-8 (accepted 10p runs) and ~400 (long B2 run) are
  the pre-existing retail `_gameskill`/`_zombiemode` class, also present on
  Task 54's HEAD control.

## Files / evidence

- Spec: `dev/tasks/task57-spawn-stack-prototype-10p/task57-spawn-stack-prototype-10p.md`.
- This write-up; tracked JPGs `docs/shots/task57-10p-spawn-c5.jpg`,
  `task57-10p-spawn-c1.jpg`, `task57-round2-c2.jpg`.
- Host logs `%TEMP%\opencode\t57-a6-host.log`, `t57-a7-host.log`,
  `t57-b2-host.log`; rejected controls `t57-a5-host.log`, `t57-b-host.log`.
- Client logs `%TEMP%\opencode\t57-a6-c*.log`, `t57-a7-c*.log`,
  `t57-b2-c*.log`; run dirs `build\run\t57-a6`, `t57-a7`, `t57-b2`.
- HTA smoke `build\run\t57-hta\host-new.log`, `client-new.log`,
  `host-launcher-before.png`, `join-launcher-bottom.png`,
  `join-launcher-connected.png`.
- Harness `%TEMP%\opencode\t57-headed10p.ps1`; build log
  `%TEMP%\opencode\t57-compile2.log`; HTA script `%TEMP%\opencode\t57-hta-smoke.ps1`.
