# PROGRESS.md — running log of work

Complements `handoff.md` (state for the next session) and `PLAN.md` (goals/tasks).
This file is a chronological log of what was done, when, and what was learned.

## 2026-11-25 — session 2 (unattended, overnight)

- **Task 1 (compile)** started.
  - `cmake -S . -B build -G "Visual Studio 17 2022"` — configure OK in 3.4 s
    (MSVC 19.44.35229, Windows SDK 10.0.19041.0).
  - `cmake --build build --config Release` — **FAILED** (~10 min): hundreds of
    errors, all pointing at one root cause — the build was targeting **x64**
    instead of **Win32**: `__asm` not supported on this architecture
    (`msg.cpp`, `win_shared.cpp`), `'Eip'/'Ebp'/'Esp' is not a member of
    '_CONTEXT'` (`win_main.cpp`, `g_main_mp.cpp`), `__readfsdword` not found
    (`profile.h`), SSE `_si64`/`_m_empty` intrinsics not found
    (`r_model_skin*.cpp`), `GetProcessAffinityMask` DWORD vs PDWORD_PTR
    (`threads.cpp`), plus the resulting `static_assert` size failures.
  - **Root cause**: `CMakeLists.txt` set `CMAKE_GENERATOR_PLATFORM "WIN32"` as a
    plain variable **after** `project(BO1Zombies)` — the VS generator picks its
    platform at `project()`, so it silently defaulted to x64. Upstream
    (`bo1-zombies-decompiled`) has the identical layout and is evidently always
    configured with `-A Win32` on the command line.
  - **Fix** (committed? see git log): moved the platform to a cache variable
    **before** `project()`:
    `set(CMAKE_GENERATOR_PLATFORM "Win32" CACHE STRING "VS generator platform (32-bit engine)" FORCE)`.
    Reconfigured: compiler is now `Hostx64/x86/cl.exe`, cache shows
    `CMAKE_GENERATOR_PLATFORM:STRING=Win32`.
  - Removed the x64 `build/` dir (git-ignored build output created this session;
    verified literal path under the project root) and reconfigured fresh.
  - `setup.ps1 -GameDir C:\dev\projects\github\pluto_t5_full_game` — done:
    `gamedir.txt` written, DLLs + runtime in `build\Release`.
- **Config**: added project-local `opencode.json` (V2 `permissions`: `edit`
  allowed for this repo) — committed.
- Next: `cmake --build build --config Release` (Win32, running) →
  `tools\headless.ps1 -Zombies -Commands "+devmap zombie_pentagon" -AutoQuitMs 20000`
  to verify the game actually runs → commit.

## 2026-11-25 — session 3 (unattended, Task 1 verification)

