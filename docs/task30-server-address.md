# Task 30 — the Tab scoreboard's server address on the host

Status: **DONE (2026-11-27)**. The Tab board's bottom-right footer shows the server address on a
listen host as well as on a remote client. The host shows the address a friend can dial
(`192.168.1.21:3094` on this machine when the socket is on the wildcard `0.0.0.0:3094`); a client keeps
showing the address it connected to (`clc->serverAddress`). The dedicated server is unchanged (no
local client, no Tab board). The Task 17/19 columns, the Task 28/29 waiting panel, the window code and
the MP/online table are untouched.

## Symptom

A client's Tab board printed `127.0.0.1:3094` bottom-right; the host's board printed nothing there.

## Root cause

`CL_GetServerIPAddress` (`src/client_mp/cl_main_mp.cpp`) formatted `clc->serverAddress` for every local
client whose connection state was >= `CA_CONNECTED`. A listen host's local client is connected over the
engine's loopback channel: `CL_MapLoading` sets `cls.servername = "localhost"`,
`NET_StringToAdr("localhost")` produces `NA_LOOPBACK` with a zero IP and port (`net_chan_mp.cpp:1012`),
and the loopback challenge keeps that type (`NET_GetLoopPacket_Real` / `NET_SendLoopPacket`). The
formatted string was therefore `"0.0.0.0:0"`, and `CG_SP_DrawBackdropServerInfo`
(`src/cgame/cg_sp_hud.cpp`) blanks exactly that string (the `"0.0.0.0:0"` rule is kept). There is no
self-connect to a real address, so the host had no address to print.

