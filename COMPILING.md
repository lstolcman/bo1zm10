# COMPILING.md — build requirements and steps

## Requirements

| requirement | details | on this machine |
|---|---|---|
| OS | Windows 10/11 x64 | ✓ Windows 10 (build 19044) |
| Visual Studio 2022 | Build Tools or Community, C++ workload, MSVC 19.44 (17.14) | ✓ `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools` (no Community install on this machine) |
| VS developer prompt | `<VS>\Common7\Tools\VsDevCmd.bat` (run `VsDevCmd.bat -arch=x86` before `cl`/`msbuild` from a shell) | ✓ `...\BuildTools\Common7\Tools\VsDevCmd.bat` |
| CMake | >= 3.18 | ✓ 4.5.1 |
| DirectX SDK (June 2010) | needs `Include\d3dx9.h`, `Include\xaudio2.h` and `Lib\x86\d3dx9.lib` (Debug: `d3dx9d.lib`). Install: https://www.microsoft.com/en-us/download/details.aspx?id=6812 | ✓ `C:\dev\software\Microsoft DirectX SDK (June 2010)` (extracted copy; the `Program Files (x86)` installer path is **not** present, so pass `-DDXSDK_DIR`) |
| Game data | a folder with `main\` (incl. `main\iw_00.iwd`), `zone\` (incl. `zone\Common`), `binkw32.dll`, `localization.txt` | ✓ `C:\dev\projects\github\pluto_t5_full_game` |
| PDBs (debugging only) | retail server PDBs, for symbol resolution | ✓ `C:\dev\projects\github\Call of Duty - Black Ops PC Server` |

Notes:

- The engine is **32-bit** (`CMAKE_GENERATOR_PLATFORM WIN32`), C++20.
- `libs/curl` is a **git submodule** of `https://github.com/curl/curl.git`, pinned to
  curl 8.13.0 (tag `curl-8_13_0`). A fresh clone needs
  `git submodule update --init libs/curl` before configuring; the build fails with
  "libs/curl is empty" if it is missing. The library is built static here (Schannel
  TLS, no zlib/PSL/SSH/HTTP2), and its licence is `libs/curl/COPYING`.
- `libs/7zip` is a **git submodule** of `https://github.com/ip7z/7zip.git`, pinned to
  tag `26.06`. `updater.exe` compiles the public-domain 7-Zip C decoder sources from
  `libs/7zip/C` (7z/LZMA/LZMA2 extraction only); fetch it with
  `git submodule update --init libs/curl libs/7zip`. See [`updater/README.md`](updater/README.md).
- **`localization.txt` does not have to sit next to the exe** (Task 20): `Win_InitLocalization` reads it from the
  working directory first, then from the game install (`fs_cdpath`, else `+set fs_cdpath` on the command line). The
  same fallback covers the optional `codlogo.bmp` syscon icon; `cod.bmp` is not read. A fresh release folder therefore
  needs no copy of any game file.
- MSVC 19.44 means the `gfx_d3d/rb_draw3d.cpp` `/Od` workaround in `CMakeLists.txt`
  (for the 19.43 c2.dll crash) does not trigger.
- CMake builds are configured for `Debug;Release;Profile` (Profile = Release + Tracy
  profiler, writes `BO1Zombies_profile.exe`).
- A configure-only test with this toolchain already succeeded (see `handoff.md`).

## Build steps

From the project dir (`C:\dev\projects\github\bo1zm10`), in an **x86** VS 2022 developer
prompt (`VsDevCmd.bat -arch=x86`) or a plain `cmd.exe` (`CMakeLists.txt` pins
`UseEnv=false` in the generated projects, so MSBuild finds the installed SDK itself):

```
git submodule update --init libs/curl
set UseEnv=true
cmake -S . -B build -G "Visual Studio 17 2022" -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"
cmake --build build --config Release
```

Both extra settings matter for a fresh build directory:

- `-DDXSDK_DIR=...` points at this machine's extracted June 2010 SDK. The
  `CMakeLists.txt` default (`C:/Program Files (x86)/Microsoft DirectX SDK (June 2010)`)
  does not exist here. Without the override the build fails in
  `src/sound/snd_driver_xaudio2.h` (`C3646 ... 'details'` and other
  `XAUDIO2_DEVICE_DETAILS` errors) because the Windows SDK `xaudio2.h` is picked up
  instead of the June 2010 one.
- `set UseEnv=true` in the `dist\_COMPILE_*.bat` scripts is kept for the old flow, but
  `CMakeLists.txt` sets `CMAKE_VS_GLOBALS "UseEnv=false"`: with `UseEnv=true` MSBuild
  takes `WindowsSdkDir` only from the prompt environment, so a plain `cmd.exe` without
  `VsDevCmd` failed with `MSB8036: Windows SDK 10.0.19041.0 not found` even though the
  SDK is installed under `Program Files (x86)\Windows Kits\10`. `UseEnv=false` lets
  MSBuild resolve the SDK, compiler and CRT from the registry and its own props in
  either prompt.

Output: `build\Release\BO1Zombies.exe` (+ `_profile.exe` for the Profile config).
The same `BO1Zombies.exe` is the only game executable: there is no separate
dedicated executable and no native Linux build.

### Dedicated server (`+set dedicated 1`)

Windows and Wine dedicated servers both run the same `BO1Zombies.exe` with
`+set dedicated 1`. A non-Windows CMake configure stops with a clear error
saying that only the Windows `BO1Zombies.exe` is built and that Linux servers
run it under Wine.

