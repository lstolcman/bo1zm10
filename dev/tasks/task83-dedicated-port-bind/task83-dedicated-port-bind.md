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

To be filled by the Task 83 worker after validation.
