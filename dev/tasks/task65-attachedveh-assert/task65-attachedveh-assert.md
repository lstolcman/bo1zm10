# Task 65 — listen-host `cg_snapshot_mp.cpp(1210) ci->attachedVehEntNum != 0` on a join burst

**Status: DONE 2026-11-30 (verification only; no code change)**

Source note (reference only, not edited):
`todos/bugs/listen-host-attachedvehentnum-assert.md`.

## Goal

Verify whether the reported listen-host assert still fires on the current tree
(`main` `902c99f`, Task 64), and patch the documented root cause **only if it
still fires**:

```
cg_snapshot_mp.cpp(1210): ci->attachedVehEntNum != 0
```

The cgame assert stays in place: it caught a real invalid state and must keep
catching it. `bo1_assert_nonfatal` must not be added to the host.

## Reported shape (source note)

- Headed listen host, `zombie_cod5_prototype`, 640x480, `sv_maxclients 10`,
  `bo1_expectedplayers 1`, `bo1_late_join_mode 1`, no
  `bo1_assert_nonfatal`.
- Host played alone into round 4 (`server_time_ms 431250`), then nine clients
  joined within ~1 s.
- The host cgame asserted in `CG_SetNextSnap` while copying the newest
  client's `attachedVehEntNum = 0`:
  `CG_ProcessSnapshots -> CG_DrawActiveFrame -> CL_CGameRendering`.
- Crash report `20261129-225607-6afd80c-dirty-client`, build
  `BO1 6afd80c-dirty 2026-11-29T21:39:28Z Release Win32`.
- Older reports with the same signature: `20261128-111333` and the Task 3
  baseline crash, both around a reconnect storm
  (`SV_MapRestart -> SV_ReconnectClients`).

## Relevant code (verified in this tree)

- `src/client_mp/g_client_mp.cpp:390-491` `ClientConnect`
  - `:427` `memset(client, 0, sizeof(gclient_s))`; only
    `:446` `client->sess.cs.clientIndex = clientNum` is restored from the
    zeroed state, so `attachedVehEntNum` is 0 after a connect.
  - `:463` `client->sess.scriptPersId = scriptPersId;` is outside the
    `newClient` block, so an init placed after it covers `SV_DirectConnect`,
    `SV_SpawnServer` and `SV_ReconnectClients`.
- `src/client_mp/g_client_mp.cpp:644` `ClientSpawn` (via `G_SpawnPlayer`) sets
  `client->sess.cs.attachedVehEntNum = 1023`.
- `src/game_mp/g_active_mp.cpp:2404-2408` `G_UpdateClientInfo` also sets 1023
  when not viewlocked; `ClientEndFrame` calls it at `:2535`.
- `src/game_mp/g_main_mp.cpp:3567-3609` `G_RunFrame` calls `ClientEndFrame`
  for **every in-use client entity**, not only for spawned players. This
  narrows the note's claimed window: after the first server frame following
  `ClientConnect`, `G_UpdateClientInfo` has already written 1023 even though
  no `ClientSpawn` has happened.
- `src/server_mp/sv_snapshot_mp.cpp:2279-2325` `SV_BuildClientSnapshot`
  copies `G_GetClientState(i)` for every `header.state >= CS_CONNECTED`
  (`:2281`, `:2285`). Task 61 sanitizes only rows with
  `header.state < CS_ACTIVE` (`:2292-2297`: ping 1023, vehicle 1023, seat 0).
- `src/cgame_mp/cg_snapshot_mp.cpp:571-582` copies the wire value into
  `ci->attachedVehEntNum` and asserts `!= 0`; the assert text keeps the SP
  source line 1210.
- `src/client_mp/sv_client_mp.cpp:1149` calls the game `ClientConnect` before
  `:1164` sets `CS_CONNECTED`; `:1851-1872` `SV_ClientEnterWorld` sets
  `CS_ACTIVE` and calls `ClientBegin`.
- `src/server_mp/sv_main_mp.cpp:1320-1358` frame order:
  pre-frame event loop -> `SV_RunFrame` (pre event loop, `G_RunFrame`, post
  event loop) -> `SV_PostFrame` (which builds/sends snapshots) -> post-frame
  event loop.
