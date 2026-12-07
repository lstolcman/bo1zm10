# Task 78 - Linux dedicated CPU overload vs Windows

**Status: DONE (2026-12-07).** The Linux dedicated server no longer burns ~2.5
cores on an idle ten-client Coast run: the same 3-minute workload measures
**2.468 -> 0.297** server cores, **100% 999-ping -> 26-42 ms**, **7.5 -> 0.59
MB/min** engine log. A full 20-minute ten-headed Linux acceptance PASSed with
0 deaths, 0 `Com_ERROR`, 0 asserts, exit 0, 0 ping-999 rows and 0
"Connection interrupted"/timeout lines.

Branch `69-70-dedicated-server`, HEAD `3b87c72` + this task's working tree.
Nothing is pushed.

## What was asked

The task-73 Linux rerun was stopped because the Linux dedicated server used
~2.6 cores where the Windows stock/dedicated servers did not; clients showed
ping 999 and the owner saw "Connection interrupted". The jobqueue workers were
at ~93% CPU each in `jqWorkerSleep -> WaitForSingleObject(jqNewJobAdded, 1)` and
the server thread was at ~39% in the `_vehicle.gsc` `cannot cast undefined to
bool` / `undefined is not an array` storm. Measure the three server configs
apples-to-apples, fix the polling, bound the script storm, rebuild and re-run
the Linux acceptance.

## Setup and method

- Map `zombie_coast`, ten headed `BO1Zombies.exe` clients (real visible
  `CoDBlackOps` windows, 640x480, `com_maxfps 12`, `nosnd`, unique
  `PlayerN`), `/god` typed into every real console, no killer bot, strict
  round gate. Same `tools\soak10-headed.ps1` path as tasks 73/74/75.
- Configs, sequential, one at a time:
  - **A** stock Windows: `build-dist\Release\BO1Zombies.exe +set dedicated 1`
  - **B** Windows dedicated: `build-dist\Release\bo1zombies_dedicated.exe`
  - **C** Linux: `dist/linux/bo1zombies_dedicated` under WSL (port 29308)