For a Windows dedicated server, pass `+set dedicated 1` and the usual paths.
The empty `bo1_master1`/`bo1_master2` values disable the UDP master heartbeats
so a LAN/offline server does not send them:

```
build\Release\BO1Zombies.exe ^
  +set dedicated 1 ^
  +set fs_basepath "<game data folder>" ^
  +set fs_homepath "%TEMP%\bo1-dedicated-home" ^
  +set fs_cdpath "<game data folder>" ^
  +set net_port 29000 +set sv_maxclients 4 ^
  +set bo1_master1 "" +set bo1_master2 "" ^
  +exec dedicated.cfg +devmap zombie_theater
```

`dedicated.cfg` is read from the game paths (`fs_homepath\main\dedicated.cfg` works), not
from the exe's folder. Interactive Windows dedicated launches create the Task 68
console window; when there is no console window (Wine without X11/Xvfb, a service
session, `+set bo1_headless 1`, or a redirected/pipe/FIFO stdin run),
`Sys_ConsoleInput` reads one console line per frame, so an unattended run can
write `status` and then `quit` without a keyboard. See
`docs/server/wine/README.md` for the Linux dedicated deployment (same
`BO1Zombies.exe` under Wine: packages, prefix, layout, systemd units, console
input and verification).


## Running

```
powershell -NoProfile -ExecutionPolicy Bypass -File setup.ps1 -GameDir "C:\dev\projects\github\pluto_t5_full_game"
Play.bat
```

`setup.ps1` records the game dir in `gamedir.txt` (git-ignored) and copies the engine
DLLs into `build\Release`. For another build directory, pass `-OutDir` (relative to
the repo root, or absolute), e.g. `setup.ps1 -GameDir "..." -OutDir "build-koledzy\Release"`;
the dist launchers in `dist\` already point at that folder. The game reads
`main\`/`zone\`/`main\video` from the game dir via `+set fs_cdpath` — the install is
only ever read, never copied. To undo: delete `gamedir.txt`.

## Useful launch lines

- Solo zombies (main menu): `Play.bat`
- `bo1_zombies` **defaults to 1** (2026-11-26): a bare launch boots the SP front end
  and the zombie maps, so `+set bo1_zombies 1` is optional. `+set bo1_zombies 0`
  selects the MP half (MP zones, `config_mp.cfg`, MP menus) and is required for MP
  runs; `tools\headless.ps1` pins it when `-Zombies` is not passed.
- Straight to a map: append `+devmap zombie_pentagon` (see `Play.bat` for the base
  `+set` line: `fs_basepath`/`fs_homepath`, `fs_cdpath`, ...). The old retail
  names `fs_b`/`fs_h` are no longer read.
- Client connect: `+connect <host-ip>` (default port 29000)
- Headless/listen servers: `tools/headless.ps1` (private desktops, per-slot ports
  29060+100*slot; `-Client` = listen server + hidden local client, without it =
  dedicated server)

## Troubleshooting

- **`MSB8036: Windows SDK 10.0.19041.0 not found`** from a plain `cmd.exe` — caused by
  `UseEnv=true` (the scripts set it) making MSBuild take `WindowsSdkDir` only from the
  prompt environment. `CMakeLists.txt` now pins `CMAKE_VS_GLOBALS "UseEnv=false"` so the
  generated projects resolve the SDK from the registry; reconfigure once to regenerate
  them. `C1083: cannot open include file: 'stdio.h'` / `LNK1104: cannot open file
  'ucrtd.lib'` has the same root cause.
- **`C3646: 'details': unknown override specifier` / `XAUDIO2_DEVICE_DETAILS` in
  `src/sound/snd_driver_xaudio2.h`** — `-DDXSDK_DIR` did not point at the June 2010 SDK,
  so the Windows SDK `xaudio2.h` was used. Re-run the configure command with the correct
  `-DDXSDK_DIR` (this machine: `C:/dev/software/Microsoft DirectX SDK (June 2010)`).
- **CMake: "DirectX SDK (June 2010) not found"** — pass `-DDXSDK_DIR=` with the SDK root.
- **`libs/curl is empty`** — the curl submodule is not initialized:
  `git submodule update --init libs/curl`.
- **DLL error on launch** — run `setup.ps1` (copies `binkw32.dll`, Steam DLLs next to the exe).
  `localization.txt`/`codlogo.bmp` are optional there: they are read from the game install when missing (Task 20).
- **Can't connect to the server / `net_port` already in use** — check `net_ip`/`net_port`.
  A dedicated server (`+set dedicated 1`) binds exactly `net_port`
  and fails hard with `NET_OpenIP: Couldn't allocate dedicated server IP port <port>.`
  (non-zero exit, no `net_port + 1` fallback) when the port is busy. Non-dedicated clients
  and listen hosts still scan `net_port` through `net_port + 15` for a free port.
  On an interactive Windows dedicated launch the Task 68 console window stays open with
  the normal steady title and the fatal error block until the user explicitly closes the
  window with its close button (X) (keys, characters and mouse clicks inside the console
  are ignored); redirected/pipe/FIFO, headless, service-session and Wine runs print the
  error and exit 2 immediately.
- **Non-Windows CMake configure fails** — expected: `BO1Zombies.exe` is a Windows-only
  32-bit build. Linux dedicated servers run the same `BO1Zombies.exe` under Wine; see
  `docs/server/wine/README.md`.
- **Steam auth** — without a running Steam client the exe is ticketless
  (`g_steamInitialized` 0); server and clients must both run without Steam.
