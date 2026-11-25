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

- **Task 2 — 4-player LAN co-op** (DONE, 2026-11-25, verified
  host14 + host15):
  All five engine fixes committed (1df6b35 bo1_pureclient, a6ff85a
  bo1_assert_nonfatal, baca68d zombiemode gamestate, da082c5 pure-client
  server-instance loads incl. the per-snapshot actor-anim fallback).
  All temporary traces removed.
  **host15 (the 4-player run)**: host (PID 18484) + c1/c2/c3, all
  four connected — host log `CS_FREE -> CS_CONNECTED (num 1/2/3)` for
  `Unknown Soldier 1/2/3` from 127.0.0.1:29160/29260/29360. The round
  ran ~6.5 min of level time (host killed at level.time 394100),
  THREE round restarts (`loadgame_continue` + `SV_MapRestart(1)` at
  host time 128221/226120/316250 ms) with all four players alive in
  the round — `bo1_death: enter last stand` for clients 0, 1, 2 AND
  3 (e.g. client 3 at level.time 270500 and 338750). Host killed with
  all three clients in-game (Stop-Process, 07:03:46): every client
  handled the disconnect gracefully (back to the menu, no crash), then
  exited 0 on bo1_autoquit. **No WerFault, no Application Error
  events, no EXE_DISCONNECTED on the host before the kill.** c1
  551 s / c2 456 s / c3 368 s in-game, each 2-3 rounds deep (the
  pre-FIX-5 crash was at ~45-70 s into the first round).
  **host14 (3-player check)**: host + c1 (lobby join) + c2
  (mid-round late join), two round restarts, `bo1_death ... client 1`
  at level.time 152800, same clean outcome.
  Client command: `+set bo1_pureclient 1 +set bo1_assert_nonfatal 1
  +wait 300 +connect 127.0.0.1:29060` (the +wait 300 avoids the
  front-end map-load racing the connect handshake — the host13 c2
  flake). Host (`-Client`, slot 0, port 29060, `+set sv_maxclients 4
  +devmap zombie_pentagon`), clients c1/c2/c3 (slots 1-3,
  `build\run\cN`). Logs: `C:\Users\Dell\AppData\Local\Temp\opencode\
  task2-host14.log`, `task2-host15.log`, `task2-c1-4p3.log`,
  `task2-c2-4p3.log`, `task2-c3-4p3.log`.
  **Known non-fatal wart**: `cscr_animtree.cpp(1979): index not in
  [1, xanim_num[SCR_XANIM_CLIENT]] 10 not in [1, 0]` on pure clients
  (script-VM client anim pub empty; benign, logged via
  bo1_assert_nonfatal, host's local client does not get it).
  **Engine change (commit 1df6b35)**: `bo1_pureclient` dvar (common.cpp) — a
  headless -Client run with it set skips `Com_LoadFrontEnd_SP` (no local
  listen server, no `map frontend` at boot). Without it, the `+connect` at
  init was overwritten: the boot `map frontend` runs `SV_SpawnServer` ->
  `CL_MapLoading` (cl_main_mp.cpp:1147), which re-challenges the local client
  to `localhost` (it only keeps a connection when servername is "localhost"),
  so a non-dedicated client always ended up on its own local server.
  Pure client = local client only; it joins the remote server via +connect.
  (First c1 run without the flag: exit 0, connected to its own local server
  `Server: frontend`, host saw no remote clients — the diagnosis.)
  **Second issue (entity-delta desync, first remote-connect ever)**: with
  bo1_pureclient, c1 reached the host (host log: `Client 0 connecting with
  50 challenge ping from 127.0.0.1:29160` -> CS_CONNECTED num 1 ->
  CS_CLIENTLOADING) but then both sides crashed on asserts in the snapshot
  decode path: client `msg_mp.cpp(2440) lc >= nextChanged` (nextChanged 62,
  lc 56, entity delta skip jumped past lastChanged) and host (local cgame)
  `cg_snapshot_mp.cpp(1210) ci->attachedVehEntNum != 0`. These are asserts
  retail compiles out (NDEBUG); the headless build makes them fatal.
  **Engine change (2nd, a6ff85a)**: `bo1_assert_nonfatal` command-line
  flag (assertive.h/.cpp g_bo1AssertNonFatal + win_main.cpp) — Assert_MyHandler
  logs and continues instead of __debugbreak. With it, c1 no longer crashes
  but is stuck in a reconnect loop: `CL_ParseGamestate: bad command byte 80`
   (Com_PrintError, not an assert — retail would hit it too).
    **Desync localized step by step** (per-configstring CSW/CSR traces,
    EIDX/ENTDELTA/FDT traces; diffs in
    `C:\Users\Dell\AppData\Local\Temp\opencode\diff_cs*.py`):
    - msg_t has TWO cursors: a bit lane (`msg->bit`, MSG_ReadBits/ReadBit,
      LSB-first) and a byte lane (`msg->readcount`, MSG_ReadByte/Short/Long/
      Data) sharing one buffer; ReadBits syncs to readcount on byte
      boundaries.
    - **Configstrings IN SYNC**: all 913 (cs, len) identical, cursor delta a
      constant -4 = the `MSG_WriteLong(client->lastClientCommand)` prefix
      (sv_client_mp.cpp:1479) read by the netcode, not CL_ParseGamestate.
    - **Entity index IN SYNC**: both sides read first baseline index=68.
    - **Desync IN entity-delta field values**: for ent=68 server wrote
      changed fields {0,6,7,14,23,29,36,56}, client read {0,6,7,8,12,15,16,
      17,18,19,20,21,27} - match on first 3, diverge at 4th (1-bit shift
      accumulated through field values). Skip-run codec verified symmetric.
    - **FDT trace (host7 + c1)** pins the first shift to **field 1
      (bits=-66 = 0xFFFFFFBE = origin-x OriginFloat)** of the first entity:
      server wrote **19 bits** (1+18, zombiemode=1), client read **25 bits**
      (neither 19 nor 17; the 16-bit MP path would give 17). Next field
      (bits=-65): server 19, client **17** (=1+16, zombiemode=0).
      => server `zombiemode`=1, client `zombiemode`=0 (or divergent branch).
      `zombiemode` is set from the map name at level load (common.cpp:3056
      `Dvar_SetBool(zombiemode, Com_IsZombieMap(mapName))`); the pure client
      may load the level before/without the map name being set.
    - **ORIGIN-W/ORIGIN-R traces (host8 + c1) confirmed the split**:
      server writes origin x/y with `zom=1`, 18 bits; client reads with
      `zom=0`, 16 bits. 2 bits/field drift => bit-lane desync.
    - **ROOT CAUSE**: the client's `zombiemode` dvar is 0 when parsing the
      gamestate. Retail sets it via the SP front end (`main_menu 'setdvar
      zombiemode 1'`); the server sets it from the map name at level load
      (common.cpp:3056). A bo1_pureclient never runs the front end, so it
      stayed 0.
    - **FIX 1 (baca68d, cl_parse_mp.cpp CL_ParseGamestate)**: after
      reading the server's mapname, set `zombiemode` =
      `Com_IsZombieMap(mapname)` (and `legacy_zombiemode` for zombie_cod5_
      maps) — mirrors the server's level-load logic, placed before
      CCS_LoadConstantConfigStrings and the entity-delta decode.
      VERIFIED (host9 + c1): zero `bad command byte` errors, ORIGIN-R
      zom=1 dBit=18, full gamestate parsed.
    - **Second issue (host9 run)**: the client then dropped right after
      its level load: `Com_ERROR: Server script compile error Could not
      find script 'maps/mp/gametypes/_hud_util'` from
      `maps/mp/_utility.gsc(2)`. The client cgame's
      `CGScr_LoadScripts` (cg_main_mp.cpp:2449, server instance, only
      loaded when !com_sv_running) unconditionally loads the MP
      prediction scripts (`maps/mp/_destructible`,
      `maps/mp/gametypes/_spawning` -> includes `maps/mp/_utility` ->
      includes missing `maps/mp/gametypes/_hud_util`, not in the zombie
      install's WADs). The server's `GScr_LoadScripts` (g_scr_main_mp.cpp
      :278) branches on `G_SP_IsSPLevel()` -> `GScr_SP_LoadScripts`
      (level script only, no maps/mp/*); the client's server-instance
      load had no such branch.
    - **FIX 2 (da082c5, cg_main_mp.cpp CGScr_LoadScripts)**: added
      the SP branch — `Com_IsSPLevel()` loads `maps/<mapname>` (level
      script) only; MP maps keep the maps/mp/* loads.
      VERIFIED (host10 + c1): the script compile error is gone, the
      level load completes.
    - **Third issue (host10 run)**: the pure client then CRASHED
      (0xC0000005) in `XAnimCreateTree` (xanim.cpp:795, `anims` NULL):
      `CG_LoadAnimTrees` (cg_main_mp.cpp:3819) loads the anim sets
      (`BG_LoadAnim`/`BG_PostLoadAnim`, which fill
      `animData->generic_human`) only `if ( loading_scripts &&
      com_sv_running )` — a pure client has no local server, so
      `generic_human` stayed NULL, the `generic_human.tree.anims`
      assert at :3828 fired non-fatally (bo1_assert_nonfatal), and
      `CG_LoadAnimTreeInstances` dereferenced it. The listen-server
      test-client path (Task 1) never hit this because it has
      com_sv_running.
    - **FIX 3 (da082c5, cg_main_mp.cpp CG_LoadAnimTrees)**: drop
      the `com_sv_running` condition — load the anim sets whenever
      `generic_human` is missing and scripts load (safe: the
      fastfile is already loaded by then; `BG_FindAnimTree` finds
      `generic_human` in the zombie fastfiles, same as the
      listen-server path).
    - **Fourth issue (host11 run, same crash RVA)**: the second
      NULL was the ACTOR tree. `CG_LoadAnimTreeInstances`
      (cg_main_mp.cpp:3865): `anims = Com_IsSPLevel() ?
      G_SP_GetActorAnims() : Dog_GetAnims()`. `G_SP_GetActorAnims`
      returns `g_actorAnimsSP`, set only by
      `G_SP_FindActorAnimTree` at the SERVER's level start
      (g_sp_levelstart.cpp:462) — NULL on a pure client. `iassert`
      is a NO-OP in Release (assertive.h:67), so
      `XAnimCreateTree(NULL)` at :3870 crashed at xanim.cpp:795
      exactly like the first one.
    - **FIX 4 (da082c5, cg_main_mp.cpp
      CG_LoadAnimTreeInstances)**: when `anims` is NULL on an SP
      level, fall back to
      `cgameGlob->bgs.animData->generic_human.tree.anims` (the
      client's own tree, guaranteed loaded by FIX 3; the same
      generic_human set the listen server uses for its actors).
    - **CONNECTED (host12 + c1, all four fixes)**: c1 exited 0
      after the full 90 s AutoQuitMs, no WerFault, no crash.
      Client timeline: state 4 (27 ms) -> 5 -> 7 -> 9 (27.5 s) ->
      **10 CA_ACTIVE (27.9 s)**, pm_type 4->0. Host log:
      `Client 0 connecting with 100 challenge ping from
      127.0.0.1:29160`, `CS_FREE -> CS_CONNECTED (num 1)`,
      `SV_SendClientGameState() for Unknown Soldier 1`,
      `CS_CONNECTED -> CS_CLIENTLOADING`; on quit
      `1:Unknown Soldier 1 EXE_DISCONNECTED`. The
      `CS_CLIENTLOADING -> CS_ACTIVE` line is Com_DPrintf
      (sv_client_mp.cpp:1801) — not in a normal log.
    - **The zombie lobby auto-starts the round on the headless
      host** (~88 s after the level load: the host client's HUD
      turns on, `bo1_death: enter last stand client 0` at level
      time 481 s proves an active round). c1 joined during the
      lobby and survived the lobby->round transition. No manual
      start command needed for Task 2.
    - **Fifth issue (host13 4-player run)**: c1 (and c3) crashed
      ~45-70 s into the ROUND (not the lobby) with a NULL-dobj
      chain on the render thread: `AimTarget_GetTagPos_0`
      (aim_target.cpp:333 `dobj`) -> `CG_DObjGetWorldTagPos`
      (cg_ents_mp.cpp:2344) -> `CG_DObjGetLocalTagMatrix`
      (:2277) -> `DObjGetBoneIndex` (dobj_utils.cpp:1180) ->
      0xC0000005 at exe+0x7706EB. The target is a ZOMBIE (eType
      17 = ET_ACTOR in zombiemode; the only non-player with a
      non-zero visBone in AimTarget_ProcessEntityInternal,
      aim_target.cpp:169). Root cause: in zombiemode
      `CG_UpdateActorDObj` (cg_actors_mp.cpp:213) takes the tree
      from `CG_SP_GetActorClientTree` ->
      `CG_SP_GetActorClientAnims` -> `G_SP_GetActorAnims()` =
      `g_actorAnimsSP` = NULL on a pure client (the same server
      global as FIX 4, reached per-SNAPSHOT), so `pAnimTree` is
      NULL, `Com_ClientDObjCreate` is skipped (the `if
      ( pAnimTree )` guard at :269), the actor has no client
      DObj, and aim assist (running every frame on the headless
      client, locking onto zombies in view) dereferences it. The
      host's local client never crashes (com_sv_running ->
      `Scr_GetAnims`, and g_actorAnimsSP is set server-side).
    - **FIX 5 (da082c5, cg_actors_mp.cpp
      CG_SP_GetActorClientAnims)**: when the resolved anims are
      NULL, fall back to
      `CG_GetLocalClientGlobals(0)->bgs.animData->generic_human.tree.anims`
      — the same set as FIX 4 / the listen server's actors.
    - **Client boot flake (host13 c2)**: c2 never connected —
      the `+connect` handshake was interrupted by the boot
      front-end map load (log: `127.0.0.1:29060 resolved to ...`
      then `Unwanted challenge response received. Ignored.` x N,
      cl_main_mp.cpp:2613). Timing race: c1/c3 completed the
      challenge round-trip before the front-end `map` ran, c2 did
      not. Fix in the launch command (not the engine): `+wait 300`
      before `+connect` so the handshake starts after the front
      end has settled.
    **TEMPORARY instrumentation**: ALL removed and committed
    (baca68d) — CSW/CSR, EIDX-W/R, ENTDELTA-W/-W-F/-R/-R-F,
    FDT-W/R, ORIGIN-W/R (marked `// zombies: temporary entdelta
    trace` in sv_client_mp.cpp, cl_parse_mp.cpp, sv_msg_write.cpp,
    sv_msg_write_mp.cpp, msg_mp.cpp).
  Engine finds `zone\` via `fs_cdpath` fallback (`db_registry.cpp:3119
  DB_UseInstallZoneIfMissing`) so run folders need no zone junction;
  `CL_Connect_f` accepts 127.0.0.1, ticketless (no Steam client running).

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
2. **Task 2 — 4-player LAN co-op**: **DONE** (2026-11-25) — verified
   host14 (3 players) + host15 (4 players, late join, 3 round restarts,
   host-disconnect behavior, no crashes). See "What is NOT done" for
   the evidence lines.
3. **Task 3 — 10 players** (COMPLETE, 2026-11-25):
   Engine fixes implemented + committed (3a5c6b7):
   - `bo1_expectedplayers` dvar (common.cpp, default 4, 1..32): `G_f_getnumexpectedplayers`
     returns it when set (the party count retail reads from Party_CountMembers);
     `G_f_numremoteclients` returns expected-1.
   - `G_f_snapshotacknowledged` (g_scr_sp_entity.cpp): the time entry is now the
     array's LAST element (was hardcoded index >= 4 = 4 client slots).
   - `CG_ScoreBarZombieColor` (cg_sp_hud.cpp): clientNum >= 4 cycles the four
     colour dvars (was uninitialised buffer / white). Scorebar materials already
     reuse `scorebar_zom_4` / `scorebar_zom_long_4` for clientNum >= 3.
   - `mods/kbcoop` copied from `bo1z-mp/mp/mods/kbcoop` (late join); host + clients
     start with `+set fs_mods kbcoop` (mods/_stack auto-added by FS_Startup).
   Baseline 10-player run started 07:19 (host slot 0 port 29060, `+set sv_maxclients 10
   +set com_maxclients 10 +set bo1_expectedplayers 10 +set fs_mods kbcoop +devmap
   zombie_pentagon`; c1..c8 early from 07:20, c9 late ~07:24; -ClientMaxFps 15 clients
   / 30 host; AutoQuitMs 700000). gsc-tool (xensik) building in
   C:\Users\Dell\AppData\Local\Temp\opencode\gsc-tool-build for retail _zombiemode.gsc
   inspection.
    **Baseline host CRASHED at 07:31:42 (733 s, ~2 s into round 2)**: `BO1_HEADLESS
    ASSERT: cg_snapshot_mp.cpp(1210): ci->attachedVehEntNum != 0` (our source
    cg_snapshot_mp.cpp:568-577), fatal because the host had no `bo1_assert_nonfatal`.
    Symbolized (llvm-symbolizer, exe + `%%%BO1Zombies.pdb%%%` staged in temp, add
    0x400000 image base to the RVAs): WinMain -> Com_Frame -> SCR_UpdateScreen ->
    CL_CGameRendering -> CG_DrawActiveFrame -> CG_ProcessSnapshots -> CG_SetNextSnap ->
    Assert_MyHandler. The server writes 1023 (ENTITYNUM_NONE) for attachedVehEntNum
    (g_active_mp.cpp:2401); the delta codec default is 0 (msg_mp.cpp:1958), so 0 = a
    field that was not on the wire because the RECEIVER's old state differed from the
    server's old state. Remote clients (bo1_assert_nonfatal) logged NO asserts, so the
    desync is host-cgame specific.
    **Reconnect storm**: in the seconds before the crash ALL 9 clients cycled
    CS_FREE -> CS_CONNECTED -> CS_CLIENTLOADING repeatedly (log lines 20107-20689).
    Cause: SP-derived `SV_MapRestart` (sv_ccmds_mp.cpp:78-79) clears every client's
    connectState and `SV_ReconnectClients` (:41-59) runs a full `ClientConnect` per
    client on EVERY round transition - inherent to the SP decompile (retail MP keeps
    players connected through round restarts). 10 players = 2.5x the 4-player storm.
    Delta-chain audit (all guards verified sound): client delta request requires
    `cl->snap.valid && serverMessageSequence == snap.messageNum` (cl_input_mp.cpp:321),
    else baseline; cgame rejects a frame with a missing base (cl_parse_mp.cpp:713-736);
    server per-client `frames[32]` ring + entity-ring staleness fallback
    (sv_snapshot_mp.cpp:129-176); archive rings sized for maxClients (sv_init_mp.cpp:
    864-899: numSnapshotClients = 32*maxClients*maxClients = 3200 at 10).
    **Second crash found while diagnosing** (both diagnostic runs, at map load):
    leftover debug print `Com_Printf(0, "cs[%u]=...")` (cl_parse_mp.cpp:458) dumps
    ~906 configstring lines per gamestate; the console flood hit
    `Con_CopyCurrentConsoleLineText` (cl_console.cpp:1449) with a NULL/0
    `circularTextBuffer` - the `IsPowerOf2(msgwnd->textBufSize)` assert
    (cl_console.cpp:925) had fired first and `bo1_assert_nonfatal` swallowed it, then
    the memcpy AV'd (0xC0000005 at +0x22CB03). Print REMOVED (this session); rebuild
    done. Diagnostic settings that are safe: `bo1_assert_nonfatal 1` on the host,
    `cl_shownet 3` + `com_verbosity 15` only AFTER `+wait 3000` (console is fragile
    during the initial gamestate parse).
    Next: 10-player run on the rebuilt exe - host (slot 0, +bo1_assert_nonfatal 1,
    delayed shownet/verbosity) + c1..c8 + c9 late (~4 min in); verify the pass bar;
    if the attachedVehEntNum assert fires non-fatally, extract the shownet context
    (task3-extract-diag.ps1) to see the frame's unchanged/delta/baseline decode.
    **Startup console AV ROOT CAUSE FOUND + FIXED (d014920)**: the faulting
    instruction was the terminator write `circularTextBuffer[pos] = 10` in
    Con_CopyCurrentConsoleLineText. A state-dump diagnostic (per-write log to
    main\bo1_console_diag.log, later removed) caught it: the minicon window's
    `circularTextBuffer`/`textBufSize` fields had been overwritten with ASCII
    text ("876:" / "777 "). Cause: a 4289-char print line (the com_verbosity 15
    server-command queue dump, the `22542: #0  22563: #0 ...` log line) against
    the 4096-byte minicon pool: the wrap memcpy writes lineOffset - poolRemaining
    bytes at pool[0], which runs 54 bytes past the pool end - and miniconText is
    immediately followed by the miniconWindow struct in `con`. The clobbered
    struct then made the next print to that window AV. Fix: cap con.lineOffset
    to textBufSize - 1 at the top of the function (plus the earlier safety nets:
    zero-length early return, window/pool range check against the con global).
    Verified: host survived map load + 700k diagnostic lines, all in-range.
    **GSC 4-player check DONE (no cap)**: xensik gsc-tool has no T5 support;
    lunar-sh gsctool is an in-game DLL dumper (retail offsets, needs injection).
    Instead: OpenAssetTools v0.34.1 prebuilt (C:\Users\Dell\AppData\Local\Temp\
    opencode\oat\Unlinker.exe) dumped the retail zone rawfiles to
    C:\Users\Dell\AppData\Local\Temp\opencode\zdump (common_zombie.ff) and
    zdump2 (zombie_pentagon.ff) - GSCs come out as SOURCE text. _zombiemode.gsc
    (155 KB), _zombiemode_spawner.gsc (136 KB), zombie_pentagon.gsc and the
    kbcoop mod GSCs all use dynamic get_players()/players.size; no 4-player cap
    (score tables are keyed by player count with set_zombie_var fallbacks).
    10-player run started 10:46 (host) / 10:47-10:48 (c1..c8); c9 late ~4 min
    in; round 1->2 transition (reconnect flood, former crash window) ~11:00.
    **Run 10:46-11:11 RESULT (console fix verified)**: host survived the full
    25 min with 10 players, NO crash, NO assert (attachedVehEntNum never fired).
    c1..c8 all reached connection state 10 (client timeline lines); c9 (late,
    11:01:30) also reached state 10 by ~11:02 (late join OK). c1..c8 auto-quit
    at 11:00:36-11:01:33 (700 s AutoQuitMs - too short) as clean CS_ZOMBIE
    disconnects; c9 was killed by an OpenCode server restart at ~11:06 (not a
    game issue); host ran to its 25 min timeout. The round 1->2 transition
    (reconnect flood) did NOT occur with 10 players present: with only host +
    c9 left after the auto-quits the round was still in progress. Remaining
    pass bar: round restart with 10 present (reconnect flood window),
    bo1_death: enter last stand for num >= 5, host-disconnect graceful.
    **Extended run 11:22-11:55 RESULT**: host (TimeoutSec 1800) + c1..c8
    (AutoQuitMs 1800000) + c9 late 11:30:21. All 10 connected (num 0..9
    CS_CONNECTED), NO crash, NO assert. Round 1->2 transition (reconnect
    flood: CS_ZOMBIE->CS_FREE for clients #1..#9) fired at ~11:36 WITH all
    10 present - the former crash window now survives. Last stand fired for
    client 2 (t=308950) and client 0 (t=316600) - both < 5. Host timed out
    11:52:45: all clients went to "Not connected to a server" (graceful),
    zero WerFault. c1..c8 + c9 all exited clean.
    **Movement run 11:58-12:26 RESULT (num >= 5 last stand CONFIRMED)**:
    passive clients only ever die at the 2 lethal fixed spawns (0 and 2), so
    last stand never reached num >= 5. Re-ran with clients given `+forward
    [+/-right]` movement (task3-start-clients-move.ps1) so they walk out of
    their spawns and deaths distribute. Result: `bo1_death: enter last stand`
    for **client 5, client 8, client 9** (all num >= 5, t=273550, mod 0
    damage 363). All 10 connected, NO crash/assert, c9 late-join OK, host
    timed out 12:18:50 -> all clients "Not connected to a server" (graceful),
    zero WerFault, zero visible windows. All processes exited clean.
    **TASK 3 PASS BAR MET (all criteria)**:
    - 9 remote clients CS_CONNECTED (num 1..9) + host = 10: YES (both runs)
    - round runs/restarts with 10: YES (restart flood 11:36 extended run;
      round running 12:xx movement run)
    - bo1_death: enter last stand for num >= 5: YES (clients 5/8/9)
    - late join works: YES (c9 both runs)
    - host disconnect graceful for all: YES (both runs, no crash)
    - no WerFault/Application Error: YES
    - no visible windows: YES

4. **Iteration 2 (added 2026-11-25 by the user)** — Tasks 4-13 in `PLAN.md`
   section "Iteration 2 tasks", in order, each in its own subagent, strictly
   sequential (no parallel runs — not enough resources). Global testing rule:
   one client per test runs **headed** (visible on the user's screen, 800x600,
   all effects off, minimal) and takes screenshots (`+screenshotJpeg name`);
   **Task 4 — 2 players, visible + screenshot — DONE (2026-11-25, final run
   "final7")**. Tasks 5-13 stay queued (the user's STOP AFTER TASK 4 note below:
   no Task 5 dispatch). Evidence and the exact recipe follow; the mechanism notes
   from the paused session are kept because Tasks 5-7 reuse them.

   **Task 4 result — DONE (2026-11-25, final run tag "final7")**
   - **Deliverable screenshot**: `build\Release\main\screenshots\bo1_99600.jpg`
     (800x600 JPEG, level time 97150 = 0.6 s after the 180 turn), copied to
     `C:\Users\Dell\AppData\Local\Temp\opencode\task4_2p.jpg`. It shows the Five
     war room from the visible client's eyes: conference table + the six screens,
     pistol + HUD (500 points, 8/24), and **the other player** - server client 1,
     entity 1, name "Player" - standing behind the president's desk at the far
     wall with its green overhead name tag "Player"; a zombie stands next to it
     (round 1). Other frames of the same burst: bo1_100100/uploads 97.6-102.2 s.
   - **Two players**: host log `Client 0 connecting with 0 challenge ping from
     127.0.0.1:29060` -> `Going from CS_FREE to CS_CONNECTED (num 1)` for
     `Unknown Soldier 1`; the task4shots probe reported `n=2` (entity 0 and
     entity 1) at every sample; host quit cleanly: `bo1_autoquit: 112007 ms after
     init; sv_running 1, mapname 'zombie_pentagon', level.time 109750`.
   - **MOVES**: p0 origin `(-498.462, 2585.24, 16.125)` -> `(-448.839, 2644.76)`
     = 77.5 units of walking (harness goto; the east wall stopped it short).
   - **ROTATES 180 DEGREES**: p0 yaw `31.9195` -> `-148.075` = **180.0 degrees**
     (exactly by construction: the pre-turn look point is `2*p0 - p1` computed
     from the players' current origins, the post-turn look point is p1's origin;
     p0 did not drift between the 0.05-s-before / 0.10-s-after reports).
     The full visible sequence: spawn yaw -171.8 -> turn left 203.7 deg to face
     exactly away from p1 -> walk -> turn 180.0 deg onto p1 (the reported turn).
   - **p1 (headless pure client)**: `(-932.0, 2343.7, 16.125)`, yaw 16.2,
     health 100, alive 1 at 92.0 / 96.5 / 96.65 s. Its run exited 0x0, window on
     the private desktop only, no WerFault.
   - **Visible client / window**: `tools\headed.ps1` printed
     `game window (user's desktop) at 534 ms: hwnd=0x4B008C class='CoDBlackOps'
     title='Call of Duty'`; exit code 0 after 132 s; no WerFault, no Application
     Error events, game install untouched. The 800x600 back buffer was saved as
     800x600 (`bo1_backbuffer: back buffer 800x600 saved to ...`).
   - **Infinite life (finding for Task 8)**: `bo1_testclient_god 1` (with
     `bo1_testclient_passive 5000`, real window + `bo1_testclient_realwindow 1`)
     held p0 at script health 100 / alive 1 for the whole run while zombies were
     in the room; the harness sets FL_GODMODE every frame, so G_Damage returns
     before the damage callbacks. It does NOT protect the other (remote) player:
     p1 is a passive pure client and round-1 zombies can down it at its podium
     from ~98-100 s in some runs - hence the 14-shot burst (below).
   - **Exact final command lines** (both use `tools\`, from the repo root):
     - Host (visible):
       `powershell -NoProfile -ExecutionPolicy Bypass -File tools\headed.ps1 -Commands "+set bo1_zombies 1 +set fs_mods kbcoop,task4shots +set net_port 3074 +set r_normalMap Flat +set r_distortion 0 +set fx_draw 0 +set r_fog 0 +set sm_enable 0 +exec task4final2" -TimeoutSec 200 -SaveLog C:\Users\Dell\AppData\Local\Temp\opencode\task4-final7-host.log`
     - Client (headless):
       `powershell -NoProfile -ExecutionPolicy Bypass -File tools\headless.ps1 -Zombies -Client -MaxSlots 10 -RunDir build\run\c1 -Commands "+set bo1_pureclient 1 +set bo1_assert_nonfatal 1 +wait 300 +connect 127.0.0.1:3074" -AutoQuitMs 140000 -TimeoutSec 170 -TailLines 25 -SaveLog C:\Users\Dell\AppData\Local\Temp\opencode\task4-final7-c1.log`
     - `build\Release\main\task4final2.cfg` (build output, not committed):
       `sv_maxclients 2`, `bo1_expectedplayers 2`, `bo1_assert_nonfatal 1`,
       `net_port 3074`, `task4_final 1`, `bo1_testclient_realwindow 1`,
       `bo1_testclient 1`, `bo1_testclient_god 1`, `bo1_testclient_passive 5000`,
       `bo1_shots "99600-104600/500"` (burst: 14 shots, level 97.2-102.2 s),
       `r_customMode 800x600`, `r_fullscreen 0`, `r_aaSamples 1`, `com_maxfps 30`,
       the effect cvars below, `bo1_autoquit 112000`, `devmap zombie_pentagon`.
       `fs_mods` MUST stay on the command line (FS_Startup reads it before +exec).
   - **Effects off / minimal (verified names in src, all set on the visible
     client)**: r_aaSamples 1, r_picmip_manual 1, r_picmip 3, r_lodBiasRigid 4,
     r_lodBiasSkinned 4, r_normalMap Flat (it is an ENUM: "Flat"=0,
     "Unchanged"=1, not an int), r_distortion 0, r_dof_enable 0, fx_draw 0,
     r_fog 0, r_fog_disable 1, r_enableDlights 0, r_heroLighting 0,
     r_bloomExpansionSource 0, r_motionblur_enable 0, r_filmTweakEnable 0,
     r_flashLightShadows 0, r_spotLightShadows 0, r_enablePlayerShadow 0,
     sm_enable 0. r_picmip is read-only unless r_picmip_manual 1. Do NOT pass
     r_glow / r_specular / snd_enablefx / voice_enable - not registered here.
   - **800x600 gotcha (fixed in `tools\headed.ps1`)**: R_SetCustomResolution
     parses `r_customMode` with `sscanf("%ix%i")`, so the value must be
     `800x600`; `"800 600"` silently fell back to the default 1024x768 (the first
     final run's JPEGs were 1024x768, the fixed runs are 800x600).
   - **Engine changes made for the real-window screenshot** (all committed):
     - `src/gfx_d3d/r_init.cpp`: the swap chain is D3DSWAPEFFECT_COPY also when
       `bo1_testclient_realwindow 1` (not just headless), so the back buffer keeps
       the presented frame.
     - `src/gfx_d3d/r_screenshot.cpp`: `R_TakeScreenshot` takes the back-buffer
       path (`R_TakeHeadlessClientScreenshot`) when `Sys_IsHeadlessClient()` or
       `bo1_testclient_realwindow`; it logs `bo1_backbuffer: back buffer WxH saved
       to ...`. Reason: the old front-buffer path (`GetFrontBufferData`) failed on
       this machine (`CreateOffscreenPlainSurface` 0x8876086c) and would have
       captured the desktop, not the game's 800x600 frame.
     - `src/win32/win_main.cpp` (from the paused session): `bo1_shots`
       (ms-after-init screenshots, with the "A-B/S" burst token) and
       `bo1_clientCommands` (ms-after-CA_ACTIVE commands) also run in a real
       window when `bo1_testclient_realwindow` is set.
     - `tools\headed.ps1`: launches the real window, 800x600 ('x' form), 30 fps,
       effects off, and reports window/WerFault/log/screenshots/exit code.
   - **`mods/task4shots`** (committed, kept for Tasks 5-7): hooks Five's own
     fix-for-the-day script `zombie_pentagon_ffotd::main_start/main_end` (plus
     `_zombiemode_ffotd::*` for the other maps), starts one probe thread per
     level, and at fixed level times reports every player's name, entity number,
     origin, angles, health and alive flag via `SetDvar("task4_probe", ...)`; in
     `task4_final 1` mode it also drives the walk + 180 turn through
     `SetDvar("bo1_testclient_goto/look", ...)`. `println()` is useless for log
     evidence (SP channel 25 is not logged); Dvar_Set logs
     `dvar set task4_probe ...`.
   - **BO1 SP GSC gotchas (each was a fatal `Com_ERROR: Server script compile
     error`; documented in `_shots.gsc`)**:
     1. no `local` keyword - declare by assignment;
     2. no inline array literals - `a = []; a[0] = ...;`
     3. `get_player_num()` is MP-only - SP uses `getplayers()`;
     4. SP has no `level.time` - use `GetTime()` (ms);
     5. `println` is a global function, not a method (`p println()` = unknown);
     6. SP GSC has no `clientCommand` builtin - screenshots must come from the
        engine (`bo1_shots`);
     7. reading a variable before its first assignment is a compile error
        ("uninitialised variable 'px'") - keep both sides of an `if` inside it;
     8. Five calls `zombie_pentagon_ffotd` (not `_zombiemode_ffotd`); hooking
        only the latter never fires on Five;
     9. `mods/` is COPIED into `build\Release\mods` by the CMake `copy_mods`
        target - editing `mods/task4shots/...` does nothing until a build or a
        manual copy syncs it (the FS search path lists the run folder's mods).
   - **fs_mods gotcha**: `fs_mods` must be set on the **command line**
     (`+set fs_mods kbcoop,task4shots`), not in a cfg. `FS_Startup` builds the
     mod search paths from `Com_StartupVariable` (command-line only) *before*
     `+exec` runs, so a cfg-set `fs_mods` is never added to the path and the
     `_modstack` hooks never fire. `FS_ModStackParse` accepts space/comma/
     semicolon separators, so the comma form avoids quoting.
   - **Other logs**: `C:\Users\Dell\AppData\Local\Temp\opencode\`
     `task4-final7-host.log`, `task4-final7-c1.log`, `task4-probe7-host.log`
     (the probe run that measured the spawns: p0 `(-498.1, 2582.6)` yaw -171.8,
     p1 `(-931.8, 2342.9)` yaw 16.2, both alive to 120 s).

## Session 2026-11-25 ~14:3x-16:0x (Task 4 completion, resumed after the pause)

- The pause (subagent `ses_ded4ff62cffe7ZrSHNlIZEaLyI`) is resolved. The only
  remaining piece was the probe (spawn positions) + final run; both are done and
  Task 4 is DONE (evidence above).
- Runs this session: probe4/probe5 (GSC compile failures fixed step by step),
  probe6/probe7 (working probe: spawns measured), final runs 1-7 (screenshot
  path fixed, 800x600 fixed, walk/turn sequence tightened, final7 = the
  evidence run). All game processes were stopped at the end; no busy headless
  slots.
- All other state: Tasks 1-3 DONE; iteration 2 Tasks 4-13 in `PLAN.md`;
  sequential-subagent rule; commit+push rule.

## STOP AFTER TASK 4 (user instruction 2026-11-25)

- **Task 4 is finished (2026-11-25, final7)**: Task 5 is NOT dispatched. This
  file and `PLAN.md` record the Task 4 result + current status; the commit is
  pushed; all BO1Zombies processes are stopped; there are no busy headless
  slots. Tasks 5-13 stay queued for a later session; resume by re-reading this
  file + `PLAN.md`.
- Task 4 subagent: `ses_ded104d7fffeX4UTwZ4tsuWikZ` (resumed 2026-11-25 after
  the pause; final run tag "final7", evidence above).
- **Map policy (user instruction 2026-11-25, also in `PLAN.md`):** Tasks 4-8
  run on **Nacht der Untoten** (`+devmap zombie_cod5_prototype`, the smallest
  zombie map in the install: 585 KB English asset file). If the Task 4
  evidence above was captured on Pentagon before this instruction, it is being
  re-run on Nacht (subagent follow-up sent). Task 9 order: the four classic
  maps first — `zombie_cod5_prototype` (Nacht), `zombie_cod5_asylum`
  (Verrueckt), `zombie_cod5_sumpf` (Shi No Numa), `zombie_cod5_factory`
  (Der Riese) — then all remaining maps sorted by `zone\Common\<zone>.ff`
  size, smallest first: `zombie_pentagon` (Five, 45.99 MB), `zombie_theater`
  (Kino, 46.58), `zombie_moon` (Moon, 49.17), `zombie_cosmodrome`
  (Ascension, 50.64), `zombie_coast` (Call of the Dead, 51.05),
  `zombie_temple` (Shangri-La, 54.29), `zombietron` (Dead Ops Arcade, 87.49).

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
  `KisakBlack`, the PDB folder, `pluto_t5_full_game`. Exceptions with **full access
  rights** (user-granted 2026-11-25: read/write/modify, merge PRs, compile; upstream
  GitHub PRs may be used to fix bugs): `C:\dev\projects\github\OpenAssetTools` (T5
  PRs at https://github.com/Laupetin/OpenAssetTools/pulls),
  `C:\dev\projects\github\gsc-tool`, `C:\dev\projects\github\gsctool`.
- Commit each bigger change. Keep `LICENSE`. Keep `handoff.md` current.
- **After each git commit: push to origin** (`git@github.com:lstolcman/bo1zm.git`,
  remote added 2026-11-25).
- Native .exe only — no wasm/web changes.
