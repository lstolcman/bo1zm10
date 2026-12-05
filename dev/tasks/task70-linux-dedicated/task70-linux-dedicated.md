# Task 70 - Linux 32-bit dedicated server built and run under WSL

Status: IN PROGRESS (build and server runtime green; Windows client reaches CL_InitCGame, CA_ACTIVE not yet - see Result)

Branch: `69-70-dedicated-server` (same branch as task 69, separate commits)

Depends on: task 69 (the dedicated target and its source whitelist).

## Goal

Compile the task 69 dedicated source set for **Linux x86 (32-bit)** with gcc under
WSL, run it against the game data **in place** under `/mnt/c` (nothing copied),
and prove that the Windows **headed client** joins it over UDP. Hosting only: no
Linux client, no renderer, no X11, no playing on Linux.

## Reference (read-only)

Branch `task11c-linux-dedicated` (1 commit, 193 commits behind `main`, base
`2ed934e`) is a stopped scaffold. Treat it as **reference only**; do not merge or
rebase it. Mine:

- `git show task11c-linux-dedicated:cmake/linux_dedicated.cmake` - source
  whitelist, exclusions, `-m32` flags, stub list, target shape.
- `git show task11c-linux-dedicated:docs/task11c-linux-handoff.md` - the exact
  state: 99 % of objects compiled, then the ASM stub failed; before stubs the
  link had 1846 undefined references / ~640 unique symbols; the shim inventory;
  the known warnings (`socklen_t*` vs `int*`).
- `git show task11c-linux-dedicated:src/linux/...` - `linux_platform.cpp`,
  `linux_console.cpp`, `linux_main.cpp`, `linux_server_glue.cpp`,
  `include/{windows,winsock2,intrin,bo1_compat}.h`.
- `git show task11c-linux-dedicated:CMakeLists.txt` and `cmake_files.cmake` -
  the `BO1_PLATFORM` / `BO1_LINUX_SKIP_TARGET` plumbing.

Do not copy the branch blindly: `main` has moved 193 commits. Re-derive the
exclusion and undefined-symbol lists against today's tree.

## Decisions (fixed by the plan review)

