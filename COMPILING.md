# COMPILING.md — build requirements and steps

## Requirements

| requirement | details | on this machine |
|---|---|---|
| OS | Windows 10/11 x64 | ✓ Windows 10 (build 19044) |
| Visual Studio 2022 | Build Tools or Community, C++ workload, MSVC 19.44 (17.14) | ✓ `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools` (no Community install on this machine) |
| VS developer prompt | `<VS>\Common7\Tools\VsDevCmd.bat` (run `VsDevCmd.bat -arch=x86` before `cl`/`msbuild` from a shell) | ✓ `...\BuildTools\Common7\Tools\VsDevCmd.bat` |
| CMake | >= 3.16 | ✓ 4.4.4 |
| DirectX SDK (June 2010) | needs `Include\d3dx9.h` and `Lib\x86\d3dx9.lib` (Debug: `d3dx9d.lib`). Install: https://www.microsoft.com/en-us/download/details.aspx?id=6812 | ✓ `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)` (both files verified) |
| Game data | a folder with `main\` (incl. `main\iw_00.iwd`), `zone\` (incl. `zone\Common`), `binkw32.dll`, `localization.txt` | ✓ `C:\dev\projects\github\pluto_t5_full_game` |
| PDBs (debugging only) | retail server PDBs, for symbol resolution | ✓ `C:\dev\projects\github\Call of Duty - Black Ops PC Server` |

Notes:

- The engine is **32-bit** (`CMAKE_GENERATOR_PLATFORM WIN32`), C++20.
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

From the project dir (`C:\dev\projects\github\bo1zm10`):

```
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

If the build stops with `C1083: cannot open include file: 'stdio.h'`, the MSBuild
include path is wrong (the 64-bit Windows SDK registry root
`HKLM\SOFTWARE\Microsoft\Windows Kits\Installed Roots\KitsRoot10` points at a
missing folder on this machine: `C:\Program Files\Windows Kits\10\`, while the
SDK is under `Program Files (x86)`). Build from a `VsDevCmd -arch=x86` prompt with
the environment's include paths:

```
cmake --build build --config Release -- /p:UseEnv=true
```

The `DXSDK_DIR` cache variable defaults to the installed SDK path; pass
`-DDXSDK_DIR=<dir>` only for an extracted copy.

Output: `build\Release\BO1Zombies.exe` (+ `_profile.exe` for the Profile config).

## Running

```
powershell -NoProfile -ExecutionPolicy Bypass -File setup.ps1 -GameDir "C:\dev\projects\github\pluto_t5_full_game"
Play.bat
```

`setup.ps1` records the game dir in `gamedir.txt` (git-ignored) and copies the engine
DLLs into `build\Release`. The game reads `main\`/`zone\`/`main\video` from the game
dir via `+set fs_cdpath` — the install is only ever read, never copied. To undo:
delete `gamedir.txt`.

## Useful launch lines

- Solo zombies (main menu): `Play.bat`
- `bo1_zombies` **defaults to 1** (2026-11-26): a bare launch boots the SP front end
  and the zombie maps, so `+set bo1_zombies 1` is optional. `+set bo1_zombies 0`
  selects the MP half (MP zones, `config_mp.cfg`, MP menus) and is required for MP
  runs; `tools\headless.ps1` pins it when `-Zombies` is not passed.
- Straight to a map: append `+devmap zombie_pentagon` (see `Play.bat` for the base
  `+set` line: `fs_b`/`fs_h`, `fs_cdpath`, ...)
- Client connect: `+connect <host-ip>` (default port 3074)
- Headless/listen servers: `tools/headless.ps1` (private desktops, per-slot ports
  29060+100*slot; `-Client` = listen server + hidden local client, without it =
  dedicated server)

## Troubleshooting

- **CMake: "DirectX SDK (June 2010) not found"** — pass `-DDXSDK_DIR=` with the SDK root.
- **DLL error on launch** — run `setup.ps1` (copies `binkw32.dll`, Steam DLLs next to the exe).
  `localization.txt`/`codlogo.bmp` are optional there: they are read from the game install when missing (Task 20).
- **Can't connect to the server** — check `net_ip`/`net_port` (the server increments
  the port if busy, the client won't).
- **Steam auth** — without a running Steam client the exe is ticketless
  (`g_steamInitialized` 0); server and clients must both run without Steam.
