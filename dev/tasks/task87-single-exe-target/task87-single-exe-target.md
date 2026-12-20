# Task 87 - remove the Linux ELF and separate dedicated executable; keep one BO1Zombies.exe

Status: DONE

Branch: create from `main` when starting (for example `task87-single-exe-target`)

GitHub issue: none

## Goal

Keep one executable target and output, the original `BO1Zombies.exe`, for all
supported modes:

- Windows client
- Windows dedicated server via `+set dedicated 1`
- Linux dedicated server via Wine, using the same `BO1Zombies.exe`

Remove the native Linux ELF target and the separate
`bo1zombies_dedicated.exe` target from CMake and code, along with the build,
source, tooling and active documentation that exist only for them.

The two extra builds do not work and are not supported. Do not add a
replacement launcher or a new Linux build; Linux servers run the Windows exe
under Wine, as the current Wine deployment docs already do.

## Context and historical references

The cleanup must be grounded in the commits that introduced the targets:

- `520fd26^` - last single-target CMake layout before Task 69. Reference for
  the `CMakeLists.txt` target shape and unguarded `cmake_files.cmake`.
- `520fd26` (Task 69) - added the `bo1zombies_dedicated` target,
  `cmake/dedicated_files.cmake`, `src/dedicated/*`, and guarded source edits.
- `b898ad5` (Task 70) - added the Linux branch, `BO1_LINUX_SKIP_TARGET`,
  `cmake/linux-*`, `src/linux/*`, and the WSL scripts.
- `f6daa52` (Task 70) - added most `BO1_LINUX` guards mixed with shared
  portability fixes.
- `68c5797` (Task 71) - added the Linux-only CA bundle configuration.

Commits are a reference, not a revert target. Do not blindly reset shared files
to `520fd26^`:

- `BO1_DEDICATED` guards already existed before Task 69 in `q_shared.h`,
  `common.cpp`, `db_registry.cpp` and other files; they were dormant for the
  full exe.
- Later commits contain runtime dedicated and Wine fixes that must stay,
  including headless-Wine commits `b9bef96` and `ea0de8f`, and runtime work
  from Tasks 17, 75, 78, 79 and 83.
- Later shared fixes from commits such as `da775c4` and `edea992` must keep
  their unconditional shared changes.
- Recent Wine deployment commits already use the full `BO1Zombies.exe`; that
  is the established replacement path.

Use `git log 520fd26^..HEAD -G'BO1_DEDICATED|BO1_LINUX' -- src` to enumerate
the guards and review each change in context.

## Scope

### 1. Build system

In `CMakeLists.txt`:

- Restore the single-target Windows setup from `520fd26^`:
  - unconditional `Debug;Release;Profile` configuration list;
  - unconditional Win32 generator platform before `project()`.
- Add a clear fatal configure error on non-Windows hosts: only the Windows
  `BO1Zombies.exe` is built, and Linux servers run it under Wine.
- Remove:
  - the `BO1_LINUX_SKIP_TARGET` setup;
  - the Linux early-include/return branch;
  - the complete Task 69 section: `BO1_BUILD_DEDICATED`,
    `bo1zombies_dedicated`, and its compile definitions, include paths, link
    set, PDB options and build-info dependency.
- Keep:
  - the existing `BO1Zombies` target and all its flags and libraries;
  - `BO1Zombies_profile.exe` for the Profile configuration;
  - `copy_mods`, `copy_base_data` and build-info helper targets.

In `cmake_files.cmake`:

- Remove the `if(NOT BO1_LINUX_SKIP_TARGET)` / `endif()` wrapper so
  `add_executable(${BIN_NAME} ...)` is unconditional again.

Delete target-only CMake files:

- `cmake/dedicated_files.cmake`
- `cmake/linux-i386.cmake`
- `cmake/linux_dedicated.cmake`
- `cmake/linux_files.cmake`

In `.gitignore`:

- Remove the explicit `/dist/linux/bo1zombies_dedicated` entry.
- Leave generic build-output ignore rules intact.

### 2. Target-only source trees

Delete:

- `src/dedicated/`: `dedicated_main.cpp`, `dedicated_null.cpp`,
  `dedicated_stubs.cpp`
- `src/linux/`: `linux_main.cpp`, `linux_platform.cpp`,
  `linux_console.cpp`, `linux_stubs.cpp`, and `src/linux/include/*`

These files are not part of the `BO1Zombies` source list.

### 3. Shared source cleanup

Guiding rule for every shared file:

