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

## Follow-up 2026-12-17: interactive dedicated bind error keeps the console window open

Owner report: on a Windows interactive dedicated launch, a busy `net_port`
fatal error made the Task 68 console window disappear immediately after the
error line was printed, so the player could not read what went wrong. Quake
3-based dedicated consoles keep the error visible (blink/repeat it and wait
for acknowledgement) instead of closing the window at once. The follow-up
implements that for the dedicated fatal path without reintroducing the old
modal `MessageBoxA` and without weakening the non-zero exit or the no-`net_port
+ 1` rule.

### Root cause

The previous Task 83 fix had `Sys_Error`'s dedicated branch call
`Sys_SetErrorText(string)` (stderr only for dedicated runtime) and then
`TerminateProcess(GetCurrentProcess(), 2)` immediately. `Com_Error` and
`Sys_SetErrorText` did write the error, but the process ended at once, so the
Task 68 console window created in `CL_InitDedicated` vanished before the user
could read it. The old alternate path (`MessageBoxA` in `Sys_SetErrorText`)
blocked forever on a dedicated window, which is why Task 83 had removed it.

### Fix

- `src/win32/win_syscon.cpp` / `src/win32/win_syscon.h`: add
  `Sys_DedicatedErrorWait(const char *buf)` and its helper checks. It is
  invoked only from the `IsDedicatedServer()` branch in `Sys_Error`
  (`src/win32/win_main.cpp`) after `Sys_SetErrorText(string)` and before the
  existing `TerminateProcess(..., 2)`, so fatal bind errors remain real fatal
  errors and still exit 2.
- Interactive detection rule (documented in the code comment):
  1. main thread, `Sys_IsHeadless()` false, and an existing visible Task 68
     console window (`s_wcd.hWnd`);
  2. not Wine (`ntdll.dll!wine_get_version` absent);
  3. the process window station is visible (`WSF_VISIBLE`), so service/session
     0 runs never wait;
  4. none of stdin/stdout/stderr is a pipe (`FILE_TYPE_PIPE`) or regular file
     (`FILE_TYPE_DISK`). Invalid/NULL handles (Explorer double-click, HTA
     `sh.Run` with no redirection) and `FILE_TYPE_CHAR` console handles are
     interactive; redirected logs/files, FIFO/pipe harnesses and the Task 83
     automation runs are non-interactive and return immediately.
  Headless runs already terminate before this path; a windowless dedicated
  run (Wine without X11/Xvfb) has no `s_wcd.hWnd`; a non-main-thread fatal
  error also returns immediately.
- Interactive behavior: restore and foreground the console
  (`ShowWindow(SW_RESTORE)` + `Sys_ForceConsoleForeground`), append a clearly
  marked block to the console edit control:

  ```text
  ======================================================================
    FATAL ERROR - DEDICATED SERVER STOPPED
  Error during initialization:
  NET_OpenIP: Couldn't allocate dedicated server IP port <port>.

    Close this window with the close button (X) to exit.
  ======================================================================
  ```

  The window keeps its normal steady title (no caption blink and no title
  rewrite). Ordinary keys, characters and mouse clicks inside the console are
  ignored; the loop pumps messages so the window stays responsive and returns
  only when the window is explicitly closed: console `WM_CLOSE` (the close
  button/X or Alt+F4, both via `WM_SYSCOMMAND SC_CLOSE` -> `WM_CLOSE`),
  `WM_QUIT`, or a hidden/destroyed window. It then returns and `Sys_Error`
  terminates with code 2. No `MessageBoxA`, no port fallback, and the engine
  log/crash bundle/stderr lines are unchanged.
- Changed from follow-up #1 (`5bcb29c`): follow-up #1 blinked the caption
  every 500 ms between the real title and `FATAL ERROR: ... - Press any key or
  close this window`, printed `Press any key or close this window to exit.`,
  and dismissed on any key/character/mouse click. Owner requested steady title
  and explicit close-button/X-only dismissal, so that behavior was removed and
  replaced by the current one; interactive detection, non-interactive immediate
  exit 2, exit code 2 and all other Task 83 behavior are unchanged.
