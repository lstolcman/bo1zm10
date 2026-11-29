# Listen-server slot accounting: `sv_maxclients 10` vs slot 1/10 (reference)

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

While decoding the 2026-11-29 listen-host crash
(`listen-host-attachedvehentnum-assert.md`) the snapshot bitmap showed the host on
server slot **1** and the ninth joiner on slot **10**, even though the host ran
`sv_maxclients 10`. That works only because `Demo_IsEnabled()` widens the join
loop to `sv_maxclients + 1`; with demo disabled a listen host may reject the
ninth joiner. This is not the crash cause, but it is a fragile 10-player limit
and needs a decision.

## Evidence

Crash report
`C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps\20261129-225607-6afd80c-dirty-client`:

- command line: `+set sv_maxclients 10 +set com_maxclients 10`
- dvar dump: `sv_maxclients "10"`, `com_maxclients "32"` (`com_maxclients` is
  read-only: console lines 242/243 and 9002/9003 say
  `com_maxclients is read only.`)
- console log lines 12514-12676, slot assignment:
  `SV_DirectConnect: 2, 0 -> ...` through `SV_DirectConnect: 10, 0 -> ...`
  (nine joiners on slots 2..10)
- the host's player is entity/client 1: `task8_probe ... Ryzen3600 e=1` and
  `task8_slots "slots t=1350 | slot0=Ryzen3600 ent=1"`; the cgame snapshot
  bitmap in the dump has nine clients at indices 1..9, no index 0
- `G_InitGame` sizes the game side from `com_maxclients`, not `sv_maxclients`:
  `src/game_mp/g_main_mp.cpp:1050` — `level.maxclients = com_maxclients->current.integer` (32)
- the server array is also allocated for 32:
  `src/server_mp/sv_init_mp.cpp:862` — `sizeof(client_t) * maxClients`

So slot 10 is in-bounds memory; the question is only whether it should be
assignable with `sv_maxclients 10`.

## Join-slot code

`src/client_mp/sv_client_mp.cpp:950-996` (`SV_DirectConnect`):

```cpp
startIndex = Com_GetPrivateClients();       // returns 0 in this port
...
if (Demo_IsEnabled()) {
    if (com_maxclients->current.integer < sv_maxclients->current.integer + 1)
        integer = com_maxclients->current.integer;
    else
        integer = sv_maxclients->current.integer + 1;   // 11
    endIndex = integer;
} else {
    endIndex = sv_maxclients->current.integer;          // 10
}
for (i = startIndex; i < endIndex; ++i) { ... first CS_FREE slot ... }
```

- `src/qcommon/common.cpp:4162-4176` — `Com_GetPrivateClients()` returns **0**
  (stub; retail's private/local-client count is not ported)
- in the crash run `onlinegame "1"` and `demo_enabled "1"`, so
  `Demo_IsEnabled()` is true (`src/demo/demo_common.cpp:2527-2544`) and
  `endIndex = 11` → slots 0..10 available, hence slot 10 was accepted
- with `Demo_IsEnabled()` false, the loop covers slots 0..9. The host is on
  slot 1 and slot 0 was not free in this run (otherwise the first joiner would
  have taken 0), so only slots 2..9 = 8 joiners would fit: a 10-player listen
  server would lose one player.

Why slot 0 was not free is not proven. The console log has no host
`SV_DirectConnect` line (the host's local client is set up before the captured
log starts), and `sv_privateClients "0"`. Candidate explanations to check:

- the host's local client was first connected on slot 0 and moved to slot 1
  during startup (slot 0 left non-free for a frame or as a placeholder)
- the engine reserves slot 0 for a private/demo/local client and starts real
  players at slot 1, in which case `endIndex` must be `sv_maxclients + 1` for
  every listen server, not only when demo is enabled

## What to test

1. Start a headed listen host exactly as `Server Host.hta` does, but with demo
   disabled (`demo_enabled 0` or a mode where `Demo_IsEnabled()` is false), then
   connect nine clients. Does the ninth get `EXE_SERVERISFULL`, and which slots
   are used?
2. Print or log `svs.clients[0].header.state` and
   `svs.clients[1].header.state` right after the first map load, plus the slot
   of the host's local client. This settles the 0/1 base question.
3. Same test on a dedicated server (`sv_maxclients 10`, no local client) to see
   whether joins start at slot 0 there. If yes, the loop is correct for
   dedicated and only the listen host needs the extra slot.
4. Decide the intended meaning: `sv_maxclients` = total players including the
   local host, or remote players only. The `.bat`/HTA files and
   `mods/10-PLAYERS.md` may already state it.

## Possible fixes (choose after the test)

- make `Com_GetPrivateClients()` return `sv_privateClients + 1` for a listen
  server (or the real local-client count) and keep `endIndex = sv_maxclients`,
  so slots 1..sv_maxclients-1 are joins; or
- keep the 1-based player slots and make `endIndex = sv_maxclients + 1` for
  listen servers (not tied to `Demo_IsEnabled()`); or
- find and free/avoid whatever holds slot 0 so joins start there.

Do not change this as part of the attachedVehEntNum fix; it is a separate slot
policy decision.

## Limitations

- Only one run inspected; the ninth joiner on slot 10 was accepted, so this is a
  latent risk rather than an observed failure.
- `com_maxclients` being read-only at 32 means memory is never the limit; only
  the admission loop matters.
- The 2026-11-29 crash itself is explained by
  `listen-host-attachedvehentnum-assert.md` and is unrelated to this note.

## References

- `src/client_mp/sv_client_mp.cpp:950-1010` — `SV_DirectConnect` slot search
- `src/qcommon/common.cpp:4162-4176` — `Com_GetPrivateClients`
- `src/demo/demo_common.cpp:2527-2544` — `Demo_IsEnabled`
- `src/game_mp/g_main_mp.cpp:1050` — `level.maxclients`
- `src/server_mp/sv_init_mp.cpp:855-872` — `SV_AllocateClientMemory`
- console log in the crash report zip, lines 12514-12676 and the dvar dumps
- `dist/Server Host.hta:585-608` — host command line
