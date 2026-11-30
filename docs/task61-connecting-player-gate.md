# Task 61 — connecting-player gate: no body before the reveal, CONN instead of 999

Date: 2026-11-30. Status: DONE. Baseline: `main` `cd70545` (Task 60). One commit.

Source note (reference only, not edited): `todos/bugs/connecting-player-visible-before-load.md`.
Spec: `dev/tasks/task61-connecting-player-gate/task61-connecting-player-gate.md`.

## Goal

While a client is in `CS_CONNECTED` / `CS_CLIENTLOADING`:

1. no playable body (not replicated/rendered, not damageable, not a zombie target);
2. its scoreboard row stays, but the ping cell shows `CONN`, not `999`;
3. once the client has reached `CS_ACTIVE` **and** finished the reveal that starts at its
   first snapshot, the body appears and the row shows the real ping. `bo1_late_join_mode`
   0/1 behavior and the Task 19 ping column layout must not change.

## What the baseline really does (measured, not assumed)

The note and the task prompt describe the body as appearing before `CS_ACTIVE`. On
`cd70545` that is not where the window is:

- `SV_DirectConnect` (`src/client_mp/sv_client_mp.cpp:1149`) calls the game
  `ClientConnect`, which for a new zombie client only sets
  `G_SP_SetClientConnectPending` (`src/client_mp/g_client_mp.cpp:475`).
  `SV_RunClientConnectCallbacks` then runs the retail `Callback_PlayerConnect`; the retail
  callback itself waits for the entity's `begin` notify, which `ClientBegin` raises
  (`src/client_mp/g_client_mp.cpp:529`) after `SV_ClientEnterWorld` set `CS_ACTIVE`
  (`src/client_mp/sv_client_mp.cpp:1852`). Measured in the fixed build: the `kbcoop`
  wrapper entry logs `kbcoop_join_wait ... active=1` and lands on the same server tick as
  `Going from CS_CLIENTLOADING to CS_ACTIVE`.
- `CL_FirstSnapshot` (`src/client_mp/cl_cgame_mp.cpp:1261`) sets the client's
  `CA_ACTIVE` (the client then sends the first usercmds, which is what makes the server
  call `SV_ClientEnterWorld`) and immediately arms `CG_SP_ScreenFadeIn(500, 750)`:
  500 ms of black plus a 750 ms fade-in. The loading screen (`MENU_INTEL LOADING...`) is
  still drawn during that hold.
- Therefore the control's body appears one server frame **after** `CS_ACTIVE`, i.e.
  inside the joining client's 1.25 s black/fade. Control `t61-probe2b` (Task 60 exe
  `E4C46F6D...60A9BE`, old `mods/`):

  ```
  Going from CS_CLIENTLOADING to CS_ACTIVE for Player 2
  dvar set kbcoop_join_mode t=46650 n=2 mode=1 path=immediate
  dvar set kbcoop_join state t=46650 player=Player 2 ss=spectator h=0 al=0 o=(72, 240, 1.125)
  dvar set kbcoop_join immediate t=46650 player=Player 2 n=2 point=(72, 240, 1.125) gap=198.283
  dvar set kbcoop_join state t=46750 player=Player 2 ss=playing h=100 al=1 o=(72, 240, 1.125)
  ```

  The joiner's own window at CS_ACTIVE+0.4 s is still `MENU_INTEL LOADING...`
  (`task61-control-joiner-loading.jpg`). There is no `ClientSpawn` before `CS_ACTIVE`, so
  the strict "before begin" half of requirement 3 already held; the exposure is the fade
  window, where the body is linked and `takedamage = 1`.
- The scoreboard row exists from `CS_CONNECTED`
  (`src/server_mp/sv_snapshot_mp.cpp:2281`, `header.state >= CS_CONNECTED`) and shows
  999: `SV_CalcPings` forces `client_t.ping = 999` for every non-`CS_ACTIVE` client
  (`src/server_mp/sv_main_mp.cpp:1010`), `G_UpdateClientInfo` copies it into
  `sess.cs.score.ping` (`src/game_mp/g_active_mp.cpp:2427`). Measured control screenshot
  `task61-control-999.jpg` (Player 1 ping 22, Player 2 999 during `CS_CLIENTLOADING`).

