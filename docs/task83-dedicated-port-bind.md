# Task 83 - dedicated server fails hard when net_port is already in use

Date: 2026-12-17. Branch: `fix/dedicated-port-bind` from `main` `82ba252`
(local only, not pushed). GitHub issue:
https://github.com/lstolcman/bo1zm10/issues/43

## Summary

A dedicated server now binds exactly the requested `net_port`. If the port is
already in use it logs an ET:Legacy-style fatal error naming the requested port
and exits non-zero (2), with no `net_port + 1` fallback and no continuation
without a socket. Non-dedicated clients and listen hosts keep the 16-port free
scan (`net_port` through `net_port + 15`).

The full Windows release `build-dist\Release\BO1Zombies.exe` was the only binary
built and validated (owner rule). The full exe was run with
`+set dedicated 1` on Windows stock and under Wine 10 on the Debian 13 LXC.
Native Linux/WSL builds, the separate `bo1zombies_dedicated.exe`, and WSL were
not built or tested.

Final build: 11,837,440 B, SHA-256
`A2C4A9681924C78FDB93FE397C9A0356CE3180769D0C6B8082E09E576BEE700D`,
banner `BO1 82ba252-dirty 2026-12-17T12:11:21Z Release Win32`, build log
`%TEMP%\opencode\task83\build-win.log`.

## Root cause

`src/win32/win_net.cpp` `NET_OpenIP` ran the same `for (int i = 0; i < 16; ++i)`
scan for every process. A dedicated server whose requested `net_port` was busy
moved to `net_port + 1`, overwrote `net_port` with that value and printed a
title on the fallback port while clients/RCON still used the configured port.
When all 16 failed it only printed `WARNING: Couldn't allocate IP port` and
returned without a socket.

A second problem surfaced on the Windows full exe dedicated path: `NET_Init`
runs after `CL_InitDedicated`, which creates the Task 68 console window. On an
unhandled `Com_Error(ERR_FATAL)` / `Sys_Error`, `Sys_SetErrorText` opened a
modal `MessageBoxA` for a dedicated server that had a console HWND, blocking
forever; and the non-headless `Sys_Error` tail used `exit(0)`, not a non-zero
code.

## Fix

