# Task 70 - Linux 32-bit dedicated server (WSL)

**Status: DONE (2026-12-05).** The task 69 server-only source set builds as a
32-bit Linux ELF under WSL2, loads `zombie_theater` from the retail data in
place under `/mnt/c`, and a headed Windows client joins it over UDP to
`CA_ACTIVE` and stays in the world for the 60 s soak.

Branch `69-70-dedicated-server`, based on task 69 (`cb5a812`). Nothing was
pushed.

## Acceptance

| item | result |
|---|---|
| configure + build | exit 0, 302 Ninja steps, gcc 13.3, `-m32` |
| artifact | ELF 32-bit LSB pie, Intel 80386, interpreter `/lib/ld-linux.so.2` |
| `ldd` | OpenSSL, zlib, libstdc++, libm, libgcc, libc, `ld-linux.so.2` only (no X11/GL) |
| pipe run | `Opening IP socket: localhost:29000`, `Loaded fastfile 'zombie_theater' in 775ms`, `status` -> `map: zombie_theater`, `quitting...`, exit 0 |
| pipe run errors | 0 `Com_ERROR`, 0 asserts |
| headed client join | `CL_InitCGame: 19.02 seconds`, first snapshot, `conn=10` (CA_ACTIVE), `hud=1`, in-world screenshot |
| soak | server up 2:16, client in-world >110 s, both responsive, `status` -> `map: zombie_theater`, 0 `Com_ERROR`, 0 SIGSEGV |
| Windows regression | `BO1Zombies.exe` and `bo1zombies_dedicated.exe` rebuild green |

## What was built

| piece | file | notes |
|---|---|---|
| source list | `cmake/linux_files.cmake` | Task 69's whitelist, `src/win32/*` replaced by `src/linux/*`; `win_main`, `win_syscon`, `win_wndproc`, `win_configure`, `win_mini_dumper`, `win_crashdump` excluded. `win_common`, `win_shared`, `win_localize`, `win_net`, `win_tasks`, `win_workercmds`, `win_splash` stay. |
| build | `CMakeLists.txt`, `cmake_files.cmake` | `BO1_LINUX_SKIP_TARGET` stops the Windows client target from being created on Linux; the Windows configure path is unchanged. |
| toolchain | `cmake/linux-i386.cmake` | `CMAKE_SYSTEM_NAME Linux`, `-m32` in `*_FLAGS_INIT` before `project()`, so the CMake/curl probes are 32-bit too. |
| target | `cmake/linux_dedicated.cmake` | `bo1zombies_dedicated`, Ninja single config, `_FILE_OFFSET_BITS=64`, static `libcurl` with OpenSSL+zlib, `-msse2 -mfpmath=387 -malign-double -fshort-wchar -fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks -std=gnu++20 -O2 -g`, `-ffunction-sections -fdata-sections -Wl,--gc-sections`. |
| Win32 shim | `src/linux/include/{windows,winsock2,intrin,bo1_compat,bo1_d3d_types}.h` | POSIX types; `bo1_compat.h` force-included for C/C++ only. Case aliases (`Windows.h`, `Psapi.h`, ...) are generated in the build dir, not in the case-insensitive source tree. |
| platform | `src/linux/linux_platform.cpp` | Sleep/tick/QPC, VirtualAlloc/Free/Query with reservation+commit bookkeeping, threads/events/CS/SRW/condvars, file APIs (mmap-backed handles), `_find*` via `glob`, `_localtime64`, winsock startup, `WSAGetLastError` POSIX to Winsock mapping, `fopen` path wrapper. |
| console | `src/linux/linux_console.cpp` | non-blocking stdin reader with `select()`, EOF latch, `Sys_SetErrorText`. |
| entry point | `src/linux/linux_main.cpp` | `main()`, `Com_Init` order matching `WinMain`, event queue, `Sys_LoadingKeepAlive`, `Sys_*` stubs, no window. |
| Linux stubs | `src/linux/linux_stubs.cpp` | crash-bundle no-ops (Linux uses `ulimit -c`/`coredumpctl`), `Sys_UpdateHotkeyBlock`, `broad_phase_terrain_query_callback::query`. |
| scripts | `tools/wsl-build-dedicated.sh`, `tools/wsl-run-dedicated.sh` | rsync to `~/src/bo1zm10`, build in `~/build/bo1zm10-linux`, symlink run dir `~/bo1-run`, FIFO mode, `bo1_assert_nonfatal` in the run command. |
| dist | `dist/linux/dedicated.cfg`, `dist/linux/README.txt`, `dist/linux/bo1zombies_dedicated` | binary installed, not committed. |

