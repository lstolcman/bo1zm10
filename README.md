# bo1zm10 — BO1 Zombies co-op, 10 players

Native Windows build of the decompiled *Call of Duty: Black Ops* Zombies engine, extended
from the stock 4-player co-op to **10 players**, played over LAN against a listen or
dedicated server.

The engine code is a copy of [`bo1-zombies-decompiled`](https://github.com/micycle1/bo1-zombies-decompiled)
(see `PLAN.md` for how it relates to the web build). All work for this project happens
in this repo; the reference repos are not modified.

## Task list

1. Compile the game — make `BO1Zombies.exe` work.
2. Make stock 4-player zombies co-op work (LAN: host + `connect`).
3. Make 10-player zombies co-op work.

Details: [`PLAN.md`](PLAN.md). Session handoff: [`handoff.md`](handoff.md).
Mods: [`mods/README.md`](mods/README.md) — what every mod does, its dvars, and how
`fs_mods` / `mods/_stack` load them.

## Build

Requirements (all present on the build machine):

- Visual Studio 2022 (MSVC 19.44) — developer prompt:
  `C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat`
- CMake >= 3.16
- DirectX SDK (June 2010): `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)`
- Game data: `C:\dev\projects\github\pluto_t5_full_game` (`main\`, `zone\`, DLLs)

```
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

Run: `setup.ps1` points the exe at the game data (`-GameDir C:\dev\projects\github\pluto_t5_full_game`),
then `Play.bat`.

## Requirements (running)

Windows 10 (every build, 1507 through 22H2) or Windows 11, 32-bit or 64-bit. The exe is
32-bit and imports no component newer than Windows 10 RTM.

Nothing has to be installed. The Release build is `/MD`, so these DLLs must travel beside
`BO1Zombies.exe`; without them the exe does not start on any Windows version:

- `msvcp140.dll`, `vcruntime140.dll` — MSVC 14.44 CRT (no `vc_redist` install needed)
- `d3dx9_43.dll` — DirectX 9 June 2010 runtime, not a Windows component
- `binkw32.dll`, `steam_api.dll`, `Steam.dll`, `steamclient.dll`, `tier0_s.dll`, `vstdlib_s.dll`
- `xinput1_3.dll` — ships with Windows 8+; the bundled copy is a fallback

Provided by Windows, never ship them: `ucrtbase.dll` and the `api-ms-win-crt-*` API sets,
`d3d9`, `dsound`, `winmm`, `ws2_32`, `kernel32`, `user32`, `gdi32`, `shell32`, `ole32`, plus
`dbghelp`, `ddraw` and `imm32`, which are loaded at runtime. `msvcrt.dll` is the legacy OS CRT
and is also always present.

Also required:

- Game data — `main\`, `zone\` and the engine DLLs from `pluto_t5_full_game`, wired up by
  `setup.ps1 -GameDir`
- `localization.txt`

Not required to run: `BO1Zombies.pdb`, `.iobj`, `.ipdb` (crash symbolication only). A Debug
build uses the debug CRT (`msvcp140d` etc.) and only runs on a machine with the toolset.

## Do not edit

- `C:\dev\projects\github\Call of Duty - Black Ops PC Server` — PDB files
- `C:\dev\projects\github\pluto_t5_full_game` — game files
- `C:\dev\projects\github\bo1z-mp`, `C:\dev\projects\github\bo1-zombies-decompiled`,
  `C:\dev\projects\github\KisakBlack` — reference repos

## Credits

- **Activision Publishing / Treyarch** — *Call of Duty: Black Ops* (2010), the original game.
- **SwagSoftware / KisakBlack** (https://github.com/SwagSoftware/KisakBlack) — open-source
  reimplementation of the BLOPS engine; the code base this project descends from. GPLv3.
- **micycle1 / bo1-zombies-decompiled** (https://github.com/micycle1/bo1-zombies-decompiled) —
  the decompiled BO1 Zombies engine this repo copies; engine source reference
  https://github.com/MisaDev4/bo1-zombies-decompiled.
- **bo1z-mp** (local repo) — the web co-op patch set for the Kisak Black browser build;
  reference for what co-op exercises, and the source of the `kbcoop` late-join GSC mod.
- **PJayB/jk3src**, **voron00/CoD2rev_Server**, **shiversoftdev/BO3Enhanced** — upstream
  references used by KisakBlack (per its credits).
- **RAD Game Tools** — Bink video library.

## License

GNU General Public License v3 (see `LICENSE`) — the license of the upstream code base.
Game assets in `pluto_t5_full_game` remain Activision's; they are referenced, not included.