- Preserve exactly the code path that today's `BO1Zombies` target compiles.
- Remove only branches compiled for `BO1_DEDICATED` or `BO1_LINUX`.
- Keep all runtime dedicated behavior: the `dedicated` dvar,
  `+set dedicated 1`, `IsDedicatedServer()`, `Sys_IsDedicatedRuntime()`,
  `Sys_IsHeadless()`, console/stdin handling, crash handling and dedicated
  port binding.
- Keep later shared fixes and Wine headless work intact.

Remove `BO1_DEDICATED` compile-time branches from:

- `src/qcommon/common.cpp`
- `src/win32/win_main.cpp`
- `src/win32/win_syscon.cpp`
- `src/win32/win_configure.cpp`
- `src/universal/q_shared.h`
- `src/clientscript/cscr_parser.cpp`
- `src/clientscript/cscr_yacc.cpp`
- `src/database/db_registry.cpp`
- `src/server_mp/sv_main_mp.cpp`

Specific outcomes:

- `IsDedicatedServer()` in `q_shared.h` becomes only the runtime `dedicated`
  dvar check.
- `DEFAULT_CFG` uses the existing full-exe definitions (`default_mp.cfg` for
  this build, preserving the `BO1_SP` conditional). Remove
  `default_dedicated.cfg`.
- `win_main.cpp` keeps the real `WinMain` and the full-exe runtime
  dedicated/headless paths, including stdout mirroring and console input
  during map loads.
- `win_syscon.cpp` keeps the runtime dedicated stdin reader already used by
  the full exe; remove the compile-time dedicated-only branch and stale Task 69
  comments.
- `win_configure.cpp` removes the dedicated-only early return; keep the
  existing runtime guard that skips the D3D probe in dedicated mode.
- `common.cpp` keeps the normal registration and initialization paths used by
  the current full exe, including runtime dedicated branches.
- `cscr_parser.cpp` and `cscr_yacc.cpp` drop the Task 69 dedicated-only
  additions and keep the current full-exe code.
- Keep the runtime emergency-log marker string `BO1_DEDICATED` in
  `win_main.cpp`; it identifies runtime mode in logs, not the removed build
  target.

Remove `BO1_LINUX` compile-time branches from:

- `src/clientscript/cscr_vm.cpp`
- `src/database/db_registry.cpp`
- `src/game/g_load_utils.cpp`
- `src/game_sp/g_sp_save_actor.inl`
- `src/gfx_d3d/r_buffers.h`
- `src/gfx_d3d/r_caps.h`
- `src/gfx_d3d/r_cinematic.h`
- `src/gfx_d3d/r_init.h`
- `src/gfx_d3d/r_jpeg.h`
- `src/gfx_d3d/r_material.h`
- `src/gfx_d3d/r_rendertarget.h`
- `src/gfx_d3d/r_scene.h`
- `src/gfx_d3d/r_state_utils.h`
- `src/gfx_d3d/r_utils.h`
- `src/gfx_d3d/r_vertexstream2.h`
- `src/gfx_d3d/r_water.h`
- `src/qcommon/bo1_http.cpp`
- `src/qcommon/common.cpp`
- `src/qcommon/msg.cpp`
- `src/qcommon/threads.cpp`
- `src/server_mp/sv_main_pc_mp.cpp`
- `src/sound/snd.h`
- `src/universal/assertive.h`
- `src/universal/com_fileaccess.cpp`
- `src/universal/com_files.cpp`
- `src/universal/memfile.cpp`
- `src/win32/win_common.cpp`
- `src/win32/win_localize.cpp`
- `src/win32/win_net.cpp`
- `src/win32/win_shared.cpp`
- `src/xanim/xanim.h`

Specific outcomes:

- All gfx headers keep their normal Windows/D3D declarations.
- `bo1_http.cpp` keeps only the Windows Schannel path; the Linux CA-bundle
  branch goes away.
- Win32 file, thread, network and timing code returns to the Windows
  implementation only.
- Unconditional shared fixes from later commits remain untouched.

Do not revert or alter:

- headless-Wine commits `b9bef96` and `ea0de8f`;
- runtime dedicated work from Tasks 17, 75, 78, 79 and 83;
- console sizing, bind-error and port-binding behavior;
- shared fixes such as Huffman tie-breaking, parser/VM changes and `com_bsp`
  light accessors;
- mod and game-logic behavior.

### 4. Tooling and active documentation

Build and server docs:

- `COMPILING.md`:
  - remove the Task 69 dedicated-exe section;
  - remove the Task 70/71 Linux ELF build and Docker sections;
  - keep one Windows build procedure for `BO1Zombies.exe`;
  - document that Windows and Wine dedicated servers use the same exe with
    `+set dedicated 1`;
  - point Linux deployment to `docs/server/wine/README.md`;
  - remove troubleshooting references to the dedicated executable.