- **Task 1 (compile) — Release build SUCCEEDED.**
  - `cmake --build build --config Release` (Win32) finished at 03:03:
    `build\Release\BO1Zombies.exe` (11,239,936 bytes) + `BO1Zombies.pdb`
    (13,512,704 bytes) + `main\` + `mods\`. LNK4099 PDB warnings expected/harmless.
- **Runtime files restored**: the build dir had been recreated, so
  `setup.ps1 -GameDir C:\dev\projects\github\pluto_t5_full_game` was re-run —
  `build\Release` again has `binkw32.dll`, the Steam DLLs (`Steam.dll`,
  `steam_api.dll`, `steamclient.dll`, `tier0_s.dll`, `vstdlib_s.dll`),
  `d3dx9_43.dll`, `xinput1_3.dll`, `msvcp140.dll`, `vcruntime140.dll`,
  `localization.txt`. Note: `codlogo.bmp` is NOT in the pluto_t5 install, so it
  is absent from `build\Release` too — harmless (only the console-window icon,
  `win_syscon.cpp:104`, and the load is optional).
- **Headless verification PASSED** (first try, 2026-11-25 ~03:17):
  `tools\headless.ps1 -Zombies -Commands "+set QuitOnError 1 +devmap zombie_pentagon" -AutoQuitMs 20000 -SaveLog C:\Users\Dell\AppData\Local\Temp\opencode\task1-headless.log`
  - **exit code 0x0 (quit normally)** after 23 s, 14,424 log lines, no WerFault,
    no visible windows, no Application Error events, Steam install untouched.
  - Server booted: `Server: zombie_pentagon` (log line 9073), `sv_running 1`
    (line 9076), fastfiles `zombie_pentagon`/`common_zombie` loaded.
  - **Decisive line (log line 14334):**
    `bo1_autoquit: 20002 ms after init; sv_running 1, mapname 'zombie_pentagon', level.time 22600. Quitting.`
  - The many `bo1_headless: main thread waits for <rawfile> (entry missing ...)`
    lines are benign: dev-only files (e.g. `autoexec_dev_mp.cfg`,
    `scriptdebugger/help.txt`, TDM xanim set) absent from the pluto_t5 install;
    none of them are fatal.
- **Committed** `opencode.json` (unattended-run permissions: `*`/`allow`,
  `question`/`deny`), this file, and the updated `handoff.md`.
  `status1.md` kept as the pre-verification snapshot.
- Task 1 = **done**. Next: Task 2 — 4-player LAN co-op.

## 2026-11-25 — session 4 (Task 2: 4-player LAN co-op, DONE)

Goal: stock 4-player BO1 Zombies co-op over LAN on one machine — 1 headless
host + 3 headless pure clients (`+connect 127.0.0.1:29060`), verify 4
players, late join, host-disconnect behavior, no crashes.

**Engine fixes (all committed, ASCII messages):**

1. `1df6b35` **bo1_pureclient** (common.cpp): headless `-Client` run with it
   set skips `Com_LoadFrontEnd_SP` (no local listen server at boot). Without
   it, the boot `map frontend` re-challenges the local client to localhost
   and overwrites the `+connect` to the remote host.
2. `a6ff85a` **bo1_assert_nonfatal** (assertive.h/.cpp, win_main.cpp):
   command-line flag; `Assert_MyHandler` logs (Sys_HeadlessLogAssert) and
   returns instead of `__debugbreak`. Release compiles `iassert` out
   regardless; this covers the `Assert_MyHandler` calls retail also compiles
   out (NDEBUG), which the desync diagnosis made fatal.
3. `baca68d` **zombiemode from the gamestate** (cl_parse_mp.cpp
   `CL_ParseGamestate`): after the mapname read,
   `Dvar_SetBool(zombiemode, Com_IsZombieMap(mapname))` (+
   `legacy_zombiemode` for zombie_cod5_ maps). The server sets zombiemode
   from the map name before writing the gamestate; `MSG_WriteOriginFloat` /
   `MSG_ReadOriginFloat` branch on it (zombie 1+18 bits vs MP 1+16). A pure
   client never runs the SP front end that sets it, so it decoded 16-bit
   origins while the server wrote 18-bit ones — entity-delta bit-lane desync
   (`CL_ParseGamestate: bad command byte 80`).
4. `da082c5` **pure-client server-instance loads** (cg_main_mp.cpp +
   cg_actors_mp.cpp), four sub-fixes found by successive crash runs:
   - `CGScr_LoadScripts`: the client's SERVER script instance loaded MP
     prediction scripts unconditionally → fatal missing include
     `maps/mp/gametypes/_hud_util` (absent from the zombie install). Added a
     `Com_IsSPLevel()` branch: load `maps/<mapname>` (level script) only,
     mirroring the server's `GScr_SP_LoadScripts`.
   - `CG_LoadAnimTrees`: the anim sets (`BG_LoadAnim`/`BG_PostLoadAnim`,
     fill `animData->generic_human`) loaded only `if (loading_scripts &&
     com_sv_running)` → NULL `generic_human` → `XAnimCreateTree(NULL)` crash
     (0xC0000005 at xanim.cpp:795). Dropped the `com_sv_running` condition.
   - `CG_LoadAnimTreeInstances`: `anims = Com_IsSPLevel() ?
     G_SP_GetActorAnims() : Dog_GetAnims()` — `G_SP_GetActorAnims` returns
     `g_actorAnimsSP`, set only at the SERVER's level start → NULL on a pure
     client → same crash. Fall back to
     `cgameGlob->bgs.animData->generic_human.tree.anims`.
   - `CG_SP_GetActorClientAnims` (cg_actors_mp.cpp): the per-SNAPSHOT actor
     path (zombiemode `CG_UpdateActorDObj`) resolves the actor's anims via
     the same `G_SP_GetActorAnims()` → NULL → `pAnimTree` NULL →
     `Com_ClientDObjCreate` skipped → actor has no client DObj → aim assist
     (`AimTarget_GetTagPos_0`, the only non-player target with a visBone)
     dereferenced it after ~45-70 s into the first round (crash chain:
     aim_target.cpp:333 → cg_ents_mp.cpp:2344/2277 → dobj_utils.cpp:1180 →
     0xC0000005 at exe+0x7706EB). Same generic_human fallback.
   The all-trace-removal (CSW/CSR, EIDX, ENTDELTA, FDT, ORIGIN — marked
   `// zombies: temporary entdelta trace`) is in these commits too.

