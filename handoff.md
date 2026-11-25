# handoff.md — state for the next session

Updated: 2026-11-25. Read `PLAN.md` (goals, tasks, code locations) and `COMPILING.md`
(requirements, build/run steps) first.

## What is done

- **Project dir initialized**: `C:\dev\projects\github\bo1zm10` is now a git repo.
  Engine code copied (2481 files, ~72.6 MB) from
  `C:\dev\projects\github\bo1-zombies-decompiled` at `main` commit
  `2ad2356` ("add hitmarker + unlimited pap +spawnrate mods"), `.git` excluded.
- **Project files created**: `README.md` (with credits), `LICENSE` (GPLv3, copied from
  KisakBlack — do not remove licenses), `PLAN.md`, `COMPILING.md`, this file.
  `.gitignore` gained a `build-*/` rule.
- **Toolchain verified** (all present):
  - MSVC 19.44 (VS 2022 Community 17.14), CMake 4.4.4
  - DX SDK June 2010 at `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)`
    (`Include\d3dx9.h`, `Lib\x86\d3dx9.lib` confirmed)
  - VsDevCmd.bat at `C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat`
  - Game data `C:\Users\Dell\Downloads\pluto_t5_full_game` (`main\`, `zone\`, DLLs)
  - PDBs `C:\Users\Dell\Downloads\Call of Duty - Black Ops PC Server`
  - **REA MCP** (reverse engineering) is available for disassembly/PDB work.
- **CMake configure test passed**: generator "Visual Studio 17 2022", MSVC 19.44,
  8.3 s configure. Test dir `build-configure-test/` is left in the project (git-ignored
  by the `build-*/` rule) — delete it or reuse it as the real build dir.
- **CMakeLists Win32 fix** (2026-11-25, session 2): the first Release build failed
  because `CMAKE_GENERATOR_PLATFORM "WIN32"` was set after `project()`, so the VS
  generator silently built **x64** (x86-only code: inline asm, `_CONTEXT.Eip`,
  `__readfsdword`, SSE `_si64` intrinsics). Fixed by making it a cache variable
  **before** `project()` with `FORCE`. `build/` now configures Win32
  (`Hostx64/x86/cl.exe`).
- **setup.ps1 run** (2026-11-25): `gamedir.txt` written
  (`C:\Users\Dell\Downloads\pluto_t5_full_game`), DLLs/runtime in `build\Release`.
- **opencode.json** (project-local, V2 permissions): `edit` allowed in this repo;
  unattended-run permissions added 2026-11-25 (`{"action":"*","resource":"*",
  "effect":"allow"}`, `{"action":"question","resource":"*","effect":"deny"}`).
- **Task 1 — DONE** (2026-11-25):
  - **Release build succeeded at 03:03**: `build\Release\BO1Zombies.exe`
    (11,239,936 bytes) + `BO1Zombies.pdb` + `main\` + `mods\` (Win32, MSVC 19.44;
    LNK4099 PDB warnings expected/harmless).
  - **Runtime files restored** by re-running
    `setup.ps1 -GameDir "C:\Users\Dell\Downloads\pluto_t5_full_game"` (the build
    dir had been recreated): `binkw32.dll`, Steam DLLs (`Steam.dll`,
    `steam_api.dll`, `steamclient.dll`, `tier0_s.dll`, `vstdlib_s.dll`),
    `d3dx9_43.dll`, `xinput1_3.dll`, `msvcp140.dll`, `vcruntime140.dll`,
    `localization.txt` all in `build\Release`. `codlogo.bmp` is absent — it is not
    in the pluto_t5 install; harmless (console-window icon only,
    `win_syscon.cpp:104`, optional load).
  - **Headless verification passed** (~03:17, first try):
    `tools\headless.ps1 -Zombies -Commands "+set QuitOnError 1 +devmap zombie_pentagon" -AutoQuitMs 20000`
    — **exit code 0x0 (quit normally)** after 23 s; 14,424 log lines; no
    WerFault, no visible windows, no Application Error events, Steam install
    untouched. Server booted (`Server: zombie_pentagon`, `sv_running 1`).
    Decisive line (saved log
    `C:\Users\Dell\AppData\Local\Temp\opencode\task1-headless.log`, line 14334):
    `bo1_autoquit: 20002 ms after init; sv_running 1, mapname 'zombie_pentagon', level.time 22600. Quitting.`
    (The `bo1_headless: main thread waits for <rawfile> (entry missing ...)`
    lines are benign: dev-only files absent from the install, none fatal.)
  - Committed: `opencode.json` + this file + `PROGRESS.md`. `status1.md` kept as
    the pre-verification snapshot.

## What is NOT done

- (nothing for Task 1 — see "What is done"; Task 2 is next)

## Verification recipe (Task 1)

- `tools\headless.ps1 -Zombies -Commands "+set QuitOnError 1 +devmap zombie_pentagon" -AutoQuitMs 20000`
  — dedicated server, windowless. Success = exit 0 and a log line
  `bo1_autoquit: ... sv_running 1, mapname 'zombie_pentagon', level.time ...`
  (see `src/win32/win_main.cpp` `Sys_AutoQuitFrame`). `-Client` adds a local
  rendered client on a private desktop for a fuller check.

## Next steps (in order)

1. **Task 1 — compile**: **DONE** (2026-11-25) — Release build at 03:03,
   `setup.ps1` re-run, headless `zombie_pentagon` verified (exit 0,
   `bo1_autoquit ... sv_running 1, mapname 'zombie_pentagon', level.time 22600`),
   committed (see "What is done").
2. **Task 2 — 4-player LAN co-op** (current): host
   `+set bo1_zombies 1 +set sv_maxclients 4 +devmap zombie_pentagon`, clients
   `+set bo1_zombies 1 +connect <host-lan-ip>` (port 3074; run without Steam for
   ticketless connect). Verify 2/3/4 players, late join, host disconnect. Commit.
3. **Task 3 — 10 players**: the ordered change list is in `PLAN.md`
   (`sv_maxclients`/`com_maxclients`, party-count port, `snapshotacknowledged` fix,
   HUD scorebars, GSC mods incl. `kbcoop` copied from `bo1z-mp`). Commit.

## Key code locations (from the code walk)

- `game_sp/g_scr_sp_players.cpp:138` — `G_f_getnumexpectedplayers`: counts connected
  offline; `Scr_Error("SP party count is not ported")` when `onlinegame`/`systemlink`.
  Retail: `Party_CountMembers` (SP 0x005ae190). `:156` `numremoteclients` hardcodes
  `partyMembers = 1`.
- `game_sp/g_scr_sp_entity.cpp:1141` — `G_f_snapshotacknowledged`: hardcodes
  "index >= 4 = time entry" (4 client slots); breaks >4 players.
- `cgame/cg_sp_hud.cpp` — zombie scorebars: `scorebar_zom_1..4` materials (clientNum
  0..3 switch at :294-304), 4 color cases (:526-540), 4-player loops (:512, :520,
  :803).
- `client_mp/cl_main_pc_mp.cpp:356` — `CL_Connect_f`: accepts IP/LAN, default port
  3074; `:342` `CL_CDKeyValidate`: ticketless when no Steam client.
- `server_mp/sv_init_mp.cpp:1084` — `sv_maxclients` (default 18, max 30 non-dedicated,
  32 dedicated); `qcommon/common.cpp:2271` — `com_maxclients` (default 18, max 32);
  engine client arrays are `[32]` everywhere (`g_clients[32]`, `clientinfo[32]`,
  `g_spPlayerGravity[32]`).
- `server_mp/sv_init_mp.cpp:561` — zombie `SV_SpawnServer` reconnect handling
  (clears connect state, "loadingnewmap" out-of-band, restores ACTIVE clients).
- `tools/headless.ps1` — N headless slots on one PC (private desktops, ports
  29060+100*slot); without `-Client` = dedicated server. Useful for a 10-player
  smoke test without real friends.
- `mods/` — native mod system, `_modstack` hooks (`maps/_modstack.gsc`); copy
  `bo1z-mp/mp/mods/kbcoop` (late-join GSC) here and start with `+set fs_mods kbcoop`.
- `data/main/playlists_sp.info` — offline stand-in for the retail online WAD entry;
  `playlist_enabled` defaults 0 unranked, so `sv_maxclients` is not forced to
  `party_maxplayers` offline.

## Rules (from the user)

- All edits/commits in `bo1zm10`. Do NOT edit: `bo1z-mp`, `bo1-zombies-decompiled`,
  `KisakBlack`, the PDB folder, `pluto_t5_full_game`.
- Commit each bigger change. Keep `LICENSE`. Keep `handoff.md` current.
- Native .exe only — no wasm/web changes.
