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

## Build

Requirements (all present on the build machine):

- Visual Studio 2022 (MSVC 19.44) — developer prompt:
  `C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat`
- CMake >= 3.16
- DirectX SDK (June 2010): `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)`
- Game data: `C:\Users\Dell\Downloads\pluto_t5_full_game` (`main\`, `zone\`, DLLs)

```
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

Run: `setup.ps1` points the exe at the game data (`-GameDir C:\Users\Dell\Downloads\pluto_t5_full_game`),
then `Play.bat`.

## Do not edit

- `C:\Users\Dell\Downloads\Call of Duty - Black Ops PC Server` — PDB files
- `C:\Users\Dell\Downloads\pluto_t5_full_game` — game files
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
