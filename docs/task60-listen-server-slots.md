# Task 60 - listen-server slot accounting (`sv_maxclients 10`, demo 0/1)

Status: **DONE** (2026-11-30). Fixed in `SV_DirectConnect` (`src/client_mp/sv_client_mp.cpp`);
the dedicated branch is unchanged. Release `dist\game` rebuilt with
`dist\_COMPILE_RELEASE.bat`, exe SHA256
`E4C46F6D044AC0D2045132F4C9F6D868D6A210128E8E24EE293EC9062560A9BE`,
`version.txt` `adf3293e260287b371e69fd9f5644885688469e7-dirty` (build date
`2026-11-30T05:07:00.1+00:00`, release).

## Symptom

On a 10-slot **listen host** the ninth joiner was accepted by
`SV_DirectConnect` but never entered the round. With `demo_enabled 1` on an
HTA-style listen host (`+devmap`, `onlinegame 1`, so `Demo_IsEnabled()` is
true), the host's own local client was placed on slot **1** and the nine joiners
on slots **2..10**. `sv_maxclients` was 10, and game scripts scan only
`0..sv_maxclients-1`, so slot 10 was invisible:

```
SV_DirectConnect: 1, 0 -> 3354        host
SV_DirectConnect: 10, 0 -> 4208       ninth joiner (slot 10)
task8_probe  t=50050 n=9 rn=1 | Player e=1 ... ss=spectator
task8_probe2 t=50050 n=9 rn=1 | Player 6 e=6 ... Player 9 e=9 ... ss=spectator
```

`task8_strict_wait` never closed (`n=9/10`), the round never started, and all
ten loaded clients stayed spectators. `status` shows ten rows, but
`getplayers()`, `getnumconnectedplayers()` and `getnumexpectedplayers()` loop
`i < sv_maxclients` (`src/game_sp/g_scr_sp_players.cpp:101`, `:117`, `:151`,
`:175`), so the server and the game disagreed about the tenth player.

With `demo_enabled 0` the same host took slot **0** and the joiners took
**1..9**; `task8_probe2 n=10` and the round started normally. The failure
therefore depended on `Demo_IsEnabled()` at the host's own connect, which in
turn depends on `onlinegame`, the game mode and `demo_recordPrivateMatch`.

The Mode B `CREATE MATCH` path is less exposed: `onlinegame` is 0 while the
front-end map is running (`src/qcommon/common.cpp:3402`) and
`Demo_IsEnabled()` also requires `demo_recordPrivateMatch` in a private match
(`src/demo/demo_common.cpp:2537-2539`), so the host there connected on slot 0
even with `demo_enabled 1`. That is why the defect looked intermittent.

## Root cause

`src/client_mp/sv_client_mp.cpp` (`SV_DirectConnect`) used one pair of bounds
for every server type:

```
startIndex = Com_GetPrivateClients();        // 0 in this port
if (Demo_IsEnabled()) ++startIndex;           // 1, for the demo client in slot 0
endIndex = Demo_IsEnabled() ? sv_maxclients + 1 : sv_maxclients;
```

On a listen server that made the **host's** slot depend on `Demo_IsEnabled()`:
slot 1 with demo enabled, slot 0 otherwise. When it was 1, the player range was
`1..sv_maxclients` = slots 1..10, but the game-side player loops only scan
`0..sv_maxclients-1` = 0..9. Memory was not the limit (`com_maxclients` is
read-only 32); the admission loop was.

`Com_GetPrivateClients()` returns the stub 0
(`src/qcommon/common.cpp:4162-4176`), so the retail "private client" offset did
not separate the local host from the demo client either.

## Decision

`sv_maxclients` means **players**, not server slots:

- **Listen host**: 10 total players = the host + 9 remote joiners. Player slots
  are always `0..sv_maxclients-1`; the host's local client owns slot 0 and
  remote joins start at 1 once it is connected. `Demo_IsEnabled()` does not
  widen the range.
- **Dedicated**: unchanged retail behaviour - 10 remote clients, and the
  existing demo widening (`1..sv_maxclients` with slot 0 reserved for the demo
  client) stays exactly as it was.

The dedicated path was kept byte-for-byte in behaviour because the owner asked
for it unchanged; only `!IsDedicatedServer()` got the new range.

## Fix

`src/client_mp/sv_client_mp.cpp`, `SV_DirectConnect`:

- The `++startIndex` and `sv_maxclients + 1` end bound moved into the dedicated
  branch only.
- New listen branch:
  - scan `svs.clients[]` for a connected `NA_LOOPBACK` local client (the host);
  - `startIndex = host connected ? 1 : 0`;
  - `endIndex = min(com_maxclients, sv_maxclients)`.
- A permanent `bo1_slots` diagnostic prints the decision inputs
  (`host`, `Com_GetPrivateClients`, `sv_maxclients`, `com_maxclients`,
  `Demo_IsEnabled`, `onlinegame`, `Demo_IsRecording`) and the 12-slot table at
  map load and after each accepted connect. It has no per-frame output and is
  log-level 15.

The demo client on a listen host can no longer take slot 0 because the host
owns it; `SV_AddDemoClient` already refuses when `clients[0]` is in use and
stops recording. Dedicated demo recording is untouched. See Limitations.

