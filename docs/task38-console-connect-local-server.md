# Task 38 - console `connect` from the SP front end (local server kept running)

Status: **fixed 2026-11-27**, build `BO1 4b51506-dirty` + this change, Release Win32.
Reported by the owner: `/connect 127.0.0.1` in the console does not join, while
`Join Game.bat` does.

## 1. Symptom

- Host: the bare owner command (no `bo1_zombies`), menu path Zombies -> Online ->
  Private Match, start map.
- Client: the same bare command, then `/connect 127.0.0.1` in the console. The
  loading screen stays at `Awaiting connection...1`, `...2`, ... `...10` and the
  client never loads.
- `Join Game.bat` (`+wait 300 +connect 127.0.0.1:3074` at boot) joins the same
  host.
- The leading slash is not the problem: `src/client/cl_keys.cpp:519-522` removes a
  leading `/` or `\` before executing the line, and the log shows
  `]/connect 127.0.0.1` followed by `127.0.0.1 resolved to 127.0.0.1:3074` and
  `bo1_onlinegame: online (connect command)`.

## 2. Conditions

- Windows 11 x64, MSVC 19.44.35230 x86, Release, 800x600 windowed, no Steam client.
- Host: `+set bo1_zombies 1 +set net_ip 0.0.0.0 +set net_port 3074 +devmap
  zombie_cod5_prototype` on 127.0.0.1 (the menu host behaves the same: the client
  side is what fails).
- Client: `fs_b`/`fs_h`/`fs_cdpath`/`fs_mods "kbcoop task8shots task10lobby"`, the
  same as the owner's command, no `+connect`. Console `/connect 127.0.0.1` after
  the SP front end is up.
- Reproduction build: `BO1 4b51506-dirty 2026-11-27T20:13:30Z Release Win32`.

## 3. Root cause

`CL_Connect_f` stopped the local server only for the literal address `localhost`
(`src/client_mp/cl_main_pc_mp.cpp:376`, unchanged since b80e15e, not from
aa10ac1):

```c
server = Cmd_Argv(1);
if ( !strcmp(server, "localhost") )
    SV_KillLocalServer();
```

The client is already running the SP front end as a local server
(`Server: frontend`, `sv_running 1`). With any other address, that server keeps
running. `Com_ClientPacketEvent` (`src/qcommon/common.cpp:1162`) reads the
client's UDP socket only while `com_sv_running` is false:

```c
if ( !com_sv_running->current.enabled )
{
    while ( NET_GetClientPacket(&adr, &netmsg) )
        Com_DispatchClientPacketEvent(adr, &netmsg);
}
```

With the front-end server running, `Com_ServerPacketEvent` consumes the UDP
packets instead and feeds the host's `challengeResponse` to `SV_PacketEvent`
(`common.cpp:1099-1103`). The host answers every `getchallenge` (packet log:
`[server] send packet 29` eleven times), but the client never sees the reply and
retries until `cl_connectionAttempts` runs out.

`Join Game.bat` works because `+connect` runs during startup, before the
front-end server exists; `com_sv_running` is false and the client reads its own
packets. The server-browser path `CL_Connect` already calls `SV_KillLocalServer()`
unconditionally (`cl_main_pc_mp.cpp:267`); the console path did not.

## 4. Fix

`src/client_mp/cl_main_pc_mp.cpp`, `CL_Connect_f`: call `SV_KillLocalServer()`
for every console connect, not only `localhost`. `SV_KillLocalServer` sets
`g_shouldKillLocalServer`; the existing `SV_Frame(ControllerIndex, 0)` on the
next line consumes it and shuts the local server down before the client
connects. At boot the flag is a no-op because `com_sv_running` is already false.

## 5. Validation

- Headed 800x600, host + bare client, console `/connect 127.0.0.1`, build with
  the fix (`build\run\t38k-*`, logs
  `build\run\t38k-client\main\console_mp.log`, `...\t38k-host\main\console_mp.log`):
  - client: `127.0.0.1 resolved to 127.0.0.1:3074`,
    `recv: 127.0.0.1:3074->'challengeResponse 2718925'`,
    `recv: 127.0.0.1:3074->'connectResponse '`,
    `Setting state to CA_LOADING in CL_InitCGame`, `CL_InitCGame: 7.45 seconds`;
  - host: `Client 0 connecting with 0 challenge ping from 127.0.0.1:3075`,
    `SV_DirectConnect: 2, 0 -> 2711`, `CS_CLIENTLOADING for Unknown Soldier 2`.
- Before the fix (`build\run\t38i-*`): the client sent
  `getchallenge 0 "" "0"` eleven times and stayed at `Awaiting connection...11`;
  the host sent the 29-byte challengeResponse eleven times but the client never
  received it.
- Control `+connect` at boot (`build\run\t38e-*`) already worked: `CA_LOADING`,
  `CL_InitCGame: 7.22 seconds`.
- No new compiler warning for the changed file.

## 6. Files

- `src/client_mp/cl_main_pc_mp.cpp` - one call site, with the reason comment.
- This document.

## 7. Not covered

- The owner's menu-created private-match host was simulated with a listen server
  on the same port; the client-side defect is independent of how the host was
  created.
- `connect localhost` retains its previous behaviour (kill the local server, then
  use the NA_LOOPBACK path).