- `COMPILING.md` troubleshooting now mentions the interactive steady-title
  close-button-only behavior next to the existing dedicated busy-port note.

### Validation (follow-up #2, current behavior)

Follow-up #1's validation (`%TEMP%\opencode\task83-followup\`, build
`93C4DC98...4856A7`) tested the superseded blink + key-dismiss behavior; the
current build and evidence below supersede it.

Final build (owner rule: only full `BO1Zombies.exe +set dedicated 1`; native
Linux/WSL ELF, WSL and `bo1zombies_dedicated.exe` were not built or tested):

- `build-dist\Release\BO1Zombies.exe`, 11,838,464 B, SHA-256
  `CFE84DC580817EBE25BBC7FFD517999CC0655709CD7ECE0E69F16D92CA3FAA97`,
  timestamp `2026-12-17T19:56:30.1587210+01:00`, banner
  `BO1 d255502-dirty 2026-12-17T19:56:18Z Release Win32`; `BO1Zombies` target
  build exit 0, no compiler warnings, log
  `%TEMP%\opencode\task83-followup2\build-win.log`.
- Windows stock non-interactive redirected second server on first dedicated
  server's port 29440 (`%TEMP%\opencode\task83-followup2\win-after`,
  `run-tests.out`): first server pid 15568 `Opening IP socket: 0.0.0.0:29440`,
  alive; second pid 10092 exited with `exitcode=2`, elapsed 2946 ms. Second
  log: `Opening IP socket: 0.0.0.0:29440`,
  `WARNING: UDP_OpenSocket: bind: WSAEADDRINUSE`,
  `Com_ERROR: NET_OpenIP: Couldn't allocate dedicated server IP port 29440.`;
  stderr:
  `Sys_SetErrorText: Error during initialization:` /
  `NET_OpenIP: Couldn't allocate dedicated server IP port 29440.`; no
  `29441` bind. First server alive after second:
  `PASS win redirected fatal line=True bind_line=True no_fallback=True
  stderr=True exit2=True server1_alive=True`.
- Windows stock pipe-redirected second server with stdin/stdout/stderr pipes
  and stdin left open (port 29441): exited immediately with `exit3=2`, exact
  fatal line, stderr error and no fallback:
  `PASS win pipe(open stdin) fatal=True no_fallback=True stderr=True exit3=2
  exited=True`.
- Windows stock interactive (plain `Start-Process` with no stdio redirection,
  own UDP socket holding port 29442, full `BO1Zombies.exe +set dedicated 1`,
  map `zombie_theater`): pid 20724, console window `CoD Black Ops WinConsole`
  (`hwnd=0x2B03F0`) found at 403 ms, still alive after 2500 ms, no `#32770`
  MessageBox dialog. Title sampled 20 times over 1.8 s: exactly one distinct
  title, `BO1Zombies Build 2026-12-17 19:56:18 (d255502-dirty) Dedicated
  Server - 0.0.0.0:29442` (steady, no `FATAL ERROR`, no blink). Console
  edit-control text (`win-after/interactive-console-text.txt`) contains the
  full `Com_ERROR` line and the `FATAL ERROR - DEDICATED SERVER STOPPED` block
  with the port error and
  `Close this window with the close button (X) to exit.`, and no `Press any
  key` text; screenshot
  `%TEMP%\opencode\task83-followup2\interactive-error-window.png` (637x490,
  `PrintWindow` true). Injected SendInput keys `A`, Enter, Space and two real
  mouse clicks inside the console client area were ignored: process still
  alive, window visible and title unchanged 1.3 s later. Posted `WM_CLOSE`
  (X path) then closed the window and exited code 2 in 35 ms:
  `PASS win interactive ignore+wmclose kept_open=True console_block=True
  close_instr=True no_key_prompt=True title_steady=True no_dialog=True
  ignored_input_alive=True exit4=2 fatal=True no_fallback=True`.