- `mods/kbcoop/maps/kbcoop/_kbcoop.gsc:99-130` `spawn_client` waits for
  `begin`/`CS_ACTIVE` and then holds every spawn path for
  `bo1_join_reveal_ms` (default 1500 ms).
- `mods/task8shots/maps/task8shots/_shots.gsc:106-118` Task 62
  `bo1_level_restart` gate for the `fast_restart` / `SV_ReconnectClients`
  path.

## Why it may still fire despite Task 61

Task 61 sanitizes only non-`CS_ACTIVE` snapshot rows. A row that first
appears while `CS_ACTIVE` still carries whatever `sess.cs` holds at that
moment. The note's root cause (0 from `ClientConnect`) would still reach the
host cgame if such a row is snapshotted before `G_UpdateClientInfo` /
`ClientSpawn` writes 1023. Against that, `G_RunFrame` runs `ClientEndFrame`
(and therefore `G_UpdateClientInfo`) for every in-use client, so on the
current tree the zero may only survive for a single frame or not at all.
Task 60 also changed listen-slot accounting (host slot 0, joiners 0..9)
after the report, so the old report's out-of-range slot possibility is gone.

**Decision rule:** run the report's join burst and the reconnect path. Patch
`ClientConnect` with the one-line init only if the assert/crash folder is
reproduced. Otherwise commit the verification result and record the residual
one-frame root cause under Limitations.

## Conditions to exercise

- Mode B headed listen host at 640x480: Zombies -> Online -> CREATE MATCH ->
  Start Match, `zombie_cod5_prototype`, `sv_maxclients 10`,
  `com_maxclients 10`, `bo1_expectedplayers 1`, `bo1_late_join_mode 1`,
  `developer 1`, no `bo1_assert_nonfatal`.
- Reach round 2+ before the burst (the report was round 4). The host's
  `task8shots` invulnerability keeps it alive while alone; a test-only
  round-advance mod in the ignored `dist\game\mods` tree may end round 1
  without touching the tracked tree.
- Launch nine headed joiners within ~1 s of each other; each uses a separate
  `fs_h`/`net_port`, `+connect 127.0.0.1:3074`.
- Repro B: force a round restart/reconnect on a full listen host
  (`fast_restart`/`map_restart` or the R game-over path) and watch the same
  log/crash evidence.

## Acceptance

1. The join burst is exercised with the host rendering in round 2+, and the
   assert result is unambiguous: either a new crash folder / `assert` log, or
   no new folder and the host stays in game.
2. If it fires: the one-line `ClientConnect` init is applied, Release is
   rebuilt, and both repros plus a normal join are clean (nine joiners reach
   `CS_ACTIVE`, spawn and play; host keeps running; no crash folder).
3. If it does not fire: no `ClientConnect` change; the result doc states the
   finding, the logs/frames that show why, and the residual one-frame window
   for future timing changes.
4. No unrelated changes; cgame assert untouched; no `bo1_assert_nonfatal`.

## Build / evidence

- Rebuild Release with `dist\_COMPILE_RELEASE.bat` from an x86 VS 2022
  developer prompt; record the exe SHA-256 and `version.txt`.
- HTA check: `dist\Server Host.hta` dedicated + one `dist\Server Join.hta`
  client must boot/connect (record any launcher failure).
- Evidence: `%TEMP%\opencode\t65-*`, `build\run\t65-*`, host/joiner logs
  around `SV_DirectConnect: 10`, `Going from CS_CONNECTED to
  CS_CLIENTLOADING`, `CS_ACTIVE`, `kbcoop_join_*`, screenshots of the host in
  round 2+ and the joined clients, crash folders before/after.

---

## Result / detailed summary

**DONE 2026-11-30 (verification only; no code change).** Full write-up:
`docs/task65-attachedveh-assert.md`.