- Each config: a fresh 3-minute in-world run (plus the shared 120-150 s lobby),
  result files under `%TEMP%\opencode\t78\{before,after}\<A|B|C>\`. The same
  runs were replayed after the fix with the rebuilt exes.
- CPU sampler (`%TEMP%\opencode\t78\sampler.ps1`, `sample-linux.sh`) every 5 s:
  server process CPU from `TotalProcessorTime` / `/proc/<pid>/stat` deltas
  (cores), Linux per-thread CPU from `/proc/<pid>/task/*/stat`, host CPU from
  `Win32_PerfRawData_PerfOS_Processor`, the ten-client CPU, RSS and the engine
  log size. The in-world marker is written when the harness logs "starting the
  in-world clock"; the analysis averages only samples for the server PID
  between that marker and the end of the run.
- Ping is the server `status` table (`num score ping ...`). "Challenge ping" is
  the `Client N connecting with X challenge ping` line. The in-world ping
  columns below exclude the lobby table.
- "Connection interrupted" is a cgame overlay string and is not written to the
  client or server log, so 0 log matches is not proof by itself; the 999-ping
  row and the hitches are the measurable side.

## Results: 3-minute A/B/C, before and after

All values are in-world only, ten headed clients, one `zombie_coast` round.
"999" is the number of status rows at 999 among the last six complete tables
(60 rows).

| # | config | server cores mean/max | host % | in-world ping ms (mean) | rows at 999 | log MB/min | hitches n/max ms | lobby s |
|---|---|---|---:|---|---:|---:|---|---:|
| A | Windows stock, before | 0.113 / 0.150 | 33.9 | 25-41 (30.6) | 0 | 0.40 | 1 / 3822 | 130 |
| A | Windows stock, after | 0.112 / 0.148 | 23.3 | 25-39 (30.9) | 0 | 0.40 | 1 / 5863 | 130 |
| B | Windows dedicated, before | **0.454 / 0.561** | 32.8 | 25-82 (42.1) | 0 | **16.07** | 4 / 7433 | 134 |
| B | Windows dedicated, after | **0.178 / 0.275** | 25.2 | 26-68 (36.1) | 0 | **0.61** | 2 / 7105 | 130 |
| C | Linux dedicated, before | **2.468 / 2.527** | 57.6 | **999 (all 60)** | **60 (100%)** | **7.46** | **46 / 12639** | 200 |
| C | Linux dedicated, after | **0.297 / 0.327** | 27.2 | **26-42 (32.0)** | **0** | **0.59** | 1 / 12338 | 130 |

The 1-2 remaining hitches in every after run are the map-load hitch (3.8-12.3
s, before any player spawns), not an in-world stall. The A host percentage is
run-to-run noise (the ten clients are most of it); the A server CPU is
unchanged at 0.112-0.113 cores.

The Linux before per-thread sample is the task-73 signature, reproduced exactly:

```text
cores=2.505 threads=0.94|0.93|0.48|0.17
cores=2.514 threads=0.94|0.94|0.46|0.16
cores=2.513 threads=0.94|0.93|0.47|0.16
```

Two threads at 0.93-0.94 cores (the jobqueue workers), the server thread at
0.46-0.48 (the script storm) and main at 0.16. After the fix the sampler sees
only `0.30|0.01` above its 0.5% threshold: no thread is near one core.

## Root cause 1 - Linux PulseEvent and the 1 ms poll

`jqWorkerSleep` (`tl/jobqueue/jobqueue_all.cpp:919`) waits on
`jqNewJobAdded` with a 1 ms timeout. `jqNewJobAdded` is a **manual-reset**
event (`CreateEventA(0, 1, 0, 0)`, line 1057). The Linux shim was:

```cpp
extern "C" BOOL PulseEvent(HANDLE handle) { return SetEvent(handle); }
```

`jqAlertWorkers` and `jqKeepWorkersAwake` call `PulseEvent`. On a manual-reset
event, `SetEvent` leaves the event signalled forever; `ResetEvent` is only
called at `_jqStop`. After the first pulse, every `WaitForSingleObject` returned
immediately, so both workers spun in `jqWorkerSleep` and re-entered the kernel
~1000x/s. On Windows the same code is cheap for two independent reasons: a
manual-reset `PulseEvent` sets and then resets, and a 1 ms timed wait is
rounded up to the ~15.6 ms timer tick.

### Fix

`src/linux/linux_platform.cpp`:

- `Bo1Handle` gains `pulse` (generation) and `waiters`.
- `PulseEvent` now has Windows semantics: with waiters, a manual-reset event
  bumps the generation and broadcasts, an auto-reset event sets `signalled`
  for one waiter; with no waiter nothing is left signalled.
- `WaitForSingleObject` captures the generation before blocking and returns
  success when either `signalled` or the generation changed. That releases the
  threads that were already waiting, not threads that arrive after the pulse,
  which a plain set-then-reset cannot express with condition variables.

`tl/jobqueue/jobqueue_all.cpp`:

- The fallback timeout moves from `1u` to `15u` (`workerSleepFallbackMs`), the
  Windows effective granularity. This is only the race fallback: a new job still
  pulses the event and wakes the workers immediately. Windows behavior is
  unchanged in practice because 1 ms already rounded to 15.6 ms there.

## Root cause 2 - `_vehicle.gsc` storm on the dedicated target

The storm is not Linux-specific: the Windows **dedicated** server produces it
too (16.07 MB/min before). The stock exe (`BO1Zombies.exe +set dedicated 1`)
does not (0.40 MB/min, 0 `_vehicle.gsc` lines). The dedicated source whitelist
excludes `gfx_d3d/r_dvars.cpp` and `client/cl_console.cpp`, so five dvars that
the map scripts `SetSavedDvar` during init did not exist:

| dvar | type/default/flags | registered by (full build) |
|---|---|---|
| `sm_sunShadowSmallScriptPS3OnlyEnable` | bool 0, 0x1000 | `r_dvars.cpp:1445` |
| `r_lightGridEnableTweaks` | bool 0, 0x1100 | `r_dvars.cpp:2526` |
| `r_lightGridIntensity` | float 1.0 [0,2], 0x1100 | `r_dvars.cpp:2536` |
| `r_lightGridContrast` | float 0.0 [-1,1], 0x1100 | `r_dvars.cpp:2543` |
| `con_typewriterColorBase` | vec3 1 1 1 [0,1], 0x1000 | `cl_console.cpp:689` |

`SetSavedDvar` throws `The dvar "..." does not exist`, which killed
`zombie_coast_fx::main` at
`maps/createart/zombie_coast_art.gsc:21-23` and `_zombiemode_load` at
`maps/_load_common.gsc:2237`. Those are real map-init failures and are fixed
below. They are not the whole story: after the dvar fix `level._vehicle_effect`
is **still** undefined, because the dedicated target never runs the per-vehicle
effect setup that the stock exe uses (A has zero `_vehicle.gsc` lines) and the
assignment lives inside the compiled `zombie_coast.ff`. The per-vehicle effect
thread in `_vehicle.gsc` therefore threw every loop iteration:

```text
******* script runtime error *******
undefined is not an array, string, or vector: (file 'maps/_vehicle.gsc', line 5627)
  if( level._vehicle_effect[ self.vehicletype ][ trace[ "surfacetype" ] ] != -1 )
            *
Error: started from:
(file 'maps/_vehicle.gsc', line 5564)
  wait repeatRate;
```

In the B before run that is 184,057 error blocks in 3 minutes (~1000/s), a
92.2 MB log, 4 hitches up to 7.4 s and a 0.443-core server thread.

### Fix (data path, then a bounded print)

`src/dedicated/dedicated_null.cpp` `Dedicated_RegisterGameplayDvars` now
registers the five dvars with the retail types/defaults/flags, before
`DB_LoadGraphicsAssetsForPC` and map load. This is the real fix for the
`SetSavedDvar` errors (`does not exist` count 0 after the fix); it does not by
itself define `level._vehicle_effect`.

The `level._vehicle_effect` assignment and the offending loop live inside the
compiled `zombie_coast.ff`; there is no map script source in this repo to patch,
and the stock exe's path is not a data source for it (it never runs this effect
thread). The remaining caught-exception loop is a permanent map-script defect,
so it is bounded instead of silently hidden:

- `src/clientscript/cscr_parser.cpp` `RuntimeErrorInternal`: byte-identical
  repeats at the same `(instance, codePos, message)` print one full block per
  second. The next block says
  `script runtime error (N identical repeats suppressed)`.
- `src/clientscript/cscr_vm.cpp` `Scr_ErrorInternal`: the KB-only
  `throwing/caught script exception` diagnostic pair (retail prints neither
  line) is limited to one pair per 500 ms per message. The runtime error block
  still carries the site and the count.

A new site or a new message always prints immediately; the table holds 8 sites
and evicts the least recently printed one, so unseen errors are never dropped.
No global "ignore script errors" switch was added.

Measured effect on B (same 3-minute workload):

| metric | before | after | reduction |
|---|---:|---:|---:|
| engine log | 92.2 MB | 3.35 MB | 27x |
| log rate | 16.07 MB/min | 0.61 MB/min | 26x |
| full error blocks | 184,057 | 2,192 | 84x |
| throw/caught diagnostic pairs | 184,057 | 2,452 | 75x |
| server-thread CPU | 0.443 cores | 0.168 cores | 2.6x |

The residual ~13/s diagnostic/block lines represent the still-running caught
exceptions (the VM throw/catch itself is not suppressed); the CPU proof is the
per-thread number, not the line count.

## Windows validation (no regression)

Both Windows exes were rebuilt from the same tree
(`BO1 3b87c72-dirty 2026-12-07T09:19:07Z Release Win32`, 2026-12-07 10:19
local) and measured after the fix. The stock server is unchanged (0.112 vs
0.113 cores, 0.40 MB/min, same ping). The dedicated server improves (0.454 ->
0.178 cores, 16.07 -> 0.61 MB/min) because its own script storm is bounded. The
shared `jqWorkerSleep` 15 ms fallback does not change Windows (the timer tick
was already 15.6 ms).

## Linux 20-minute acceptance

One full 20-minute run plus the two 3-minute runs above, with the final fixed
binary. `linux20b` PASSed; the earlier `linux20` is kept as evidence of an
external-input failure (not CPU): three `/god` toggles arrived after the lobby
(no harness input after the lobby) and one player lost god and died.

| run | started | lobby s | in-world min | players | deaths | Com_ERROR | asserts | server cores | host % | ping ms | 999 rows | log MB/min | exit |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|---:|---:|
| linux20 (external god input) | 10:46 | 126 | 20.0 | 10 | 1 | 0 | 0 | 0.322 | 27.4 | 24-40 | 0 | 0.59 | 0 |
| **linux20b** | 11:09 | 126 | **20.0** | **10** | **0** | **0** | **0** | **0.308** | **25.3** | **26-43** | **0** | **0.59** | **0** |

`linux20b`: ten `bo1_god: client N on` lines, ten status rows every sample,
RSS 432.5/434.2 MB, one 12.3 s map-load hitch, no in-world hitch, 0
`Connection interrupted` / `connection timed out` in the client logs, 0
`_vehicle.gsc` blocks beyond the throttled ones. Challenge pings 0-100 ms (max
100). The 20-minute engine log is 13.1 MB (0.59 MB/min), so the old ~16 MB/min
storm would have written ~320 MB.

## Code changes

- `src/linux/linux_platform.cpp` - PulseEvent generation/waiters semantics;
  WaitForSingleObject observes the pulse generation.
- `tl/jobqueue/jobqueue_all.cpp:919` - 1 ms -> 15 ms worker fallback.
- `src/dedicated/dedicated_null.cpp` - register the five renderer/client dvars
  in `Dedicated_RegisterGameplayDvars`.
- `src/clientscript/cscr_parser.cpp` - throttle identical runtime-error blocks.
- `src/clientscript/cscr_vm.cpp` - throttle the KB-only throw/caught diagnostic.

Rejected alternatives:

- Making `PulseEvent` just set-then-reset without a generation counter: a
  waiter woken by the broadcast rechecks `signalled` after the reset and goes
  back to sleep, so a manual-reset pulse would wake nobody.
- Removing the `jqWorkerSleep` timeout entirely: a job queued between the queue
  check and the wait would sleep until the next unrelated pulse. 15 ms keeps
  that race bounded without the 1 ms burn.
- Killing the broken `_vehicle.gsc` thread after N repeats: the VM catch path
  unwinds through `Scr_KillThread`/local-var frames; doing it from the error
  handler is a much larger, riskier change than bounding the output. A real fix
  needs the map fastfile source.
- A global script-error suppression dvar: it would hide every error class, not
  just the byte-identical repeat.

## Limitations

- The Linux server is 0.30 cores vs 0.18 on the Windows dedicated (same order,
  both far below the old 2.47). The gap is the still-running caught-exception
  loop (~1000/s) plus glibc `longjmp`; printing is no longer the cost. Only a
  map-script/data fix would remove it.
- `level._vehicle_effect` remains undefined on the dedicated target. The five
  missing dvars were one root cause and are fixed, but the map's own effect
  table initialization is not reachable without recompiling `zombie_coast.ff`.
- "Connection interrupted" is a cgame overlay and is not logged by either
  side; the evidence is the status ping (C before 100% 999, after 26-43 ms) and
  the hitch count (46 -> 1).
- Host CPU includes the ten 12-fps clients and varies by several points between
  runs; the server process cores are the stable comparison.
- The 3-minute runs sample 29-41 in-world points; the 20-minute run is the
  steady-state acceptance. Only one full 20-minute run was required by the
  task (plus a short run); task 73 can run its remaining two.
- `linux20` (the first 20-minute attempt) has one death and three `/god` off
  lines from input outside the harness; its CPU/ping/log numbers are still
  valid and match `linux20b`. The machine's last-input time was ~11:05, inside
  that run.
- The Windows client and both server exes were rebuilt, but the client source
  changes are only the shared script-error printing; no client gameplay path
  changed.

## Evidence

- Root: `%TEMP%\opencode\t78\`
- Before: `before\A`, `before\B`, `before\C` (C used the pre-fix binary built
  from `HEAD` in `before-src\`, `BO1_LINUX_SRC=~/src/bo1zm10-t78before`).
- After: `after\A`, `after\B`, `after\C`.
- Acceptance: `accept\linux20`, `accept\linux20b`.
- Every run: `sampler.csv` (CPU per process/thread, host, RSS, log bytes),
  `analysis.txt`, `inworld-start.txt`, `zombie_coast\harness.log`,
  `samples.txt`, `summary.txt`, `zombie_coast\home\main\console_mp.log`,
  `clients\`.
- Tools: `sampler.ps1`, `sample-linux.sh`, `run-one.ps1`, `analyze.ps1`,
  `linux-smoke.ps1` in the same root; build logs `build-win*.log`,
  `build-linux*.log`.
- Binaries: `build-dist\Release\BO1Zombies.exe` 11,786,752 B,
  `build-dist\Release\bo1zombies_dedicated.exe` 5,148,672 B (2026-12-07
  10:19), `dist\linux\bo1zombies_dedicated` 42,286,944 B (2026-12-07 10:45),
  all `BO1 3b87c72-dirty 2026-12-07T09:19:07Z`.
