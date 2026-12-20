# Task 91 - held movement keys must not be cleared by player-spawn callbacks

Status: IN PROGRESS

Branch: create from `main` when starting (for example
`task91-spawn-key-clear`)

GitHub issue: none

## Goal

A player's held movement key must follow the physical keyboard while zombie
players spawn:

- An existing player holding `W` must keep moving when another player joins the
  running server; they must not have to release and press `W` again.
- The local player returning from spectator/rejoin while holding `W`
  (`bo1_late_join_mode` 0 at round end, or a reconnect/immediate spawn) must
  keep moving without re-clicking `W`.
- A player who is **not** holding `W` when they respawn/rejoin/spectate-exit
  must stay still (`forwardmove = 0`). The fix must not synthesize, preserve or
  re-trigger movement on its own; it only stops clearing keys that the player
  is physically still holding.

Focus is zombie maps only. Do not change multiplayer maps.

## Owner report and agreed behavior (2026-12-20)

While a server is running, players move forward holding `W`. When another
player joins, an existing player stops moving forward and has to click/press
`W` again. The owner also asked to cover the local player's own rejoin from
spectator: returning from spectator/rejoin should not require re-pressing a
held `W`. The owner clarified that "keys follow the physical keyboard": if the
player is not holding `W` while respawning, they must not move.

## Root cause (code trace; confirm with a repro first)

The stock zombie client script's player-spawn callback clears the local
keyboard state on every player entity spawn:

1. `CG_Player()` in `src/cgame_mp/cg_players_mp.cpp` (`playerspawned` call
   around line 690-696) runs the client script `playerspawned` once for every
   player entity that appears in snapshots, using the local client number.
2. `CGScr_LoadClientScripts_SP()` in `src/cgame_mp/cg_main_mp.cpp` loads
   `clientscripts/_callbacks::playerspawned` for zombie/SP levels.
3. The stock `clientscripts/_callbacks.csc::playerspawned(localClientNum)`
   invokes `level._playerCBFunc(localClientNum)`.
4. The stock zombie client script `clientscripts/_zombiemode.csc` registers
   `level._playerCBFunc = on_player_spawn`, and `on_player_spawn` calls
   `ForceGameModeMappings(localClientNum, "default")`.
5. `CScr_ForceGameModeMappings()` in `src/cgame/cg_scr_sp_client.cpp` executes
   `CL_ClearKeys(localClientNum)` unconditionally at line ~256 (and inside the
   `default` gamepad branch at ~241), even when `gpad_enabled` is `0`.
6. `CL_ClearKeys()` in `src/client_mp/cl_input_mp.cpp` memsets `playersKb`
   (`kbutton_t[47]`). `CL_KeyMove()` derives `forwardmove` from
   `playersKb[2]` (`+forward` / `IN_ForwardDown`), so a held `W` becomes
   `forwardmove = 0` until a new `+forward` key-down arrives.

`GamerProfile_ExecControllerBindings()` in `src/win32/win_gamerprofile.cpp`
only does work when gamepad support is enabled (`gamerSettings[].gpadEnabled`);
with the default `gpad_enabled 0`, `ForceGameModeMappings` has no controller
mapping work to do and only ends up wiping keyboard state. A remote player's
new entity triggers the per-entity `playerspawned` script on every existing
client; the local player's own spawn after spectator/rejoin triggers the same
path on their client.

Verify the failure before changing code. If the own-player spectator/rejoin
case still loses held keys through a different path (for example a map
restart/menu clear), record that evidence and follow the confirmed path.

## Scope

- Fix the spawn-triggered key wipe in the engine builtin, not by editing stock
  fastfile scripts:
  - In `CScr_ForceGameModeMappings()` (`src/cgame/cg_scr_sp_client.cpp`), make
    the builtin a no-op when `gpad_enabled` is false (after the existing
    parameter validation): no controller mapping work and no `CL_ClearKeys()`.
  - With `gpad_enabled` true, apply the controller mapping configuration and
    clear keys only when the mapping mode is actually applied/changed from the
    last applied mode for that local client (for example an initial application
    at connect/load or a mode switch from `default` to `zombietron`), not on
    every `on_player_spawn` callback. Keep the gamepad mapping behavior intact.
  - Leave unrelated `CL_ClearKeys()` / `Key_ClearStates()` callers unchanged
    (`win_gamerprofile.cpp`, UI/menu paths, `devgui_input.cpp`, etc.).