## Validation

All final runs used `dist\game\BO1Zombies.exe` SHA256
`E4C46F6D...60A9BE` (above), `sv_maxclients 10`, `com_maxclients 10`,
`bo1_expectedplayers 10`, `bo1_strict_wait 1`, `zombie_theater`, 640x480.
Joiners were headed 640x480 clients with `bo1_pureclient 1` and
`+connect 127.0.0.1:3074` (ports 3076+); no `bo1_testclient_*` was used.

| # | Mode | `demo_enabled` | Host slot | Joiner slots | `task8_probe2 n=` | Round | `EXE_SERVERISFULL` |
|---|---|---|---|---|---|---|---|
| 1 | listen, CREATE MATCH (Mode B) | 1 | 0 | 1..9 | 10 | `start_of_round n=10` | no |
| 2 | listen, CREATE MATCH (Mode B) | 0 | 0 | 1..9 | 10 | `start_of_round n=10` | no |
| 3 | listen, HTA-style `+devmap` (previously failing) | 1, `Demo_IsEnabled=1` | 0 | 1..9 | 10 | `task8_strict_wait close reason=full n=10/10`, `start_of_round n=10` | no |
| 4 | dedicated control | 0 | - | 0..9 | 10 | ten `status` rows | no |

All ten players were `h=100 ss=playing` in the probe lines (not spectators) and
no new `Com_ERROR`/assert/crash folder came from the final runs.

Before/after, HTA-style listen host with demo enabled:

```
before (t60-base-dev-d1, instrumented pre-fix exe):
  bo1_slots join host=1 ... demo=1 onlinegame=1
  SV_DirectConnect: 1, 2, 3, 4, 5, 6, 7, 8, 9, 10
  task8_probe2 t=50050 n=9 ... all ss=spectator
after (t60-final-dev-d1, final exe):
  bo1_slots join host=0 ... demo=1 onlinegame=1
  SV_DirectConnect: 0, 1, 2, 3, 4, 5, 6, 7, 8, 9
  task8_strict_wait close t=48900 reason=full n=10/10
  task8_probe2 t=60050 n=10 ... all ten ss=playing
```

A tenth joiner was attempted on the fixed listen host (`t60-final-dev-d1x`):
only nine got slots (1..9), `task8_strict_wait close t=52500 reason=full
n=10/10`, no slot 10, and the over-cap client never connected.

**HTA smoke** (`t60-hta2`): `dist\Server Host.hta` in dedicated mode booted
`Server: zombie_cod5_prototype` with `sv_maxclients 10`; `dist\Server Join.hta`
connected, the host logged `SV_DirectConnect: 1` (dedicated demo path
unchanged) and `CS_CONNECTED -> CS_CLIENTLOADING`, and the client logged
`CL_InitCGame: 6.45 seconds`. It did not reach `CS_ACTIVE` within 120 s - the
known client-load stall already recorded for Task 59, not a launcher failure.
`launcher_server.json` was restored after the test.

## Files / evidence

- Source: `src/client_mp/sv_client_mp.cpp` (range + `bo1_slots`),
  `src/server_mp/sv_init_mp.cpp` (map-load call/declaration).
- Write-up: this file; spec
  `dev/tasks/task60-listen-server-slots/task60-listen-server-slots.md`.
- JPGs: `docs/shots/task60-modeb-demo1.jpg`,
  `docs/shots/task60-modeb-demo0.jpg` (host view, ten score rows).
- Logs: `%TEMP%\opencode\t60-base-dev-d1-host.log` (before),
  `t60-final-dev-d1-host.log`, `t60-final-dev-d1x-host.log`,
  `t60-final-mb-d1-host.log`, `t60-final-mb-d0-host.log`,
  `t60-final-ded-d0-host.log`, `t60-hta2` output; run folders under
  `build\run\t60-*`.
- The 2026-11-29 crash report cited by the source note
  (`20261129-225607-6afd80c-dirty-client`) no longer exists; only later crash
  folders were available.

## Limitations

- Two interim runs (not the final binary validation) hit the pre-existing
  `src/cgame_mp/cg_snapshot_mp.cpp:1210 ci->attachedVehEntNum != 0` assert
  while many clients were loading (`20261130-053304-adf3293-dirty-client`,
  `20261130-054323-adf3293-dirty-client`). This is the separate
  `todos/bugs/listen-host-attachedvehentnum-assert.md` item, not caused by the
  slot change; the final four runs plus the HTA smoke produced no crash folder.
- Demo **recording** from a listen host is not preserved: the host now owns
  slot 0, and `SV_AddDemoClient` refuses when `clients[0]` is used. Dedicated
  demo recording (slot 0 + players 1..maxclients) is unchanged. Theater
  recording from a listen host was not tested and is not part of this task.
- `Com_GetPrivateClients()` remains the 0 stub; `sv_privateClients` is still
  unused. The listen policy is encoded in `SV_DirectConnect`, not in that
  function, because changing it would also move `Session_StartHost`'s
  private/public split.
- Only `zombie_theater` was used. All joiners ran on 127.0.0.1; LAN address
  handling follows the same `local host present -> start at 1` branch.