- `docs/server/wine/README.md`:
  - make it the canonical Linux dedicated server guide;
  - remove references to the deleted Linux ELF and dedicated `.exe`;
  - update references to the old dedicated target's stdin behavior to describe
    the full exe's runtime dedicated path.
- `docs/server/linux/README.md`:
  - replace the ELF deployment guide with a short pointer to
    `docs/server/wine/README.md`.
- `examples/README.md` and `examples/linux/server/README.md`:
  - remove native-ELF instructions;
  - retain or relocate `logrotate-bo1zm` only if still useful for the Wine
    layout, otherwise remove the obsolete Linux example directory.

Scripts:

- Delete native-ELF build and test scripts:
  - `tools/wsl-build-dedicated.sh`
  - `tools/wsl-run-dedicated.sh`
  - `tools/wsl-soak-server.sh`
  - `tools/debian13-docker-test.sh`
- Update Windows soak tooling:
  - `tools/soak10-headed.ps1`: make `BO1Zombies.exe` with
    `+set dedicated 1` the Windows server default, reuse its existing
    stock-server mode, and remove the WSL/ELF server branches;
  - `tools/soak10.ps1`: switch the server default to `BO1Zombies.exe` with
    `+set dedicated 1` and remove the Linux binary/WSL paths;
  - `tools/soak10-matrix.ps1`: remove or update process-name cleanup for
    `bo1zombies_dedicated`;
  - update help text and comments so no active tool points at a deleted
    binary.

Historical records to leave unchanged:

- `docs/task69-*`, `docs/task70-*`, `docs/task71-*`, `docs/task78-*` and other
  completed task write-ups;
- completed task specs under `dev/tasks/`;
- historical rows in `dev/tasks/README.md`;
- `PROGRESS.md` and existing `handoff.md` history entries.

They are records of what was done at the time and must not be rewritten.

### 5. Verification and completion

Validation:

1. Configure on Windows with the normal x86 VS 2022 setup and existing
   `UseEnv=true` / `DXSDK_DIR` settings. Confirm only `BO1Zombies` exists as
   the application target, with no `bo1zombies_dedicated` project.
2. Build `BO1Zombies` Release. Confirm it links with no new warnings or errors
   and produces `BO1Zombies.exe` plus its PDB. Confirm the Profile configuration
   still maps to `BO1Zombies_profile.exe`.
3. Run CMake configure on Linux/WSL if available and confirm it fails with the
   explicit Windows-only / use-Wine message. If WSL is unavailable, record that
   this check was not executed.
4. Search active build, source and tool files for `BO1_DEDICATED`,
   `BO1_LINUX`, `bo1zombies_dedicated`, `linux_dedicated`, `linux-i386`,
   `src/dedicated` and `src/linux`. Remaining matches should be limited to
   historical docs, the runtime log string in `win_main.cpp`, and unrelated
   game terms such as `band_dedicated` and `sv_dedicatedmaxclients`.
5. Launch normal `BO1Zombies.exe` client and confirm the normal front end/map
   still works.
6. Start Windows dedicated with `BO1Zombies.exe +set dedicated 1 ...` on a
   test port. Confirm map load and UDP bind, send `status` and `quit` through
   the runtime console path, and confirm clean exit with no `Com_ERROR` or
   asserts.
7. If Wine is available locally, run the same exe under Wine with the existing
   Wine command line. If not available, record Wine runtime validation as not
   performed here and do not touch production servers.
8. Review the diff and confirm shared-file edits only remove inactive target
   branches and preserve the compiled `BO1Zombies` path, with no unrelated
   runtime dedicated or Wine changes lost.

Deliverables:

- Clean CMake/configuration, source, tooling and active documentation changes
  from this spec.
- `docs/task87-single-exe-target.md` with what happened, conditions, changes,
  validation, files/evidence and limitations.
- Filled result section below, Task 87 row in `dev/tasks/README.md` marked DONE,
  and the top `Current state` block of `handoff.md` updated.
- One commit containing only this task's files, using the detailed AGENTS.md
  commit format. Do not push unless asked.

Acceptance:

- `BO1Zombies` is the only application target and `BO1Zombies.exe` is the only
  game executable output (apart from the existing `BO1Zombies_profile.exe`).
- `BO1Zombies.exe` still runs as a client, as a dedicated server on Windows,
  and as a dedicated server under Wine.
