# Task 69 - dedicated server as a separate Windows executable

Status: DONE (2026-12-05)

Branch: `69-70-dedicated-server` (one branch for tasks 69 and 70, multiple commits)

## Goal

Build `bo1zombies_dedicated.exe` as a **second** executable from a dedicated-only
source list: no renderer, no DirectX, no audio backend, no input backend, no game
window. `BO1Zombies.exe -dedicated` keeps working exactly as today, and the normal
client build is byte-for-byte unaffected in behaviour.

This is the prerequisite for task 70 (the same dedicated target compiled for
Linux, 32-bit, under WSL). Task 69 does not touch Linux and copies no game assets.

## Decisions (fixed by the plan review)

| Area | Decision |
|---|---|
| Source selection | Plain CMake **whitelist** in a new `cmake/dedicated_files.cmake`, assembled from the existing group variables in `cmake_files.cmake` (ET:Legacy `ETLBuildServer.cmake` style). `cmake_files.cmake` itself is not edited. |
| Target | `add_executable(bo1zombies_dedicated ...)` with `WIN32_EXECUTABLE FALSE` (console subsystem, CRT looks for `main`), same per-config output directory as the client. |
| Define | `BO1_DEDICATED` plus the existing `WIN32 _CONSOLE BO1_MP _CRT_SECURE_NO_WARNINGS _WINSOCK_NO_DEPRECATED_NO_WARNINGS`, `NDEBUG` for non-Debug, `CURL_STATICLIB`. With `BO1_DEDICATED`, `IsDedicatedServer()` is compile-time true and `DEFAULT_CFG` is `default_dedicated.cfg`. |
| Entry point | New `src/dedicated/dedicated_main.cpp`: `main()` reconstructs the raw command line tail from `GetCommandLineA()` and calls the existing `WinMain`. `src/win32/win_main.cpp` is not refactored. |
| Missing symbols | Null layer first (`src/dedicated/dedicated_null.cpp`): real no-op implementations that mean "the client/renderer/audio is absent", each with a comment why. `src/dedicated/dedicated_stubs.cpp` only for leftovers the linker reports; it should end up tiny or empty. No blanket `.S`, no `Com_Error` where a no-op is correct. |
| Renderer | Zero `gfx_d3d` TUs. `DB_LoadGraphicsAssetsForPC` already lives in `database/db_registry.cpp`; `R_MakeDedicated`/`SetGfxConfig`/`R_RegisterDvars` are supplied by the null layer if the dedicated path still calls them. |
| Links | `ws2_32`, static `libcurl`, `shell32 ole32 advapi32 psapi comctl32 user32 gdi32`; `winmm` only if the linker proves it. **No** `d3d9 dxguid d3dx9 dsound xinput xapobase dxerr binkw32 nvapi steam_api libvpx`. |
| Console | Keep the task68 Win32 console window on Windows, but `Sys_ConsoleInput` must also read a redirected stdin (pipe) so unattended runs can drive `status`/`quit` without focus or keystrokes. A small `#ifdef BO1_DEDICATED` fallback in `win_syscon.cpp` is allowed and expected. |
| Scope guard | Files outside `src/dedicated/` may change only when the linker/behaviour requires it, and every such edit is listed in the doc. Client target compile/link flags must not change. |

## What to build

1. `cmake/dedicated_files.cmake` - whitelist. Start from the server-side groups
   (`BGAME, CLIENTSCRIPT, COMMON, DATABASE, GAME, GAME_MP, GAME_SP, IK, PHYSICS,
   QCOMMON, RAGDOLL, SERVER, SERVER_MP, TURRET, UNIVERSAL, XANIM, ZLIB, MINILZO,
   LIBS, TL_*`), plus the individual files the dedicated path needs from
   `CLIENT_MP` (`g_client_mp.cpp`, `sv_client_mp.cpp`), from `WIN32`
   (`win_main, win_common, win_shared, win_localize, win_net, win_syscon,
   win_tasks, win_workercmds, win_mini_dumper, win_splash, win_wndproc`), from
   `SOUND` only what the server actually references, and from `LIVE` only what
   the linker demands. Exclude every renderer/audio/input/UI/cgame/demo/bink/
   video/Steam/Tracy/voice/monkey/NVAPI/DXSDK TU and every `steam_api` link.