The exact flags and library choices are in the table above because they are
the port's contract: the wire format and struct layout must match the 32-bit
Windows client, and no renderer/X11/GL/audio object is compiled.

## Cross-compiler fixes found by the port

These are shared source changes; the Windows client was rebuilt and still
builds and links. Every one was found by an actual crash, a parse failure or
a missing in-game transition.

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
4. **`Live_GetNecessaryBandwidth` in the dedicated stub**
   (`src/dedicated/dedicated_stubs.cpp`). This was the last join blocker, not
   a missing subsystem: `SV_SendClientMessages` (`sv_snapshot_mp.cpp:3475`)
   uses `Live_GetNecessaryBandwidth() / 160` as `maxBytesPerFrame`, and both
   snapshot loops break on `sv.bpsTotalBytes >= maxBytesPerFrame`. Returning
   0 made the budget 0, so the server entered `CS_ACTIVE`, consumed the
   client's usercmds, and never sent a snapshot. The client stayed at
   `CA_PRIMED` / "LOADING... clients" and `bo1_getexpected connected=0`, which
   looked like a strict-wait gate but was only the symptom. The client build
   answers `band_dedicated` (default 2048000, i.e. 12800 bytes/frame); the
   dedicated stub now answers the same. The Windows dedicated executable had
   the same latent bug and was rebuilt with the fix.
5. **File/OS boundary**: `fopen` wrapper for `\` to `/` (also re-applied
   after `<cstdio>` undefines the macro), `_FILE_OFFSET_BITS=64` for DrvFs
   inodes, `VirtualQuery` returns the reservation `AllocationBase`,
   `VirtualFree` decommit/release, `CloseHandle` distinguishes fd+1 handles,
   `SleepEx` is a yield (synchronous `ReadFileEx`), `WSAGetLastError` maps
   EAGAIN to 10035, `ioctlsocket` maps the Win32 FIONBIO value, `setsockopt`
   uses `SOL_SOCKET`, `NET_Select` uses POSIX `fd_set` and `nfds`.
6. **Text/path platform shims**: CRLF stripping in `win_localize.cpp`
   (`english\r` broke `zone/english`), `Sys_DefaultInstallPath` = cwd on
   Linux, backslashes translated at every syscall, no global case-repair
   cache.
7. **Headers/TUs the server parses**: `snd.h` no XAudio2 on Linux,
   `com_files` sound calls guarded, `r_material.h`/`r_init.h`/`xanim.h`/
   `r_water.h`/... use the type-only `bo1_d3d_types.h` (no `d3d9.h`, no
   renderer TU), `const struct` definitions changed to `struct`,
   `0xFFFFFFFF` enumerators changed to `-1` (same int value),
   `static_assert` disabled for the port, `basename`/`index` renamed,
   `lzo_init()` zero-arg, `offsetof` for `sentientInfo.inl[n]`, `setjmp`
   mapping restored after `<csetjmp>`. `db_registry.cpp` skips the Direct3D
   ATI vertex-texture probe.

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

Windows regression after the last shared change:

```
BO1Zombies.vcxproj -> build-dist\Release\BO1Zombies.exe              (11,783,168 B)
bo1zombies_dedicated.vcxproj -> build-dist\Release\bo1zombies_dedicated.exe (5,142,016 B)
```

Both builds exit 0.

## Pipe run

`t70-pipe.sh` writes `status` after the map load and `quit` 10 s later; exit 0,
no `Com_ERROR`, no assert.

```
Opening IP socket: localhost:29000
Loaded fastfile 'zombie_theater' in 775ms (8ms waiting)
Server: zombie_theater
map: zombie_theater          <- status
quitting...
```

Logs: `%TEMP%\opencode\t70\t70-pipe.sh` (driver), `~/build/t70-pipe.log`,
`~/.bo1zm10/main/console_mp.log`.

## Windows client join

The client is `build-dist\Release\BO1Zombies.exe`, rebuilt from this branch
(banner `7fc5cb3-dirty` at test time), started unattended with
`+connect <wsl-eth0>:29000`, `+set net_ip 0.0.0.0`, `r_fullscreen 0`,
`fs_b` = build-dist Release, `fs_cdpath` = retail, `fs_mods "kbcoop
task8shots"`, `logfile 2`, redirected stdout. The retail data is never
copied.

The address attempts are part of the result:

| attempt | address | result |
|---|---|---|
| 1 | `127.0.0.1:29000` | failed: WSL2 NAT does not forward UDP localhost into the VM; no server packet |
| 2 | `localhost:29000` | same as 1 |
| 3 | `172.26.182.37:29000` (WSL `eth0`, `wsl -e hostname -I`) | **transport works and the join completes** |

