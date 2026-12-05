# Task 69 — dedicated server as a separate Windows executable

**Status: DONE (2026-12-05).** Branch `69-70-dedicated-server`. The second target
`bo1zombies_dedicated.exe` builds from a dedicated-only whitelist and links no
renderer, audio, input, UI, cgame, demo, Bink, video, Steam, Tracy, voice, NVAPI or
DirectX library. `BO1Zombies.exe -dedicated` is unchanged. The acceptance pipe run,
the 60-second idle run, the client build and the headless client + dedicated smoke
all pass.

## What was built

| piece | file | notes |
|---|---|---|
| source whitelist | `cmake/dedicated_files.cmake` | Plain CMake list built from the existing group variables in `cmake_files.cmake`; that file is not edited. |
| target | `CMakeLists.txt` | `option(BO1_BUILD_DEDICATED ... ON)`, target `bo1zombies_dedicated`, `WIN32_EXECUTABLE FALSE`, `BO1_DEDICATED`, `CURL_STATICLIB`, reduced links, same `/machine:x86`, `/DYNAMICBASE:NO /LARGEADDRESSAWARE /DEBUG`, `/ignore:4099`, `/d1trimfile`, `/PDBALTPATH`, `bo1_build_info` dependency. |
| entry point | `src/dedicated/dedicated_main.cpp` | `main()` rebuilds the raw command-line tail from `GetCommandLineA()` (skip argv[0], honour quotes), prints one banner line naming the dedicated build, and calls the existing `WinMain` in `src/win32/win_main.h`. |
| null client surface | `src/dedicated/dedicated_null.cpp` | Real no-ops (or zero/empty answers) for the client/renderer/audio/input/Steam/con-sole/MJPEG functions the shared server path reaches, each with a comment why the subsystem is absent. Also the server-side pieces the client build gets from `client_mp/cl_main_mp.cpp`: `CL_InitDedicated`, the `svs.clients` allocation, `CL_InitOnceForAllClients`, `Con_Restricted_AddBuf`, `R_RegisterDvars`. |
| typed leftover stubs | `src/dedicated/dedicated_stubs.cpp` | 492 function definitions and 125 global definitions, generated once from the linker error list and kept typed by the owning headers. This is large because the shared game code calls the client/renderer API directly from live server functions; it is not a blanket assembly stub and it does not call `Com_Error`. |

## Build

From an **x86** VS 2022 developer prompt, with `UseEnv=true` (see `COMPILING.md`):

```
cmake -S . -B build-dist -G "Visual Studio 17 2022" -A Win32 ^
  -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"
cmake --build build-dist --config Release --target bo1zombies_dedicated
```

Output: `build-dist\Release\bo1zombies_dedicated.exe` (and `.pdb`). The client
`BO1Zombies` target is untouched and still builds.

### Deviations from the source-selection decision

- **DXSDK Include is on the compile line.** The shared game headers include
  `sound/snd.h` -> `snd_dsp.h` -> `snd_driver_xaudio2_dsp.h`, which includes
  `XAPOBase.h`/`XAudio2.h` from the June 2010 SDK. No DXSDK **library** is linked
  (see the `dumpbin` result below); the include path is compile-time only.
- **`ui/ui_playlists.cpp` is included.** It is playlist table parsing, not a menu
  or draw TU; the server's `UI_LoadArenas`/`UI_LoadMaps` path uses it. It is the
  only `ui/` translation unit in the whitelist.
- **`win_configure.cpp` and `win_crashdump.cpp` are included.** They are Win32
  TUs outside the spec's starting list: the first gives `sys_info` CPU/memory
  data (its Direct3D adapter probe is compiled out under `BO1_DEDICATED`), the
  second is the task16b/task67 crash bundle and upload. Neither creates a D3D
  device.
- **`com_expressions_eval.cpp` is removed** from the universal group: it is the
  457-entry UI menu expression evaluator. `Expression_MapIndexToFunction` is a
  no-op in `dedicated_null.cpp`; a dedicated server has no menus.
