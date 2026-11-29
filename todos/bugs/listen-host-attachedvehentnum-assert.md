# Listen host asserts on `ci->attachedVehEntNum != 0` when players join (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records a bug finding for a future owner decision. It is **not** a task
> and is not scheduled by the project task list (`PLAN.md`, `PROGRESS.md`,
> `handoff.md`, `dev/tasks/README.md`). Skip `todos/` during a task set. Do not
> change code, configs, mods or runner defaults because of this file.
>
> Promote it into a real task only after an explicit user decision.

Date: 2026-11-29

## Why this exists

A headed listen host running `zombie_cod5_prototype` crashed the moment nine pure
clients joined at once. The report was triaged on 2026-11-29; this note records the
root cause, the exact evidence and the proposed one-line engine fix so it is not
lost. It also explains the older one-off report `20261128-111333` and the Task 3
baseline crash, which have the same signature.

## Symptom

- Report:
  `C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps\20261129-225607-6afd80c-dirty-client`
- Build: `BO1 6afd80c-dirty 2026-11-29T21:39:28Z Release Win32`
  (sha `6afd80c5e367b6ade11c53150352a24aca7b852b`)
- `reason: assert`
  `cg_snapshot_mp.cpp(1210): ci->attachedVehEntNum != 0`
  (the port's code is `src/cgame_mp/cg_snapshot_mp.cpp:568-577`; the assert keeps
  the SP source line in its text)
- Exception `0x80000003` in `Assert_MyHandler`, called from
  `CG_SetNextSnap+0x808`;
  stack `CG_ProcessSnapshots -> CG_DrawActiveFrame -> CL_CGameRendering ->
  SCR_UpdateFrame -> Com_Frame_Try_Block_Function -> WinMain`
- Map / role: `zombie_cod5_prototype`, listen-server client, zombies, `tdm`,
  **players 9 / max 10**, `server_time_ms 431250` (round 4)
- Host command line highlights: `+set sv_maxclients 10 +set com_maxclients 10
  +set bo1_expectedplayers 1 +set bo1_late_join_mode 1`, **no
  `bo1_assert_nonfatal`** (the assert is fatal by default)
- `fs_mods "kbcoop task8shots"`; `bo1_late_join_mode 1` comes from
  `dist/Server Host.hta:598` and makes kbcoop spawn joiners immediately

Console log (`console_mp.log` in the report zip):

- the host played alone for ~431 s (zombies round 4, `task8_round ... rn=4`
  at t=392050)
- lines 12514-12676: nine clients connect in about one second
  (`SV_DirectConnect: 2` .. `SV_DirectConnect: 10`, each followed by
  `Going from CS_CONNECTED to CS_CLIENTLOADING`), then the process dies
- no round restart before the crash; this is a plain mid-round join burst

## Dump evidence

The dump is `MiniDumpNormal` and the public PDB has no locals, so the
`CG_SetNextSnap` frame was decoded from its disassembly (see the sibling
`pdb-public-symbols-and-locals.md`).

The failing check is at `BO1Zombies.exe+0x21621a`:

```
006161fe  mov ecx,[esi+eax+3A750h]   ; ecx = snapshot->clients[num].attachedVehEntNum
00616205  mov [edx+edi+5F4F4h],ecx   ; ci->attachedVehEntNum = ecx
0061621a  test ecx,ecx
0061621c  jne  ok
0061621e  push ... "ci->attachedVehEntNum != 0"
```

Stack values at the call (caller `esp = 0x0019ED58`):

| slot | value | meaning |
|---|---|---|
| `[esp+0Ch]` | `0x03909EC0` | snapshot pointer |
| `[esp+14h]` | `0x2A6DFB00` | `cgameGlob` (`cgArray[localClientNum]`) |
| `[esp+28h]` | `0x680` | `num * 0xD0` (`sizeof(clientState_s)` = 208) → **num = 8**, the 9th entry |
| `[esp+24h]` | `0x3408` | `clientIndex * 0x5C8` (`sizeof(clientInfo_t)` = 1480) → **clientIndex = 9** |
| pushed `ecx` | `0` | the failing `attachedVehEntNum` value |

The `clientIndex[]` bitmap that `CG_SetNextSnap` fills is at `0x0019EE90`
(`memset` target `[esp+13Ch]`, loop store `[esp+eax*4+138h]`); it contains nine
`1`s at indices **1..9**. So the snapshot held exactly clients 1..9, in order,
and the assert fired on the last (newest) one. Clients 1..8 had a valid value,
otherwise the loop would have asserted earlier.

Report header `players: 9` matches: host + eight joiners were in the snapshot;
the ninth joiner (`SV_DirectConnect: 10`) connected after it was built.

## Root cause

`ClientConnect()` wipes the client struct and never initialises the vehicle field:

- `src/client_mp/g_client_mp.cpp:427` — `memset(client, 0, sizeof(gclient_s))`
- `:446` — only `client->sess.cs.clientIndex = clientNum` is restored
- `client->sess.cs.attachedVehEntNum` therefore stays **0**

It first becomes `1023` (`ENTITYNUM_NONE`) at spawn:

- `src/client_mp/g_client_mp.cpp:644` — `ClientSpawn`
  (`G_SpawnPlayer`) sets `client->sess.cs.attachedVehEntNum = 1023`
- `src/game_mp/g_active_mp.cpp:2401` — `G_UpdateClientInfo`, called from
  `ClientEndFrame` (`:2530`), which only runs for entities with the client
  handler (set in `ClientSpawn` at `:615`)

