# Task 60 — listen-server slot accounting (`sv_maxclients 10`, demo 0/1)

**Status: DONE 2026-11-30**

Source note (reference only, do not edit): `todos/bugs/listen-server-slot-accounting.md`.

## Goal

Make the server slot policy deterministic so that, with `sv_maxclients 10`:

- a **listen host** (CREATE MATCH / headed host, host is a player) accepts exactly
  **9 remote joiners**, i.e. 10 players including the host, with
  `Demo_IsEnabled()` **false and true** (`demo_enabled 0` and `1`);
- a **dedicated server** still accepts exactly **10 remote clients**;
- no ninth joiner gets `EXE_SERVERISFULL`;
- all ten players are visible to the game (`status`, `getplayers()` /
  `task8_probe2 n=10`) — no hidden slot 10;
- round/join behavior is otherwise unchanged.

Do **not** raise `sv_maxclients` in the launchers or rely on
`Demo_IsEnabled()` widening the join loop. `com_maxclients` is read-only 32 and
memory is never the limit.

## Decision to settle

`SV_DirectConnect` (`src/client_mp/sv_client_mp.cpp:950-996`) uses:

```
startIndex = Com_GetPrivateClients();        // 0 in this port
if (Demo_IsEnabled()) ++startIndex;           // 1 when online+demo_enabled
endIndex = Demo_IsEnabled() ? sv_maxclients+1 : sv_maxclients;
```

The host's own local client goes through the same path. Whether a listen host
keeps 10 player slots with demo off depends on the host's slot and whether
slot 0 is usable. Instrument `svs.clients[0..11]` and decide from evidence, then
encode one policy.

## Plan

1. Temporary `bo1_slots` log at map load and after every accepted join: slot,
   `header.state`, `name`, `bIsDemoClient`, `netchan.remoteAddress.type`,
   `connectState`, plus `Com_GetPrivateClients()`, `sv_maxclients`,
   `com_maxclients`, `Demo_IsEnabled()`, and the host/local-client slot.
2. Rebuild Release with `dist\_COMPILE_RELEASE.bat`; record exe SHA256 and
   `version.txt`.
3. Mode B listen host (`CREATE MATCH` → `Start Match`, 640x480) with 9 joiners,
   twice: `demo_enabled 1` (default) and `+set demo_enabled 0`, both with
   `sv_maxclients 10`.
4. Dedicated control with 10 joiners, plus the HTA host/join smoke check.
5. Implement the deterministic policy, re-run the three cases on the final exe.
6. Test the `dist\Server Host.hta` (dedicated) + `dist\Server Join.hta` path.

## Acceptance

- listen + 9 joiners accepted with demo 0 and demo 1 (`sv_maxclients 10`), no
  `EXE_SERVERISFULL`, `task8_probe2 n=10` / `status` shows ten players;
- dedicated still accepts 10;
- no new `Com_ERROR`/assert/crash folder;
- one commit with the full AGENTS.md template.

---

## Result / detailed summary

DONE 2026-11-30. Full write-up: `docs/task60-listen-server-slots.md`.

- **Decision:** `sv_maxclients` counts players. A listen host uses player slots
  `0..sv_maxclients-1` (host slot 0, remote joiners 1..9 for 10 slots);
  `Demo_IsEnabled()` no longer widens the range. Dedicated keeps its retail
  behaviour unchanged (0..9 without demo; 1..10 with the demo client in slot 0).
- **Root cause:** `SV_DirectConnect` applied `++startIndex` and
  `endIndex = sv_maxclients + 1` to listen servers too. On an HTA-style listen
  host with `onlinegame 1` and `demo_enabled 1`, the host took slot 1 and the
  ninth joiner slot 10; game scripts scan only `0..sv_maxclients-1`, so the
  ninth joiner was accepted but never counted and the round never started.
- **Fix:** `src/client_mp/sv_client_mp.cpp` `SV_DirectConnect`: dedicated branch
  untouched; listen branch selects `startIndex = 1` when a `NA_LOOPBACK` local
  client is connected, else 0, and `endIndex = min(com_maxclients,
  sv_maxclients)`. Permanent `bo1_slots` diagnostic at map load and each join.
- **Validation:** final exe SHA256 `E4C46F6D...60A9BE`, version
  `adf3293-dirty`. Listen host + 9 joiners, `sv_maxclients 10`: CREATE MATCH
  demo 1 (host 0, joiners 1..9, `task8_probe2 n=10`), CREATE MATCH demo 0 (same),
  HTA-style `+devmap` demo 1 with `Demo_IsEnabled=1` (same; this was host 1,
  joiners 2..10, `n=9` before the fix), dedicated demo 0 control (joiners 0..9,
  ten `status` rows). No `EXE_SERVERISFULL`; no new crash from the final runs.
  HTA host/join smoke booted and connected (`CL_InitCGame 6.45 s`, known
  not-`CS_ACTIVE` client-load stall). JPGs `docs/shots/task60-modeb-demo1.jpg`,
  `task60-modeb-demo0.jpg`.
- **Limitations:** listen-host demo *recording* loses slot 0 to the host
  (`SV_AddDemoClient` stops recording); dedicated recording is unchanged. Two
  interim runs hit the separate pre-existing `attachedVehEntNum` assert during
  loading; final validation runs did not. Only `zombie_theater` / loopback
  joiners were tested.

