# Task 87 - remove the Linux ELF and separate dedicated executable; keep one BO1Zombies.exe

Branch `task87-single-exe-target` from `main` (`c3071f7`). Start commit
`fdbceaa` (`task87: add task spec and queue entry`).

## What happened

The repository built three game executables: the 32-bit Windows
`BO1Zombies.exe` client, a second Windows server-only
`bo1zombies_dedicated.exe` target (Task 69), and a native 32-bit Linux ELF
`bo1zombies_dedicated` target (Task 70/71). The two extra builds were not
supported and did not work; the established Linux dedicated deployment already
runs the full Windows `BO1Zombies.exe` under Wine with `+set dedicated 1`.

Task 87 removed both extra targets and kept one Windows target,
`BO1Zombies.exe`, for the Windows client, the Windows dedicated server
(`+set dedicated 1`) and the Wine dedicated server. There is no replacement
launcher or new Linux build.

## Conditions

- Windows 10 build 19044 x64, VS 2022 Build Tools, MSVC 19.44.35230.0
  (`VsDevCmd.bat -arch=x86`), CMake 4.5.1, DirectX SDK June 2010 at
  `C:/dev/software/Microsoft DirectX SDK (June 2010)`, `UseEnv=true`.
- Game data at `C:\dev\projects\github\pluto_t5_full_game` (read only).
- WSL Ubuntu 24.04 available for the non-Windows configure check; no Wine on
  the Windows host or in WSL.

## Changes

### Build system

- `CMakeLists.txt`: removed the Task 70 `BO1_LINUX_SKIP_TARGET` setup and the
  Linux early include/return branch; restored the unconditional
  `Debug;Release;Profile` configuration list and the Win32 generator platform
  before `project()`; removed the complete Task 69
  `BO1_BUILD_DEDICATED` / `bo1zombies_dedicated` section (compile definitions,
  includes, link set, PDB options, build-info dependency).
- Added an early non-Windows host check with a clear `FATAL_ERROR` naming the
  Windows-only `BO1Zombies.exe` and pointing Linux servers to
  `docs/server/wine/README.md`.
- Kept the existing `BO1Zombies` target, its flags and libraries, the
  `BO1Zombies_profile` output mapping, `copy_mods`, `copy_base_data` and
  `bo1_build_info`.
- `cmake_files.cmake`: removed the `BO1_LINUX_SKIP_TARGET` wrapper so
  `add_executable(${BIN_NAME} ...)` is unconditional.
- Deleted `cmake/dedicated_files.cmake`, `cmake/linux-i386.cmake`,
  `cmake/linux_dedicated.cmake`, `cmake/linux_files.cmake`.
- `.gitignore`: removed the explicit `/dist/linux/bo1zombies_dedicated` entry
  and its Task 70 comment; generic build-output rules stay.

### Target-only source trees

Deleted `src/dedicated/` (`dedicated_main.cpp`, `dedicated_null.cpp`,
`dedicated_stubs.cpp`) and `src/linux/` (`linux_main.cpp`,
`linux_platform.cpp`, `linux_console.cpp`, `linux_stubs.cpp`,
`src/linux/include/*`). None of these files was in the `BO1Zombies` source
list.

### Shared source cleanup

Removed only preprocessor branches that today's `BO1Zombies` target does not
compile (`#ifdef BO1_DEDICATED`, `#ifndef BO1_DEDICATED`, `#ifdef BO1_LINUX`,
`#ifndef BO1_LINUX`), keeping the exact branch compiled by the full Windows
target:

