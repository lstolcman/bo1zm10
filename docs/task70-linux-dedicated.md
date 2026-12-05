# Task 70 — Linux 32-bit dedicated server (WSL)

**Status: IN PROGRESS.** The Linux target configures, builds and links; the
server loads `zombie_theater`, accepts pipe commands and exits 0. A Windows
headed client reaches the server over the WSL `eth0` address, receives the
gamestate and completes `CL_InitCGame` (19 s), but the server keeps it in
`CS_CLIENTLOADING` and the client never reaches `CA_ACTIVE`. The remaining
blocker and every attempt are below; this is not a claim of green.

Branch `69-70-dedicated-server`, based on task 69 (`cb5a812`). Nothing is
pushed.

## What was built

| piece | file | notes |
|---|---|---|
| source list | `cmake/linux_files.cmake` | Task 69's whitelist, `src/win32/*` replaced by `src/linux/*`; `win_main`, `win_syscon`, `win_wndproc`, `win_configure`, `win_mini_dumper`, `win_crashdump` excluded. `win_common`, `win_shared`, `win_localize`, `win_net`, `win_tasks`, `win_workercmds`, `win_splash` stay. |
| build | `CMakeLists.txt`, `cmake_files.cmake` | `BO1_LINUX_SKIP_TARGET` stops the Windows client target from being created on Linux; the Windows configure path is unchanged. |
| toolchain | `cmake/linux-i386.cmake` | `CMAKE_SYSTEM_NAME Linux`, `-m32` in `*_FLAGS_INIT` before `project()`, so CMake/curl probes also run 32-bit. |
| target | `cmake/linux_dedicated.cmake` | `bo1zombies_dedicated`, Ninja single config, `_FILE_OFFSET_BITS=64`, static `libcurl` with OpenSSL+zlib, `-msse2 -mfpmath=387 -malign-double -fshort-wchar -fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks -std=gnu++20 -O2 -g`, `-ffunction-sections -fdata-sections -Wl,--gc-sections`. |
| Win32 shim | `src/linux/include/{windows,winsock2,intrin,bo1_compat,bo1_d3d_types}.h` | POSIX types; `bo1_compat.h` force-included for C/C++ only. Case aliases (`Windows.h`, `Psapi.h`, ...) are generated in the build dir, not in the case-insensitive source tree. |
| platform | `src/linux/linux_platform.cpp` | Sleep/tick/QPC, VirtualAlloc/Free/Query with reservation+commit bookkeeping and the `VirtualFree(ptr, 0, MEM_RELEASE)` length table, threads/events/CS/SRW/condvars, file APIs (mmap-backed handles), `_find*` via `glob`, `_localtime64`, winsock startup, `WSAGetLastError` POSIX→Winsock mapping, `fopen` path wrapper. |
| console | `src/linux/linux_console.cpp` | non-blocking stdin line reader with `select()`, EOF latch, `Sys_SetErrorText`. |
| entry point | `src/linux/linux_main.cpp` | `main()`, `Com_Init` order matching WinMain, event queue, `Sys_LoadingKeepAlive`, `Sys_*` stubs, no window. |
| Linux stubs | `src/linux/linux_stubs.cpp` | crash-bundle no-ops (Linux uses `ulimit -c`/`coredumpctl`), `Sys_UpdateHotkeyBlock`, `broad_phase_terrain_query_callback::query`. |
| scripts | `tools/wsl-build-dedicated.sh`, `tools/wsl-run-dedicated.sh` | rsync to `~/src/bo1zm10`, build in `~/build/bo1zm10-linux`, symlink run dir `~/bo1-run`, FIFO mode. |
| dist | `dist/linux/dedicated.cfg`, `dist/linux/README.txt`, `dist/linux/bo1zombies_dedicated` | binary installed, not committed. |

## Cross-compiler fixes found by the port

These are shared source changes; the Windows client was rebuilt and still
builds and links. Every one was found by an actual crash or parse failure.

1. **Huffman qsort tie-break** (`src/qcommon/huffman.cpp`). `qsort` is not
   stable; MSVC and glibc built different Huffman trees for the equal-weight
   nodes, so the client decoded the server's `MSG_WriteBigString` config
   strings differently (`CL_ParseGamestate: bad command byte 46`). The
   comparator now breaks ties by weight, symbol and node creation index, so
   both compilers produce the same tree. **The Windows client must be rebuilt
   from the same tree**; an older client binary desyncs.
2. **`pmove_t::proximity_data` vtable** (`src/bgame/bg_pmove.cpp`). The
   embedded `colgeom_visitor_inlined_t<200>` is in a POD struct; the global
   `g_pmove` never ran its constructor, so the GJK ground trace called a null
   vtable (`gjk_query`, `self=2`). `Pmove` now placement-news it when the
   vtable is null.
3. **Actor think calling convention** (`src/game_mp/actor_mp.cpp`). The
   decompiler's `(int (__thiscall *)(actor_s *))pfnThink` cast is
   MSVC-compatible (this in ECX) but GCC's `__thiscall` is cdecl and
   `__fastcall` uses EAX, so `Actor_Zombie_Exposed_Think` got `self=2` and
   wrote through it. The call now uses the declared `pfnThink(self)` type.
