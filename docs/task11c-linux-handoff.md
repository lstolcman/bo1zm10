# Task 11c — Linux dedicated server: WIP handoff

**STATUS: STOPPED — do not start without an explicit user request. WIP branch `task11c-linux-dedicated`.**

This branch is the Linux/WSL track for Task 11c. It is based on `2ed934e`
(Task 15, `main`). Do **not** merge it into `main` or push `main`; the main agent
owns integration. Task 20 (full build) and Task 21 (packaging) remain ON HOLD.

No Linux executable has been produced yet, no server has been started, no client
has connected and no evidence JPG exists. The text below is a resumable state
report, not a claim that the port works.

---

## 1. Branch / commits

| item | value |
|---|---|
| branch | `task11c-linux-dedicated` |
| base | `2ed934e` (`task15: make Options -> Audio switch the output device`) |
| task plan base | `a29efa4` (`task11c: add Linux dedicated-server plan`) |
| pushed | only this branch, via `git push -u origin task11c-linux-dedicated` |
| merged / PR | none, deliberately |

The working tree also contains unrelated 0-byte Task 8 artifacts
(`task8-dry.ps1`, `task8fast{6,8,10}d.cfg`); they are not part of this commit and
must not be staged.

## 2. What was implemented so far

### CMake

- `CMakeLists.txt`
  - new cache option `BO1_PLATFORM` (`win32` default, `linux` for this track);
  - `CMAKE_GENERATOR_PLATFORM "Win32"` is now set only when
    `CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows"`, so Unix Makefiles no longer
    receives the VS platform;
  - `BO1_PLATFORM=linux` includes `cmake/linux_dedicated.cmake` and returns
    before the Windows-only target/link flags.
- `cmake_files.cmake`
  - the existing `add_executable(${BIN_NAME} ...)` is wrapped in
    `if(NOT BO1_LINUX_SKIP_TARGET)`; Windows output is unchanged.
- `cmake/linux_dedicated.cmake` (new)
  - target `BO1ZombiesDed` (`BO1_MP`, `BO1_LINUX`, `BO1_DEDICATED`, `NDEBUG`);
  - 32-bit flags `-m32 -msse2 -mfpmath=387 -malign-double -fshort-wchar`;
  - links `pthread dl m`, no renderer/audio/X11;
  - source exclusions for renderer, client glass, UI expression engine,
    client-only DynEntity/flame/aim-assist/vehicle/effects files, and SP-only
    client helpers;
  - adds `src/linux/*`, `src/client_mp/g_client_mp.cpp`,
    `src/client_mp/sv_client_mp.cpp`, `src/physics/phys_render.cpp` and the
    platform Win32 files (`win_common`, `win_shared`, `win_localize`, `win_net`,
    `win_tasks`, `win_workercmds`).
  - post-build creates `build-linux/run/BO1ZombiesDed` (symlink to the binary).

### Linux platform layer (`src/linux/`)

- `include/windows.h` — Win32 type/API shim, POSIX includes, `CRITICAL_SECTION`
  backed by `pthread_mutex_t`, GUID/RECT/MSG/D3D-adjacent aliases, file/thread/
  console/process declarations, and `#include <winsock2.h>`.
- `include/d3d9.h` — opaque D3D9 interfaces/enums so shared headers parse; the
  renderer is not compiled.
- `include/intrin.h` — `__rdtsc`, `_Interlocked*`, `_BitScan*`, `MemoryBarrier`,
  `SwitchToThread`, `__readfsdword`; C++-only overloads are guarded.
