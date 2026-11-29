# Task 55 — strict expected-player gate (`bo1_strict_wait`)

**Status (2026-11-29): DONE.** Headed dedicated 640x480 runs A-D plus a non-strict
control, all on `zombie_cod5_prototype`. GSC-only change in
`mods/task8shots/maps/task8shots/_shots.gsc`; no `.exe` change.

## The problem

`bo1_expectedplayers` was never a gate. Task 11b turned the retail
`all_players_connected` wait into a **first-join window**: `task8_spawn` waited
`bo1_join_freeze_ms` (default 20 s) for the group and then started round 1 with
whoever was in, lowering `bo1_expectedplayers` and raising
`all_players_connected` itself (`_shots.gsc`, task8_spawn). That is the right
default for a public server (one hung client cannot deadlock the lobby) but
wrong for a controlled 10-player group: round 1 started with 5 loaded clients in
the control run below (`t55-c0`), and the last clients then came in as kbcoop
late joiners and spectated.

## What changed (`mods/task8shots/maps/task8shots/_shots.gsc`)

New gate branch in `task8_spawn`, selected by `bo1_strict_wait`:

| dvar | default | effect |
|---|---|---|
| `bo1_strict_wait` | **0** | `0` = the Task 11b window / legacy `task8_connect_timeout_ms` path, byte for byte. `1` = strict gate: no window, no timeout; wait until `getplayers().size >= bo1_expectedplayers` or the retail `all_players_connected` flag is set. The mod does not lower `bo1_expectedplayers` and does not raise the flag while waiting. |
| `task8_strict_wait_ms` | 0 | `> 0` bounds a strict gate. When it expires the legacy timeout path runs (lower expected to the connected count, raise the flag, start). `0` = wait forever. |
| `task8_strict_force` | 0 | Admin escape: `set task8_strict_force 1` on the dedicated console breaks the strict gate immediately, then the timeout path starts the round and restores the configured expected size. |

The loop polls every 50 ms and re-reads `bo1_expectedplayers` on every poll, so
lowering the dvar on the server console to the connected count is the second,
non-destructive escape. `task8_round_watch` and the Task 54 placement are
untouched; nothing else in the mod reads the new dvars.

Logging, one dvar (`task8_strict_wait`) with `t=`, `n=`, `expected=`, `force=`
(all times are server ms):

```
task8_strict_wait arm t=<ms> n=<connected>/<expected> expected=<n> force=<0|1> strict_ms=<ms>
task8_strict_wait wait t=<ms> n=<connected>/<expected> expected=<n> force=<0|1> strict_ms=<ms> waited_ms=<ms>   (every 5 s)
task8_strict_wait close t=<ms> reason=<full|flag|lowered> n=<connected>/<expected> expected=<n> force=<0|1> strict_ms=<ms> waited_ms=<ms>
task8_strict_wait force t=<ms> n=<connected>/<expected> expected=<n> force=1 strict_ms=<ms> waited_ms=<ms>
task8_strict_wait timeout t=<ms> n=<connected>/<expected> expected=<n> force=0 strict_ms=<ms> waited_ms=<ms>
```

After a `force`/`lowered`/`timeout` close the round still starts through the
existing timeout body (`task8_spawn_timeout ...`, lower expected, raise
`all_players_connected`, `task8_spawned_watch`). One deliberate difference: when
the admin **lowered** `bo1_expectedplayers`, that value is not restored
(`reason=lowered`, no `restored_expected` line) — it is the admin's choice. A
`force` or `task8_strict_wait_ms` close does restore the configured size, same as
the legacy timeout, so the next game after an empty-server reset still waits for
the full group.

A `close ... reason=full` also gives the retail flag 2 s to appear before the
forced path takes over, so a full group can never hang on a late flag. In run B
the flag was already set and no `task8_spawn_timeout` line appeared.

## Validation (headed dedicated server, 640x480, `zombie_cod5_prototype`)

Harness: `%TEMP%\opencode\t54-headed10p.ps1` (Task 54) and
`%TEMP%\opencode\t55-runb.ps1`, a copy with two additions: the host runs
`sv_timeout 30` and the driver can send a console command at a given
`waited_ms` through `%TEMP%\opencode\t55-console.ps1` (no focus, no SendKeys: it
sets the text of the console input control and posts `WM_CHAR 13`, which is what
`InputLineWndProc` in `src/win32/win_syscon.cpp` turns into `Sys_ConsoleInput`).