- No active CMake, source, script or documentation path builds, launches or
  instructs the use of a Linux ELF or `bo1zombies_dedicated.exe`.
- Build and runtime validation results are recorded accurately.

## Out of scope

- Deleting existing untracked or ignored local artifacts such as old build
  directories, `dist/linux/bo1zombies_dedicated`, or previously generated
  executables unless explicitly requested.
- Modifying deployed Wine servers or running processes.
- Rewriting Git history or historical task records.
- Adding a Linux client, a new Linux build, or a new launcher.
- Changing gameplay, mod behavior or unrelated runtime dedicated features.

---

## Result / detailed summary

DONE 2026-12-20 on branch `task87-single-exe-target` (start commit `fdbceaa`).

- What happened: the unsupported Windows server-only `bo1zombies_dedicated.exe`
  target (Task 69) and native Linux ELF `bo1zombies_dedicated` target
  (Task 70/71) were removed, leaving one Windows target/output,
  `BO1Zombies.exe`, for the Windows client, Windows dedicated (`+set dedicated
  1`) and Wine dedicated. No replacement launcher or Linux build was added.
- Root cause / scope: the Task 69 second target, Task 70/71 Linux target and
  their compile-time guards (`BO1_DEDICATED`, `BO1_LINUX`) were build-only
  extras; the full exe already has the runtime dedicated/headless/Wine paths.
- Changes: `CMakeLists.txt` restored the single Windows target and adds a
  clear non-Windows configure `FATAL_ERROR` pointing at
  `docs/server/wine/README.md`; `cmake_files.cmake` target creation is
  unconditional; deleted `cmake/{dedicated_files,linux-i386,linux_dedicated,linux_files}.cmake`,
  `src/dedicated/*`, `src/linux/**`,
  `tools/{wsl-build-dedicated.sh,wsl-run-dedicated.sh,wsl-soak-server.sh,debian13-docker-test.sh}`,
  `examples/linux/server/*` (logrotate moved to `examples/wine/server/`).
  Removed only inactive `BO1_DEDICATED`/`BO1_LINUX` branches from the 38
  listed shared files, keeping the exact `BO1Zombies` compiled path, all
  runtime dedicated/Wine behavior (headless-Wine `b9bef96`/`ea0de8f`, Tasks
  17/75/78/79/83) and later shared fixes (Huffman, parser/VM, `com_bsp`) intact.
  The runtime emergency-log marker `BO1_DEDICATED` in `win_main.cpp` is kept.
  Updated `COMPILING.md`, `docs/server/wine/README.md`,
  `docs/server/linux/README.md` (pointer), `docs/anim-stall-debugging.md`,
  `examples/README.md`, `tools/soak10-headed.ps1`, `tools/soak10.ps1`,
  `tools/soak10-matrix.ps1`; historical task docs/specs/PROGRESS/handoff
  history untouched.
- Validation: fresh Windows configure (exit 0) shows only `BO1Zombies` as
  application target with no `bo1zombies_dedicated` project; Release build in
  existing `build-dist` reconfigured/built exit 0 with 0 warnings/errors,
  `BO1Zombies.exe` 11,853,312 B SHA-256
  `419C815DB5C5D303AB8080F7CD38A405CE622D5DF21C595859D96526DBAD3B25`
  (`BO1Zombies.pdb` produced); generated project confirms Profile maps to
  `BO1Zombies_profile`; WSL Ubuntu 24.04 CMake configure exits 1 with the
  explicit Windows-only/Wine message; active grep audit leaves only
  `win_main.cpp:331` `BO1_DEDICATED` log string; normal client smoke loaded
  `zombie_cod5_prototype` and exited 0 with 0 `Com_ERROR`/asserts; Windows
  dedicated smoke (port 29487, `+set dedicated 1 +set bo1_headless 1` runtime
  stdin console) bound UDP 127.0.0.1:29487, answered `status`, quit cleanly
  (exit 0, `ShutdownGame (1)`, 0 `Com_ERROR`/asserts). Wine runtime was not
  available locally (no `wine`/`wine64` on Windows or in WSL) and was not run;
  no production server/LXC/UDP 29000/PID 88 was touched. Full write-up and
  evidence paths: `docs/task87-single-exe-target.md`,
  `%TEMP%\opencode\task87\`.
- Limitations: Wine runtime not re-executed here; Profile mapping verified
  from the generated project, not built; soak scripts updated and
  PowerShell-parsed but not re-run as full 10-player soaks; old untracked
  build artifacts were left in place per deletion rules/task scope. See
  `docs/task87-single-exe-target.md`.
