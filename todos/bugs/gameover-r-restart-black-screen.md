# Game over -> one player presses R -> all clients black, nothing drawn (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records a bug finding for a future owner decision. It is **not** a task
> and is not scheduled by the project task list (`PLAN.md`, `PROGRESS.md`,
> `handoff.md`, `dev/tasks/README.md`). Skip `todos/` during a task set. Do not
> change code, configs, mods or runner defaults because of this file.
>
> Promote it into a real task only after an explicit user decision.

Date: 2026-11-29

## Owner report

After all players are killed by zombies, the game-over scoreboard and the
`Press R to restart` hint show. One player presses R. After that **every client
is on a black screen and nothing is drawn** (no loading screen, no HUD, no
world). It never recovers.

Expected: reload the round in place. The map is already loaded, so there should
be no map loading; fade from dark and show the player spawned at a random spawn
point.

## Conditions

- `zombie_cod5_prototype` (Nacht der Untoten), dedicated server
  (`build-koledzy\Release`, `BO1 eacad2f-dirty 2026-11-29T16:18:17Z Release Win32`).
- Nine clients in the reported run (`Player 1` … `Player 9`).
- Normal play: `task8_final 0`, `task8_invuln 0`; `bo1_expectedplayers` set for
  the group; `bo1_join_freeze_ms` / strict mode as in the owner's launcher.
- The owner supplied the server log; this note has **not** yet been reproduced in
  a controlled headed 10-player run (see the reproduction plan).

## Evidence (owner server log)

The restart path is a full level shutdown/rebuild, not an in-place round reload:

```
==== ShutdownGame (0) ====
G_FreeEntity: Player 1 is being freed.
...
G_FreeEntity: Player 9 is being freed.
SV_FreeClientScriptId: 1, 1387 -> 0
SV_FreeClientScriptPers: 1, 0 -> 1387
...
------- Game Initialization -------
gamename: Call of Duty...
gamedate: Nov    5 2010
Spawner at (2086.7 176.6 18.2) is in solid
Spawner at (2081.1 130.9 18.2) is in solid
Spawner at (2086.1 76.2 18.2) is in solid
-----------------------------------
Error: Could not load rawfile "shock/zombie_death.shock".
Error: couldn't open 'shock/zombie_death.shock'.
'0' is not a valid value for dvar 'bg_shock_viewKickPeriod'
    Domain is any number from 0.001 to 1000
'0' is not a valid value for dvar 'bg_shock_soundFadeInTime'
    Domain is any number from 0.001 to 1000
There were errors when building fast file 'zombie_cod5_prototype'
ERROR: No collmap for bone [door_l_jnt_d] but it has a physPreset [...]
ERROR: No collmap for bone [door_r_jnt_d] but it has a physPreset [...]
ERROR: No collmap for bone [hood_jnt_d] but it has a physPreset [...]
Hitch warning: 796 msec frame time
```

Earlier in the same log the server was still loading the group:

```
bo1_empty_reset: first client connected; empty reset armed (delay 2000 ms)
bo1_waitnames: 9 names (9 loading): 'Player 5|Player 4|Player 8|Player 7|Player 3|Player 2|Player 9|Player 1|Player 6'
Hitch warning: 9065 msec frame time
```

The full `ShutdownGame (0)` + `Game Initialization` + `building fast file` cycle
means R took the "restart the level" path. The `Spawner … is in solid` warnings
and the missing `shock/zombie_death.shock` rawfile are map/build noise to note,
not necessarily the black-screen cause.

## What to look at later

- The R forwarding path from Task 48 (`Press R` -> server restart) and whether it
  uses `fast_restart` / `SV_MapRestart` or a full `map` load. The log shows a full
  shutdown/rebuild, which is the wrong shape for a round reload.
- Client state after the restart: black screen with nothing drawn is usually
  `CA_LOADING` / `CA_CONNECTING` with the loading screen not painted, or a
  `Com_LoadFrontEnd`/`map frontend` detour. Check `CL_GetLocalClientConnectionState`
  and `bo1_loading` / `loadscreen_<map>` logs on a client.
- The existing game-over fixes: `docs/task48-gameover-r-restart.md`,
  `docs/task48b-gameover-blackout.md`, `docs/task48c-autosave-while-dead.md`,
  `docs/task48d-esc-menu-on-gameover.md`.
- `task8_round`, `kbcoop` round-end respawn and the `bo1_gameover` / `M 1` flag.
- Whether all nine clients are still `CS_ACTIVE` after the restart or whether the
  restart drops/reconnects them.

## Reproduction plan (future task, not this note)

1. Dedicated server (`dist\Host Dedicated.bat 10` or the HTA) on
   `zombie_cod5_prototype`, `bo1_strict_wait` as needed for the group.
2. Ten headed 640×480 clients, **ultra low** settings, from `build-koledzy\Release`
   (the same `dist` runners / `%TEMP%\opencode\t54-headed10p.ps1` harness; run
   folders keep per-client logs).
3. Let all players die (round loss), wait for the scoreboard and `Press R to
   restart`, then press R on one client.
4. Capture every client's `main\console_mp.log` and a JPG every 1-2 s for 10-15 s
   after R. Confirm whether the server does `ShutdownGame` + `Game
   Initialization` and whether any client reaches `CA_ACTIVE` again.
5. Repeat 2-3 times; this is reported as intermittent/shape-dependent.

## References

- Owner server log excerpt (pasted 2026-11-29).
- `docs/task48-gameover-r-restart.md`, `docs/task48b-gameover-blackout.md`,
  `docs/task48c-autosave-while-dead.md`, `docs/task48d-esc-menu-on-gameover.md`.
- `todos/feature/round-restart-late-joiner.md` (a different round-restart stall).