| run | tag | setup | result |
|---|---|---|---|
| A strict holds | `t55-a2` | 2 clients, `bo1_strict_wait 1`, `bo1_expectedplayers 10` | `n=2/10` heartbeats from `t=30000` to `t=120000`, **no** `start_of_round`, **no** `task8_spawn`, **no** `task8_spawn_timeout`, **no** `task8_join_window`; both clients `ss=spectator h=0 al=0` and their own log shows `ls_status Waiting for other players` | **PASS** |
| B strict completes | `t55-b6` | 11 clients, `sv_maxclients 11` (spare slot for the known per-run load stall), expected 10 | `close t=51050 reason=full n=10/10`; `task8_spawn t=51150 n=10 counts=3/3/2/2 fallbacks=0`; `start_of_round t=61350 rn=1 n=10 unfrozen=10 invuln_off=10`; probe at 106 s: all ten `h=100 ss=playing` | **PASS** |
| C admin escape (lowered) | `t55-c2` | 2 clients, strict; console input `set bo1_expectedplayers 2` at `waited_ms=45000` | `dvar set bo1_expectedplayers 2` immediately followed by `close t=48300 reason=lowered n=2/10`, `task8_spawn t=48300 n=2 counts=1/1/0/0`, `start_of_round t=58550 rn=1 n=2`; no `restored_expected` | **PASS** |
| C2 admin escape (force) | `t55-c3` | 2 clients, strict; console input `set task8_strict_force 1` at `waited_ms=45000` | `force t=48250 n=2/10 expected=10 force=1`, `restored_expected value=10 n=2`, `start_of_round t=58500 rn=1 n=2` | **PASS** |
| D bounded fallback | `t55-d` | 2 clients, strict + `task8_strict_wait_ms 30000` | `timeout t=30000 n=1/10 expected=10 force=0 strict_ms=30000 waited_ms=30000`, `restored_expected value=10`, `start_of_round t=40250 rn=1 n=1` | **PASS** |
| control, non-strict | `t55-c0` | 10 clients, `bo1_strict_wait 0` (default) | unchanged: `task8_join_window open t=18250 n=2/10`, `expired t=38250 n=5/10`, `task8_spawn_timeout t=38250 expected=10 n=5 missing= Player 6 Player 7 Player 8 Player 9 Player 10 ...`, `restored_expected value=10 n=5`, `start_of_round t=48500 rn=1 n=9` | **PASS** |

Extra holds observed while tuning (each is the gate doing its job, no timeout):

- `t55-a` (host autoquit at 90 s, 2 clients): `n=1/10` for 20 heartbeats, no start.
- `t55-b2` (10 clients, 8 active): `n=8/10` from `t=45000` to `t=120000` (75 s), no start,
  no `task8_spawn_timeout`.
- `t55-b3` / `t55-b4`: `n=9/10` for minutes with 10 and 12 launched clients. In `t55-b4`
  the twelfth client could not connect at all because `sv_maxclients 10` was full
  (9 active + 1 stuck in `CS_CLIENTLOADING`) — launching extras does not help unless
  there is a spare slot, which is why run B uses `sv_maxclients 11`.

### Exact log lines

Run A (strict holds, `%TEMP%\opencode\t55-a2-host.log`):

```
dvar set task8_strict_wait arm t=0 n=0/10 expected=10 force=0 strict_ms=0
dvar set task8_strict_wait wait t=20000 n=1/10 expected=10 force=0 strict_ms=0 waited_ms=20000
dvar set task8_strict_wait wait t=30000 n=2/10 expected=10 force=0 strict_ms=0 waited_ms=30000
...
dvar set task8_strict_wait wait t=120000 n=2/10 expected=10 force=0 strict_ms=0 waited_ms=120000
dvar set task8_probe task8_probe t=40050 n=2 rn=1 | Player 1 e=1 o=(0, 0, 8.125) d=0 m=0 h=0 al=0 ss=spectator | Player 2 e=2 o=(0, 0, 8.125) d=0 m=0 h=0 al=0 ss=spectator
```

(no `task8_round`, no `task8_spawn t=`, no `task8_spawn_timeout t=`, no
`task8_join_window open`; `bo1_empty_reset: server is empty` only after the two
clients auto-quit at 120 s).

Run B (strict completes, `%TEMP%\opencode\t55-b6-host.log`):

```
dvar set task8_strict_wait arm t=0 n=0/10 expected=10 force=0 strict_ms=0
dvar set task8_strict_wait wait t=50000 n=9/10 expected=10 force=0 strict_ms=0 waited_ms=50000
dvar set task8_strict_wait close t=51050 reason=full n=10/10 expected=10 force=0 strict_ms=0 waited_ms=51050
dvar set task8_spawn task8_spawn t=51150 n=10 structs=4 wraponly=0 counts=3/3/2/2 fallbacks=0 | s0=Player 3 e=1 g=0 o=(-2.79753e-06, 392, 1.125) a=(0, 180, 0) h=100 alive=1 | ...
dvar set task8_spawnchk t=58050 after_ms=6900 below_z=none unmoved=10/10
dvar set task8_round start_of_round t=61350 rn=1 n=10 unfrozen=10 invuln_off=10
dvar set task8_probe2 task8_probe2 t=106050 n=10 rn=1 | ... | Player 10 e=10 o=(99.7128, 512, 1.125) d=3.8147e-06 m=3.8147e-06 h=100 al=1 ss=playing
```

