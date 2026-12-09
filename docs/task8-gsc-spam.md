# Task 8 — factory GSC error spam fills server logs

Status: DONE 2026-12-09. One engine commit on
`dedicated-server-configs-parser-fix`, not pushed. Logrotate deployed on the
LXC only.

## What happened

`zombie_cod5_factory` produced tens of thousands of repeated script-error
stack frames per minute. Task 6 counted 69,606 repetitions of the
`maps/_zombiemode_powerups.gsc', line 331` / `wait( 0.05 );` frame in a factory
soak; at the time of this task the rotation service's log held 167,580 such
frames and 167,678 `script runtime error` blocks, while `zombie_cod5_sumpf`
(48) and `zombie_cod5_asylum` (6) on the same service were effectively clean.
The primary service's log had 61,493 errors on `zombie_cod5_prototype` and 30
on `zombie_cod5_asylum`.

The repeated block in `server.log` (systemd stdout) is only the stack frame,
because `RuntimeErrorInternal` calls `Scr_PrintPrevCodePos(inst, 0, ...)`
(channel 0) for callers while the header uses channel 6. Channel 6 is written
to `console_mp.log` but skipped by `Sys_Print`, so `server.log` shows bare
source lines:

```
(file 'maps/_zombiemode_powerups.gsc', line 331)
  wait( 0.05 );
  *
```

The same block in `main/console_mp.log` carries the full context:

```
******* script runtime error *******
undefined is not an array, string, or vector: (file 'maps/_zombiemode_powerups.gsc', line 303)
  if(self.zombie_vars[PowerUp_timer] < 5 && 
          *
Error: called from:
(file 'maps/_zombiemode_powerups.gsc', line 289)
  players[p] thread solo_power_up_hud( "zom_icon_minigun", ... );
                    *
Error: started from:
(file 'maps/_zombiemode_powerups.gsc', line 331)
  wait( 0.05 );
  *
Error: ************************************
```

## Logging type and root cause

- Printer: `Com_PrintError` (`src/qcommon/common.cpp:587-603`) prefixes `^1`
  (red) and calls `Com_PrintMessage(channel, ..., 3)`. `error == 3` bypasses
  every console channel filter at `common.cpp:440-441`; `common.cpp:510-511`
  also writes the text to `console_mp.log`. The frames use channel 0/6 from
  `RuntimeErrorInternal` (`src/clientscript/cscr_parser.cpp:2175-2218`).
- It **is** a GSC script runtime error, not a `Com_Printf` or game-log message.
  It is non-fatal: `Scr_IgnoreErrors(inst) && inst != SCRIPTINSTANCE_CLIENT`
  clears `abort_on_error` at `cscr_parser.cpp:2057-2059`.
- The throwing code is retail GSC in `zombie_*.ff`; there is no raw
  `_zombiemode_powerups.gsc` in this repo, the game data or gsc-tool (which
  does not support T5). `solo_power_up_hud()` reads
  `self.zombie_vars[PowerUp_timer]` at lines 303/310/319 after only a 0.1 s
  wait (line 262) for `init_player_zombie_vars`. When that table is missing,
  one powerup HUD thread throws nine distinct (site, message) pairs every
  0.05 s. Factory keeps those threads alive longer than the other maps in the
  observed runs; the short ten-map cycles show the same class on sumpf, coast,
  temple and moon, so the trigger is script state, not a map name.

## Why task 78's throttle did not stop it

Task 78 added an eight-slot, one-second dedupe in `RuntimeErrorInternal`. Nine
interleaved (site, message) pairs evict each other before their one-second
window expires. Evidence: the rotation log had 167,580 printed line-331 frames
and only one suppression notice, while the primary logged 425 notices over the
same error classes.

## Fix

`src/clientscript/cscr_parser.cpp`: 64 throttle slots instead of 8 and a
10,000 ms per-site window instead of 1,000 ms. Distinct site/message pairs
still print immediately; identical repeats are counted and reported with the
next block. No GSC, dvar, gameplay or map data changed.

## A/B validation (LXC scratch server, 60 s, `zombie_cod5_factory`)

A scratch mod threw the same five undefined-value messages at 20 Hz from nine
sites; the only difference was the ELF. Evidence:
`%TEMP%\opencode\task8-gscspam\ab-{before,after}-result*.txt`,
`ab-distinct-result.txt`.

| ELF | errors/min | console bytes/min | stdout bytes/min | suppression notices/min |
|---|---:|---:|---:|---:|
| before (`3ce1b58...`, 8 slots / 1 s) | 8,794 | 2,914,993 | 554,022 | 408 |
| after (`ffddc0ac...`, 64 slots / 10 s) | 84 | 533,270 | 5,292 | 84 |

All five distinct messages still appear after the fix (56 / 16 / 16 / 16 / 8
blocks); suppression counts rose from ~20 to ~199 per notice, so no error class
is swallowed. Both runs loaded factory and had identical health markers
(0 `Com_ERROR`, 1 `assert` startup line, 47 localisation `EXE_ERR_*` lines).
A Windows dedicated rebuild also succeeded from the same source; it was not
deployed because both LXC services run the Linux ELF, and both were `active`
after deployment on ports 29000/29001.

## Disk and logrotate

Neither service had a logrotate rule; both used systemd
`StandardOutput=append:` plus the engine's `console_mp.log`. Before the fix the
measured rate (2.91 MB/min engine + 0.55 MB/min stdout) is ~208 MB/h, enough to
consume the 7.2 GB free on the 20 GB LXC disk in about a day of factory play.
After the fix the same harness writes ~0.53 MB/min (~32 MB/h), which still
grows without bound. `/etc/logrotate.d/bo1zm` was added on the LXC: daily,
`rotate 30`, `compress`, `copytruncate`, `dateext`, all four log paths;
`logrotate -d` accepted it. No existing log was deleted or truncated by this
task.

## Limitations

- The retail GSC could not be edited; the fix bounds repeated output, it does
  not stop the defective script thread from throwing.
- The scratch harness reproduces the error class, not the exact retail
  powerup pickup condition; the live factory log before deployment supplies
  the real-world volume.
- Logrotate prunes archives older than 30 days; no live log is touched by the
  rotation policy until its first scheduled run.