- `BO1_DEDICATED` branches removed from `src/qcommon/common.cpp`,
  `src/win32/win_main.cpp`, `src/win32/win_syscon.cpp`,
  `src/win32/win_configure.cpp`, `src/universal/q_shared.h`,
  `src/clientscript/cscr_parser.cpp`, `src/clientscript/cscr_yacc.cpp`,
  `src/database/db_registry.cpp`, `src/server_mp/sv_main_mp.cpp`.
  `IsDedicatedServer()` is only the runtime `dedicated` dvar check;
  `DEFAULT_CFG` uses the full-exe definitions; `win_configure.cpp` keeps its
  runtime dedicated guard before the D3D probe; `common.cpp` keeps all runtime
  dedicated branches and registration.
- `BO1_LINUX` branches removed from the listed `clientscript`, `database`,
  `game`, `game_sp`, `gfx_d3d`, `qcommon`, `server_mp`, `sound`, `universal`,
  `win32` and `xanim` files. `bo1_http.cpp` keeps the Windows Schannel path
  only; the gfx headers keep `<d3d9.h>`; Win32 file/thread/network/timing code
  keeps the Windows implementation.
- Cleaned stale Task 69/70 comments in `win_main.cpp`, `win_syscon.cpp` and
  `sv_main_pc_mp.cpp`. The runtime emergency-log marker string `BO1_DEDICATED`
  in `win_main.cpp` (`Sys_HeadlessEmergencyLog("BO1_DEDICATED %s\n", what)`) is
  kept because it labels runtime dedicated emergency logs, not the removed
  build target.
- Preserved runtime dedicated behavior and later shared fixes untouched:
  headless-Wine commits `b9bef96` and `ea0de8f` (stdout mirroring, runtime
  dedicated stdin/pipe/FIFO reader, loading keepalive), Tasks 17/75/78/79/83
  runtime work, console geometry, port-binding behavior, Huffman tie-break,
  parser/VM fixes, `com_bsp` accessors and game logic.

### Tooling and active docs

- `COMPILING.md`: removed the Task 69 dedicated-exe section and the Task 70/71
  Linux ELF/Docker sections; kept one Windows build procedure for
  `BO1Zombies.exe`; documented that Windows and Wine dedicated servers use the
  same exe with `+set dedicated 1`; points Linux deployment to
  `docs/server/wine/README.md`; updated troubleshooting.
- `docs/server/wine/README.md`: now the canonical Linux dedicated server
  guide; removed references to the deleted Linux ELF and dedicated `.exe`;
  updated stdin/console input text to describe the full exe's runtime
  dedicated path; mentioned the logrotate template.
- `docs/server/linux/README.md`: replaced with a short pointer to
  `docs/server/wine/README.md`.
- `examples/README.md`: removed the native-ELF instructions; moved
  `logrotate-bo1zm` to `examples/wine/server/logrotate-bo1zm` with Wine paths
  and removed the obsolete `examples/linux/server/` files.
- `docs/anim-stall-debugging.md`: folded the separate Linux dedicated server
  wording into Wine dedicated on Linux.
- Deleted `tools/wsl-build-dedicated.sh`, `tools/wsl-run-dedicated.sh`,
  `tools/wsl-soak-server.sh`, `tools/debian13-docker-test.sh`.
- `tools/soak10-headed.ps1`: default server is now
  `build-dist\Release\BO1Zombies.exe` with `+set dedicated 1` using the
  existing Task 75 stock-server mode (Task 68 console window driven with
  `WM_CHAR`, `console_mp.log`); removed all WSL/ELF server branches and
  `bo1zombies_dedicated` process handling; only `windows` platform remains.
- `tools/soak10.ps1`: default server is now
  `build-dist\Release\BO1Zombies.exe` with `+set dedicated 1` (plus
  `+set bo1_headless 1` so the headless soak keeps its stdout mirror and
  stdin pipe runtime console); removed all Linux binary/WSL paths and server
  process-name handling; records the server engine child PID for RSS.
- `tools/soak10-matrix.ps1`: Windows-only matrix; timeout cleanup now kills
  `BO1Zombies.exe` processes whose command line is under that map's
  `build\run\soak\<map>\server-windows` run directory instead of
  `bo1zombies_dedicated`.

## Validation