- **The null layer is large.** The linker needed 617 symbols from the shared
  `bgame`, `game`, `database`, `qcommon`, `universal`, `server` and `win32`
  translation units. Real server TUs were added where the code is server logic
  (`EffectsCore` state without the three draw files, `DynEntity`, `DDL`,
  `Stringed`, `Vehicle`, `Glass` server/shards, flame damage/aging, playlists).
  The rest are typed no-ops in `dedicated_stubs.cpp`; the client/renderer/UI
  API that a dedicated server cannot run is the only thing they implement.

## Runtime fixes outside `src/dedicated/`

Every edit below is guarded by `BO1_DEDICATED` (or `#ifndef BO1_DEDICATED`), so
the client compile is unchanged.

| file | change |
|---|---|
| `src/win32/win_main.cpp` | Guard the XAudio2/XAPO header and `SD_Xaudio2CanInit`; `PC_StartWithNoSounds` returns true; mirror `Sys_Print` to stdout when redirected; keep `SE_CONSOLE` events during `Sys_LoadingKeepAlive`; `I_strncpyz` size fix for console lines ("status" -> "statu", "quit" -> "qui"); do not register the headless UI/movie commands and skip the headless UI frame calls. |
| `src/win32/win_syscon.cpp` | `Sys_ConsoleInput` polls a redirected stdin pipe/file with `PeekNamedPipe` and returns one line at a time; the task68 window behaviour is unchanged when stdin is a console. |
| `src/win32/win_configure.cpp` | `Sys_DetectVideoCard` returns `"Dedicated server (no renderer)"` and never calls `Direct3DCreate9`. |
| `src/clientscript/cscr_parser.cpp` | The fastfile script source buffer is allocated with one extra byte and NUL-terminated (the lexer reads until NUL; the client relied on hunk padding). |
| `src/clientscript/cscr_yacc.cpp` | `ScriptParse` points `yyin` at `NUL` so the lexer's EOF `yyrestart(yyin)` does not block on the command pipe. |

## Acceptance

### Target build

`cmake --build build-dist --config Release --target bo1zombies_dedicated` exits 0.
Final Release exe:

- size **5,142,016 bytes**
- SHA-256 **B59DEA82CEC2E4EF67480818BC469142D060D987B4A7D3652F01AAD04E23AE43**
- banner: `bo1zombies_dedicated: BO1 4a84228-dirty 2026-12-05T17:23:02Z Release Win32 - dedicated server build (no renderer, no audio, no input, no DirectX)`

### `dumpbin /dependents`

Full output: `%TEMP%\opencode\t69\dependents-final.txt`. The import list is
`WS2_32.dll WINMM.dll SHELL32.dll ole32.dll ADVAPI32.dll USER32.dll GDI32.dll
bcrypt.dll CRYPT32.dll KERNEL32.dll MSVCP140.dll VCRUNTIME140.dll` plus the
`api-ms-win-crt-*` forwarders. **None** of `d3d9.dll`, `d3dx9*.dll`,
`dinput8.dll`, `dsound.dll`, `xinput*.dll`, `binkw32.dll`, `steam_api*.dll`,
`nvapi*.dll` is present.

### Unattended pipe run (the acceptance run)

Command, from `dist\game`, stdin/stdout/stderr redirected by a .NET process:

```
bo1zombies_dedicated.exe
  +set fs_b "C:/dev/projects/github/pluto_t5_full_game"
  +set fs_h "%TEMP%/opencode/t69/home"
  +set fs_cdpath "C:/dev/projects/github/pluto_t5_full_game"
  +set net_port 29000 +set sv_maxclients 4 +set com_maxclients 4
  +set logfile 2
  +set bo1_master_url1 "" +set bo1_master_url2 ""
  +set bo1_master_url3 "" +set bo1_master_url4 ""
  +exec dedicated.cfg
  +devmap zombie_theater
```