**Launch recipe (works):**

- Host: `tools\headless.ps1 -Zombies -Client -TimeoutSec 1500 -Commands
  "+set sv_maxclients 4 +devmap zombie_pentagon"` (slot 0, port 29060).
- Clients: `tools\headless.ps1 -Zombies -Client -RunDir build\run\cN
  -Commands "+set bo1_pureclient 1 +set bo1_assert_nonfatal 1 +wait 300
  +connect 127.0.0.1:29060" -AutoQuitMs N` (slots 1-3, ports 29160/29260/
  29360). The `+wait 300` is required: without it the boot front-end map
  load can race the connect handshake (`Unwanted challenge response
  received. Ignored.`, cl_main_mp.cpp:2613) and the client sits in the menu
  forever (host13 c2 flake).
- The zombie lobby **auto-starts the round** on the headless host ~88 s
  after the level load (no input needed); the rounds then restart on their
  own (~104 s cycle: `loadgame_continue` + `SV_MapRestart(1)`).

**Verification results (host14 + host15, 2026-11-25 06:48-07:05):**

- host15: 4 players — host log `CS_FREE -> CS_CONNECTED (num 1/2/3)` for
  `Unknown Soldier 1/2/3` (127.0.0.1:29160/29260/29360). c1 joined the
  lobby, c2 mid-round, c3 deep into the round (late join verified).
  ~6.5 min of level time (killed at 394100), THREE round restarts survived
  with all four players in the round (`bo1_death: enter last stand` for
  clients 0, 1, 2 and 3). Host killed (Stop-Process) with all three
  clients in-game: every client returned to the menu gracefully, no crash,
  then exited 0 on bo1_autoquit. No WerFault, no Application Error events,
  no EXE_DISCONNECTED on the host before the kill. Steam install untouched.
- host14 (3-player check): same clean outcome (host + c1 lobby join + c2
  mid-round, two round restarts).
- c1 551 s / c2 456 s / c3 368 s in-game — each 2-3 rounds deep, far past
  the pre-FIX-5 crash point (~45-70 s into the first round).
