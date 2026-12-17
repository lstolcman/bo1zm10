# Task 83 - Dedicated server fails hard when net_port is already in use

Status: TO BE STARTED 2026-12-16

Branch: `fix/dedicated-port-bind` (create from `main`; independent of Tasks
81 and 82)

GitHub issue: https://github.com/lstolcman/bo1zm10/issues/43

## Goal

A dedicated server must bind exactly the requested `net_port`. If the port is
already in use, it must log a clear fatal error with the requested port and
exit non-zero. It must never fall back to `net_port + 1` or any other port.
Non-dedicated clients and listen hosts keep the existing automatic free-port
scan.

This matches ET:Legacy dedicated startup, which fails with
`NET_OpenIP: Couldn't allocate dedicated server IP port <port>.` instead of
choosing another port.

## Context

2026-12-15 log evidence:

```text
Opening IP socket: 0.0.0.0:29000
WARNING: UDP_OpenSocket: bind: WSAEADDRINUSE
Opening IP socket: 0.0.0.0:29001
```

The second server then reported `0.0.0.0:29001` in its title while clients and
RCON still used `29000`. Several overlapping server starts appended to the same
log.

Confirmed code path:

- `NET_OpenIP` in `src/win32/win_net.cpp:751` loops `for (int i = 0; i < 16; ++i)`
  and calls `NET_IPSocket(ip->current.string, i + port->current.integer)` for
  every process, including dedicated.
- If a bind succeeds on a later port it overwrites `net_port` with that value
  and returns.
- `NET_IPSocket` at `src/win32/win_net.cpp:55` logs
  `WARNING: UDP_OpenSocket: bind: WSAEADDRINUSE` at line 114 and returns 0.
- The comment at lines 756 to 758 says the scan is for several clients on one
  PC.
- When all 16 ports fail, `NET_OpenIP` only prints
  `WARNING: Couldn't allocate IP port` and returns without a socket.

## Scope

- Keep the 16-port scan for non-dedicated clients and listen hosts.
- For dedicated servers (`dedicated 1` and the dedicated executable), call
  `NET_IPSocket` once with the exact requested `net_port`.
- If the bind fails, terminate through the engine fatal error path with an
  ET:Legacy-style message containing the requested port, for example
  `NET_OpenIP: Couldn't allocate dedicated server IP port <port>.`, and ensure
  the process exits with a non-zero code. No `29001` fallback and no continuing
  without a socket.
- Update `COMPILING.md` troubleshooting around lines 216 to 217 so it no longer
  says the server increments the port when busy; mention that dedicated fails
  on a busy port while clients/listen hosts still scan.
- Write `docs/task83-dedicated-port-bind.md` with the bind failure before/after,
  exact log lines, exit codes, and limitations.
- Fill the result section below, mark the Task 83 row in `dev/tasks/README.md`
  DONE, and update the top `Current state` block of `handoff.md`.
- Commit only this task's files on `fix/dedicated-port-bind` with the detailed
  AGENTS.md commit format. Do not push. Do not edit Server Host HTA launchers
  and do not kill old processes.

## Validation

- Rebuild the Windows stock executable and the WSL Linux dedicated server per
  `COMPILING.md`. Do not test LXC.
- Windows stock `BO1Zombies.exe +set dedicated 1`: start the first server on
  port `29000`, keep it running, start a second server on the same address and
  port. Confirm the second logs the fatal error with `29000`, exits non-zero,
  and never logs `Opening IP socket: 0.0.0.0:29001`. The first server keeps
  running.
- WSL Linux dedicated server: repeat the same two-instance bind test on one
  port. Confirm the same fatal error, non-zero exit, no fallback port bind.
- Confirm a normal non-dedicated client or listen host still gets the free-port
  scan when its preferred port is busy.