Evidence root: `%TEMP%\opencode\task87\`.

1. **Fresh Windows configure** (`configure-fresh.log`, exit 0; configure at
   `%TEMP%\opencode\task87\configure-check`): solution lists only the
   `BO1Zombies` application target plus helper targets (`ALL_BUILD`,
   `INSTALL`, `PACKAGE`, `ZERO_CHECK`, `bo1_build_info`, `copy_base_data`,
   `copy_mods`, libcurl libraries); no `bo1zombies_dedicated` project or
   `CMakeFiles/bo1zombies_dedicated.dir`.
2. **Release build** in the existing `build-dist` after in-place reconfigure
   (`build-release.log`, exit 0, 727 log lines, 0 compiler/linker warnings and
   0 errors): `build-dist\Release\BO1Zombies.exe` 11,853,312 B, SHA-256
   `419C815DB5C5D303AB8080F7CD38A405CE622D5DF21C595859D96526DBAD3B25`,
   `BO1Zombies.pdb` 14,602,240 B. Generated `BO1Zombies.vcxproj` shows
   `TargetName` `BO1Zombies_profile` for Profile and PDB
   `Release/BO1Zombies_profile.pdb`; Profile was not built.
   `build-dist\BO1Zombies.sln` regenerated without a
   `bo1zombies_dedicated` project (the old pre-existing
   `build-dist\bo1zombies_dedicated.vcxproj` file on disk was left in place
   because deleting untracked build artifacts is out of scope).
   `setup.ps1 -OutDir build-dist\Release` populated the runtime DLLs/loose
   files (`setup-build-dist.log`, exit 0).
3. **Non-Windows configure** (WSL Ubuntu 24.04):
   `wsl.exe -e timeout 90 cmake -S /mnt/c/dev/projects/github/bo1zm10 -B /tmp/bo1zm10-task87-configure-check2 -G Ninja -DCMAKE_BUILD_TYPE=Release`
   exited 1 with the explicit `BO1Zombies.exe is a Windows-only build ... Linux
   dedicated servers run the same Windows BO1Zombies.exe under Wine; see
   docs/server/wine/README.md` message (`wsl-configure-check.log`).
4. **Grep audit** (`grep-audit.txt`): active build/source/tool/doc files
   excluding historical `docs/task*`, `dev/tasks`, `handoff.md`, `PROGRESS.md`,
   `todos/` and `bugs/` have exactly one match for the audited terms:
   `src/win32/win_main.cpp:331` runtime log string `BO1_DEDICATED`. No active
   path references `BO1_LINUX`, `bo1zombies_dedicated`, `linux_dedicated`,
   `linux-i386`, `src/dedicated`, `src/linux`, or the deleted WSL/Docker
   scripts. Deleted path checks: `src/dedicated`, `src/linux`,
   `examples/linux` and the deleted cmake/tool files do not exist.
5. **Normal client smoke** (`client-smoke.ps1`, `client-smoke\harness.log`,
   `client-smoke\console_mp.log`): normal `BO1Zombies.exe` launched with
   `+set bo1_zombies 1 +devmap zombie_cod5_prototype +set bo1_autoquit 45000`,
   windowed, build-dist paths and a temp home. PID 19588 exited 0; 9,803
   console lines; loaded `common_zombie`, `zombie_cod5_prototype` and
   `CL_InitCGame` (`6.53 seconds`); `bo1_autoquit: 45011 ms after init;
   sv_running 1, mapname 'zombie_cod5_prototype', level.time 38450. Quitting.`;
   fastfiles unloaded; 0 `Com_ERROR`, 0 asserts.
6. **Windows dedicated smoke** (`dedicated-smoke.ps1`,
   `dedicated-smoke\harness.log`, `dedicated-smoke\server.out`): `BO1Zombies.exe`
   with `+set dedicated 1 +set bo1_headless 1 +set fs_basepath ... +set
   fs_homepath ... +set fs_cdpath ... +set net_port 29487 +set sv_maxclients 4
   +set bo1_master1 "" +set bo1_master2 "" +devmap zombie_cod5_prototype` via
   cmd wrapper with piped stdin (the windowless runtime console path). Wrapper
   PID 21072; map ready; `Get-NetUDPEndpoint` showed
   `127.0.0.1:29487` (`bo1_headless` appends `net_ip 127.0.0.1`); `status`
   returned the `map: zombie_cod5_prototype` / `num score ping guid ...` table;
   `quit` produced `quitting...` and `==== ShutdownGame (1) ====`, exit code 0;
   106,319 stdout bytes; 0 `Com_ERROR`/crash lines and 0 asserts. Title line:
   `BO1Zombies Build 2026-12-20 02:58:11 (fdbceaa-dirty) Dedicated Server -
   127.0.0.1:29487`.
7. **Wine runtime**: not performed here. `Get-Command wine`/`wine64` found
   none on the Windows host, and WSL `bash -lc 'command -v wine; command -v
   wine64'` reported `no-wine`/`no-wine64`. No production server, UDP 29000,
   PID 88 or LXC was contacted or modified.