4. **File/OS boundary**: `fopen` wrapper for `\`→`/` (also re-applied after
   `<cstdio>` undefines the macro), `_FILE_OFFSET_BITS=64` for DrvFs inodes,
   `VirtualQuery` returns the reservation `AllocationBase`, `VirtualFree`
   decommit/release, `CloseHandle` distinguishes fd+1 handles, `SleepEx` is a
   yield (synchronous `ReadFileEx`), `WSAGetLastError` maps EAGAIN to 10035,
   `ioctlsocket` maps the Win32 FIONBIO value, `setsockopt` uses `SOL_SOCKET`,
   `NET_Select` uses POSIX `fd_set` and `nfds`.
5. **Text/path platform shims**: CRLF stripping in `win_localize.cpp`
   (`english\r` broke `zone\english`), `Sys_DefaultInstallPath` = cwd on Linux,
   backslashes translated at every syscall, no case-repair cache.
6. **Headers/TUs the server parses**: `snd.h` no XAudio2 on Linux, `com_files`
   sound calls guarded, `r_material.h`/`r_init.h`/`xanim.h`/`r_water.h`/...
   use the type-only `bo1_d3d_types.h` (no `d3d9.h`, no renderer TU),
   `const struct` definitions changed to `struct`, `0xFFFFFFFF` enumerators
   changed to `-1` (same int value), `static_assert` disabled for the port,
   `basename`/`index` renamed, `lzo_init()` zero-arg, `offsetof` for
   `sentientInfo.inl[n]`, `setjmp` mapping restored after `<csetjmp>`.
   `db_registry.cpp` skips the Direct3D ATI vertex-texture probe.

## Build evidence

`~/build/bo1zm10-linux/bo1zombies_dedicated`, Ninja `-j11`, final link exit 0.
`dist/linux/bo1zombies_dedicated`:

```
ELF 32-bit LSB pie executable, Intel 80386, version 1 (GNU/Linux),
dynamically linked, interpreter /lib/ld-linux.so.2, for GNU/Linux 3.2.0,
with debug_info, not stripped
```

`ldd` resolves only `libssl.so.3`, `libcrypto.so.3`, `libz.so.1`,
`libstdc++.so.6`, `libm`, `libgcc_s`, `libc` and `ld-linux.so.2`. No X11, GL,
D3D, SDL or audio library.

Windows regression: `cmake --build build-dist --config Release --target
BO1Zombies bo1zombies_dedicated` both exit 0 after the shared changes
(`BO1Zombies.exe` 11,783,168 B, `bo1zombies_dedicated.exe` 5,142,016 B).

## Pipe run (acceptance 2)

`t70-pipe.sh` writes `status` after the map load and `quit` 10 s later; exit 0,
no `Com_ERROR`, no `BO1_HEADLESS ASSERT`.

```
Opening IP socket: localhost:29000
Loaded fastfile 'zombie_theater' in 775ms (8ms waiting)
Server: zombie_theater
map: zombie_theater          <- status
quitting...
```

Logs: `%TEMP%\opencode\t70\t70-pipe.sh` (driver), `~/build/t70-pipe.log`,
`~/.bo1zm10/main/console_mp.log`.

## Windows client join (acceptance 3, partial)

The client is `build-dist\Release\BO1Zombies.exe`, rebuilt from this branch
(banner `cb5a812-dirty`), started unattended with `+connect <addr>:29000`,
`+set net_ip 0.0.0.0`, `r_fullscreen 0`, `fs_b` = build-dist Release,
`fs_cdpath` = retail, `fs_mods "kbcoop task8shots"`, `logfile 2`, redirected
stdout. The retail data is never copied.

| attempt | address | result |
|---|---|---|
| 1 | `127.0.0.1:29000` | failed: the server was bound to localhost at that point; after `net_ip 0.0.0.0` the WSL2 NAT still does not forward UDP localhost into the VM. No server packet. |
| 2 | `localhost:29000` | same as 1. |
| 3 | `172.26.182.37:29000` (WSL `eth0`, `wsl -e hostname -I`) | **transport works**: `tcpdump -i any udp port 29000` shows the client's 25-byte getchallenge packets from 172.26.176.1:3074; the server logs `Client 0 connecting`, `SV_DirectConnect`, `Going from CS_FREE to CS_CONNECTED`, `CS_CONNECTED to CS_CLIENTLOADING`, sends the gamestate (20950 B config strings, 571 B baselines, 713 B gentity numbers, 11334 B entity deltas, 2 B DynEnt). |

Client log key lines:

```
127.0.0.1:29000 resolved to ...
172.26.182.37:29000 resolved to 172.26.182.37:29000
bo1_onlinegame: online (connect command)
CL_InitCGame: 19.02 seconds
LOADING... clients
ls_status "Waiting for other players"
```

Server log key lines:

```
Client 0 connecting with 50 challenge ping from 172.26.176.1:3074
Going from CS_FREE to CS_CONNECTED for  (num 0 guid 0)
Going from CS_CONNECTED to CS_CLIENTLOADING for Unknown Soldier 0
Gamestate has 20950 bytes of config strings (865 total config strings)
...
bo1_waitnames: 1 names (1 loading): 'Unknown Soldier 0'
bo1_getexpected party=1 min=1 connected=0
```

Blocker: the client reaches `CA_PRIMED`/`CL_InitCGame` and the server stays in
`CS_CLIENTLOADING`; the first usercmd does not trigger
`SV_ClientEnterWorld`, so the server never sends the first snapshot and the
client stays on `LOADING... clients` / `Waiting for other players`. The client
has `cl_timeout 3600` and `cl_connectTimeout 600` in the test, so this is not a
client timeout. Tried without success: waiting until the server heartbeat and
game init finished before connecting; `set ai_disableSpawn 1`; `set
bo1_expectedplayers 1`; `bo1_lobbystart zombie_theater`; a 100 s window;
`bo1_assert_nonfatal` as a bare server argument. The server survives these
runs (the `dobj_skel` NaN assert is non-fatal), and the AI/player GJK crashes
are fixed.

## Other evidence

- `DynEnt_ReadGameState` crash (stale client): `2026-12-05 19:45:21` client
  crash report `DynEnt_ReadGameState+0x24D`, `EXCEPTION_ACCESS_VIOLATION`
  write at `0x35370`; after the Huffman fix the same client binary
  desynced with `CL_ParseGamestate: bad command byte 46`. Rebuilding the
  client from this tree removed the desync.
- `gjk_query` crash (`Self=2`) at `phys_gjk_collision_detection.cpp:1197`;
  fixed by the `Pmove` constructor.
- `Actor_Zombie_Exposed_Think` crash (`self=2`) at
  `actor_zombie_exposed.cpp:1374`; fixed by the `pfnThink` typed call.
- `dobj_skel.cpp(461)` NaN assert: non-fatal with `bo1_assert_nonfatal`, not
  fixed.
- Master heartbeat is attempted (`bo1_master: heartbeat ...`), but
  `https://master.bo1zm.one.pl/heartbeat` fails with OpenSSL
  `unable to get local issuer certificate`; the LAN join does not depend on
  it. The system `curl` gets HTTP 405 from the same URL, so the CA store is
  fine in the kernel but the static libcurl build does not use it here.