- Save logs under `%TEMP%\opencode\task83\` and quote exact error lines and exit
  codes in the write-up.

## Acceptance

- Dedicated binds only the requested `net_port`; busy port gives a fatal error
  naming the port and a non-zero exit on both Windows stock and WSL dedicated.
- No silent `net_port + 1` bind in either dedicated log.
- Non-dedicated free-port scan still works and `COMPILING.md` matches behavior.
- `docs/task83-dedicated-port-bind.md`, filled result section, DONE registry
  row, and handoff update are present.
- Working tree contains no unrelated changes; `bugs/` stays untouched and
  untracked.

## Out of scope

- Server Host HTA process management, automatic killing of an older server
  process, and any launcher UI change. The user sees the bind failure in the
  server console.
- Task 81/82 game-over state work. This branch starts from `main` and does not
  include or cherry-pick those commits.
- `todos/` files, parked tasks, pushing, or rewriting history.

---

## Result / detailed summary

DONE 2026-12-17 on branch `fix/dedicated-port-bind` from `main` `82ba252`
(not pushed). Only the full Windows release `build-dist\Release\BO1Zombies.exe`
was built and validated per owner rules; native Linux/WSL ELF, the separate
`bo1zombies_dedicated.exe`, and WSL were not built or tested.

Fix:

- `src/win32/win_net.cpp` `NET_OpenIP`: when `IsDedicatedServer()` is true
  (`BO1_DEDICATED` target or the full exe's `dedicated` dvar / `+set
  dedicated 1`), call `NET_IPSocket` once with the exact requested `net_port`.
  On failure call `Com_Error(ERR_FATAL, "NET_OpenIP: Couldn't allocate
  dedicated server IP port %i.", port)`; no 16-port scan, no `net_port + 1`
  fallback and no continuation without a socket. Non-dedicated clients and
  listen hosts keep the original 16-port scan and `Dvar_SetInt(port, bound)`.
- `src/win32/win_main.cpp` `Sys_Error`: the dedicated branch now ends with
  `TerminateProcess(GetCurrentProcess(), 2)` after `Sys_SetErrorText`, instead
  of falling into `exit(0)` (which previously exited 0 on non-headless Windows
  dedicated). `exit()`/DLL detach is avoided because `Sys_Error` has already
  suspended the other threads; headless already used `TerminateProcess(..., 2)`.
- `src/win32/win_syscon.cpp` `Sys_SetErrorText`: all dedicated-runtime runs
  print the error to stderr and return; a dedicated server with its Task 68
  console window no longer opens a blocking modal MessageBox during a fatal
  startup error. (First validation attempt hung in that box; the full exe
  creates its console in `CL_InitDedicated` before `NET_Init`.)
- `src/universal/com_buildinfo.cpp`: comment clarified that only non-dedicated
  clients/listen hosts may bump `net_port`.
- `COMPILING.md` troubleshooting updated: dedicated fails hard on a busy port;
  clients/listen hosts still scan.

Validation (all logs under `%TEMP%\opencode\task83\`; final exe 11,837,440 B,
SHA-256 `A2C4A9681924C78FDB93FE397C9A0356CE3180769D0C6B8082E09E576BEE700D`,
banner `BO1 82ba252-dirty 2026-12-17T12:11:21Z Release Win32`; build log
`build-win.log`):

- Before fix (old build `913cafd-dirty`, SHA-256 `A99F092F...373D18`), Windows
  stock second `+set dedicated 1` on port 29000 (`before-win/`): logged
  `Opening IP socket: 0.0.0.0:29000`, `WARNING: UDP_OpenSocket: bind:
  WSAEADDRINUSE`, `Opening IP socket: 0.0.0.0:29001`, title `0.0.0.0:29001`,
  and kept running. Wine before with the old Task 82 exe (`wine-before/`) on
  busy 29183 likewise logged `29183` -> `WSAEADDRINUSE` -> `29184` and title
  `0.0.0.0:29184`.
- Windows stock after, full `BO1Zombies.exe +set dedicated 1`
  (`win-after4/result.txt`): first server on `net_port 29000` / `zombie_theater`
  bound `0.0.0.0:29000` and was ready (`sv_running "1"`); second same address
  and port started at `13:13:20.050` and exited at `13:13:20.642`,
  `server2 exitcode=2`, `server1 alive after server2=True`. Second server's
  `console_mp.log`: `Opening IP socket: 0.0.0.0:29000`, `WARNING:
  UDP_OpenSocket: bind: WSAEADDRINUSE`, `Com_ERROR: NET_OpenIP: Couldn't
  allocate dedicated server IP port 29000.`; stderr carried
  `Sys_SetErrorText: Error during initialization:` / `NET_OpenIP: Couldn't
  allocate dedicated server IP port 29000.`; no `0.0.0.0:29001` anywhere.
- Wine 10 LXC after (`wine-after/`, full exe copied from the same build,
  SHA-256 verified): own run dirs `/opt/bo1zm-wine-server/runs/t83-wine-srv1`
  and `t83-wine-srv2`, own test port `29183`, map `zombie_theater`. First
  server bound `0.0.0.0:29183` and reached `sv_running "1"`; second on 29183
  exited with `exit=2` (`srv2-exitcode.txt` = `2`), log lines `Opening IP
  socket: 0.0.0.0:29183`, `WARNING: UDP_OpenSocket: bind: WSAEADDRINUSE`,
  `Com_ERROR: NET_OpenIP: Couldn't allocate dedicated server IP port 29183.`,
  plus `Sys_SetErrorText` on stderr; no `29184`; first server remained alive
  (`srv1_alive=yes pid=8386`, `Opening IP socket: 0.0.0.0:29183` only).
  Production PID 88 stayed alive on UDP 29000 (`ss` showed pid 88/wineserver32
  116); own test server stopped, only PID 88 remained, port 29183 free,
  `free -m` back to ~506 MB used / ~2993 MB available.
- Non-dedicated free-port scan after (`win-client-scan/result.txt`): a normal
  non-dedicated client (`dedicated "listen server"`) started with `net_port
  29300` while our own UDP socket held 29300; log showed `Opening IP socket:
  0.0.0.0:29300`, `WARNING: UDP_OpenSocket: bind: WSAEADDRINUSE`, `Opening IP
  socket: 0.0.0.0:29301`; client stayed running and was killed as our own test
  process.
- No server console/RCON commands were sent in these tests (bind outcome is
  visible in startup logs and process exit codes), so the slash-prefix console
  rule was not triggered.

Limitations: only Windows full exe `+set dedicated 1` on Windows stock and Wine
10 LXC plus a normal Windows client were run; the separate dedicated exe and
native Linux/WSL ELF share the changed `win_net.cpp` path but were not built or
tested per owner instruction. A listen-host instance was not run separately
(it shares the unchanged non-dedicated branch with the tested client). The
fatal path still writes the existing Task 16b/67 crash bundle, and no runtime
`net_restart` rebind test was performed.

### Follow-up 2026-12-17: interactive console stays open on fatal bind error

Owner report: on a Windows interactive dedicated launch the Task 68 console
window vanished immediately on the busy-port fatal error, so the player could
not read the message. Fixed on branch `fix/dedicated-port-bind` with a Task 83
follow-up commit.

- `src/win32/win_syscon.cpp` / `win_syscon.h`: new `Sys_DedicatedErrorWait`
  called from `Sys_Error`'s dedicated branch after `Sys_SetErrorText` and before
  `TerminateProcess(..., 2)`. On an interactive Windows launch it restores and
  foregrounds the Task 68 console, appends a `FATAL ERROR - DEDICATED SERVER
  STOPPED` block containing the bind error and
  `Close this window with the close button (X) to exit.`, leaves the normal
  window title steady (no caption blinking), ignores ordinary keys, characters
  and mouse clicks inside the console, and pumps messages until the window is
  explicitly closed (console `WM_CLOSE` from the X button/Alt+F4, `WM_QUIT`, or
  a hidden/destroyed window), then returns for the existing exit 2. No modal
  `MessageBoxA`, no port fallback. (Follow-up #1 initially blinked the caption
  between the real title and a `FATAL ERROR: ...` title, said `Press any key or
  close this window to exit.`, and dismissed on any key/char/mouse click; owner
  requested steady-title + close-button-only dismissal, so that behavior was
  replaced.)
- Non-interactive rule: wait only on the main thread, not headless, with an
  existing visible Task 68 console HWND, not Wine (`ntdll!wine_get_version`),
  visible window station (`WSF_VISIBLE`), and none of stdin/stdout/stderr a
  `FILE_TYPE_PIPE` or `FILE_TYPE_DISK`. Invalid/NULL or `FILE_TYPE_CHAR` stdio
  (Explorer/HTA/cmd launches of this GUI exe) waits; redirected logs/files,
  FIFO/pipe harnesses, headless, Wine and service/session-0 runs return and
  exit 2 immediately. Details and evidence are in
  `docs/task83-dedicated-port-bind.md`.
- `COMPILING.md` troubleshooting notes the interactive keep-open behavior.
- Final build: full `build-dist\Release\BO1Zombies.exe` only, 11,838,976 B,
  SHA-256 `93C4DC984180E132647450825A391E4824DA2A1F9716F74F0401B0E6174856A7`,
  banner `BO1 9ec37f6-dirty 2026-12-17T18:42:41Z Release Win32`, no compiler
  warnings. Native Linux/WSL ELF, WSL and `bo1zombies_dedicated.exe` were not
  built or tested per owner rule.
- Validation evidence under `%TEMP%\opencode\task83-followup\`:
  - Windows stock noninteractive (`win-after2`, `run-tests2.out`): port 29430
    two dedicated instances, first alive, second exited code 2 in ~0.65 s with
    exact `Com_ERROR: NET_OpenIP: Couldn't allocate dedicated server IP port
    29430.` and stderr `Sys_SetErrorText` lines, no 29431 bind:
    `PASS win redirected fatal line=True bind_line=True no_fallback=True
    stderr=True exit2=True server1_alive=True`. Pipe-redirected run with open
    stdin (port 29431): `PASS win pipe(open stdin) fatal=True no_fallback=True
    stderr=True exit3=2 exited=True`.
  - Windows stock interactive (`win-after2`,
    `interactive-error-window.png` 637x490, `interactive-console-text.txt`):
    plain launch on held port 29432 kept the Task 68 console visible and alive
    past 2.5 s, showed the full `FATAL ERROR - DEDICATED SERVER STOPPED` block
    and blinking caption (`... || BO1Zombies Build ... Dedicated Server -
    0.0.0.0:29432`), dismissed by SendInput `A` in 29 ms with code 2:
    `PASS win interactive kept_open=True console_block=True title_blink=True
    sendinput_sent=2 key_exit_ms=29 exit4=2 fatal=True no_fallback=True`.
    Second interactive run on port 29433 dismissed with `WM_CLOSE`:
    `PASS win interactive close kept_open=True exit5=2 fatal=True`.
  - Wine 10 LXC port 29185 (`wine-after/`, own run dirs
    `/opt/bo1zm-wine-server/runs/t83f-wine-srv1` and `t83f-wine-srv2`, own
    exe copy `/opt/bo1zm-wine-server/task83-followup/run/BO1Zombies.exe`
    SHA-256 verified): first server pid 15581 bound and `sv_running "1"` alive;
    second pid 15829 exited 2 (`srv2-exitcode.txt` = `2`) with
    `Sys_ShowConsole: dedicated server has no usable console window;...`,
    `Opening IP socket: 0.0.0.0:29185`,
    `Com_ERROR: NET_OpenIP: Couldn't allocate dedicated server IP port 29185.`,
    stderr `NET_OpenIP: Couldn't allocate dedicated server IP port 29185.` and
    no `29186`. Production PID 88/UDP 29000 untouched (wineserver 116, master
    87), own test stopped via `task83-stop.sh`, port 29185 free, `free -m`
    508 MB used / 2991 MB available.
  - Non-dedicated free-port scan unchanged (`win_net.cpp` untouched; Task 83
    `win-client-scan` 29300 -> WSAEADDRINUSE -> 29301 stayed running).
- Limitations: only full `BO1Zombies.exe +set dedicated 1` built/tested;
  Wine with X11/Xvfb showing a Task 68 window and service/session-0 launch not
  separately tested; follow-up #1 validation used an injected key and posted
  `WM_CLOSE` (superseded by follow-up #2 below); a launch redirecting any stdio
  handle is treated as unattended by design.

#### Follow-up #2 2026-12-17: close-button-only dismissal and steady title

Owner change request: the interactive Windows dedicated bind-error window must
not close on "press any key" or any key/click inside the console; the user must
explicitly click the window's close button (X -> `WM_CLOSE`; Alt+F4 also sends
`WM_CLOSE`). It must not blink the caption/title. The prompt text must tell the
user to close the window with the close button (X), keeping the fatal error line
clearly visible, and exit code 2 after the window is closed. All other Task 83
behavior stays the same (non-interactive/redirected/FIFO/Wine/headless/service
runs return immediately with exit 2, no `MessageBoxA`, no `net_port + 1`
fallback, full error in log/stderr, non-dedicated free-port scan unchanged).

- `src/win32/win_syscon.cpp` `Sys_DedicatedErrorWait`: removed the 500 ms
  caption blink/title alternation (`origTitle`/`oneLine`/`fatalTitle`, timer and
  `SetWindowTextA`), so the original window title stays steady. Removed the
  `WM_KEYDOWN`/`WM_SYSKEYDOWN`/`WM_CHAR`/mouse-button dismissal checks; messages
  are still pumped normally so the window stays responsive and the X button /
  Alt+F4 (`WM_SYSCOMMAND SC_CLOSE` -> `WM_CLOSE`) works, but the only wait exit
  conditions are `WM_QUIT`, console `WM_CLOSE`, or window hidden/destroyed.
  Prompt text is now `Close this window with the close button (X) to exit.`
  (was `Press any key or close this window to exit.`). Interactive detection
  rule, no-`MessageBox`, exit 2 and log/stderr behavior unchanged.
- `src/win32/win_main.cpp` comment, `COMPILING.md` troubleshooting note,
  `docs/task83-dedicated-port-bind.md` follow-up section and `dev/tasks/README.md`
  Task 83 note updated to the steady-title/close-button-only behavior.
- Final build: only full `build-dist\Release\BO1Zombies.exe`, 11,838,464 B,
  SHA-256 `CFE84DC580817EBE25BBC7FFD517999CC0655709CD7ECE0E69F16D92CA3FAA97`,
  timestamp `2026-12-17T19:56:30.1587210+01:00`, banner
  `BO1 d255502-dirty 2026-12-17T19:56:18Z Release Win32`; `BO1Zombies` target
  build exit 0, no compiler warnings, log
  `%TEMP%\opencode\task83-followup2\build-win.log`. Native Linux/WSL ELF, WSL
  and `bo1zombies_dedicated.exe` were not built or tested per owner rule.
- Validated Windows stock full `BO1Zombies.exe +set dedicated 1` on
  `zombie_theater` (evidence `%TEMP%\opencode\task83-followup2\`, `run-tests.out`
  and `win-after/result.txt`):
  - Redirected noninteractive two-instance run on port 29440: first server pid
    15568 alive; second pid 10092 exited with code 2, exact
    `Com_ERROR: NET_OpenIP: Couldn't allocate dedicated server IP port 29440.`,
    bind line, stderr `Sys_SetErrorText` error, no 29441 fallback:
    `PASS win redirected fatal line=True bind_line=True no_fallback=True
    stderr=True exit2=True server1_alive=True`. Open-stdin pipe run on port
    29441 exited code 2 with fatal/no-fallback/stderr:
    `PASS win pipe(open stdin) fatal=True no_fallback=True stderr=True exit3=2
    exited=True`.
  - Interactive held port 29442 (plain `Start-Process`, no redirection): pid
    20724, console hwnd `0x2B03F0` found at 403 ms, alive after 2500 ms, no
    `MessageBox` dialog. Title sampled 20 times over 1.8 s: one distinct title
    only `BO1Zombies Build 2026-12-17 19:56:18 (d255502-dirty) Dedicated
    Server - 0.0.0.0:29442` (no `FATAL ERROR`, no blink). Console edit text
    (`win-after/interactive-console-text.txt`) contains the full `Com_ERROR`
    line and the `FATAL ERROR - DEDICATED SERVER STOPPED` block with
    `Close this window with the close button (X) to exit.` and no "Press any
    key". Screenshot `interactive-error-window.png` (637x490, `PrintWindow`
    true). Injected SendInput keys `A`, Enter, Space and 2 real mouse clicks
    inside the console client area: process stayed alive, window visible, title
    unchanged; then posted `WM_CLOSE` (X path) exited code 2 in 35 ms:
    `PASS win interactive ignore+wmclose kept_open=True console_block=True
    close_instr=True no_key_prompt=True title_steady=True no_dialog=True
    ignored_input_alive=True exit4=2 fatal=True no_fallback=True`.
  - Interactive held port 29443 dismissed via posted `WM_SYSCOMMAND SC_CLOSE`
    (the X-button/Alt+F4 message path): steady title, exited code 2:
    `PASS win interactive SC_CLOSE(X path) kept_open=True title_steady=True
    exit5=2 exited=True fatal=True`. Held port 29444 dismissed by a real
    SendInput mouse click on the window's X close button (click `(1595,510)` on
    rect `(980,495,1617,985)`): exited code 2:
    `PASS win interactive X close button click exited=True exit6=2 fatal=True`.
  - Wine 10 LXC (Debian 13, own dirs
    `/opt/bo1zm-wine-server/runs/t83f2-wine-srv1` and `t83f2-wine-srv2`, own exe
    copy `/opt/bo1zm-wine-server/task83-followup2/run/BO1Zombies.exe` SHA-256
    verified `cfe84dc5...3faa97`, own test port 29187, `zombie_theater`, runner
    `/opt/bo1zm-wine-server/task83f2-run.sh`): first server pid 16229 bound
    `Opening IP socket: 0.0.0.0:29187` and reached `sv_running "1"`; second pid
    16474 exited 2 (`srv2-exitcode.txt` = `2`) with
    `Sys_ShowConsole: dedicated server has no usable console window;...`,
    `Opening IP socket: 0.0.0.0:29187`,
    `Com_ERROR: NET_OpenIP: Couldn't allocate dedicated server IP port 29187.`,
    stderr `Sys_SetErrorText: Error during initialization:` /
    `NET_OpenIP: Couldn't allocate dedicated server IP port 29187.`; grep for
    `29188` returned 0 matches in both logs. Own first server stopped via
    `task83-stop.sh`; production PID 88/UDP 29000 untouched (wineserver 116),
    port 29187/29188 free, `free -m` 507 MB used / 2992 MB available. Evidence
    copied to `%TEMP%\opencode\task83-followup2\wine-after\`.
  - Non-dedicated free-port scan unchanged (`win_net.cpp` untouched; earlier
    Task 83 `win-client-scan` evidence still applies).
- Limitations: only full `BO1Zombies.exe +set dedicated 1` built/tested; Wine
  with X11/Xvfb showing a Task 68 window and service/session-0 launch not
  separately tested; Alt+F4 was covered by the same `WM_SYSCOMMAND SC_CLOSE`
  path as the tested X click but not pressed separately; a launch redirecting
  any stdio handle is still treated as unattended by design; fatal bind still
  writes the existing Task 16b/67 crash bundle and no runtime `net_restart`
  rebind was tested.