- Interactive held port 29443 dismissed via posted `WM_SYSCOMMAND SC_CLOSE`
  (the X-button/Alt+F4 message path): steady title, exited code 2:
  `PASS win interactive SC_CLOSE(X path) kept_open=True title_steady=True
  exit5=2 exited=True fatal=True`. Held port 29444 dismissed by a real
  SendInput mouse click on the X close button (click `(1595,510)` on rect
  `(980,495,1617,985)`): `PASS win interactive X close button click
  exited=True exit6=2 fatal=True`.
- Wine 10 LXC (Debian 13, own dirs
  `/opt/bo1zm-wine-server/runs/t83f2-wine-srv1` and `t83f2-wine-srv2`, own exe
  copy `/opt/bo1zm-wine-server/task83-followup2/run/BO1Zombies.exe` SHA-256
  verified `cfe84dc5...3faa97`, own test port 29187, `zombie_theater`, runner
  `/opt/bo1zm-wine-server/task83f2-run.sh`): first server pid 16229 bound
  `Opening IP socket: 0.0.0.0:29187` and reached `sv_running "1"`; second pid
  16474 exited 2 (`wine-after/srv2-exitcode.txt` = `2`) with
  `Sys_ShowConsole: dedicated server has no usable console window;...`,
  `Opening IP socket: 0.0.0.0:29187`,
  `Com_ERROR: NET_OpenIP: Couldn't allocate dedicated server IP port 29187.`,
  stderr `Sys_SetErrorText: Error during initialization:` /
  `NET_OpenIP: Couldn't allocate dedicated server IP port 29187.`; no `29188`
  bind (grep count 0 in both logs). Own first server stopped with
  `/opt/bo1zm-wine-server/task83-stop.sh`; production PID 88 stayed alive on
  UDP 29000 (wineserver 116), port 29187/29188 free, `free -m` after stop
  507 MB used / 2992 MB available. Evidence copied to
  `%TEMP%\opencode\task83-followup2\wine-after\`.
- Non-dedicated free-port scan is unchanged by this follow-up: `win_net.cpp`
  is untouched; the earlier Task 83 `win-client-scan` evidence (client started
  with `net_port 29300` while that port was held, logged `Opening IP socket:
  0.0.0.0:29300`, `WARNING: UDP_OpenSocket: bind: WSAEADDRINUSE`, `Opening IP
  socket: 0.0.0.0:29301`, and stayed running) still applies.

### Limitations

- The interactive wait is keyed to OS state (Task 68 console HWND, non-Wine,
  visible window station, no FILE_TYPE_PIPE/FILE_TYPE_DISK stdio). A launch
  that redirects any stdio handle to a file or pipe is deliberately treated as
  unattended and exits 2 at once; the HTA launchers use `sh.Run(cmd, 1, false)`
  with no redirection, so they remain interactive. The explicit Wine branch
  was validated by the no-DISPLAY LXC run (where `s_wcd.hWnd` is also absent);
  Wine with X11/Xvfb showing a Task 68 window was not separately tested, and
  a session-0/service launch was not directly tested (WSF_VISIBLE guard).
- Only full `BO1Zombies.exe +set dedicated 1` was built and tested per owner
  rule; `bo1zombies_dedicated.exe` and native Linux/WSL ELF share the modified
  `win_syscon.cpp`/`win_main.cpp` source but were not built or tested.
- The close-button path was tested with a real SendInput mouse click on the X
  button, a posted `WM_SYSCOMMAND SC_CLOSE` message, and a posted `WM_CLOSE`;
  Alt+F4 shares the `WM_SYSCOMMAND SC_CLOSE` path but was not pressed
  separately. Fatal bind still writes the existing Task 16b/67 crash bundle
  and no runtime `net_restart` rebind was tested.