## Fix

### 1. Hold every spawn path until the client's reveal (GSC)

`mods/kbcoop/maps/kbcoop/_kbcoop.gsc` `spawn_client`:

- `self endon("disconnect")` first, then `kbcoop_join_wait t=... active=...`.
- If the client is not yet `CON_CONNECTED` (`kbcoop_client_active` checks `getplayers()`,
  which is exactly the `CON_CONNECTED` set in `G_f_getplayers`), `self waittill("begin")`.
  This is the defensive path for a callback that starts before `ClientBegin`; the notify is
  not queued, so a bare `waittill` would hang on the replay path, hence the guard.
- `kbcoop_join_begin t=...`, then `wait bo1_join_reveal_ms / 1000` and
  `kbcoop_join_spawn t=... reveal_ms=...` before the existing
  normal/spectator/immediate branch.
- `bo1_join_reveal_ms` is a server dvar (command line `+set`), default **1500 ms**
  (`CL_FirstSnapshot`'s 500 + 750 ms plus margin), clamped 0..5000; `0` disables the extra
  hold for A/B.

No `ClientSpawn` happens before `CS_ACTIVE`, and none during the black/fade. The player
entity stays unlinked (`G_InitGentity`, `takedamage = 0`, no body in the entity snapshot;
`CG_UpdatePlayerDObj` needs a next-state), so it is not damageable and not a zombie target.

### 2. CONN row on the wire (server + cgame)

- `src/server_mp/sv_snapshot_mp.cpp` clientState loop: for
  `clients->header.state < CS_ACTIVE` only, set the snapshot row's
  `score.ping = 1023` and `attachedVehEntNum = 1023`, `attachedVehSeat = 0`.
  `score.ping` is a 10-bit `PING_BITS` netfield (`src/qcommon/msg_mp.cpp:1991`), so the
  prompt's `-1` would be truncated to 1023 on the wire; 1023 is the explicit sentinel, and
  a real ping is clamped to 999 by `SV_CalcPings`. The vehicle value is the legal "no
  vehicle" 1023 and covers the item 9 `attachedVehEntNum != 0` cgame assert for a row sent
  before the first `ClientEndFrame`. The general `ClientConnect` root cause is untouched
  (item 65).
- `src/cgame_mp/cg_snapshot_mp.cpp` `CG_CopyScoreFromClientState`: map the wire 1023 to
  `-1` before the `cg_ScoresPing_Interval` multiply.
- `CG_SetNextSnap`: skip `CG_UpdatePlayerDObj` for a snapshot client whose wire ping is
  the sentinel (belt and braces; no DObj for a connecting slot even if an entity delta
  ever arrives).
- `src/cgame/cg_sp_hud.cpp` `CG_SP_DrawClientScore` case 3 (the zombies Tab board) and
  `src/cgame_mp/cg_scoreboard_mp.cpp` `LCT_PING` (MP board): draw `CONN` when
  `score->ping < 0`, otherwise the number. The column width/alignment is unchanged and
  the row is not removed.

## Build

```
dist\_COMPILE_RELEASE.bat        (x86 VS 2022 developer prompt, UseEnv=true)
```

Final `dist\game\BO1Zombies.exe` SHA256
`DDEF4AB6AAB6153358C46F6DC01AD9609308B3C1A26B6F8882B4CDC3C2B7E1F1`;
`version.txt` `build hash: cd70545...-dirty`, `build type: release`.
The same C++/GSC also built as `49730CC0...48C3E` in an earlier incremental pass
(`t61-fix1`); the final rebuild only added the `active=` wait log and a fresh link
timestamp, and `t61-mode0`/`t61-10p`/the Mode B runs below used the final exe.

## Validation

### Mode A — dedicated, 640x480, `zombie_cod5_prototype`, `bo1_late_join_mode 1`

Same shape in control and fixed: dedicated server, `bo1_expectedplayers 1`,
`bo1_strict_wait 1`, an observer client (slot 0) in the live round (god), one late joiner
(slot 1) launched afterwards.

| | control (Task 60 exe) | fixed (49730CC0... / final DDEF4...) |
|---|---|---|
| `kbcoop_join_begin` | — (not logged) | `t=46650` (= CS_ACTIVE tick) |
| first spawn state | `ss=playing h=100` at `t=46750` (+100 ms) | `ss=spectator h=0` at `t=48150`, `ss=playing h=100` at `t=48250` (+1600 ms) |
| `kbcoop_join_spawn` | — | `t=48150 ... reveal_ms=1500` |
| joining client at +0.4 s | `MENU_INTEL LOADING...` | `MENU_INTEL LOADING...` |
| board during `CS_CLIENTLOADING` | 999 (`task61-control-999.jpg`) | `CONN` (`task61-fixed-conn.jpg`) |
| board after the reveal | 28 (control `t61-probe2b`) | 21-26 (`task61-fixed-ping.jpg`) |
| `task8_hurt` / `bo1_death` for the joiner before the reveal | none (not spawned before begin) | none |

The fixed server log (`%TEMP%\opencode\t61-fix1-host.log`):

```
Going from CS_CLIENTLOADING to CS_ACTIVE for Player 2
dvar set kbcoop_join_begin t=46650 player=Player 2 e=1
dvar set kbcoop_join_spawn t=48150 player=Player 2 e=1 reveal_ms=1500
dvar set kbcoop_join_mode t=48150 n=2 mode=1 path=immediate
dvar set kbcoop_join state t=48150 player=Player 2 ss=spectator h=0 al=0
dvar set kbcoop_join immediate t=48150 player=Player 2 n=2 point=(72, 240, 1.125) gap=198.283
dvar set kbcoop_join state t=48250 player=Player 2 ss=playing h=100 al=1
```

The same run with `bo1_late_join_mode 0` (`t61-mode0`) still spectates:
`kbcoop_join_mode t=50000 n=2 mode=0 path=spectator`, `Player 2 ... ss=spectator h=100`;
the spectator spawn also happened 1500 ms after begin.

### Mode A — ten-player dedicated round

`t61-10p` (Task 60 harness, dedicated, 10 joiners launched 3 s apart):

```
start_of_round t=73800 rn=1 n=10 unfrozen=10 invuln_off=10
task8_probe t=70050 n=10 rn=1 | Player 2 ... h=100 al=1 ss=playing | ... (ten rows)
```

Every joiner logged `kbcoop_join_wait ... active=1`, `kbcoop_join_begin`, and
`kbcoop_join_spawn ... reveal_ms=1500` 1500 ms later. The first n=10 proof is at t=70 s,
before the round gate's `start_of_round` (73.8 s): the gate still counted all ten, the
spawns happened at the reveal, and the round started. The later `ss=intermission` lines
(after t=150 s) are the normal zombie game-over of ten idle players, not a spawn failure.

### Mode B — headed listen host, CREATE MATCH -> Start Match

`t61-mb-obs4`: 640x480 host, `+set demo_enabled 1`, `sv_maxclients 10`,
`bo1_expectedplayers 1`, `bo1_late_join_mode 1`, `task8_final 1 task8_invuln 1` so the
host could stand in the open while observing; navigation
`Zombies -> Online -> CREATE MATCH -> Start Match` (the `t60-modeb` input path), then one
headed joiner with `+connect 127.0.0.1:3074`.

Host log:

```
bo1_slots join host=0 ... sv_maxclients=10 ... (host slot 0)
bo1_slots join host=0 ... (joiner slot 1)
kbcoop_join_wait t=56900 player=Player 2 e=1 active=1
kbcoop_join_begin t=56900 player=Player 2 e=1
kbcoop_join_spawn t=58400 player=Player 2 e=1 reveal_ms=1500
kbcoop_join state t=58400 player=Player 2 ss=spectator h=0 al=0 o=(100, -1240, 80.125)
kbcoop_join state t=58500 player=Player 2 ss=playing h=100 al=1 o=(-38, -1241, 92.125)
```

Host Tab shows `CONN` during the joiner's load (`task61-modeb-conn.jpg`) and 26 after the
reveal (`task61-modeb-ping.jpg`); the host stayed `h=100 al=1 ss=playing`. The joiner's
own screen was still the loading screen at `begin`+0.4 s in the control; in the fixed run
the body appears only after the 1500 ms hold (host-active vs host-after frames).

### Item 9 repro — headed listen host + 9 joiners launched together

`t61-mb-repro`: same CREATE MATCH host, 9 joiners launched 3-4 s apart (`t60-mb-join`),
`bo1_late_join_mode 1`. Result: `cg_snapshot_mp` **0** and `attachedVehEntNum` **0** in
every client log (c2..c10) and in the host log; no `Com_ERROR`/crash folder. The
`attachedVehEntNum = 1023` sanitisation for not-yet-active rows removed the item 9 assert
for this shape; the general pre-`ClientEndFrame` zeroing root cause is still item 65.

### HTA check

`dist\Server Host.hta` (dedicated, minplayers 10) + `dist\Server Join.hta`:
host `Server: zombie_cod5_prototype`; client `SV_DirectConnect`, `Going from
CS_CONNECTED to CS_CLIENTLOADING for Ryzen3600`, `CL_InitCGame 6.51 seconds`; the host did
not see `CS_ACTIVE` within 120 s — the known client-load stall (unchanged, later item),
not a launcher failure. Both games were stopped afterwards and
`launcher_server.json` was restored.

## Files

- `mods/kbcoop/maps/kbcoop/_kbcoop.gsc` — reveal gate, `kbcoop_client_active`,
  `kbcoop_join_reveal_ms`, `kbcoop_join_wait/begin/spawn` evidence.
- `src/server_mp/sv_snapshot_mp.cpp` — per-connecting-client CONN/vehicle sentinel.
- `src/cgame_mp/cg_snapshot_mp.cpp` — sentinel -> -1, skip DObj for connecting rows.
- `src/cgame/cg_sp_hud.cpp`, `src/cgame_mp/cg_scoreboard_mp.cpp` — draw `CONN`.
- `dev/tasks/task61-connecting-player-gate/task61-connecting-player-gate.md`,
  `dev/tasks/README.md`, `handoff.md`, `PROGRESS.md`.
- `docs/shots/task61-control-999.jpg`, `task61-control-joiner-loading.jpg`,
  `task61-fixed-conn.jpg`, `task61-fixed-ping.jpg`, `task61-fixed-joiner-loading.jpg`,
  `task61-modeb-conn.jpg`, `task61-modeb-ping.jpg`.

Logs: `%TEMP%\opencode\t61-{probe2b,fix1,mode0,10p,mb-obs2,mb-obs3,mb-obs4,mb-repro}-host.log`,
per-client `t61-*-c*.log`, run dirs `build\run\t61-*`, HTA `build\run\t61-hta`.

## Limitations

- The joining body is not in the observing client's view in the captured control/fixed
  frames: `kbcoop_spawn_immediate` picks the farthest `initial_spawn_points` struct, 191-198
  units from the observer and behind the start-room geometry. The body evidence is the
  server `ss=playing h=100` + the joining client's `MENU_INTEL LOADING...` frame at the
  same time, not a body JPG.
- `bo1_join_reveal_ms` is a constant (1500 ms) tied to `CL_FirstSnapshot`'s 500+750 ms
  fade; a future change to that fade must update the default.
- The listen-host Mode B observation used `task8_final 1 task8_invuln 1` to keep the host
  alive (god alone did not stop zombie damage in this port); the joining player's own
  vulnerability was not used as evidence in that run. The dedicated runs did not use
  invulnerability for the joiner.
- The HTA join client still stalls before `CS_ACTIVE` (known client-load issue, later
  item), so the HTA path proves boot/connect only.
- The mode-0 spectator path gets the same 1500 ms delay; it still spectates
  (`path=spectator`, `ss=spectator`).