- Do not change stock scripts, menus, callbacks, network code, pmove/movement
  rules, late-join timing, round logic, or the points/game-over/reconnect
  tasks. Do not add a console/dvar workaround unless the root fix proves
  insufficient.
- Keep the behavior deterministic: no synthetic `forwardmove`/movement state,
  and no key state held after the player releases the key. If a player is not
  holding `W` when spawning, `playersKb[forward]` stays inactive and
  `forwardmove` stays 0.
- Write `docs/task91-spawn-key-clear.md` with what happened, conditions, root
  cause, fix, validation, files/evidence, and limitations.
- Fill the result section below, mark the Task 91 row in `dev/tasks/README.md`
  DONE, and update the top `Current state` block of `handoff.md`.
- Commit only this task's files with the detailed AGENTS.md commit format. Do
  not push.

## Validation

Owner validation rules:

- Zombie maps only; no multiplayer maps.
- Use full `BO1Zombies.exe` natively on Windows (client and
  `+set dedicated 1` server) and, if needed, under Wine 10 on Debian 13 LXC
  `root@192.168.100.113`. Do NOT use WSL, native Linux ELF, or
  `bo1zombies_dedicated.exe`.
- Always prefix command lines sent to game/server with `/` (for example
  `/rcon ...`, `/disconnect`) because unprefixed lines become player chat.
- Headed Windows clients for the input observations, with screenshots/logs
  under `%TEMP%\opencode\task91\`.
- The LXC has limited RAM; leave the production Wine server on UDP 29000
  untouched. Use own run directories/ports and stop only own test processes.
- Do not use `bo1_testclient_*` or `bo1_clientCommands` on the playable headed
  host.

Test plan:

- **Baseline repro first:** two headed clients (or listen host + joiner) on a
  zombie map. Player A holds `W` and moves forward. Player B joins mid-round.
  Observe A stop moving with `W` still physically held, then resume only after
  releasing and pressing `W` again. Capture server/client evidence (position /
  `forwardmove` probe or logs/screenshots) at the join.
- **Own spectator/rejoin baseline:** with `bo1_late_join_mode 0`, have the
  local player in spectator hold `W` through round end / respawn (or through a
  rejoin/spawn) and confirm the held key is currently dropped; also confirm a
  spectator not holding `W` stays still, as required.
- **After the fix:**
  - A holds `W`; B joins mid-round (and a third player joins too): A's
    movement/position stays continuous across each join with no key re-press.
  - Local player in spectator holding `W` through round-end spawn/rejoin:
    keeps moving after returning without re-clicking. Released `W`:
    stays still. Not holding `W` while respawning: stays still.
  - Normal round start, death/respawn, reconnect, and both
    `bo1_late_join_mode 0` and `1` paths still work.
  - `gpad_enabled 1` path: source/build check (or gamepad test if available)
    that mapping mode changes still apply and clear keys, while repeated spawns
    of the same mode do not wipe held keys.
  - Negative checks: no new script errors, asserts, `Com_ERROR`, or crash
    folder; releasing `W` always stops movement; multiplayer is untouched.
- Record exact PASS/FAIL results and evidence paths in the write-up. Do not
  claim a run you did not observe.

## Acceptance

- Existing players holding `W` keep moving when another player joins, with no
  re-press.
- A local player holding `W` through spectator return/rejoin/spawn keeps
  moving, while a player not holding `W` stays still.
- No spawn callback in this path clears keyboard/mouse key state when no
  controller mapping change is being applied; gamepad mapping-change behavior
  is preserved.
- `docs/task91-spawn-key-clear.md`, filled result section, DONE registry row,
  and `handoff.md` state update are present.
- Working tree contains no unrelated changes; `bugs/` stays untouched and
  untracked.

## Out of scope

- Task 87 single-exe cleanup, Task 88 explosion FX, Task 89 reconnect loadout
  restore, Task 90 HUD points leak, or other queued work.
- Changing movement speeds, sprint rules, spectator controls, or round/late
  join timing.
- Changing stock fastfiles/scripts or unrelated input/UI key-clear paths.
- Multiplayer maps and non-zombie modes.

---

## Result / detailed summary

TO BE FILLED after implementation.