| Area | Decision |
|---|---|
| Reference model | ET:Legacy/coduomp: separate `add_executable` (console `main()`), closed source list, `DEDICATED`/`BO1_DEDICATED` define, platform code selected by the build system. |
| Bitness | `-m32` (32-bit) so the wire format and struct layout match the 32-bit Windows client. i386 multilib is installed. |
| Flags | `-m32 -msse2 -mfpmath=387 -malign-double -fshort-wchar -fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks -std=gnu++20`, `-O2`, `-g`. |
| Platform layer | Keep `src/win32/*` untouched. Add `src/linux/*` implementing the same `Sys_*`/Win32 surface, selected by CMake. A Win32 shim layer (`src/linux/include/windows.h`, `winsock2.h`, `intrin.h`, force-included `bo1_compat.h`) is the agreed approach. **No `d3d9.h` shim**: a TU that needs a D3D type is excluded from this target. |
| Networking | All game transport is one file, `src/win32/win_net.cpp`, plain BSD UDP. Preferred: compile it against the winsock shim with the smallest documented diff (the old branch needed 14 lines). Only if that fails, add `src/linux/linux_net.cpp`. Never duplicate the netcode. |
| Renderer | Zero `gfx_d3d` TUs. Null/absent-client implementations live in `src/dedicated/` (task 69) and are shared. |
| Console | `Sys_ConsoleInput()` reads stdin with `select()`; pump it from `Com_Frame` (directly or through the existing event queue) so `status`/`map_restart`/`quit` work over a pipe or SSH. Logs to stdout plus `logfile`. |
| Paths | `\` → `/` normalisation at the syscall boundary; real on-disk names from the directory scan; no global case-repair cache (both reference projects leave loose files exact-case; only archive internals are case-folded). Add a fallback only if a real case failure is observed, and record it. |
| Assets | Nothing copied. The server's `fs_b` points at a WSL run directory (`~/bo1-run`) that holds **symlinks** to the real data: `main/`, `zone/`, `binkw32.dll`, `localization.txt` from `/mnt/c/dev/projects/github/pluto_t5_full_game`, and `mods/` from `/mnt/c/dev/projects/github/bo1zm10/mods` (mods are loaded from `fs_b/mods/<name>`, per `src/universal/com_files.cpp:2527-2535`). `+set fs_h ~/.bo1zm10`, `+set fs_mods "kbcoop task8shots"` (the list the `dist/*.hta` launchers use), `+set net_port 29000`, `+set sv_maxclients 4`, map `zombie_theater`. |
| HTTP | libcurl built for Linux with OpenSSL + zlib (`libssl-dev:i386`, `zlib1g-dev:i386` installed). Master heartbeat works; the R2 crash upload stays Windows-only. |
| Steam / crash | `Steam_Init` no-op, custom crash handler/minidump/WER stubbed; README documents `ulimit -c unlimited` and `coredumpctl`. |
| Build location | Source of truth `C:\dev\projects\github\bo1zm10`; rsync mirror to `~/src/bo1zm10` in WSL ext4 (no `--delete`, no submodule init); objects in `~/build/bo1zm10-linux`; artifact installed to `/mnt/c/dev/projects/github/bo1zm10/dist/linux/`. |

## What to build

1. `cmake/linux_files.cmake` - the Linux source set: reuse the task 69 dedicated
   whitelist, replace `src/win32/*` entries with `src/linux/*` (keeping only the
   `win_*.cpp` that compile through the shim, e.g. `win_net.cpp`), add the Linux
   excludes from the reference branch that still apply.
2. `CMakeLists.txt` - platform selection that does not disturb Windows:
   only add the Linux target when `CMAKE_SYSTEM_NAME STREQUAL "Linux"`; the VS
   configure must be unchanged. `BO1_PLATFORM` or a plain `if(UNIX)` is fine, but
   the Windows cache must not gain a platform option that breaks it.
3. `src/linux/include/*` - the Win32 shims (windows, winsock2, intrin, and any
   SDK headers the decompiled sources include), force-included `bo1_compat.h`.
4. `src/linux/linux_platform.cpp` - POSIX implementations of the Win32 APIs the
   server uses (Sleep, GetTickCount, QPC, VirtualAlloc/Free, threads, mutexes,
   events, SRW locks, critical sections, file APIs, `_find*`, `_localtime64`,
   `_aligned_*`, winsock startup, shell/crash stubs). Keep the reference's
   `VirtualFree` length bookkeeping fix.
5. `src/linux/linux_console.cpp` - stdin console and `Sys_SetErrorText`.
6. `src/linux/linux_main.cpp` - `main()`, init order matching `WinMain`, frame
   loop, no window.
7. Link closure: real implementations first; `src/linux/linux_stubs.cpp` (or the
   shared `src/dedicated/` null file) for the rest, one explicit reviewed stub
   per symbol. No blanket `.S` weak stubs. Aim for a documented count, not a
   claim.
8. `tools/wsl-build-dedicated.sh`, `tools/wsl-run-dedicated.sh`.
9. `dist/linux/bo1zombies_dedicated`, `dist/linux/dedicated.cfg`,
   `dist/linux/README.txt` (exact copy-paste run command, stdin commands, stop).
10. `docs/task70-linux-dedicated.md`, README row, `COMPILING.md` Linux section
    written for a **blank Ubuntu 24.04**: `dpkg --add-architecture i386`,
    `gcc-multilib g++-multilib libssl-dev:i386 zlib1g-dev:i386 cmake
    ninja-build rsync`, then build and run.

## Acceptance

- Configure + build in WSL: exit 0, no unresolved symbols. `file
  dist/linux/bo1zombies_dedicated` = ELF 32-bit x86; `ldd` shows no X11/GL.
- Pipe run: server starts, loads `zombie_theater`, prints the `net_port 29000`
  and heartbeat/`sv` state, accepts `status`, exits 0 on `quit`. No
  `Com_ERROR`/assert. Logs under `%TEMP%\opencode\t70\` and `~/build/...`.
- Windows headed client, **no user input** (`+connect` on its command line):
  joins at `127.0.0.1:29000`, then `localhost:29000`, then the WSL `eth0` IP
  (`wsl -e hostname -I`). Retry each address with escalating diagnostics
  (`ss -lunp`, WSL vEthernet/firewall check, client socket-error grep) until one
  works. Assert `CL_InitCGame`/`CA_ACTIVE`, 60 s soak, mod `kbcoop` loaded, no
  `Com_ERROR`/assert on either side. Screenshot optional.
- Client at 3 addresses documented with their results; the working one is the
  headline evidence.
- If every address and diagnostic fails, park the branch with the exact evidence
  and do not claim green. Keep retrying across resumed attempts, as agreed.

## Out of scope

Linux client, playing on Linux, 64-bit, bink video, Steam, Linux crash upload,
release archives/installers, client-code changes.

---

## Result / detailed summary

**IN PROGRESS, not green.** Full write-up: `docs/task70-linux-dedicated.md`.

What works:

- `cmake/linux-i386.cmake`, `cmake/linux_dedicated.cmake`,
  `cmake/linux_files.cmake` and the `src/linux/*` platform layer build
  `bo1zombies_dedicated` as ELF 32-bit i386 with gcc 13.3/Ninja, exit 0.
  `ldd` shows only OpenSSL, zlib, libstdc++, libm, libgcc and libc.
- Pipe run: `+devmap zombie_theater` loads (775 ms), `net_port 29000`,
  `status` prints `map: zombie_theater`, `quit` exits 0, no `Com_ERROR` or
  assert.
- The Windows headed client rebuilt from this branch connects over the WSL
  `eth0` address 172.26.182.37:29000 (tcpdump sees its getchallenge; the
  server logs `Client 0 connecting`, CS_CONNECTED and CS_CLIENTLOADING) and
  completes `CL_InitCGame: 19.02 seconds`.

Blockers fixed on the way: Huffman qsort tie-break (gcc vs MSVC trees),
`pmove_t::proximity_data` vtable, actor `pfnThink` `__thiscall` cast, CRLF
localization, DrvFs stat/`_FILE_OFFSET_BITS=64`, VirtualQuery/Free,
Win32 socket constants/`fd_set`, path conversion.

Remaining: the client stays at `LOADING... clients` / `Waiting for other
players` (CA_PRIMED) while the server stays in CS_CLIENTLOADING; the first
usercmd does not reach `SV_ClientEnterWorld`. `ai_disableSpawn`,
`bo1_expectedplayers 1`, `bo1_lobbystart zombie_theater`, a longer timeout and
`bo1_assert_nonfatal` were tried; the client never reached `CA_ACTIVE`, so the
60 s soak is not proven. Address attempts: 127.0.0.1 and localhost fail
(WSL2 NAT does not forward UDP localhost); 172.26.182.37 works as transport.
The server survives, and the earlier GJK/actor SIGSEGVs are fixed; a
`dobj_skel.cpp(461)` NaN assert remains non-fatal.

Evidence: `%TEMP%\opencode\t70\`, `~/build/t70-pipe.log`,
`~/build/t70-server.log`, `~/build/t70-gjk-gdb.log`; client crash reports
under `Documents\BO1Zombies\crashdumps\`. Windows `BO1Zombies` and
`bo1zombies_dedicated` both rebuild green.

---

