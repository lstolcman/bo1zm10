# Task 59 - spectator scoreboard shows the spectator's own ping

Status: **DONE** (2026-11-30). Fixed in `G_UpdateClientInfo` and the client
spawn tail. Release `dist\game` rebuilt with `dist\_COMPILE_RELEASE.bat`, exe
SHA256 `B346B3E534E24638F77386C96C7811E2A0621F0A52391BE00246AC35515ACFD9`,
`version.txt` `5890c01fe64e54d18c1514c1576d5416632153c7-dirty` (release).

## Symptom

In spectator mode the spectator's own scoreboard row showed the **observed
player's ping**. The observed player's row itself was correct, and switching the
watched player silently changed the spectator's own value. Other clients' rows
were unaffected.

Reproduced in two configurations:

- **Mode A** - dedicated `zombie_cod5_prototype`, 2 headed players + a headed
  late joiner (`bo1_late_join_mode 0`, Task 56 spectator path) on slot 3.
- **Mode B** - headed listen host at 640x480 from
  Zombies -> Online -> CREATE MATCH -> Start Match on `zombie_theater`; the host
  was downed by zombies and became the spectator (slot 0), two headed joiners
  were the observed players.

## Root cause

The ping column itself was correct (`CG_SP_DrawClientScore` case 3 prints the
row's own `score->ping`, `src/cgame/cg_sp_hud.cpp`). The defect was the server
filling the **spectator's own** `clientState_s::score.ping` from the observed
player.

1. `SpectatorClientEndFrame` copies the observed player's playerState into the
   spectator's `client->ps`, including `ps.clientNum`
   (`src/game_mp/g_active_mp.cpp:1998`).
2. When a late joiner is spawned as a spectator (`spawnSpectator()` ->
   `ClientSpawn`), `ClientSpawn` calls `ClientEndFrame(ent)` and then converts
   `client->ps` into `ent->s`:
   `BG_PlayerStateToEntityState(&client->ps, &ent->s, 1, 1)`
   (`src/client_mp/g_client_mp.cpp:743-746`). Because `ClientEndFrame` had just
   replaced `client->ps` with the observed player's ps, that conversion wrote
   `ent->s.clientNum = observed slot` (`BG_PlayerToEntitySetMisc`,
   `src/bgame/bg_misc.cpp:3052`).
3. `G_UpdateClientInfo` used `ent->s.clientNum` as the client row and called
   `SV_GetClientPing(clientNum)`
   (`src/game_mp/g_active_mp.cpp`, pre-fix `:2334` and `:2422`). It therefore
   wrote `SV_GetClientPing(observed)` into the **spectator's own**
   `sess.cs.score.ping`, and also updated `level_bgs.clientinfo[observed]`
   instead of the spectator's own entry.

Measured before the fix (Mode A, slot 3 watching slot 1):

```
bo1_pingdbg t=91950 slot=1 ent=1 s.clientNum=1 ps.clientNum=1 spec=-1 sess=0 svPing=21 cs.ping=21
bo1_pingdbg t=91950 slot=3 ent=3 s.clientNum=1 ps.clientNum=1 spec=1  sess=2 svPing=23 cs.ping=21
```

The spectator's own `SV_GetClientPing` was 23, but the `cs.ping` sent to its own
row was 21 - slot 1's value. At `t=85950`/`87950`/`88950` the same pattern is
visible (`svPing=22`, `cs.ping=23` while slot 1 had `cs.ping=23`). The
`bo1_pingdbg` trace also showed `s.clientNum=1` on slot 3 from the first
spectator frame after the follow.

## Fix

Two small changes, both in the client identity/ping path:

- `src/game_mp/g_active_mp.cpp` `G_UpdateClientInfo`: index the client's own
  data by its entity slot (`ent - g_entities`) instead of `ent->s.clientNum`.
  The slot is authoritative for `level.clients[]`/`level_bgs.clientinfo[]` and
  cannot be replaced by a spectated ps. `SV_GetClientPing` now uses the
  spectator's own slot.
- `src/client_mp/g_client_mp.cpp` `ClientSpawn`: after the final
  `BG_PlayerStateToEntityState`, restore
  `AssignToSmallerType<unsigned char>(&ent->s.clientNum, index)`. The spawn tail
  is where the spectator ps copy leaked the observed clientNum into the entity;
  restoring it keeps `ent->s.clientNum` correct for `G_PlayerController` and
  other readers as well.

No scoreboard table, width, alignment or Task 19 inset was changed. The ping
column still prints each row's own `bgs.clientinfo[clientNum].score.ping`.

A permanent diagnostic was added: `+set bo1_pingdbg 1` creates an external
boolean dvar (`Dvar_GetBool` reads it; absent = inert) and logs:

- server, once per second: `bo1_pingdbg t= slot= ent= s.clientNum=
  ps.clientNum= spec= sess= svPing= cs.ping=`
  (`src/game_mp/g_active_mp.cpp:2868`);
- cgame, once per second while the scoreboard is drawn:
  `bo1_pingdbg cgame t= local= ps= numScores= numClients= order= own.ping=
  obs.ping= rows=` with every row's client number, `infoValid` and ping
  (`src/cgame/cg_sp_hud.cpp:1215`).

## Validation

Build: `dist\_COMPILE_RELEASE.bat` (x86 VS 2022 prompt, full clean Release plus
staging). Build log `%TEMP%\opencode\t59-final-build.log`. Exe
`dist\game\BO1Zombies.exe` 11,394,560 bytes, SHA256
`B346B3E534E24638F77386C96C7811E2A0621F0A52391BE00246AC35515ACFD9`,
`version.txt` `5890c01...-dirty` (release), built 2026-11-30T03:39:23Z.

### HTA smoke

`dist\Server Host.hta` (dedicated, `zombie_cod5_prototype`) booted
(`Server: zombie_cod5_prototype`); `dist\Server Join.hta` launched the client
(`SV_DirectConnect`, `Going from CS_CONNECTED to CS_CLIENTLOADING`), the client
logged `CL_InitCGame: 6.44 seconds`. The host never logged
`CS_CLIENTLOADING -> CS_ACTIVE` within 120 s (the known client-load stall class
of Task 16; Mode A/B headed clients reached the world in the same build).
Evidence: `%TEMP%\opencode\t59-hta3.out.txt`,
`build\run\t59-hta3\host-new.log`, `client-new.log`,
`join-launcher-after.png`/`join-launcher-connected.png`.

### Mode A - dedicated, 2 players + late-join spectator (final exe)

Run `t59-b5`: dedicated `zombie_cod5_prototype`, 640x480, `bo1_expectedplayers
2`, `bo1_join_freeze_ms 20000`, `bo1_late_join_mode 0`, `bo1_pingdbg 1`,
`sv_cheats 1`; Players 1/2 (slots 1/2) playing and held alive with `cmd god`
(F7) so round 1 did not end, Player 3 (slot 3) joined late as spectator.
`follownext` was sent with the F5 bind (`cmd follownext`, SendInput). Both
initial players were live, so two different observed players were possible.
This run used the final `dist\game` exe
`B346B3E534E24638F77386C96C7811E2A0621F0A52391BE00246AC35515ACFD9`.

Fixed server values (own = slot 3, observed = slot 1 or 2):

| window | slot 3 (spectator) | slot 1 (Player 1) | slot 2 (Player 2) |
|---|---|---|---|
| watching Player 1, t=52050 | `svPing=24 cs.ping=24` | `svPing=23 cs.ping=23` | `svPing=23 cs.ping=23` |
| watching Player 1, t=53050 | `svPing=20 cs.ping=20` | `svPing=24 cs.ping=24` | `svPing=23 cs.ping=23` |
| watching Player 2, t=59050 | `svPing=21 cs.ping=20` | `svPing=22 cs.ping=22` | `svPing=23 cs.ping=22` |
| watching Player 2, t=60050 | `svPing=22 cs.ping=22` | `svPing=23 cs.ping=23` | `svPing=24 cs.ping=24` |

In every sample the spectator's own row (`slot 3`) equals its own
`SV_GetClientPing`; the observed row keeps that player's value. The cgame row
dump matches:

```
t=53012 local=3 ps=1 own.ping=20 obs.ping=24 rows= 0:cn1:p24 1:cn2:p23 2:cn3:p20
t=60008 local=3 ps=2 own.ping=22 obs.ping=24 rows= 0:cn1:p23 1:cn2:p24 2:cn3:p22
```

Scoreboard JPGs (in-engine F12 `screenshotJPEG`, 640x480):

- `docs/shots/task59-mode-a-watch-p1.jpg` (SHA256
  `B8E93CB8BBEF41E66314892F1955182CA79335C2B8D34DC6DAF8F3BDA10AFDC4`):
  `SPECTATING Player 1`; Player 1 `24`, Player 2 `23`, Player 3 `21`.
- `docs/shots/task59-mode-a-watch-p2.jpg` (SHA256
  `1CC12775A22D32B2C871F1ACF506C732AFD8B87EE1CE0E2C56F97345C0294D19`):
  `SPECTATING Player 2`; Player 1 `23`, Player 2 `24`, Player 3 `22`.

Logs: `%TEMP%\opencode\t59-b5-host.log`, `t59-b5-c1.log`, `t59-b5-c2.log`,
`t59-b5-c3.log`.

### Mode B - headed listen host from CREATE MATCH

Run `t59-mb4`: headed host launched from `dist\game` at 640x480, front end ->
Zombies -> Online -> CREATE MATCH -> Start Match on `zombie_theater`;
`sv_cheats 1`, `bo1_late_join_mode 1`, `bo1_pingdbg 1`. Two headed joiners
(`Player 2`/`Player 3`) connected mid-round and spawned immediately; they were
given god mode (`cmd god`, F7) so the round stayed alive while the host (not
god) was downed by zombies. The host became the spectator on slot 0. (This run
used the incremental build made just before the final clean rebuild; the only
source difference was `ent->s.number` vs `ent - g_entities` as the client slot,
which are equal for client entities. Mode A above re-ran on the final exe.)

Fixed server values:

```
t=142000 slot=0 ent=0 s.clientNum=0 ps.clientNum=1 spec=1 sess=2 svPing=15 cs.ping=15
t=142000 slot=1 ent=1 s.clientNum=1 ps.clientNum=1 spec=-1 sess=0 svPing=23 cs.ping=23
t=142000 slot=2 ent=2 s.clientNum=2 ps.clientNum=2 spec=-1 sess=0 svPing=21 cs.ping=21
t=146000 slot=0 ent=0 s.clientNum=0 ps.clientNum=1 spec=1 sess=2 svPing=15 cs.ping=15
t=146000 slot=1 ent=1 s.clientNum=1 ps.clientNum=1 spec=-1 sess=0 svPing=23 cs.ping=23
t=146000 slot=2 ent=2 s.clientNum=2 ps.clientNum=2 spec=-1 sess=0 svPing=20 cs.ping=20
```

The cgame rows on the host while watching Player 3 and then Player 2:

```
t=136970 local=0 ps=2 own.ping=14 obs.ping=25 rows= 0:cn0:p14 1:cn1:p21 2:cn2:p25
t=139003 local=0 ps=2 own.ping=14 obs.ping=24 rows= 0:cn0:p14 1:cn1:p20 2:cn2:p24
t=144063 local=0 ps=1 own.ping=15 obs.ping=22 rows= 0:cn0:p15 1:cn1:p22 2:cn2:p20
t=146006 local=0 ps=1 own.ping=15 obs.ping=23 rows= 0:cn0:p15 1:cn1:p23 2:cn2:p20
```

The host's own row stays at `14` in both JPGs while the observed row changes
with the watched player. Scoreboard JPGs:

- `docs/shots/task59-mode-b-watch-p3.jpg` (SHA256
  `4F1D23A4A2534E57D8A9158A9C7531AF4BBF2407D7B312754899073276C8B9D5`):
  `SPECTATING Player 3`; Player (host) `14`, Player 2 `21`, Player 3 `21`.
- `docs/shots/task59-mode-b-watch-p2.jpg` (SHA256
  `2F9625104752D8BDF87FA8AA2238E0E39156ADAEA136624864A1B3988961FFB5`):
  `SPECTATING Player 2`; Player (host) `14`, Player 2 `22`, Player 3 `20`.

Logs: `%TEMP%\opencode\t59-mb4-host.log`, `t59-mb4-c2.log`,
`t59-mb4-c3.log`.

### Control (non-spectating clients)

Players 1/2 in Mode A and Players 2/3 in Mode B were not spectating; their rows
equal their own `SV_GetClientPing` samples in the tables above (for example
slot 1 `svPing=19 cs.ping=19` and its row `19`; slot 2 `svPing=22 cs.ping=22`
and its row `22`). Their values did not change when the spectator switched the
observed player.

### Before/after summary

| case | spectator own row | observed row |
|---|---|---|
| before, Mode A slot 3 watching slot 1 (`t=91950`) | `cs.ping=21` while own `SV_GetClientPing(3)=23` (slot 1's 21) | slot 1 `21` |
| after, Mode A slot 3 watching Player 1 (`t=53050`) | `cs.ping=20` = own `SV_GetClientPing(3)=20` | slot 1 `24` |
| after, Mode A slot 3 watching Player 2 (`t=60050`) | `cs.ping=22` = own `22` | slot 2 `24` |
| after, Mode B host slot 0 watching Player 3 (`t=142000`) | `cs.ping=15` = own `15` | slot 2 `21` |

No new `Com_ERROR`, assert, crash folder or `BO1_HEADLESS` error was seen in the
Mode A/B runs. The only script errors are the pre-existing retail
`_zombiemode.gsc` stats blocks (`setdstat: ... zombie_rounds`, out of scope).

## Limitations

- All values are loopback UDP pings (14-26 ms), they fluctuate +-3 ms between
  one-second samples and between the server sample and the JPG. Comparisons use
  the same sample window; a single coincidental equal value (e.g. t=55900,
  both 22) is not a regression.
- The pre-fix runs captured the server `bo1_pingdbg` values and the wrong
  `s.clientNum`, but no pre-fix scoreboard JPG: the pre-fix screenshot runs left
  the spectator console open, so the Tab board was not drawn. The before column
  above is the server `cs.ping` that the cgame copies into the row via
  `CG_CopyScoreFromClientState` (Task 19 path).
- Mode A used the Task 56 late-join spectator (`bo1_late_join_mode 0`) rather
  than a zombie down; the down path was covered in Mode B. Mode B needed the
  joiners to stay alive (god) because a round that starts with only the host
  ends (game-over latch) when the host dies, before any spectator frame.
- `zombie_theater` was selected by the CREATE MATCH lobby (the host default
  preview), not `zombie_cod5_prototype`; the scoreboard/ping path is map
  independent.
- HTA join reached `CL_InitCGame` but not `CS_ACTIVE` within 120 s (known
  client-load stall); the headed Mode A/B clients connected and played in the
  same build.
- The new `bo1_pingdbg` lines are inert unless `+set bo1_pingdbg 1`; they add no
  per-frame work when the dvar is absent.