`dedicated.cfg` is created in `%TEMP%\opencode\t69\home\main\` (the fs_h home),
because `+exec` searches the game paths, not the exe's working directory. It sets
`net_port 29000`, `sv_maxclients 4`, `com_maxclients 4`, `logfile 2`.

The runner waits for the map-load line `Server: zombie_theater`, then for the
post-init `Working directory:` line, writes `status\n`, waits for the
`map: zombie_theater` status header, then writes `quit\n`. Result:

- exit code **0**, 9 s
- banner line at stdout line 1
- `Opening IP socket: localhost:29000` (stdout 6119)
- `Server: zombie_theater` (stdout 6614) and `Loaded fastfile 'zombie_theater' in 422 ms`
- `bo1_getplayers n=0 max=32 sv_maxclients=4` and `bo1_slots ... sv_maxclients=4`
- `map: zombie_theater` from `status` (stdout 8043), then the quit
- 0 `Com_ERROR`, 0 `BO1_HEADLESS ASSERT`

Logs: `%TEMP%\opencode\t69\run-stdout.log`, `run-status.log`,
`home\main\console_mp.log`. The master URLs are disabled for the LAN/offline run
(the HTA does the same); leaving them on made the first frame wait on the HTTPS
heartbeat for minutes in this environment.

### 60-second idle run

With `+set bo1_autoquit 60000` and no stdin commands: exit 0, no `Com_ERROR`, no
assert, `bo1_autoquit: 60004 ms after init; sv_running 1, mapname
'zombie_theater', level.time 64950`. Log `%TEMP%\opencode\t69\idle-stdout.log`.

### Regression: client build and headless smoke

- `cmake --build build-dist --config Release --target BO1Zombies` exits 0.
  `build-dist\Release\BO1Zombies.exe` is 11,783,168 bytes, built
  `2026-12-05 18:23:43`.
- Headless smoke with a temporary copy of `tools\headless.ps1` pinned to
  `build-dist\Release`: dedicated server `zombie_theater` on `127.0.0.1:29060`
  plus a `-Client` headless client on slot 1 connecting to it.
  - host exit **0** after 123 s, 0 visible windows, no WerFault
  - client exit **0** after 74 s, game window only on the private desktop,
    `CL_InitCGame: 21.88 seconds`, connection state **10 (CA_ACTIVE)**,
    `pm_type 0`, `hud 1`, no `Com_ERROR`/assert
  - host saw `Going from CS_CONNECTED to CS_CLIENTLOADING for Player 2`
  - logs `%TEMP%\opencode\t69\smoke-host.log`, `smoke-client.log`

## Files / evidence

- `cmake/dedicated_files.cmake`
- `src/dedicated/dedicated_main.cpp`, `dedicated_null.cpp`, `dedicated_stubs.cpp`
- `CMakeLists.txt` (new option and target), `COMPILING.md`
- `dev/tasks/task69-dedicated-exe/task69-dedicated-exe.md` result section,
  `dev/tasks/README.md` row
- `dist\game\bo1zombies_dedicated.exe` (staged copy, not committed)
- `%TEMP%\opencode\t69\dependents-final.txt`, `run-stdout.log`,
  `run-status.log`, `home\main\console_mp.log`, `idle-stdout.log`,
  `smoke-host.log`, `smoke-client.log`

## Limitations

- The typed stub layer is large (97 KB) because the decompiled shared game code
  calls the client/renderer/UI API directly. A later split of those call sites
  behind `#ifdef BO1_DEDICATED` would shrink it, but that is out of this task's
  scope.
- `sv_maxclients` is 4; `com_maxclients` becomes 32 because
  `sv_dedicatedmaxclients` (the allocation size) defaults to 32, exactly as in
  the existing client-as-dedicated path. `sv_maxclients` is the enforced limit.
- The status/quit pipe reader requires a **pipe or file** on stdin. A console
  window still uses the task68 `WM_CHAR` path.
- Three earlier failed acceptance attempts wrote crash reports to
  `Documents\BO1Zombies\crashdumps\` and uploaded them through the task67
  Worker (HTTP 201). They are not part of this commit and were not deleted.
- No gameplay soak: the 60 s idle run and the headless smoke prove the server
  stays up and accepts a client; a long zombie round on the dedicated exe is not
  covered here.
- Linux (task 70) is not touched.
- Update from task 70: the dedicated stub `Live_GetNecessaryBandwidth()` here
  returned 0, which made `SV_SendClientMessages` break before sending any
  snapshot. The smoke above used the headless `BO1Zombies.exe` host, so it did
  not exercise that stub. Task 70 changed the stub to return `band_dedicated`
  and rebuilt `bo1zombies_dedicated.exe`; a fresh Windows-dedicated client join
  is still not part of either task's recorded acceptance.