- `src/win32/win_net.cpp` `NET_OpenIP`: if `IsDedicatedServer()` (the
  `BO1_DEDICATED` target, or the full exe's `dedicated` dvar set by `+set
  dedicated 1`), call `NET_IPSocket` once with the exact requested
  `port->current.integer`. On failure call
  `Com_Error(ERR_FATAL, "NET_OpenIP: Couldn't allocate dedicated server IP port %i.", port->current.integer)`.
  There is no scan, no port rewrite, and no return without a socket. The
  non-dedicated path is unchanged (16-port scan, `Dvar_SetInt` to the bound
  port). The Linux dedicated target shares this file (`BO1_LINUX`), so the same
  branch applies there and its `Sys_Error` already ends in `_exit(2)`.
- `src/win32/win_main.cpp` `Sys_Error`: the dedicated branch calls
  `Sys_SetErrorText(string)` and then `TerminateProcess(GetCurrentProcess(), 2)`.
  It no longer reaches `exit(0)` and does not run `exit()`/DLL detach while the
  other threads are suspended (the same reasoning as the existing headless
  `TerminateProcess(..., 2)` path).
- `src/win32/win_syscon.cpp` `Sys_SetErrorText`: every dedicated-runtime call
  prints the error to stderr and returns; no modal MessageBox, with or without
  the Task 68 console window. Non-dedicated clients keep the existing behavior.
- `src/universal/com_buildinfo.cpp`: stale comment corrected to say only
  non-dedicated clients/listen hosts may bump `net_port`.
- `COMPILING.md`: troubleshooting now says dedicated fails hard on a busy
  `net_port` (non-zero, no increment) while clients/listen hosts still scan.

## Before evidence

Old build `913cafd-dirty` (Task 82 branch build), SHA-256
`A99F092F141ECC2FDD48401E73D59A1E84C9AC0986B16B21AF532D317B973D18`.

Windows stock, first `BO1Zombies.exe +set dedicated 1` on `net_port 29000`
(`zombie_theater`) ready, second on the same address/port (`before-win/server2-console_mp.log`,
run 2026-12-17T13:06:48+01:00):

```text
bo1_windowtitle: "BO1Zombies Build 2026-12-17 11:47:54 (913cafd-dirty) Dedicated Server - 0.0.0.0:29000"
Opening IP socket: 0.0.0.0:29000
WARNING: UDP_OpenSocket: bind: WSAEADDRINUSE
Opening IP socket: 0.0.0.0:29001
bo1_windowtitle: "BO1Zombies Build 2026-12-17 11:47:54 (913cafd-dirty) Dedicated Server - 0.0.0.0:29001"
```

The second process stayed running on 29001; our own test processes were then
stopped.

Wine 10 LXC, old Task 82 exe (same `913cafd-dirty` hash) started while our own
first test server held 29183 (`wine-before/before-console_mp.log`):

```text
Opening IP socket: 0.0.0.0:29183
WARNING: UDP_OpenSocket: bind: WSAEADDRINUSE
Opening IP socket: 0.0.0.0:29184
bo1_windowtitle: "BO1Zombies Build 2026-12-17 11:47:54 (913cafd-dirty) Dedicated Server - 0.0.0.0:29184"
```

## After evidence

All evidence is under `%TEMP%\opencode\task83\`.

### Windows stock, two dedicated instances, port 29000

`win-after4/result.txt`:

```text
exe=C:\dev\projects\github\bo1zm10\build-dist\Release\BO1Zombies.exe
sha256=A2C4A9681924C78FDB93FE397C9A0356CE3180769D0C6B8082E09E576BEE700D
server1 pid=8592 started=2026-12-17T13:13:17.4550556+01:00
server1 ready=True at=2026-12-17T13:13:20.0435800+01:00
server2 pid=4544 started=2026-12-17T13:13:20.0505798+01:00
server2 exited=True at=2026-12-17T13:13:20.6423070+01:00
server2 exitcode=2
server1 alive after server2=True
```

Both launched as `BO1Zombies.exe +set dedicated 1` on `zombie_theater`. First
server log (`win-after4/server1-console_mp.log`):

```text
bo1_windowtitle: "BO1Zombies Build 2026-12-17 13:11:21 (82ba252-dirty) Dedicated Server - 0.0.0.0:29000"
Winsock Initialized
Opening IP socket: 0.0.0.0:29000
```

Second server (`win-after4/server2-console_mp.log` and captured stderr):

```text
bo1_windowtitle: "BO1Zombies Build 2026-12-17 13:11:21 (82ba252-dirty) Dedicated Server - 0.0.0.0:29000"
Winsock Initialized
Opening IP socket: 0.0.0.0:29000
WARNING: UDP_OpenSocket: bind: WSAEADDRINUSE
Com_ERROR: NET_OpenIP: Couldn't allocate dedicated server IP port 29000.
Sys_SetErrorText: Error during initialization:
NET_OpenIP: Couldn't allocate dedicated server IP port 29000.
```

No `Opening IP socket: 0.0.0.0:29001` line appears in the second server log
(grep for `29001|29184` returned nothing). The first server kept running while
the second exited with code 2.

### Wine 10 LXC, two dedicated instances, port 29183

Own test dirs `/opt/bo1zm-wine-server/runs/t83-wine-srv1` and
`/opt/bo1zm-wine-server/runs/t83-wine-srv2`, own test port 29183, map
`zombie_theater`, same exe copied to `/opt/bo1zm-wine-server/task83/run/`
(SHA-256 verified). Logs copied to `wine-after/`.

First server (`wine-after/srv1-console_mp.log`) bound `Opening IP socket:
0.0.0.0:29183` and reached `Server: zombie_theater` / `sv_running "1"`.

Second server (`wine-after/srv2-server.log`, `srv2-console_mp.log`):

```text
Winsock Initialized
Opening IP socket: 0.0.0.0:29183
WARNING: UDP_OpenSocket: bind: WSAEADDRINUSE
Com_ERROR: NET_OpenIP: Couldn't allocate dedicated server IP port 29183.
Sys_SetErrorText: Error during initialization:
NET_OpenIP: Couldn't allocate dedicated server IP port 29183.
```

Runner output: `run=t83-wine-srv2 port=29183 map=zombie_theater pid=8645 exit=2`
and `wine-after/srv2-exitcode.txt` = `2`. No `29184` bind line. First server
remained alive (`srv1_alive=yes pid=8386`), and its log only has `Opening IP
socket: 0.0.0.0:29183`.

LXC state: production PID 88 stayed alive on UDP 29000 (`ss` showed
`wineserver32` 116 and `BO1Zombies.exe` 88); only our own test processes were
stopped with `/opt/bo1zm-wine-server/task83-stop.sh`; port 29183 is free and
`free -m` returned to ~506 MB used / ~2993 MB available. Test run dirs left
inert under `/opt/bo1zm-wine-server/runs/t83-*`.

### Non-dedicated free-port scan unchanged

`win-client-scan/result.txt`: our own PowerShell process bound UDP 29300, then
a normal non-dedicated full client started with `+set net_port 29300` (no
`+set dedicated 1`; log shows `dedicated "listen server"`):

```text
Winsock Initialized
Opening IP socket: 0.0.0.0:29300
WARNING: UDP_OpenSocket: bind: WSAEADDRINUSE
Opening IP socket: 0.0.0.0:29301
```

The client stayed running after the scan and was stopped as our own test
process; the UDP holding socket was closed. No server console/RCON commands
were needed in the Task 83 tests, so the slash-prefix console rule was not
triggered.

## Limitations

- Validated only the full Windows exe `+set dedicated 1` on Windows stock and
  Wine 10 LXC, plus a normal Windows non-dedicated client. The separate
  `bo1zombies_dedicated.exe` and native Linux/WSL ELF were not built or tested
  per owner instruction; both use the same changed `win_net.cpp` dedicated
  branch (`BO1_DEDICATED` / `BO1_LINUX`), and Linux `Sys_Error` already exits 2.
- A listen-host instance was not run separately; it shares the unchanged
  non-dedicated branch with the tested client.
- The fatal path still writes the existing Task 16b/67 crash bundle as before
  (fatal `Com_Error`/`Sys_Error` behavior), and no runtime `net_restart` rebind
  was tested.
- No push and no changes to Task 81/82 code, Server Host HTA launchers, or
  production processes.
