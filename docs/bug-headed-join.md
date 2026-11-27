# Bug - a headed client cannot join a host (999 ping + "Lost connection to host")

Reported 2026-11-27 by the user, testing two batch-launched windows on one PC:

> i run game for 10 plaayers using batch ... game shows ok ... then i use join server
> batch script ... in the running game in tab scoreboard i can see a player with 999
> ping for second, and the it disconnects, and in player which is joining, the plyare
> loads menu istead of connecting.

The join window showed `Press Any Key` / the main menu instead of the game; the host
showed the joining slot at 999 ping for a moment and then `EXE_DISCONNECTED`.

The same client line works when launched headless (`tools\launch.ps1 -Mode Join
-Headless`): the 4/6/8/10-player tests all used `bo1_pureclient 1`, which skips the SP
front end at boot.

## Root cause (three parts, all on the client side)

1. **The boot-time `+connect` is undone by the SP front end.** A headed client runs the
   startup commands, then `Com_LoadFrontEnd_SP()` queues `map frontend` - a local
   *listen server* on the front-end level. Its `SV_SpawnServer` calls `CL_MapLoading`,
   which (because `cls.servername` is now the remote host, not `localhost`) disconnects
   local client 0, closes the menus and sets `CA_CHALLENGING` back towards the local
   server. The remote host, meanwhile, allocated the slot, sent its gamestate and waited
   (`CS_CLIENTLOADING`, no ack, so the scoreboard shows 999 ping) until it dropped the
   client.
2. **The front-end listen server eats the remote server's packets.** Even if the
   connection survives to the menu (e.g. a `connect` typed later), the client and its
   local server share one `ip_socket`, and `Com_ServerPacketEvent` gives every inbound
   UDP packet to `SV_PacketEvent` first. The remote `challengeResponse` is dropped by
   `SV_ConnectionlessPacket` as an unknown command, so the client resends `getchallenge`
   forever and finally shows **"Lost connection to host"**.
3. **`bo1_expectedplayers`/the waiting panel.** With the join fixed, a late joiner is a
   *spectator* (kbcoop `_zombiemode::spawnSpectator`) and never draws the full HUD, so
   the Task 14b "waiting for players to load" panel never latched `CG_BO1IsHudDrawn()`.

## Fix

| file | change |
|---|---|
| `src/qcommon/common.cpp` | `Com_IsBootJoinPending()` (zombies, not dedicated, not `bo1_pureclient`, local client in `CA_CONNECTING`/`CA_CHALLENGING`, target address `NA_IP`) makes `Com_LoadFrontEnd()` skip `Com_LoadFrontEnd_SP()` and log `bo1_joinclient: <addr> is pending; no front-end level at boot`. The headed join then runs as the same pure-client shape as the headless tests: no local server, the client alone reads the socket, no `CL_MapLoading` reset. |
| `src/cgame_mp/cg_draw_mp.cpp` | the Task 14b HUD latch also accepts `ps->otherFlags & POF_FOLLOW` (a following spectator is a running-game frame). |
| `src/client_mp/cl_input_mp.cpp` | `CG_HandleSpecialStateInput` is called from `CL_CreateCmd` for every client and removed from `CL_GamepadMove`. Before, only the gamepad path consumed `KB_SPECTATE`, so the on-screen **"Press SPACE for 3rd person view"** did nothing on a keyboard: SPACE runs `+toggleSpec` (`CL_HandleKeySpectatorInput`, `cl_keys.cpp`) which sets `KB_SPECTATE`, and nothing read it. |

## Validation

Build `build\Release\BO1Zombies.exe` 11,568,128 B (2026-11-27 01:41), Release Win32.
Two windows: host `+devmap zombie_cod5_prototype -Players 1` on UDP 3094, client with the
package's exact join line (`+wait 300 +connect 127.0.0.1:3094`), separate home folders.

- host: `Client 0 connecting with 50 challenge ping from 127.0.0.1:3074`,
  `Going from CS_CONNECTED to CS_CLIENTLOADING for Unknown Soldier 1`.
- client: `bo1_joinclient: 127.0.0.1:3094 is pending; no front-end level at boot`,
  `127.0.0.1:3094 resolved`, `Setting state to CA_LOADING`,
  `Loading fastfile 'zombie_cod5_prototype'`, `CL_InitCGame: 7.45 seconds`,
  `bo1_waitnames: shown ... hud=0`, `bo1_waitnames: hidden t=17405 hud=1`.
- SPACE: `dvar set cg_spectateThirdPerson 1` / `0` on each press (third-person view of
  the followed player visible in the client window).
- Before/after: the same line on the package build showed only
  `bo1_openmainmenu: builtin 'main' ... connected 2` and the main menu; the host logged
  `CS_CLIENTLOADING` then `EXE_DISCONNECTED`.

## Limitations / open issues

- **Zombie animation is frozen on the remote client** (2026-11-27, separate issue).
  The client receives the actor *positions* (instrumented: `#339` moved
  `(1327.5,-771.0,36.0)` -> `(1094.7,-657.7,10.0)` between 2 s probes, `cg`/`sv` times
  advancing), and the host renders the same zombies animated, but the client's models
  do not animate. Likely candidate: `CG_UpdateEntInfo` (`cg_view_mp.cpp:5073`) only
  advances the `DObj` animation for entities listed in `nextSnap->numEntities` (the
  snapshot delta), so entities that do not change in a given delta are not animated;
  verify `numEntities` and whether the retail per-frame entity loop also runs for a
  remote client.
- **Round restart stalls with a late joiner**: the host log shows `task8_round arm
  t=414700` and `kbcoop_points init t=414700` but no following `start_of_round`, the
  server stays in the round-end (`pm=6`) state. Seen once with a headed host + one
  headed client; not reproduced on the dedicated/headless path. Separate task.
- The launcher still passes `+wait 300 +connect`; `wait` on the command line only sets
  `cmd_wait`, which `Com_AddStartupCommands`' per-line `Cbuf_ExecuteBuffer` ignores, so
  it was never a delay. It is harmless.
- The Task 21 package `2026-11-26-16-43-48-0b329ed` was updated in place with this exe
  for immediate testing; a proper repackage (Task 21 flow) is still needed.