(The `task8_spawn` table catches the tenth player as `s9=Player 10 ... h=0 alive=0`
because it had just been placed; the next probe shows it `h=100 al=1 ss=playing`
on its ring point, and the round started 10 s later with `n=10`.)

Run C (admin lower, `%TEMP%\opencode\t55-c2-host.log`):

```
dvar set task8_strict_wait wait t=45000 n=2/10 expected=10 force=0 strict_ms=0 waited_ms=45000
dvar set bo1_expectedplayers 2
dvar set task8_strict_wait close t=48300 reason=lowered n=2/10 expected=10 force=0 strict_ms=0 waited_ms=48300
dvar set task8_spawn_timeout t=48300 expected=10 n=2 missing= Player 3 ... Player 10 timeout_ms=30000 nojoin_ms=31200 window_start=-1 freeze_ms=20000 restore_expected=10
dvar set task8_spawn task8_spawn t=48300 n=2 structs=4 wraponly=0 counts=1/1/0/0 fallbacks=0 | s0=Player 2 e=1 g=0 o=(0, 424, 1.125) a=(0, 180, 0) h=0 alive=0 | s1=Player 1 e=2 g=1 o=(72, 496, 1.125) a=(0, 180, 0) h=0 alive=0
dvar set task8_round start_of_round t=58550 rn=1 n=2 unfrozen=2 invuln_off=2
```

Run C2 (admin force, `%TEMP%\opencode\t55-c3-host.log`):

```
dvar set task8_strict_wait force t=48250 n=2/10 expected=10 force=1 strict_ms=0 waited_ms=48250
dvar set task8_spawn_timeout restored_expected t=48250 value=10 n=2
dvar set task8_round start_of_round t=58500 rn=1 n=2 unfrozen=2 invuln_off=2
```

Run D (bounded, `%TEMP%\opencode\t55-d-host.log`):

```
dvar set task8_strict_wait timeout t=30000 n=1/10 expected=10 force=0 strict_ms=30000 waited_ms=30000
dvar set task8_spawn_timeout t=30000 expected=10 n=1 missing= Player 2 ... Player 10 timeout_ms=30000 nojoin_ms=30000 window_start=-1 freeze_ms=20000 restore_expected=10
dvar set task8_spawn_timeout restored_expected t=30000 value=10 n=1
dvar set task8_round start_of_round t=40250 rn=1 n=1 unfrozen=1 invuln_off=1
```

Every run: `Com_ERROR:` 0. The only script-runtime lines are the known
pre-existing retail ones at `maps/_gameskill.gsc:573/578`
(`difficulty_func` undefined, called from `common_scripts/utility.gsc:1391`),
6-12 lines per real round start; run C2 additionally logged
`maps/_zombiemode.gsc:5084/5086/5258/5259/5896` after its two players were
downed by zombies in round 1 (`bo1_death ... mod 0 damage 358`), which is retail
round/hurt code on that 2-player path, not this change (run C2, the clean
lowered-escape run, has 0 script errors).

## Limitations

- **One headed client per run can stall in `CS_CLIENTLOADING`** on this machine
  (same on HEAD, present in Task 54 too): the client finishes its own load and
  renders the waiting panel while the server keeps it in `CS_CLIENTLOADING`, so
  `getplayers()` never counts it. With `sv_maxclients` equal to the expected
  group size that caps the server at 9 active players and the strict gate then
  waits forever by design. Run B therefore launches one spare client with
  `sv_maxclients 11`; ten players started. A stuck client's slot is not reusable
  by a relaunched process with the same name (the relaunch connects and loads but
  stays uncounted), so the driver does not rely on relaunches.
- `bo1_lobbystart <map>` restarts the map and keeps the clients; it does not
  bypass the gate. The documented bypass is `set bo1_expectedplayers <n>` or
  `set task8_strict_force 1` on the dedicated console.
- The gate is server-script only. It does not change the retail flag logic, the
  late-join path (`kbcoop`), or the `_gameskill`/`_zombiemode` retail errors.
- `dist/` launcher documentation is intentionally unchanged in this task (owner
  WIP); the dvars are documented in `mods/README.md` and here.

## Files changed

- `mods/task8shots/maps/task8shots/_shots.gsc` — strict branch, `task8_strict_wait`
  logging, `task8_strict_wait` seeded in `task8_arm`, header section 1d.
- `mods/README.md` — dvar table and the no-deadlock paragraph.
- `docs/task55-strict-wait.md` — this file.
- `PROGRESS.md`, `handoff.md`, `dev/tasks/task55-strict-wait/task55-strict-wait.md`,
  `dev/tasks/README.md`.
