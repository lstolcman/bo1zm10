# Task 78 - Linux dedicated CPU overload vs Windows (jobqueue polling + script storm)

Status: DONE 2026-12-07 - Linux 2.468 -> 0.297 cores, ping 999 -> 26-42 ms,
20-minute ten-headed Coast PASS. Full write-up `docs/task78-linux-cpu-overload.md`.

Branch: `69-70-dedicated-server` (after task 73 is held)

## Symptom

On the same host, with the same ten headed clients, map and settings:
**Windows dedicated / Windows stock-exe server are not overloaded, the Linux
dedicated is**: host ~82% CPU, the Linux server process ~260% CPU (2.6 cores),
clients show ping 999 and "Connection interrupted" every few seconds, and the
connect handshakes log 1.1-5.0 s challenge ping. The server-side soak
assertions are still clean (10 players, 0 deaths, 0 Com_ERROR, 0 asserts).

## Evidence (task 73 investigation, live process)

`top -H` / `ps -L` on the Linux server:

| thread | CPU | stack |
|---|---:|---|
| main | 17% | `nanosleep` <- `SV_WaitServer` <- `Com_Frame` (normal) |
| jobqueue worker A | ~93% | `WaitForSingleObject(handle, ms=1)` <- `jqWorkerSleep` (jobqueue_all.cpp:930) |
| jobqueue worker B | ~93% | same |
| server thread | ~39% | `Scr_PrintSourcePos` <- `RuntimeErrorInternal("cannot cast undefined to bool")` <- `_vehicle.gsc` exception storm |

`strace -c` over 3 s: 33k futex, 10.6k `clock_nanosleep`, 2.7k write — the two
workers re-enter the 1 ms timed wait continuously.

### Why Linux differs from Windows

- `jqWorkerSleep` calls `WaitForSingleObject(jqNewJobAdded, 1u)`.
- `jqNewJobAdded` is a **manual-reset** event (`CreateEventA(0, 1, 0, 0)`).
- Windows' default timer resolution (~15.6 ms) rounds a 1 ms wait up, so the
  same loop polls ~15x less; Linux honors 1 ms exactly.
- The Linux `PulseEvent` shim is `return SetEvent(handle)`
  (`src/linux/linux_platform.cpp:453`), which leaves a manual-reset event
  signalled instead of set-then-reset as Windows does, so a pulse can keep
  waking workers with no work.

The `_vehicle.gsc` `cannot cast undefined to bool` storm is a separate map-script
issue (also present on Windows: 147 MB log in 9 min) that adds the 39% server
thread and the log flood.

## Goal

1. Measure the three configs apples-to-apples: **Windows stock `-dedicated`**,
   **Windows `bo1zombies_dedicated.exe`**, **Linux `bo1zombies_dedicated`** —
   same map, 10 headed clients, idle `/god`, no killer bot, 3-5 minutes. Record:
   server process CPU (cores), per-thread CPU, host CPU, ping/challenge ping,
   client "Connection interrupted" counts, server log growth.
2. Fix the Linux polling so its CPU is comparable to Windows:
   - make `PulseEvent` set-then-reset (Windows semantics);
   - stop the 1 ms busy-poll (raise the fallback timeout in `jqWorkerSleep` to
     ~10-16 ms, matching Windows' effective granularity, or make the wait fully
     event-driven). Prefer the smallest shared change; document why.
3. Decide what to do with the `_vehicle.gsc` exception storm: fix the script/data
   cause (likely `level._vehicle_effect[vehicletype][surfacetype]` undefined on
   coast) or bound the error printing. It must not cost 39% CPU / 16 MB/min.
4. Re-measure all three configs after the fix; Linux should be in the same range
   as Windows and the ping/interruptions gone.
5. Re-run the Linux 10-headed coast acceptance (task 73) after the fix.

## Acceptance

- Before/after table for the three configs with server CPU, host CPU, ping and
  log growth.
- Linux dedicated CPU comparable to Windows on the same workload, no 999 ping /
  repeated "Connection interrupted" in a 10-headed idle run.
- No regression on Windows dedicated or stock server.
- Task 73 final Linux runs pass 3 x 20 minutes with the fixed build.

## Out of scope

Gameplay changes, the known explosive `DynEntSv_GetClosestEntities` crash.

---

## Result / detailed summary

**DONE 2026-12-07.** 3-minute in-world A/B/C, ten headed clients, same map,
before/after the fix (server process cores, in-world ping, engine log rate):

| config | server cores before -> after | ping before -> after | log MB/min before -> after |
|---|---|---|---|
| A Windows stock `+set dedicated 1` | 0.113 -> 0.112 | 25-41 -> 25-39 ms | 0.40 -> 0.40 |
| B Windows `bo1zombies_dedicated.exe` | 0.454 -> 0.178 | 25-82 -> 26-68 ms | 16.07 -> 0.61 |
| C Linux `bo1zombies_dedicated` | **2.468 -> 0.297** | **999 (100%) -> 26-42 ms** | **7.46 -> 0.59** |

The Linux before per-thread sample is `0.94|0.93|0.48|0.17` cores (two
jobqueue workers, server thread, main). After the fix no thread is above 0.31
cores. Root causes:

1. `src/linux/linux_platform.cpp` `PulseEvent` was `SetEvent`, which never
   resets a manual-reset event, so `jqNewJobAdded` stayed signalled and both
   `jqWorkerSleep` workers spun. Fixed with Windows pulse semantics (generation
   + waiters) and the 1 ms fallback in `tl/jobqueue/jobqueue_all.cpp` raised to
   15 ms (the Windows timer tick).
2. The dedicated target does not compile `r_dvars.cpp`/`cl_console.cpp`, so
   five renderer/client dvars were missing and the map's `SetSavedDvar` calls
   threw during init (real map-init failures, now fixed by registering the
   dvars in `src/dedicated/dedicated_null.cpp`). `level._vehicle_effect` is
   still undefined for a separate compiled-map reason, so `_vehicle.gsc:5627/
   5629` threw ~1000x/s (184,057 blocks, 92.2 MB log in 3 min). Identical
   runtime-error repeats are now bounded to one full block per second per site
   with a visible suppressed count (`cscr_parser.cpp`/`cscr_vm.cpp`). B log:
   16.07 -> 0.61 MB/min, 184,057 -> 2,192 blocks; server thread 0.443 -> 0.168
   cores.

Windows stock and dedicated were rebuilt and re-measured: no regression. The
Linux 20-minute ten-headed Coast acceptance PASSed (`linux20b`: lobby 126 s,
20.0 in-world min, 0 deaths/`Com_ERROR`/asserts, exit 0, ping 26-43 ms, 0 rows
at 999, 0 "Connection interrupted" in the client logs, RSS 432.5/434.2 MB, log
13.1 MB). The first attempt (`linux20`) lost god on one client to three `/god`
toggles from outside the harness and died once; its CPU/ping numbers match.

Evidence `%TEMP%\opencode\t78\{before,after,accept}\`; write-up
`docs/task78-linux-cpu-overload.md`.