- `include/bo1_compat.h` — forced include: `__cdecl/__stdcall/__declspec`,
  MSVC `__int*`, `min`/`max` using-declarations, `static_assert` disabled for
  this WIP (documented), MSVC CRT aliases (`_snprintf`, `_atoi64`,
  `_strlwr`, …), `offsetof` workaround, `setjmp/longjmp` mapping (engine stores
  `int[16]`; glibc's jmp_buf is larger) and C++ secure-CRT templates.
- `include/winsock2.h`, `include/winsock.h` — BSD socket mapping.
- `include/{ShlObj,memoryapi,psapi,dbghelp,minwindef,io,direct,corecrt_malloc,wincrypt}.h`
  — minimal SDK shims for headers the decompiled sources include.
- `linux_platform.cpp` — POSIX implementations of `Sleep`, `GetTickCount`,
  `QueryPerformanceCounter`, `VirtualAlloc/Free/Query`, threads/mutexes/events/
  SRW locks/critical sections, file APIs, `_findfirst64i32` family, registry-free
  system/memory info, `_localtime64`, `_aligned_*`, `_find*`, winsock startup,
  Shell folder and crash-dump stubs. `VirtualFree(ptr, 0, MEM_RELEASE)` currently
  loses the mmap length; fix before long runs.
- `linux_console.cpp` — stdin/stdout `Sys_ConsoleInput`, `Sys_SetErrorText`;
  `Sys_ShowConsole`/`Create`/`Destroy` are no-ops.
- `linux_main.cpp` — `main()` mirroring the dedicated part of `WinMain`:
  `Sys_InitializeCriticalSections`, `PMem_Init`, `track_init`,
  `Win_InitLocalization`, `Com_InitParse`, `Dvar_Init`, `InitTiming`,
  `Sys_FindInfo`, `Sys_SetupTLCallbacks`, `Com_Init(commandLine)`, then
  `Com_Frame()` + `Sys_AutoQuitFrame()`. Implements the `Sys_*` used by the
  core: events/console queue, error/quit/print, `Sys_Init` dvars
  (`bo1_autoquit`, `bo1_dvardump`, `bo1_quitnotify`, …), info/config stubs.
- `linux_server_glue.cpp` — real implementations for functions that lived in
  excluded client TUs but are used by the server: `DynEnt_GetEntityDef`,
  `DynEnt_GetEntityColl`, `phys_cross`, `ConvertQuatToMat`,
  `Com_IsRagdollTrajectory`; `SV_Flame_Apply_Damage` is a no-op.
- `linux_weak_stubs.S` — generated weak stubs for client/renderer/audio symbols
  from the linker list (525 functions + 117 data symbols at the last link).
  Strong definitions override them. **This is a WIP aid, not a production
  design:** a weak stub that is actually called returns 0/no-ops.

### Header/source portability patches (all `BO1_LINUX`-guarded or ABI-neutral)

- `BO1_LINUX` enum values `0xFFFFFFFF` -> `-1` (GCC rejects them in `int` enums):
  `dwQoS.h`, `DynEntity_client.h`, `bg_unlockable_items.h`,
  `bg_vehicle_anim.h`, `cg_shellshock.h`, `cl_gamepad.h`, `cl_milestone.h`,
  `cscr_main.h`, `live_combatrecord.h`, `live_stats.h`, `live_storage.h`,
  `nvapi.h`, `phys_broad_phase.h`, `phys_colgeom.h`, `phys_gjk.h`,
  `qcommon/threads.h`, `ui_shared.h`, `vehicle/nitrous_vehicle.h`, `ik.h`,
  `game/actor.h`, `fxprimitives.h`, `r_material.h`, `r_rendercmds.h`,
  `glass.h`, `r_scene.h`.
- `const struct` definitions changed to `struct` (GCC rejects the MSVC form):
  `actor_events.cpp`, `fxprimitives.h`, `r_rendercmds.h`, `glass.h`,
  `live_storage.h`, `phys_broad_phase.h`, `phys_colgeom.h`, `phys_gjk.h`,
  `nitrous_vehicle.h`, `DynEntity_client.h`, `dwQoS.h`, `cscr_main.h`,
  `cg_shellshock.h` and `tracy/.../dwarf.cpp` (the latter is excluded).
- `src/universal/q_shared.h` — `PATH_SEP` is `/` on `BO1_LINUX`.
- `src/universal/assertive.h` — variadic empty `iassert` on Linux (the
  decompiled physics calls `iassert(expr, "file", line, "msg")`).
- `src/universal/memfile.cpp` — zero-argument `lzo_init()` macro on Linux.
- `src/universal/com_files.cpp` — sound/xaudio includes and the SND stream
  close call are `#ifndef BO1_LINUX` (no sound device on a dedicated server).
- `src/sound/snd.h` — `snd_dsp.h` (XAudio2/XAPO) replaced by the six-float
  `snd_dsp_meters` POD under `BO1_LINUX`.
- `src/qcommon/common.cpp` — redefines the `setjmp/longjmp` mapping after
  `<csetjmp>` (which `#undef`s the compat macros).
- `src/qcommon/threads.cpp` — Linux no-op `SetThreadName`,
  `Win_Lock/UnlockThreadAffinity`, `Sys_ModPCore*`, `Sys_ModApplyPriority`.
- `src/qcommon/threads.h`, `src/qcommon/cm_trace.h` — GCC enum/`const struct`
  fixes above.
- `src/qcommon/msg.cpp` — `MSG_RoundFloatToInt` uses `nearbyint(value + bias)`
  on Linux instead of the MSVC `__asm` x87 block (same round-to-nearest).
- `src/qcommon/files.cpp` — `basename` local renamed `fs_basename` (glibc).
- `src/game/g_load_utils.cpp` — `index` renamed `g_vtos_index` (glibc).
- `src/clientscript/cscr_variable.h` — `VariableUnion(int)` constructor for
  Linux (C-style cast from int).
- `src/clientscript/cscr_vm.cpp` — restores the jmp_buf mapping after
  `<csetjmp>`.
- `src/game_sp/g_sp_save_actor.inl` — Linux `AF` macro uses a direct
  member-address offset expression (GCC rejects nested `offsetof` paths).
- `src/physics/destructible.h` — Linux `destructible_hit(int)` constructor.
- `src/database/db_registry.cpp` — no D3D `CheckDeviceFormat` on Linux
  (`skipLoadingMaterialsHack = 0`).
- `src/monkey/monkey_comm.cpp` — `s_addr` and POSIX `FD_SET`/`select` branch.
- `src/win32/win_shared.cpp` — `timeGetTime` shim is in the platform file;
  `Sys_SnapVector` uses `nearbyint` on Linux.
- `src/win32/win_net.cpp` — `s_addr` and POSIX `FD_SET`/`select` branch.
- `src/linux/include/d3d9.h` — D3D9 type surface; `src/linux/include/...` are
  only on the Linux include path.

## 3. Build status at stop

Environment (Ubuntu 24.04 WSL2, `volti-ryzen3600`,
`6.18.58.1-microsoft-standard-WSL2`, x86_64; 11 CPUs):

```
gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0
g++ 13.3.0
cmake 3.28.3
GNU Make 4.3
```

Installed with `wsl.exe -d Ubuntu-24.04 -u root -- apt-get install -y
gcc-multilib g++-multilib libc6-dev-i386 lib32gcc-s1` (the user wrote "apk";
Ubuntu uses **apt**, not apk).

Commands used:

```sh
cd /mnt/c/dev/projects/github/bo1zm10
cmake -S . -B build-linux -G 'Unix Makefiles' -DCMAKE_BUILD_TYPE=Release \
      -DBO1_PLATFORM=linux
cmake --build build-linux -j11
```

Current result: **no executable**. The build reached ~99% of the C/C++ objects
and then failed compiling the generated assembly stub file:

```
/mnt/c/.../src/linux/include/intrin.h:41: Error: no such instruction: ...
gmake[2]: *** [CMakeFiles/BO1ZombiesDed.dir/build.make:11765:
  CMakeFiles/BO1ZombiesDed.dir/src/linux/linux_weak_stubs.S.o] Error 1
```

Root cause: `target_compile_options(BO1ZombiesDed PRIVATE ... -include
.../bo1_compat.h)` applies to **ASM** sources too, so the C++ compat header is
fed to `as`. Fix: use a generator expression restricted to C/CXX, e.g.
`$<$<COMPILE_LANGUAGE:C,CXX>:-include;.../bo1_compat.h>`, or compile the stub
file as a separate target without `-include`.

Before the stub file was added, the link reached `ld` and reported **1,846
undefined references / ~640 unique symbols**, dominated by client/renderer/
audio/UI functions (`CG_*`, `CL_*`, `R_*`, `SND_*`, `Demo_*`, `Live*`,
`Material_*`, `phys_*` math). `linux_weak_stubs.S` was generated from that list
to get past the link; it has not been linked yet.

Build logs:
- `/tmp/cmake.log`
- `/tmp/build.log` (WSL; current failure at the bottom)
- per-file syntax logs `/tmp/bo1logs/*.log`
- generated stub source: `src/linux/linux_weak_stubs.S`
- syntax harness (temp only): `%TEMP%\opencode\task11c-syntax.sh`,
  `%TEMP%\opencode\task11c-*.py`

Warnings worth knowing: `-fpermissive` is required for many pointer-size
casts; `static_assert(sizeof(...))` is disabled for this WIP (MSVC vs GCC class
layout differences, notably the physics GJK classes); `VirtualFree` ignores the
release size; `GetFileSize` warns on 64-bit shift; `win_common` uses the
`_findfirst64i32` shim; `win_net` still emits `socklen_t*` vs `int*` conversion
warnings.

## 4. What is left (ordered)

1. **Fix the CMake ASM flag** (see above), rebuild, get a clean link. Keep the
   weak stubs temporary and weak.
2. **Replace weak stubs that the server actually calls.** Start the binary with
   `gdb`/`strace` or add `-Wl,--trace-symbol`/logging; each no-op that is hit
   must become a real implementation or the real TU must be compiled. Priority:
   `SV_*` (server client state), `G_*`/`SV_*` game functions, `Sys_*`,
   `NET_*`/`Sys_GetPacket`/`Sys_SendPacket`, `DB_*`, `FS_*`, `CM_*`,
   `SND_*` only if the zombie path calls it, and the physics math
   (`phys_multiply_mat`, `make_rotate`) used by movement.
3. **Boot the dedicated server** from the symlinked run dir (below) and check
   `Server: zombie_cod5_prototype`, `sv_running 1`, `net_port 3074`, no
   `Com_ERROR`/assert. `bo1_autoquit 25000` is the first smoke test.
4. **Resolve the remaining runtime platform gaps**: `VirtualFree(ptr, 0,
   MEM_RELEASE)` size tracking, `GetModuleFileNameA`, `CreateFileA` error
   semantics, `SetFilePointer`, `FindFirstFileA`/`_find*` case behavior,
   `GetCurrentProcess`/`OpenProcess` pseudo-handles, thread join/affinity
   semantics, and WSL path case sensitivity (`/mnt/c` is case-insensitive;
   a native ext4 build is not).
5. **Symlink layout (no copies)**:
   ```sh
   cd /mnt/c/dev/projects/github/bo1zm10/build-linux/run
   ln -sfn /mnt/c/dev/projects/github/pluto_t5_full_game/main main
   ln -sfn /mnt/c/dev/projects/github/pluto_t5_full_game/zone zone
   ln -sfn /mnt/c/dev/projects/github/bo1zm10/mods mods
   ln -sfn /mnt/c/dev/projects/github/pluto_t5_full_game/localization.txt localization.txt
   ```
   `fs_basepath`, `fs_cdpath` and `fs_homepath` = `build-linux/run` (writable
   home path for logs/config; game data is only read through the symlinks).
6. **Run command** (port 3074; use 3075 only if a Windows Task 15/client run is
   using 3074):
   ```sh
   cd build-linux/run
   ./BO1ZombiesDed +set dedicated 1 +set bo1_zombies 1 \
     +set fs_basepath "$PWD" +set fs_homepath "$PWD" +set fs_cdpath "$PWD" \
     +set net_ip 0.0.0.0 +set net_port 3074 \
     +set sv_maxclients 10 +set com_maxclients 10 \
     +set bo1_expectedplayers 10 +set fs_mods kbcoop,task8shots \
     +set logfile 2 +devmap zombie_cod5_prototype
   ```
   For a first solo smoke test use `+set bo1_expectedplayers 1` (or
   `bo1_lobbystart zombie_cod5_prototype` from the console).
7. **Windows client test** (Task 15 now committed at `2ed934e`; do not run two
   Windows game sets in parallel):
   ```bat
   BO1Zombies.exe +set bo1_zombies 1 +set fs_b "%~dp0" +set fs_h "%~dp0" \
     +set fs_cdpath "%~dp0" +set bo1_pureclient 1 +set bo1_assert_nonfatal 1 \
     +wait 300 +connect <WSL-host-IP>:3074
   ```
   Verify round 1 (`start_of_round`, zombies spawn, move/shoot), capture an
   **800x600** `docs/shots/task11c-linux-dedicated.jpg` from the real client,
   and commit a real server log excerpt (not a composite/fake).
8. **Ports/networking**:
   - game traffic is **UDP 3074 only** for a direct `connect`; no Steam ports;
   - WSL2 default NAT does **not** forward LAN UDP to WSL;
     `netsh interface portproxy` forwards TCP only, so it is not a solution;
   - options: Windows 11 `networkingMode=mirrored` in `%UserProfile%\.wslconfig`
     plus a Windows Firewall inbound UDP 3074 rule (and Hyper-V firewall), a UDP
     relay on the Windows host to the WSL IP, or run the client on the Windows
     host and test `localhost:3074` (UDP localhost forwarding is not guaranteed
     in NAT mode);
   - WSL1 shares the Windows stack: `net_ip 0.0.0.0` + firewall rule should be
     LAN-reachable; record the WSL version;
   - if `ufw` is enabled in WSL: `sudo ufw allow 3074/udp`.
9. **Write `docs/task11c-linux-dedicated.md`** with options, exact compile/run
   commands, ports/firewall, required files, symlink layout, logs, JPG and
   limitations. Do not edit `PLAN.md`, `handoff.md` or `PROGRESS.md`; the main
   agent integrates them.
10. **Exact zombie files to document/verify** (not yet verified; confirm each in
    the FS open log):
    - `BO1ZombiesDed` + Linux ELF/DWARF (Windows PDBs cannot symbolize it;
      PDBs are for retail/Windows crash work only);
    - `main/`: `iw_*.iwd` / `localized_English_iw*.iwd` the engine maps and
      `localization.txt`;
    - `zone/Common/`: `code_pre_gfx_mp.ff`, `code_post_gfx_mp.ff`, `common_mp.ff`,
      `common_zombie.ff`, `common_zombie_patch.ff`, `ui_mp.ff`, `patch_mp.ff`,
      `patch_ui_mp.ff`, the map zone `zombie_cod5_prototype.ff` +
      `zombie_cod5_prototype_patch.ff`;
    - `zone/English/`: `en_code_pre_gfx_mp.ff`, `en_code_post_gfx_mp.ff`,
      `en_common_zombie.ff`, `en_zombie_cod5_prototype.ff`;
    - `mods/kbcoop` and `mods/task8shots` GSC (repo `mods/` via symlink, no copy);
    - **no** Windows DLLs (`binkw32`, `steam*`, `d3dx9_43`, `xinput1_3`,
      `msvcp140`, `vcruntime140`) and no `.pdb` at runtime.
    Verify with `strace -f -e openat` that the server reads through the
    symlinked `fs_*` paths and writes only under `fs_homepath`; compare the
    Windows install's hashes/mtimes before/after.

## 5. Known limitations / blockers

- **No working Linux executable yet.** The current blocker is the ASM `-include`
  error; after that the weak-stub link may expose called stubs.
- **Weak stubs are a scaffold.** They can silently return 0 for a client/UI
  function the server path needs; replace them with real definitions or compile
  the real TU before claiming playability.
- **ABI differences.** 32-bit chosen to keep pointers/`long` at 4 bytes;
  `-malign-double` matches MSVC double alignment, `-fshort-wchar` matches
  2-byte `wchar_t`, `-mfpmath=387` keeps `phys_gjk.cpp`'s x87 requirement.
  Class layouts containing virtual bases (GJK/physics) may still differ because
  GCC/Itanium and MSVC vfptr rules differ; layout `static_assert`s are disabled
  in this WIP and must be re-checked before trusting physics.
- **`long double`** is 12/16 bytes on GCC i386 vs 8 on MSVC; `SysInfo` and
  timing code use it. Verify any serialized/cross-boundary use.
- **No renderer/audio/client** is compiled; the Windows client remains the
  only visual evidence path.
- **No server start, no client connect, no round 1, no JPG, no
  `docs/task11c-linux-dedicated.md`** yet.
- **No UDP forwarding test** yet (WSL2 NAT specifics above).
- The branch must not be merged/pushed to `main`; Task 20/21 stay on hold.

## 6. Resume checklist

```sh
# 1) fix the ASM -include (see section 3), then:
cd /mnt/c/dev/projects/github/bo1zm10
cmake --build build-linux -j11 2>&1 | tee /tmp/task11c-build.log
# 2) if it links:
cd build-linux/run
ln -sfn /mnt/c/dev/projects/github/pluto_t5_full_game/main main
ln -sfn /mnt/c/dev/projects/github/pluto_t5_full_game/zone zone
ln -sfn /mnt/c/dev/projects/github/bo1zm10/mods mods
ln -sfn /mnt/c/dev/projects/github/pluto_t5_full_game/localization.txt localization.txt
timeout 60 ./BO1ZombiesDed +set dedicated 1 +set bo1_zombies 1 \
  +set fs_basepath "$PWD" +set fs_homepath "$PWD" +set fs_cdpath "$PWD" \
  +set net_ip 0.0.0.0 +set net_port 3074 +set sv_maxclients 10 \
  +set bo1_expectedplayers 1 +set fs_mods kbcoop,task8shots \
  +set logfile 2 +set bo1_autoquit 25000 +devmap zombie_cod5_prototype \
  2>&1 | tee /tmp/task11c-first-start.log
```

Then replace called weak stubs, verify `Server: zombie_cod5_prototype` and
`sv_running 1`, and only then run the Windows client and take the JPG.