8. **Diff review**: `git diff --check` clean (no whitespace errors);
   `git diff` shows shared source files only losing inactive target branches
   (387 deletions in the guard pass; comment cleanup in `win_main.cpp`,
   `win_syscon.cpp`, `sv_main_pc_mp.cpp`), with the full-exe dedicated/Wine
   runtime paths and later shared fixes kept.

## Files / evidence

- Changed: `CMakeLists.txt`, `cmake_files.cmake`, `.gitignore`,
  `COMPILING.md`, `docs/server/wine/README.md`,
  `docs/server/linux/README.md`, `docs/anim-stall-debugging.md`,
  `examples/README.md`, `examples/wine/server/logrotate-bo1zm` (moved from
  `examples/linux/server/`), `tools/soak10-headed.ps1`, `tools/soak10.ps1`,
  `tools/soak10-matrix.ps1`, the 38 listed `src/` files, `dev/tasks/README.md`,
  `handoff.md`, the Task 87 spec, this write-up.
- Deleted: `cmake/{dedicated_files,linux-i386,linux_dedicated,linux_files}.cmake`,
  `src/dedicated/*`, `src/linux/**`,
  `tools/{wsl-build-dedicated.sh,wsl-run-dedicated.sh,wsl-soak-server.sh,debian13-docker-test.sh}`,
  `examples/linux/server/{README.md,logrotate-bo1zm}`.
- Evidence: `%TEMP%\opencode\task87\configure-fresh.log`,
  `build-release.log`, `wsl-configure-check.log`, `grep-audit.txt`,
  `client-smoke\{harness.log,console_mp.log,home\main\console_mp.log}`,
  `dedicated-smoke\{harness.log,server.out,console_mp.log}`.

## Limitations

- Wine runtime was not available locally, so the same exe under Wine was not
  re-run in this task; only the Windows client and Windows dedicated runs were
  executed here. The Wine deployment documentation and units already use the
  full `BO1Zombies.exe` (unchanged except doc wording).
- The Profile configuration output mapping was verified from the generated
  Visual Studio project, not by building the Profile config.
- The dedicated smoke used `+set bo1_headless 1` to exercise the windowless
  runtime console path; an interactive Windows dedicated launch still opens
  the Task 68 console window and takes keyboard input there (runtime behavior
  preserved).
- The soak scripts were updated and PowerShell-parsed, but full 10-player
  soaks were not re-run for this task.
- Pre-existing untracked/ignored build artifacts
  (`build-dist\Release\bo1zombies_dedicated.exe`,
  `build-dist\bo1zombies_dedicated.vcxproj`, old `.dir` folders, ignored
  `dist\linux\`) were not deleted per the global deletion rule and task scope.
