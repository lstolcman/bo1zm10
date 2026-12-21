# bo1zm10 — BO1 Zombies co-op, 10 players

Custom *Call of Duty: Black Ops* Zombies engine for Windows with **10-player**
zombie co-op support, played over LAN against a listen or dedicated server.

## Task list

1. Compile the game — make `BO1Zombies.exe` work.
2. Make stock 4-player zombies co-op work (LAN: host + `connect`).
3. Make 10-player zombies co-op work.

Details: [`PLAN.md`](PLAN.md). Session handoff: [`handoff.md`](handoff.md).
Mods: [`mods/README.md`](mods/README.md) — what every mod does, its dvars, and how
`fs_mods` / `mods/_stack` load them.

## Build

Requirements (all present on the build machine):

- Visual Studio 2022 **Build Tools** (MSVC 19.44) — use the *x86 Native Tools Command
  Prompt for VS 2022*, or run
  `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat -arch=x86`
- CMake >= 3.18
- DirectX SDK (June 2010) at `C:\dev\software\Microsoft DirectX SDK (June 2010)`
- Game data: (`main\`, `zone\`, DLLs)

`libs/curl` is a git submodule (curl 8.13.0, used by the non-blocking HTTPS client).
A fresh clone must initialize it once; its licence is `libs/curl/COPYING`:

```
git submodule update --init libs/curl
```

From a 32-bit VS 2022 developer prompt, in the project dir:

```
set UseEnv=true
cmake -S . -B build -G "Visual Studio 17 2022" -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"
cmake --build build --config Release
```

Both extra settings are required on this machine, for configure *and* build:

- `set UseEnv=true` — the 64-bit Windows SDK registry entry
  (`HKLM\SOFTWARE\Microsoft\Windows Kits\Installed Roots\KitsRoot10`) points at
  `C:\Program Files\Windows Kits\10\`, which has no `Include\` or `Lib\`. Without it
  MSBuild ignores the developer prompt's `INCLUDE`/`LIB` and fails with
  `C1083: cannot open include file: 'stdio.h'` (and CMake's compiler check with
  `LNK1104: cannot open file 'ucrtd.lib'`).
- `-DDXSDK_DIR=...` — `CMakeLists.txt` defaults to the `Program Files (x86)` installer
  path, which does not exist here. Without it the build fails in
  `src/sound/snd_driver_xaudio2.h` with `C3646 ... 'details'` /
  `XAUDIO2_DEVICE_DETAILS` errors, because the Windows SDK `xaudio2.h` is used instead
  of the June 2010 one.

Details and troubleshooting: [`COMPILING.md`](COMPILING.md).

Or use the one-shot scripts in `dist\`: `dist\_COMPILE_RELEASE.bat` builds `build-dist\Release`,
`dist\_COMPILE_DEBUG.bat` builds `build-dist\Debug`, and both then copy the runnable set — exe, PDB,
engine DLLs, DirectX / VC++ runtimes, `localization.txt` — into `dist\game` (git-ignored).
`dist\_CLEAN.bat` removes `build-dist\` and `dist\game\` again (it asks first; `-n` only lists them).
See [`dist/COMPILING.md`](dist/COMPILING.md) for the steps and for using a Debug build.

Run: `setup.ps1` points the exe at the game data (e.g. `-GameDir C:\games\bo1\pluto_t5_full_game`),
then `Play.bat`. The launchers in `dist\` (`Server Host DEDICATED INTERNET.hta`,
`Server Host DEDICATED LAN.hta`, `Server Join via IP.hta`, `Join server DEBUG.hta`)
do the same job with panels; set their **Game folder** to the build you want to run — `dist\game` for a
build made by the two scripts, or `build-dist\Release` once `setup.ps1` has populated that folder.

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

- Game data — `main\`, `zone\` and the engine DLLs, wired up by
  `setup.ps1 -GameDir`
- `localization.txt`

Not required to run: `BO1Zombies.pdb`, `.iobj`, `.ipdb` (crash symbolication only). A Debug
build uses the debug CRT (`msvcp140d` etc.) and only runs on a machine with the toolset.

## Cheats and debug commands

Cheats are server-side and are meant for local testing/debugging only. `sv_cheats` defaults to `1` on this server; if a command answers `GAME_CHEATSNOTENABLED` or `/sv_cheats 1` does not stick mid-game, launch with `+set sv_cheats 1` before `+devmap`. Open the in-game console with the grave key (`` ` ``, above Tab), type the command and press Enter. Most cheat commands require you to be alive/spawned; unknown or not-loaded `/give` names are ignored and logged as `bo1_cheat: give <name> ignored (weapon not loaded)` instead of giving an invalid weapon index (for example `ray_gun_upgraded_zm` on `zombie_cod5_prototype`, where that weapon is not in the map's loaded weapon table). `/cmdlist` lists registered console commands and `/dvarlist` lists dvars.

### Cheat commands (stock and debug additions)

| Command | Effect |
|---|---|
| `/god` | Toggle invincibility (`FL_GODMODE`); also accepted before the first spawn for a connected client. |
| `/demigod` | Toggle demi-god mode. |
| `/notarget` | Toggle: zombies and AI ignore you. |
| `/noclip` | Toggle: fly through geometry. |
| `/ufo` | Toggle: UFO/free-fly movement. |
| `/kill` | Kill yourself (useful to test death/restart after `/god`). |
| `/give health [amount]` | No amount restores full max health; `amount` adds health. |
| `/give weapons` | Give all weapons the player can carry. |
| `/give ammo [amount]` | No amount refills all held weapons; `amount` adds that much ammo to the current weapon. |
| `/give allammo <amount>` | Add `amount` ammo to every held weapon (an amount is required). |
| `/give all` | Give all weapons, ammo and full health. |
| `/give <weapon/item>` | Give one weapon or item by asset name, but only if it is already loaded for the current map; not-loaded names are rejected with `bo1_cheat: give ... ignored (weapon not loaded)` (this stops a missing client weapon definition from crashing the game). Confirmed names in this port include `ray_gun_zm` (Ray Gun), `thundergun_zm`, `claymore_zm`, `zombie_cymbal_monkey`, `zombie_thompson`, `m14_zm`, `m1911_upgraded_zm`, `m16_gl_upgraded_zm`, `gl_m16_upgraded_zm` (availability depends on the map). Use `/give all` if unsure of an asset name. |
| `/take health/weapons/ammo/all [amount]` | Remove the matching health, weapons or ammo (the chat-command equivalent of the script-only `takeallweapons` builtin). |
| `/player_sustainAmmo 1` | Firing does not decrease clip ammo; `0` restores normal ammo use. |
| `/give points <amount>` | **Zombie debug:** add `<amount>` points (money). `/give money <amount>` is an alias; `points`, `money`, `cash` and `score` default to 1000 when no amount is given. Calls the stock `maps/_zombiemode_score::add_to_player_score`, so the HUD, scoreboard and end stats update normally. Logs `bo1_cheat: give points ...` to `console_mp.log`. |
| `/killallzombies` | **Zombie debug:** kill every live hostile AI actor in the current wave (zombies and zombie dogs; the round enemy if present). Uses normal lethal damage credited to you, so round counting and score callbacks run. Logs `bo1_cheat: killallzombies killed N zombies`. Aliases: `/killzombies`, `/give killallzombies`. |

Example debug launch addition:

```
+set sv_cheats 1 +devmap zombie_coast
```

Then in the console:

```
/give points 5000
/give money 250
/killallzombies
/give ray_gun_zm
```

`/give points` and `/killallzombies` log `bo1_cheat:` lines in `console_mp.log`; they are the quickest way to confirm the command was handled.

### Other debug commands

| Command | Effect |
|---|---|
| `/where` | Print your current position. |
| `/setviewpos x y z yaw [pitch]` | Teleport to a position and view angle (cheat protected). |
| `/entitycount` | Print the server entity count (with `sv_cheats 1`). |
| `/printentities` | Dump server entities to the console/log. |
| `/ai ...` | AI debugging command (cheat protected). |
| `/visionsetnaked <name> <duration>` / `/visionsetnight <name> <duration>` | Test vision sets. |
| `/follownext` / `/followprev` | Cycle spectator targets. |
| `/bo1_quickrestart` | Server restart shortcut (the same path as R after game over). |
| `/cmdlist`, `/dvarlist` | List registered commands / dvars. |
| `cg_drawFPS 1; cg_drawBudgets 2` | FPS and asset pool overlay; see "Debug overlay" below. |

## Debug overlay (FPS, pool budgets)

Zombie animation stalls, frozen poses and animation command diagnostics:
[`docs/anim-stall-debugging.md`](docs/anim-stall-debugging.md).

Launch flags (put them before the `+devmap`/`+map` command):

```
+set cg_drawFPS 1 +set cg_drawFPSLabels 1 +set cg_drawBudgets 2
```

Or type the same in the in-game console (press the grave key, the key above Tab):

```
cg_drawFPS 1; cg_drawFPSLabels 1; cg_drawBudgets 2
```

Turn it off:

```
cg_drawBudgets 0; cg_drawFPS 0
```

- The top block shows FPS (min-max) and `cg ms/frame` (the frame-time label).
- `cg_drawBudgets 2` lists every asset pool with capacity >= 64 as `used / limit`.
  White is below 88%, yellow 88-95%, red 95% and above
  (`src/cgame/cg_draw_debug.cpp:1193-1201`).
- `cg_drawBudgets 1` shows only pools at 95% or more; `cg_drawBudgets 0` hides them.
- Do not use `cg_drawFPS 2` for the budgets: that path also enumerates images through
  `R_SumOfUsedImages` and trips the pre-existing `r_image.cpp(225)` counter bug (see
  `docs/task36-rawfile-pool-2048.md`). `cg_drawFPS 1` plus `cg_drawBudgets 2` is enough.

## In-game console scrolling

Open the in-game console with the grave key (`` ` ``, above Tab). Plain `~` opens or closes
the input bar; `Shift`+`~` shows or hides the scrollable output window:

| Input | Action |
|---|---|
| `Home` / `End` | Jump to the top / bottom of the console output |
| `Page Up` / `Page Down` | Scroll one full page (the visible output height) |
| Mouse wheel up / down | Scroll 3 lines per notch |

The keypad `Home`, `End`, `PgUp` and `PgDn` keys do the same. Scrolling stops at the top and
bottom of the output. Because `Home` and `End` now always scroll the output, use `Ctrl+A` /
`Ctrl+E` to move the command-input caret to the start / end; `Shift`+mouse wheel still cycles
command history.

## Do not edit

- `C:\dev\projects\github\Call of Duty - Black Ops PC Server` — PDB files
- `C:\dev\projects\github\pluto_t5_full_game` — game files
- `C:\dev\projects\github\bo1z-mp`, `C:\dev\projects\github\bo1-zombies-decompiled`,
  `C:\dev\projects\github\KisakBlack` — reference repos

## Credits

- **Activision Publishing / Treyarch** — *Call of Duty: Black Ops* (2010), the original game.
- **SwagSoftware / KisakBlack** (https://github.com/SwagSoftware/KisakBlack) — open-source
  reimplementation of the BLOPS engine; the code base this project descends from. GPLv3.
- **ET:Legacy / etlegacy** (https://github.com/etlegacy/etlegacy) — open-source
  *Wolfenstein: Enemy Territory* engine; GPLv3.
- **micycle1 / bo1-zombies-decompiled** (https://github.com/micycle1/bo1-zombies-decompiled) —
  the decompiled BO1 Zombies engine this repo copies.
- **bo1z-mp** (local repo) — the web co-op patch set for the Kisak Black browser build;
  reference for what co-op exercises, and the source of the `kbcoop` late-join GSC mod.
- **PJayB/jk3src**, **voron00/CoD2rev_Server**, **shiversoftdev/BO3Enhanced** — upstream
  references used by KisakBlack (per its credits).
- **RAD Game Tools** — Bink video library.

## License

GNU General Public License v3 (see `LICENSE`) — the license of the upstream code base.

`libs/curl` is an unmodified git submodule of curl 8.13.0. Its licence is in
`libs/curl/COPYING` (the curl licence, MIT-like).