## Files/evidence

- Committed: `cmake/linux-i386.cmake`, `cmake/linux_dedicated.cmake`,
  `cmake/linux_files.cmake`, `src/linux/*`, `tools/wsl-*-dedicated.sh`,
  `dist/linux/dedicated.cfg`, `dist/linux/README.txt`, the shared fixes above,
  `COMPILING.md`, this file and the task registry row.
- Not committed: `dist/linux/bo1zombies_dedicated` (42 MB ELF with -g).
- Logs: `%TEMP%\opencode\t70\t70-pipe.sh`, `~/build/t70-pipe.log`,
  `~/build/t70-server.log`, `~/build/t70-gjk-gdb.log`,
  `%TEMP%\opencode\t70\home\main\console_mp.log`,
  `%TEMP%\opencode\t70\client-t70-*-stdout.log`, `%TEMP%\opencode\t70\*.ps1`.
- Crash reports: `Documents\BO1Zombies\crashdumps\20261205-194521-…-client`
  (and the later 20:00/20:1x client reports); the later server runs are
  crash-free after the fixes.

## Next steps

1. Instrument `SV_ClientThink`/`SV_PacketEvent` to see whether the client's
   first usercmd reaches `CS_CLIENTLOADING` and which condition blocks
   `SV_ClientEnterWorld`. The client log shows `LOADING... clients`; the
   server's `bo1_waitnames`/`bo1_getexpected` are the visible gate.
2. If the mod's expected-player/name gate is the cause, start the server with
   `bo1_expectedplayers 1` set **after** the game dvars exist (FIFO), or add
   the client name to the wait list; do not pass `ai_disableSpawn` on the
   command line (it asserts before the game dvars are registered).
3. Then run the 60 s soak and record `CA_ACTIVE`/`CL_InitCGame` on both sides.
4. Fix the `dobj_skel` NaN and any remaining actor physics layout issue.
5. Make the master heartbeat trust the system CA bundle (static libcurl).

## Limitations

- The client does not reach `CA_ACTIVE`; the join is proven to
  `CS_CLIENTLOADING`/`CL_InitCGame` only.
- The Windows client must be rebuilt from the same tree because of the
  Huffman tie-break change; an old `build-dist` exe desyncs.
- No Linux client, renderer, X11, audio, 64-bit build or gameplay soak.
- The server's `ai_disableSpawn` is a game dvar and cannot be set on the
  command line (`+set` asserts before registration); use the console after
  the map exists.
- Master heartbeat TLS fails in this static libcurl build; LAN hosting works.