2. `CMakeLists.txt` - new option `BO1_BUILD_DEDICATED` (default ON), include the
   new file, declare the target with the same includes/defines as the client
   (minus the DXSDK include directory), the reduced link set, `/machine:x86`,
   `/DYNAMICBASE:NO /LARGEADDRESSAWARE /DEBUG`, `/ignore:4099`, `/d1trimfile`,
   `/PDBALTPATH`, and the same `bo1_build_info` dependency. Reuse `copy_mods` and
   `copy_base_data` only if the dedicated target needs them in its own folder.
3. `src/dedicated/dedicated_main.cpp` - `main()` wrapper described above. Log one
   line naming the dedicated build so the log proves which exe ran.
4. `src/dedicated/dedicated_null.cpp` (+ `dedicated_stubs.cpp` if needed) - the
   null client/renderer/audio/input surface, added only as required.
5. `dist/game/bo1zombies_dedicated.exe` - copy of the Release binary for the
   acceptance run; do not commit the binary.
6. `docs/task69-dedicated-exe.md`, `dev/tasks/README.md` row, `COMPILING.md`
   paragraph: how to build and run the new exe (including the piped-stdin form).

## Acceptance

- `cmake --build build --config Release --target bo1zombies_dedicated` exits 0.
- `dumpbin /dependents` on the produced exe lists **none** of `d3d9.dll`,
  `d3dx9*.dll`, `dinput8.dll`, `dsound.dll`, `xinput*.dll`, `binkw32.dll`,
  `steam_api*.dll`, `nvapi*.dll`.
- Unattended run, no keyboard and no focus:
  `bo1zombies_dedicated.exe +set fs_b <game data> +set fs_h <temp home> +exec dedicated.cfg`
  with stdin/stdout redirected; wait for the map-load line, write `status\n`,
  then `quit\n`; process exits 0.
- The log shows the dedicated banner, `net_port 29000`, `sv_maxclients 4`, and a
  completed `zombie_theater` load. No `Com_ERROR`, no assert, no window opened by
  a renderer.
- `BO1Zombies` (client) and `BO1Zombies -dedicated` still build and pass the
  existing headless smoke (headless client + dedicated, loopback) - the same
  assertions the last green task used.
- Record exe size, SHA-256, banner line and every log path under
  `%TEMP%\opencode\t69\` in the task result.

## Out of scope

Linux (task 70), game-asset copying, client behaviour changes, release
packaging, 64-bit.

---

## Result / detailed summary

Done. Full write-up: `docs/task69-dedicated-exe.md`.

- `bo1zombies_dedicated.exe` builds from `cmake/dedicated_files.cmake`; Release
  5,142,016 B, SHA-256 `B59DEA82CEC2E4EF67480818BC469142D060D987B4A7D3652F01AAD04E23AE43`.
- `dumpbin /dependents` lists no `d3d9`, `d3dx9`, `dinput8`, `dsound`, `xinput`,
  `binkw32`, `steam_api` or `nvapi` DLL.
- Unattended pipe run on `zombie_theater` (port 29000, `sv_maxclients 4`) exits 0
  after `status` and `quit`; banner, port, map load, status header, no
  `Com_ERROR`/assert. A second 60 s idle run also exits 0.
- Client `BO1Zombies` still builds; headless client + dedicated loopback smoke:
  both exit 0, client reaches `CL_InitCGame: 21.88 s` and `CA_ACTIVE`.
- Deviations: the DXSDK Include path is compile-only (shared headers include
  `XAPOBase.h`); `ui/ui_playlists.cpp`, `win_configure.cpp` and
  `win_crashdump.cpp` are included as server/data TUs; `com_expressions_eval.cpp`
  is replaced by a no-op map function. All out-of-`src/dedicated/` edits are
  listed in the doc and are `BO1_DEDICATED`-guarded.