A second, pre-existing defect showed up while validating the client string: the port is stored in
network order (`NET_StringToAdr`/`SockadrToNetadr`), but it was printed raw, so a server on **3094** was
shown as **5644** (and the Task 19 JPG's `127.0.0.1:524` is a 3074 server). A friend copying the
client's number would dial the wrong port.

## Fix

Files:

- `src/win32/win_net.cpp` / `.h` — `NET_GetHostBindAddressString(out, size, &source)` builds the
  listen host's `"<ip>:<port>"`. The IP is chosen in this order:
  1. **`net_ip`**, when it is a concrete IPv4 (the server was bound to that interface — e.g. a machine
     with `+set net_ip 192.168.1.21`);
  2. else the local address of the adapter that owns the **default route**. A UDP socket is
     `connect()`ed to `8.8.8.8:53` and `getsockname()`d: connect on UDP only performs the route lookup,
     no packet is sent, so it works without internet and never prompts;
  3. else the first non-loopback IPv4 from the `gethostbyname` list `NET_GetLocalAddress` already keeps
     for `Sys_IsLANAddress` (a `169.254.x.x` link-local address only when nothing else exists);
  4. else `0.0.0.0` (the caller still formats it with the port, so the cgame draws
     `0.0.0.0:<port>` rather than garbage).
  The port is the bound `net_port` dvar — `NET_OpenIP` has already moved it to the port it actually
  bound when the requested one was busy. The probe result is cached after the first Tab draw; the
  concrete `net_ip` is re-read each call.
- `src/client_mp/cl_main_mp.cpp:5032-5093` — `CL_GetServerIPAddress`:
  - when `com_sv_running` is on, the process is the listen host: return
    `NET_GetHostBindAddressString` (the host's own bound/LAN address);
  - otherwise, a connected local client keeps the `clc->serverAddress` path, with the port now passed
    through `BigShort()` (host order);
  - a not-connected client still returns `""`.
  - one permanent `bo1_serverinfo:` line is printed when the role/address/source changes (not per
    frame), e.g. `bo1_serverinfo: role=host address='192.168.1.21:3094' source=default-route`.
- `src/cgame/cg_sp_hud.cpp:764-800` — one permanent layout line per footer string change:
  `bo1_serverinfo: footer host='BlackOpsZombie' ip='192.168.1.21:3094' scale=0.200 ipWidth=64
  footerLeft=493.0 footerRight=561.0 y=408.0 rowLimitY=395.0 pingRight=537.0
  worst='255.255.255.255:65535' worstScale=0.200 worstWidth=138 worstFits=1`.
  It measures the longest possible address through the same font/shrink loop as the draw. Nothing that
  is drawn changed.

Strings (exact):

| role | string | source |
|---|---|---|
| listen host, wildcard bind (default `net_ip localhost`) | `192.168.1.21:3094` | `default-route` |
| listen host, `+set net_ip 192.168.1.21` | `192.168.1.21:3094` | `net_ip` |
| listen host, `net_ip 127.0.0.1` (headless pin) | `127.0.0.1:3094` | `net_ip` |
| client connected to `127.0.0.1:3094` | `127.0.0.1:3094` | `server-address` |
| client connected to `192.168.1.21:3094` | `192.168.1.21:3094` | `server-address` |
| not connected | `""` (blank; the `0.0.0.0:0` rule still blanks) | `none` |

Before the port fix the client showed `127.0.0.1:5644` for a 3094 server (and `127.0.0.1:524` for a
3074 server, the Task 19 JPG).

## Overlap check (800x600)

Task 19's ping column ends at `pingRight = 537.0` virtual units (list width 482, 24-unit inset), the
footer's right edge is `561.0`, and the score rows stop at `rowLimitY = 395.0` while the footer's text
cell starts at `y = 408.0` — a **13.0 vu** (16.25 px) guaranteed gap, because
`CG_SP_DrawTeamOfClientScore` skips a row whose bottom would cross `rowLimitY`. The columns, widths and
the 24-unit ping inset are unchanged.

Measured on the 10-row 800x600 JPG (`docs/shots/task30-host-tab-10p.jpg`, 162,343 B): the last row's
Ping ink is `y 462..481` (`x 655..679`), the footer ink is `y 500..507` (`x 634..696`) — **19 px clear**
(26 px between the digits and the address), and the address never reaches the ping values' row. The red
score-bar points at the board's right edge are on the row heights, not at the footer's row.

Longest string check: `255.255.255.255:65535` with the host name measures **138 vu** at the untouched
`scale 0.200` against **486 vu** available (`cg_scoreboardWidth 500 - 14`), so the shrink loop does not
trigger and the address stays fully inside the footer (`worstFits=1`, worst left edge
`561 - 138 - 4 = 419 vu`). No 21-character IPv4 is bindable on this machine, so the worst case is
reported by the footer's own measurement line (code path identical to the draw) rather than a JPG.

## Runs

Build: incremental Win32 Release, exit 0, from a `VsDevCmd -arch=x86` shell
(`cmake --build build --config Release -- /p:UseEnv=true`);
`build\Release\BO1Zombies.exe` **11,587,584 B**, 2026-11-27 11:43:27,
`BO1 c8a7d66-dirty 2026-11-27T10:43:14Z Release Win32`,
title `BO1Zombies Build 2026-11-27 11:43:14 (c8a7d66-dirty)`. Build logs
`%TEMP%\opencode\task30-build-{1,2}.log`.

### Headless first

- `task30-h3` — listen host, `net_ip 127.0.0.1` (headless pins it), port 3094, 1 player:
  `role=host address='127.0.0.1:3094' source=net_ip`, Tab + back-buffer JPG, exit 0, no errors.
- `task30-h6` — listen host + one headless pure client, 2 players: host
  `role=host address='127.0.0.1:3094' source=net_ip`, client
  `role=client address='127.0.0.1:3094' source=server-address` (the port fix; before it was 5644).
  Both boards were captured, exit 0, no `Com_ERROR`/assert/timeout.
- `task30-h10` — listen host + 9 headless clients, 10 rows, 800x600: host Tab JPG
  `task30-host-tab-10p.jpg`; all 10 clients also logged the host address and took their own board
  shots; exit 0, no errors. (The host frame carries the game-over overlay because the round ended; the
  10 rows and the footer are the layout evidence. A second `start_of_round n=10` followed at
  t=61600.)
- `task30-ded` / `task30-ded2` — dedicated server (`tools\headless.ps1`, no `-Client`),
  `Server: zombie_cod5_prototype`, autoquit, exit 0, **no** `bo1_serverinfo` line (no local client,
  no Tab board) — unchanged.

The wildcard/LAN branch cannot be exercised headlessly: the exe appends
`+set net_ip 127.0.0.1` last for `bo1_headless`/`bo1_headless_client` (`win_main.cpp:2493/2501`).
A headless client also binds its own socket to 127.0.0.1, so it cannot dial a LAN address. Both are
tested headed (below).

### Headed (800x600, real Tab through SendInput, PrintWindow)

- `task30-headed3` / `task30-headed4` — headed host at 800x600 with the **default** `net_ip`
  (wildcard bind) and `+devmap zombie_cod5_prototype`, plus a headed pure client that
  `+connect 192.168.1.21:3094` (the address the host printed) and a headless loopback client:
  - host `bo1_serverinfo: role=host address='192.168.1.21:3094' source=default-route` — the machine's
    Ethernet adapter (192.168.1.21, default route) won over ZeroTier (192.168.192.10) and the WSL/Hyper-V
    adapters, exactly as the route table says;
  - the headed client connected to that printed address and logged
    `role=client address='192.168.1.21:3094' source=server-address` — the printed address accepts a
    connection;
  - `start_of_round rn=1 n=3`, 3 rows on both boards, all windows closed with `WM_CLOSE`, host and
    client exit 0, no `Com_ERROR`/assert.
- `task30-netip` — headed host, `+set net_ip 192.168.1.21`: `role=host address='192.168.1.21:3094'
  source=net_ip` (the explicit-bind branch), exit 0.
- The first Tab frame (before the clients join) shows the address under the Task 28/29 waiting panel:
  `docs/shots/task30-host-waiting.jpg`, 20,388 B.

JPGs (800x600):

| file | bytes | what |
|---|---|---|
| `docs/shots/task30-host-tab.jpg` | 109,687 | headed host Tab, 3 rows, `192.168.1.21:3094` bottom-right |
| `docs/shots/task30-client-tab.jpg` | 102,996 | headed client (connected to the printed LAN address) Tab, same address |
| `docs/shots/task30-host-tab-10p.jpg` | 162,343 | 10 rows, ping column clear of the footer, `127.0.0.1:3094` |
| `docs/shots/task30-host-waiting.jpg` | 20,388 | host Tab over the waiting panel, address visible |

Copies: `%TEMP%\opencode\task30-host-tab.jpg`, `task30-client-tab.jpg`,
`task30-host-tab-10p.jpg`, `task30-host-waiting.jpg`, plus the headless frames
`task30-host-tab-headless.jpg` / `task30-client-tab-headless.jpg`.

## Limitations

- The host address is the machine's address, not a public one: behind NAT a friend still needs the
  router's port forward. The footer cannot know the external address.
- The default-route probe needs a route; offline (no default route) the host falls back to the first
  `gethostbyname` IPv4, and with no usable adapter at all to `0.0.0.0:<port>` (drawn, not blank).
- A multi-homed machine can print an address that only one of its networks can reach; the choice is
  deterministic (default-route adapter first) and logged, so a wrong network is diagnosable from
  `bo1_serverinfo`.
- Headless runs always print `127.0.0.1` (the exe pins `net_ip` for headless), so the LAN branch needs
  a headed run.
- The client path now prints the real port instead of the byte-swapped value — a deliberate one-line
  correction, so a client no longer shows `5644` for a `3094` server.
- MP's scoreboard footer uses the same function, so an MP listen host also gains the address; it was
  not part of this task's test matrix.