- **Assert did not fire.** Four Mode B headed listen-host runs on
  `zombie_cod5_prototype` in round 2 (`t65-reproA1..A3`, nine joiners ~0.8 s
  apart; `t65-reproB3` on the rebuilt exe after the owner deleted the build
  tree) produced no `cg_snapshot_mp.cpp(1210)` / `ci->attachedVehEntNum` line
  and no new crash folder. A1 and B3 reached **9/9** `CS_ACTIVE`; A2/A3 reached
  8/9 because one client timed out in the known `LOADING... clients` phase after
  a successful `CL_InitCGame` (`sv_timeout 240`, `EXE_TIMEDOUT`, state 4), not
  because of the assert. All active joiners spawned (`kbcoop_join_spawn ...
  reveal_ms=1500`, `task8_probe n=10/9 rn=2`, `ss=playing`) and the host stayed
  in game. `ClientConnect` was not changed; the cgame assert and the fatal
  default are untouched.
- **Why the 1500 ms pre-spawn hold is not a zero window:** `G_RunFrame` calls
  `ClientEndFrame` for every in-use client entity (`g_main_mp.cpp:3567-3609`),
  and `ClientEndFrame` calls `G_UpdateClientInfo`
  (`g_active_mp.cpp:2535`), which writes 1023 (`:2404-2408`) on the first
  server frame after `ClientConnect`, long before `CS_ACTIVE`. The 1500 ms hold
  delays only `ClientSpawn`; it does not leave `sess.cs.attachedVehEntNum` at 0.
  Task 61's `< CS_ACTIVE` sanitization is still correct; a `CS_ACTIVE` row
  already carries 1023.
- **Repro B:** `/map_restart` on the 10-player listen host reconnected all ten
  clients (`Going from CS_CONNECTED to CS_CLIENTLOADING`), reloaded the map and
  reran the Task 64 deferred table refill (`deferred checksums client=
  server=-2017597643`, `refilled 0 ... kept 767`) with no assert/crash. With all
  nine joiners active on the rebuilt exe (`t65-reproB3`), the window was
  unresponsive for ~11 s and recovered (`SendMessageTimeout` 13:52:16 ->
  13:52:17, CPU ~320%); that is the known synchronous map re-init hitch.
- **Why one joiner timed out:** A2 `Task65J9` and A3 `Task65J2` completed
  `CL_InitCGame` (equal deferred checksums, `refilled 0`), reached
  `LOADING... clients`, and stopped there (`headicon_american`/menufile errors
  for A2; `Unlock_Bink_textures2: LockRect failed` for A3). The host dropped
  them at state 4 after `sv_timeout 240` with `EXE_TIMEDOUT`. This is the known
  one-client load stall, not the assert and not a Task 61/62/64 regression. Exact
  lines are in `docs/task65-timeout-lines.txt`; a B3 j9 stall was captured as a
  1.26 GB full minidump plus log under `%TEMP%\opencode\t65-hung-b3-j9-*`, but
  cdb could not unwind its WOW64 guest stacks.
- **HTA check:** `t65-hta` (first build) booted the dedicated
  `dist\Server Host.hta` on `zombie_pentagon`; the `dist\Server Join.hta` client
  connected (`CS_CONNECTED -> CS_CLIENTLOADING`, `CL_InitCGame 8.37 s`), no
  `Com_ERROR`/assert. The host did not log `CS_ACTIVE` within 120 s (known Task
  63/64 HTA stall, unchanged); `launcher_server.json` restored.
- **Separate open issue (not fixed here):** with at least one client still in
  `LOADING... clients`, `/map_restart` left the host window "Not Responding" for
  >113 s (B1) and B2 was killed after ~22 min; the B1 log shows forward progress
  through the map load/reconnect, so a deadlock is not proven, but a host stack
  is still missing. B1/B2 host and j9 dumps were not captured (processes gone,
  `build/` deleted). This is recorded as an open issue with the surviving
  harness logs and the B1 screenshot, not as an assert cause.
- **Limitations:** the assert window is still one-frame-wide in theory; the
  zero initializer remains in `ClientConnect` and a future
  snapshot-before-first-`ClientEndFrame` or out-of-range-slot change could
  bring it back. A2/A3 lost one joiner to the known load stall; the
  round-advance mod was test-only in the ignored `dist\game` tree; Repro B
  used `/map_restart`, not the `R`/`fast_restart` branch.