The snapshot includes every client from `CS_CONNECTED` on and copies the game
client state verbatim:

- `src/server_mp/sv_snapshot_mp.cpp:2281` —
  `if ( clients->header.state >= CS_CONNECTED )`
- `:2284-2285` — `memcpy(v12, G_GetClientState(i), sizeof(clientState_s))`

`SV_DirectConnect` calls the game `ClientConnect` before it sets
`CS_CONNECTED` (`src/client_mp/sv_client_mp.cpp:1098`, then `:1113`), so the only
window in which a snapshot can carry a bad value is **ClientConnect →
ClientSpawn**. During that window the clientState is on the wire with
`attachedVehEntNum = 0`, and the host cgame's assert is fatal.

Why this run:

- all nine clients joined at once; `bo1_late_join_mode 1` makes kbcoop run
  `level.spawnPlayer` immediately for each joiner
  (`mods/kbcoop/maps/kbcoop/_kbcoop.gsc:80-86, 114-149`), so clients 2..8 were
  already spawned and carried 1023
- the newest client in the snapshot (client 9, `Player 7`, gamestate at log lines
  12634-12643) had not been spawned yet and carried 0
- only the host's cgame was parsing snapshots; the joiners were still loading

Same root cause as the older reports:

- `20261128-111333` (the one-off `cg_snapshot_mp.cpp(1210)` assert after a
  gamestate resend) and the Task 3 baseline crash at 733 s both happened around
  a reconnect storm. `SV_MapRestart` → `SV_ReconnectClients`
  (`src/server_mp/sv_ccmds_mp.cpp:36-62`) calls `ClientConnect` for every client,
  and each client stays at 0 until the game respawns it. The earlier "delta
  desync" explanation in `handoff.md` is a consequence, not the root: the server
  really holds 0, and the delta codec default is 0 too
  (`src/qcommon/msg_mp.cpp:1958`).

## Proposed fix (NOT implemented)

In `src/client_mp/g_client_mp.cpp`, `ClientConnect()`, after
`client->sess.scriptPersId = scriptPersId;` (outside the `newClient` block, so it
also covers the zombies reconnect path):

```cpp
// zombies: SV_BuildClientSnapshot() sends a clientState for every slot from
// CS_CONNECTED on, but ClientSpawn/G_UpdateClientInfo only set this later. The
// zeroed value made the host cgame assert (cg_snapshot_mp.cpp:1210,
// ci->attachedVehEntNum != 0) when a joiner appeared before its first spawn
// (late join / round-restart reconnect storm).
client->sess.cs.attachedVehEntNum = 1023;
client->sess.cs.attachedVehSeat = 0;
```

This covers all three entry points that call `ClientConnect`
(`SV_DirectConnect`, `SV_SpawnServer`, `SV_ReconnectClients`) and leaves the
cgame assert in place, because the assert caught a real invalid state.

Optional defence-in-depth (not needed with the init): in
`SV_BuildClientSnapshot`, coerce a 0 to 1023 for clients whose header state is
still `CS_CONNECTED`/`CS_CLIENTLOADING`. Prefer the single source of truth above.

## Validation plan

1. Rebuild Release.
2. Headed listen host exactly as the report: `Server Host.hta`,
   `zombie_cod5_prototype`, `sv_maxclients 10`, `bo1_expectedplayers 1`,
   `bo1_late_join_mode 1`; reach round 2+, then launch all nine joiners at once.
   Pass = no new crash folder, host stays in game, all joiners spawn.
3. Round-restart / reconnect soak with 10 players (the `20261128-111333` and
   Task 3 window). Pass = no `attachedVehEntNum` assert.
4. Optional instrumented run: temporary `Com_Printf` in
   `SV_BuildClientSnapshot` when `attachedVehEntNum == 0`; it must fire before
   the fix and never after.

## Limitations

- Not fixed or re-run as of 2026-11-29; this note is triage only.
- The report's `bo1_expectedplayers 1` means the host started a one-player game
  and the joiners are all late joins; the same window exists after a map restart
  even in a full game.
- Slot numbering oddities seen in this run (host on slot 1, joiner on slot 10
  with `sv_maxclients 10`) are documented separately in
  `listen-server-slot-accounting.md`; they are not the cause of this crash.

## References

- `src/cgame_mp/cg_snapshot_mp.cpp:566-577` — clientState copy and assert
- `src/client_mp/g_client_mp.cpp:390-491, 532-644` — `ClientConnect`,
  `ClientSpawn`, `G_SpawnPlayer`
- `src/game_mp/g_active_mp.cpp:2305, 2401, 2530` — `G_UpdateClientInfo`
- `src/server_mp/sv_snapshot_mp.cpp:2281-2309` — snapshot client list
- `src/client_mp/sv_client_mp.cpp:1098, 1113` — `ClientConnect` before
  `CS_CONNECTED`
- `src/server_mp/sv_ccmds_mp.cpp:36-62` — `SV_ReconnectClients`
- `mods/kbcoop/maps/kbcoop/_kbcoop.gsc:61-149` — late-join spawn
- `dist/Server Host.hta:595-600` — host command line (`bo1_late_join_mode 1`)
- `todos/findings.md` item 3 — the older `20261128-111333` occurrence
- `handoff.md` — Task 3 baseline crash write-up (lines ~2697-2733)