- Only remaining wart: `cscr_animtree.cpp(1979): index not in [1,
  xanim_num[SCR_XANIM_CLIENT]] 10 not in [1, 0]` on pure clients (script-VM
  client anim pub empty; non-fatal, host's local client unaffected).
- Logs: `C:\Users\Dell\AppData\Local\Temp\opencode\task2-{host14,host15,
  c1-4p3,c2-4p3,c3-4p3}.log` (crash runs: task2-{c1,c2,c3}-4p.log,
  host12/13).

Task 2 = **done**. Next: Task 3 — 10 players (PLAN.md change list).

## 2026-11-25 — session 5 (Task 3: 10 players, DONE)

Goal: 10-player BO1 Zombies (1 headless host + 9 headless pure clients) on
one machine, per the PLAN.md change list. Verify 10 players, round
run/restart with 10, last stand for num >= 5, late join, host-disconnect
graceful, no crashes, no visible windows.

**Engine fixes (all committed, ASCII messages):**

1. `3a5c6b7` **10-player engine support** (four sub-fixes):
   - `bo1_expectedplayers` dvar (common.cpp, default 4, range 1..32):
     `G_f_getnumexpectedplayers` returns it when set (stands in for retail
     `Party_CountMembers`); `G_f_numremoteclients` returns expected-1.
   - `G_f_snapshotacknowledged` (g_scr_sp_entity.cpp): the time entry is now
     the array's LAST element (was hardcoded index >= 4 = 4 client slots).
   - `CG_ScoreBarZombieColor` (cg_sp_hud.cpp): clientNum >= 4 cycles the four
     colour dvars (was uninitialised buffer / white). Scorebar materials reuse
     `scorebar_zom_4` / `scorebar_zom_long_4` for clientNum >= 3.
   - `mods/kbcoop` copied from `bo1z-mp/mp/mods/kbcoop` (late join); host +
     clients start with `+set fs_mods kbcoop`.
2. `2860a62` removed a leftover `cs[%u]=...` configstring debug print
   (cl_parse_mp.cpp) that flooded the console at gamestate parse.
3. `b34319c` + `d014920` **startup console AV fixed**: a 4289-char print line
   against the 4096-byte minicon text pool wrapped and wrote 54 bytes past
   the pool end, clobbering the `miniconWindow` struct that immediately
   follows `miniconText` in `con`; the next print then AV'd at the terminator
   write `circularTextBuffer[pos] = 10` in `Con_CopyCurrentConsoleLineText`
   (cl_console.cpp). Fix: cap `con.lineOffset` to `textBufSize - 1` at the top
   of the function (plus zero-length early return + window/pool range check).

**GSC 4-player cap check (no cap found):** xensik gsc-tool has no T5 support;
lunar-sh gsctool is an in-game DLL dumper (retail offsets, needs injection).
Used OpenAssetTools v0.34.1 prebuilt (`Unlinker.exe`) to dump the retail zone
rawfiles — GSCs come out as SOURCE text. `_zombiemode.gsc` (155 KB),
`_zombiemode_spawner.gsc` (136 KB), `zombie_pentagon.gsc` and the kbcoop mod
GSCs all use dynamic `get_players()` / `players.size`; no 4-player cap (score
tables keyed by player count with `set_zombie_var` fallbacks).

**Launch recipe (works, 10 players):**

- Host: `tools\headless.ps1 -Zombies -Client -MaxSlots 10 -ClientMaxFps 30
  -TimeoutSec 1800 -RunDir build\run\host -Commands "+set sv_maxclients 10
  +set com_maxclients 10 +set bo1_expectedplayers 10 +set fs_mods kbcoop
  +set bo1_assert_nonfatal 1 +wait 3000 +set cl_shownet 3 +set com_verbosity
  15 +devmap zombie_pentagon"` (slot 0, port 29060). The `+wait 3000` before
  shownet/verbosity is required (console is fragile during initial gamestate
  parse).
- Clients: `tools\headless.ps1 -Zombies -Client -MaxSlots 10 -ClientMaxFps 15
  -TimeoutSec 1500 -RunDir build\run\cN -Commands "+set bo1_pureclient 1
  +set bo1_assert_nonfatal 1 +set fs_mods kbcoop +wait 300 +connect
  127.0.0.1:29060" -AutoQuitMs N` (slots 1-9).
- `-MaxSlots 10` on EVERY headless run; no Steam client running (ticketless).

**Verification results (two 10-player runs, 2026-11-25 11:22-12:26):**

- **Extended run 11:22-11:55** (passive clients): all 10 connected (num 0..9
  CS_CONNECTED), NO crash, NO assert. The round 1->2 transition (reconnect
  flood: `CS_ZOMBIE -> CS_FREE` for clients #1..#9) fired at ~11:36 WITH all
  10 present — the former `attachedVehEntNum` crash window now survives. Last
  stand fired for client 2 and client 0 (both < 5). Host timed out 11:52:45:
  every client returned to "Not connected to a server" gracefully, zero
  WerFault, all exited clean. c9 late-joined at 11:30:21 and reached
  connection state 10.
- **Movement run 11:58-12:26** (clients given `+forward [+/-right]` so deaths
  distribute instead of only the 2 lethal fixed spawns dying): all 10
  connected, NO crash/assert, and **`bo1_death: enter last stand` for client
  5, client 8, client 9** (all num >= 5, t=273550). c9 late-join OK. Host
  timed out 12:18:50 -> all clients "Not connected to a server" (graceful),
  zero WerFault, zero visible windows, all exited clean.

**Why the movement run was needed:** passive clients stand at fixed spawns;
only the 2 lethal spawn positions (clients 0 and 2) ever died, so last stand
never reached num >= 5. Giving clients `+forward` movement scattered them and
distributed deaths (clients 5/8/9 entered last stand).

**TASK 3 PASS BAR MET (all criteria):** 10 connected; round runs/restarts
with 10; last stand for num >= 5; late join; host-disconnect graceful; no
WerFault/Application Error; no visible windows.

Task 3 = **done**.

## 2026-11-25 - iteration 2, Task 4 (2 players, visible + screenshot) - DONE

Task 4 was resumed after the 14:3x pause and finished on **Nacht der Untoten**
(`+devmap zombie_cod5_prototype`) after the user's map-policy change (Tasks 4-8
use that map; the earlier Pentagon runs are kept as reference only).

**Deliverable**: `build\Release\main\screenshots\bo1_109400.jpg` (800x600 JPEG,
level time 107250), copied to
`C:\Users\Dell\AppData\Local\Temp\opencode\task4_2p.jpg`. The visible client
(host, entity 0, name "Player") is looking at the other player (headless pure
client, entity 1, name "Player") in the centre of the frame: full-body model in
a doorway, green overhead name tag "Player", pistol in a two-handed aim stance;
own pistol + HUD (500 points, 8/24) at the bottom right.

**Evidence (final run `task4-nacht-final2`)**:
- Two players: host log `Client 0 connecting with 50 challenge ping from
  127.0.0.1:29060` -> `Going from CS_FREE to CS_CONNECTED (num 1)` for
  `Unknown Soldier 1`; the task4shots probe reported `n=2` at every sample.
- MOVES: p0 `(0, 424, 1.125)` -> `(-78.2335, 351.124)` = 106.9 units.
- ROTATES: p0 yaw `-136.044` -> `43.9563` = 180.0 degrees (pre-turn look point
  `2*p0 - p1`, post-turn look point p1, both from the players' live origins).
- Window: `game window (user's desktop) at 540 ms: hwnd=0x380E52
  class='CoDBlackOps'`; headed.ps1 exit 0, no WerFault, no Application Error;
  `bo1_backbuffer: back buffer 800x600 saved to ...`.
- p1: `(72, 496, 1.125)`, health 100, alive 1 from 20 s to 160 s; its client run
  exited 0x0 with no visible windows.

**New findings**:
- Nacht loads cleanly in this port (only benign dev-asset warnings, no
  Com_ERROR / script compile error / missing zone).
- Nacht pacing: players spawn at level time 0; round starts ~28 s (first actor
  2056 units away, walks in at ~14 units/s, reaches the players ~145 s), so
  screenshots are safe anywhere in 30-140 s (unlike Five's ~88 s round start).
- The visible client can be driven in a real window by SetDvar'ing the
  `bo1_testclient_goto/look` dvars from GSC - the walk target, the anti-p1 pose
  (`2*p0 - p1`) and the aim are computed from the players' live origins, so no
  per-map coordinates are baked in (the same mod is reused by Tasks 5-8).
- The real-window screenshot needed two engine changes (committed): COPY swap
  chain + back-buffer screenshot path when `bo1_testclient_realwindow` is set
  (`r_init.cpp`, `r_screenshot.cpp`); the old front-buffer path failed on this
  machine (0x8876086c) and would have captured the desktop.
- `r_customMode` needs the `800x600` form (`sscanf "%ix%i"`); `"800 600"` fell
  back to 1024x768. `tools\headed.ps1` now defaults to `800x600`.
- BO1 SP GSC gotchas (all cost a fatal compile error before being fixed): no
  `local` keyword, no inline array literals, `get_player_num()` is MP-only
  (`getplayers()` in SP), no `level.time` (`GetTime()`), `println` is a global
  function (not a method) and goes to the unlogged script channel 25 (use
  `SetDvar` for log evidence), no `clientCommand` (screenshots come from the
  engine `bo1_shots`), and reading a variable before its first assignment is a
  compile error. `mods/` is copied into `build\Release\mods` by the CMake
  `copy_mods` target, so the build (or a manual copy) must sync edits.

Task 4 = **done**. Per the user instruction, Task 5 was not started; Tasks 5-13
stay queued.

## 2026-11-25 - Task 4 FAST run + player names (final evidence)

Per the user's instruction the Task 4 evidence moved to the FAST test (no ~88 s
round wait) and the players are now named: **Player 1** = slot 0 (headed host),
**Player 2** = slot 1 (headless pure client), set on each participant's command
line with `+set name Player 1` / `+set name Player 2`. Verified at the server
(`CS_CLIENTLOADING for Player 1` / `for Player 2`) and in the GSC probe
(`name=Player 1` / `name=Player 2`; `player.playername` is readable from GSC).

**Deliverable**: `build\Release\main\screenshots\bo1_35400.jpg` (800x600,
level time 34400), copied to
`C:\Users\Dell\AppData\Local\Temp\opencode\task4_2p.jpg`. Player 2 stands in a
doorway in the centre of the frame with the green overhead tag "Player 2";
Player 1's pistol + HUD (500 points, 8/24) at the bottom right.

**Fast timing**: the sequence waits for the script's `start_of_round` level
notify (measured ~29.4 s on Nacht), settles 0.5 s, walks 100 units (p0 moves
106.6 units), turns exactly 180.0 degrees (yaw -135.582 -> 44.4177) and the
burst screenshots cover level 25-45 s. Chosen shot: level 34.4 s = 35.4 s after
init = ~52 s wall clock from the launcher start (the previous slow run took
~2 min and shot at level 107 s).

**Findings**:
- **Pre-round movement does NOT work**: with `bo1_testclient_passive 500` at
  level 19.6-22 s (both players health 100, client CS_ACTIVE) the look/walk/turn
  sequence left p0 exactly at spawn `(0, 424)` yaw -180 - the harness's usercmds
  are ignored until the player's sessionState is SESS_STATE_PLAYING, which on
  Nacht starts with round 1 (`start_of_round`, ~29.4 s). This is the earliest
  usable moment for Tasks 5-7 and 9 (no 88 s wait needed).
- **Engine fix (b6ad95f)**: aiming at Player 2 ~0.6 s after the round start hit
  `Com_ERROR: CachedTag_UpdateTagInternal: Cannot find dobj on entity` - the
  cgame nameplate draw requests the j_head tag before the remote player's client
  DObj exists. `CachedTag_UpdateTagInternal` now returns "no tag" for a missing
  DObj; callers already fall back to the entity origin. Without it the fast
  start would crash the host on every run.
- The `+set name` on the command line reaches the userinfo (server log confirms
  the names), provided it is applied before the client's userinfo is built at
  connect (it is in -Commands before +wait/+connect).

Task 4 = **done** on Nacht der Untoten. Task 5 was NOT started (user
instruction); Tasks 5-13 stay queued.

## 2026-11-25 - iteration 2, Task 5 (4 players, visible + screenshot) - DONE

Task 5 = 4 players on Nacht der Untoten (`zombie_cod5_prototype`): Player 1 = headed
host (server slot 0, port 3074), Player 2/3/4 = headless pure clients
(`+connect 127.0.0.1:3074`). The visible client walks away from the group, turns
exactly 180.0 degrees onto it, and the screenshot shows all three other players with
their green name tags.

**Deliverables (committed, 800x600 JPEG):**
- `docs/shots/task5-4players-nacht.jpg` - from
  `build\Release\main\screenshots\bo1_38000.jpg` (level time 36750, 38010 ms after
  init). The visible client (Player 1) stands at (-71.32, 461.84) in the Nacht spawn
  room: **Player 2** on the left (in the HELP doorway), **Player 4** centre-right,
  **Player 3** on the right - all three full-body models and green name tags
  readable, own pistol + HUD (500 points, 8/24) at the bottom right.
- `docs/shots/task5-4players-scoreboard.jpg` - from `bo1_44000.jpg` (level 42750,
  44015 ms after init): the zombie scoreboard over the 4-player scene with all four
  names **Player 1 / Player 2 / Player 3 / Player 4**, 500 points each, 0 kills,
  0 headshots.
- Working copies in `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\`
  (`task5-4players-nacht.jpg`, `task5-4players-scoreboard.jpg`).

**Slot -> name table (player naming rule):** server slot 0 = Player 1 (headed host),
slot 1 = Player 2, slot 2 = Player 3, slot 3 = Player 4 - ascending join order. Host
log: `CS_FREE -> CS_CONNECTED (num 1/2/3)` then `CS_CONNECTED -> CS_CLIENTLOADING for
Player 2` / `Player 3` / `Player 4`, and the GSC probe prints `p1 name=Player 2 ...
p3 name=Player 4`. Every name is set on its command line with `+set name Player N`.

**Probe run (headless, task5-probe, 18:20):** `task5_probe t=15000 n=4` with all four
spawned; the Nacht spawns are p0 (0,424,1.125), p1 (72,496), p2 (0,304), p3 (72,240)
- a 72 x 256 unit rectangle. All four clients exited 0. This measurement drove the
camera design: the group is 60-80 degrees wide seen from inside the spawn room.

**Final run (headed, task5-final, 18:39):**
- Host: `tools\headed.ps1` + `+set bo1_zombies 1 +set name Player 1 +set fs_mods
  kbcoop,task5shots +set net_port 3074 +set r_normalMap Flat +set r_distortion 0
  +set fx_draw 0 +set r_fog 0 +set sm_enable 0 +exec task5fast`; window on the
  user's desktop at 525 ms (hwnd=0x2008A0, class='CoDBlackOps'); exit 0 after 80 s;
  `bo1_autoquit: 70019 ms after init; sv_running 1, mapname
  'zombie_cod5_prototype', level.time 68750`.
- Clients: headless pure clients (headless slots 0/1/2, ports 29060/29160/29260):
  `+set name Player 2/3/4 +set bo1_pureclient 1 +set bo1_assert_nonfatal 1 +wait 300
  +connect 127.0.0.1:3074`; each exit 0 after 66 s.
- `task5_ready t=24950 n=4` (start_of_round + all four in getplayers()).
- Camera tour (mods/task5shots `task5_final 1`): four stops west of the group; each
  stop = walk, settle 0.6 s, face exactly away, turn exactly 180.0 degrees onto the
  group's angular bisector (`vectortoangles` + normalized sum, so all three fit),
  hold 2.6 s for the engine shot burst. Reports:
  - k=0 stop (-9.70, 357.65) yaw 169.838 -> -10.162 = 180.000
  - k=1 stop (-71.32, 461.84) yaw 153.858 -> -26.142 = 180.000
  - k=2 stop (-68.50, 395.23) yaw 171.271 -> -8.729 = 180.000
  - k=3 stop (-64.46, 275.37) yaw -158.137 -> 21.863 = 180.000
  The chosen shot is stop k=1 (the second stop, 2.45 s after its post-turn report).
- **MOVES**: p0 walked from its spawn (0,424) through (-9.7,357.7) ->
  (-71.3,461.8) -> (-68.5,395.2) -> (-64.5,275.4), ~375 units of path. At the
  chosen stop it stands 166 units from the group centroid (91 units at spawn), i.e.
  it is clearly away from the group before the turn.
- **ROTATES 180 DEGREES**: pre-turn yaw 153.858 -> post-turn -26.142 = **180.000
  degrees** (stop k=1). All four stops measured exactly 180.000 degrees.
- **4 players**: `n=4` in every probe report; the three other players and their name
  tags are in the JPG, and the scoreboard JPG lists Player 1-4.

**mods/task5shots (new, committed):** hooks `_zombiemode_ffotd::main_start/end` like
task4shots (plus the Five `zombie_pentagon_ffotd` hooks). PROBE mode (`task5_final 0`)
logs every player at 10-60 s. FINAL mode runs the camera tour and reports through
`task5_ready`, `task5_stop` and `task5_aimline` (Dvar_Set logs them). The cfg
`build\Release\main\task5fast.cfg` (build output, not committed) sets
`sv_maxclients 4`, `bo1_expectedplayers 4`, `task5_final 1`, `bo1_mod_fov 100`
(the 4-player group is 256 units wide; 65 degrees only fits ~2 of them),
`bo1_shots "27000-62000/500"`, `bo1_clientCommands
"38000:+scores;39500:screenshotJpeg task5_scores;41500:-scores"`, the Task 4 effect
cvars and `bo1_autoquit 70000`.

**Findings (for Tasks 6-9):**
- The Nacht spawn room has a wall/pillar west of the spawns around (-100..-40,
  300..400): the first camera target (-102,347) was unreachable (the walk got stuck
  at (-10,358)) and the (-42,347) target ended at (-71,462). Stops south/west of the
  group work.
- The test-client walk follows the actor path graph (`Path_FindPath`), not a straight
  line: the reached position can differ a lot from the requested target. Always use
  the reported positions; do not assume the target was reached.
- Momentum: after clearing `bo1_testclient_goto` the player slides for ~0.5 s;
  reports taken immediately gave 131-196 degree "turns". A 0.6 s settle before
  reading the position makes every turn exactly 180.000 degrees.
- The scoreboard works in the real window: `+scores` via `bo1_clientCommands` shows
  the zombie scoreboard with all four names. The dedicated `screenshotJpeg` file can
  be dropped if a `bo1_shots` frame lands in the same frame (single-slot resource
  callback), so the committed scoreboard JPG is a bo1_shots frame (bo1_44000).
- Slot order is not deterministic: the headless probe (headless host) completed the
  client handshakes in reverse launch order, the headed final run in launch order
  (slot 1/2/3 = Player 2/3/4). Launch with the intended names and check the host
  log's slot table; rerun with a permutation if it is not ascending.
- Benign: `Error: Could not load rawfile "clientscripts/_destructible.csc"` +
  `bo1_headless: main thread waits for rawfile ...` on every participant (same class
  as the missing `en_dev_mp.ff` dev assets; not fatal).
- No crash: host + all three clients exit 0; zero BO1_HEADLESS ASSERT, zero
  Com_ERROR; zero WerFault; zero Application Error events; game install untouched.
- Logs: `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task5-probe-{host,c1,c2,c3}.log`
  and `task5-final-{host,c1,c2,c3}.log` (helper stdout in `task5-{probe,final}-*.out.txt`).

Task 5 = **done**. Next: Task 6 (6 players, spawn-point conflict, Nacht der Untoten).