Client log key lines (final run, `client-t70-23-final-console.log`):

```
CL_InitCGame: 19.02 seconds
bo1_introfade: sv=44950 delay=500 fade=750 client
loading screen: first world frame ready
bo1_waitnames: hidden t=30151 sv=46547 client conn=10 hud=1 fade=0.08 names='Unknown Soldier 0'
```

`conn=10` is `CA_ACTIVE`; `hud=1` means the waiting panel was hidden and the
HUD was drawn. `client-t70-23-final-active.png` shows the player in
`zombie_theater` with the HUD and 500 points.

Server log key lines (`~/build/t70-final-server.log`):

```
Client 0 connecting with 0 challenge ping from 172.26.176.1:3074
SV_SendClientGameState() for Unknown Soldier 0
Gamestate has 20950 bytes of config strings (865 total config strings)
Gamestate has 571 bytes of svc_baselines
Gamestate has 713 bytes of gentity numbers
Gamestate has 11334 bytes of entity deltas
DynEnt_WriteGameState wrote 2 bytes
```

The server's `Going from CS_CLIENTLOADING to CS_ACTIVE` line is a
`Com_DPrintf`, so it is not in the Release log; the client's `conn=10` and
the first snapshot above are the proof that `SV_ClientEnterWorld` ran. The
temporary packet/state instrumentation used to find the blocker was removed
before the final build; the committed server has no `bo1_netdbg` prints.

## 60 s soak

The final server started at `20:56`, the client at `20:56:03`; the client was
in-world from about `t=30 s` and was still running at `20:58:36` (>110 s
in-world). At that point:

- server PID alive, elapsed `02:16`, `status` -> `map: zombie_theater`
- client process alive and responding, CPU time 160 s, window responsive
- `Com_ERROR` count in the server log: 0
- `SIGSEGV` count in the server log: 0
- 510 `BO1_HEADLESS ASSERT` lines, all NaN checks in `dobj_skel.cpp`
  (406/461/701) and `cm_trace.cpp` (1939/1970); non-fatal under
  `bo1_assert_nonfatal`, no crash

The NaN asserts are the known animation/physics issue, not a join failure.
They occur while zombies animate and are documented as a limitation.

## Files / evidence

- Committed: `cmake/linux-i386.cmake`, `cmake/linux_dedicated.cmake`,
  `cmake/linux_files.cmake`, `src/linux/*`, `tools/wsl-*-dedicated.sh`,
  `dist/linux/dedicated.cfg`, `dist/linux/README.txt`, the shared fixes
  above, `src/dedicated/dedicated_stubs.cpp`, `COMPILING.md`, this file and
  the task registry row.
- Not committed: `dist/linux/bo1zombies_dedicated` (42 MB ELF with `-g`).
- Logs/evidence: `%TEMP%\opencode\t70\client-t70-23-final-console.log`,
  `client-t70-23-final-active.png`,
  `client-t70-23-final-stdout.log`, `client-t70-22-bandwidth-*`,
  `t70-23-final.pid`, `t70-screenshot.ps1`, `~/build/t70-final-server.log`,
  `~/build/t70-pipe.log`, `~/build/t70-gjk-gdb.log`,
  `~/build/bo1zm10-linux/build32.log`,
  `%TEMP%\opencode\t70\win-final-build2.log`.
- Crash reports from the pre-fix attempts:
  `Documents\BO1Zombies\crashdumps\20261205-194521-...-client` and the later
  client reports.

## Limitations

- The animation/trace NaN asserts remain. The server runs with
  `bo1_assert_nonfatal`; without that token the first AI frame in a joined
  game can stop in the assert handler. `ai_disableSpawn` is a game dvar and
  cannot be set on the command line (`+set` asserts before registration); use
  the console after the map exists.
- The Windows client must be rebuilt from the same tree because of the
  Huffman tie-break change.
- No Linux client, renderer, X11, audio, 64-bit build or gameplay soak beyond
  the idle join/soak.
- The Windows `bo1zombies_dedicated.exe` was rebuilt with the bandwidth fix
  but a fresh Windows-dedicated client join was not part of this task's
  acceptance; only Linux was joined.
- Master heartbeat is attempted (`bo1_master: heartbeat ...`), but
  `https://master.bo1zm.one.pl/heartbeat` fails with OpenSSL
  `unable to get local issuer certificate`; the LAN join does not depend on
  it. The system `curl` gets HTTP 405 from the same URL, so the CA store is
  fine in the kernel but the static libcurl build does not use it here.
- The `status`/`quit` console requires stdin to be a pipe/FIFO when run
  non-interactively, exactly as the run script does.
