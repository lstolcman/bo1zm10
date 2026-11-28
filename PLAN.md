# bo1zm10 — BO1 Zombies co-op, 10 players, native .exe only

Goal: play BO1 Zombies with friends like the original (connect together, play against
zombies), with max players raised from 4 to 10.

Scope: **the Windows .exe only.** The web/wasm build (vel.gg/bo1z, `bo1z-mp`) is out of
scope and stays unmodified — it is used as a read-only reference.

**2026-11-27 status:** Tasks 23-32 are DONE and passed the joint regression (headless 4p,
headed 2p, crash folder); see `docs/task23-31-final-verification.md` and
`docs/task32-player-name-row.md`. **Task 33 is also DONE and the Task 32 + Task 33 joint
check is PASS on one build** (headless sound+UI, headed Game and Sound tabs); see
`docs/task32-33-verification.md`. **Task 34** (player-name cursor/main-menu commit
and quit/map-load crash) is DONE and user-verified
(`docs/task34-player-name-cursor-and-quit.md`). **Task 35** (`onlinegame` = network
session; private-match client assert) is **DONE** (below; write-up
`docs/task35-onlinegame-session.md`). **Task 36** (rawfile pool 1024 -> 2048 +
two-map stress) is **DONE** (max rawfile 1031/2048). **Task 37** (other-pool
budgets + `r_image` list fix, the residual Task 36 observations) is queued
**TO BE STARTED**; its detailed spec lives in
`dev/tasks/task37-pool-budget-followups/task37-pool-budget-followups.md` and is
not duplicated here.

## Task list

1. **Compile the game** — make `BO1Zombies.exe` work.
2. **Stock 4-player zombies** — make it work over LAN (host + `connect`).
3. **10-player zombies** — make it work.

## Project layout

| path | role |
|---|---|
| `C:\dev\projects\github\bo1zm10` | **project dir, git repo — all edits and commits land here** |
| `C:\dev\projects\github\bo1z-mp` | do NOT edit: web co-op patch set; reference + source of the `kbcoop` GSC mod |
| `C:\dev\projects\github\bo1-zombies-decompiled` | do NOT edit: upstream engine this repo copies from |
| `C:\dev\projects\github\KisakBlack` | do NOT edit: MP sibling, reference only |
| `C:\dev\projects\github\Call of Duty - Black Ops PC Server` | do NOT edit: PDB files |
| `C:\dev\projects\github\pluto_t5_full_game` | do NOT edit: game files (`main\`, `zone\`, DLLs) — read in place as the release asset source |
| `C:\dev\projects\github\bo1zmax_full_game` | **full access** (user-granted 2026-11-26): release output tree — Task 20 writes `build_verification\<id>\`, Task 21 writes `distribution\<id>\`. Plain files, **not a git repo** (never `git init`/commit there); the distribution holds only our files, never game data |
| `C:\dev\projects\github\gsc-tool` | **full access** (user-granted 2026-11-25: read/write/modify, merge PRs, compile): GSC decompiler, https://github.com/xensik/gsc-tool |
| `C:\dev\projects\github\gsctool` | **full access** (user-granted 2026-11-25: read/write/modify, merge PRs, compile): GSC decompiler, https://github.com/lunar-sh/gsctool — README: supports **T5** (BO1) |
| `C:\dev\projects\github\OpenAssetTools` | **full access** (user-granted 2026-11-25: read/write/modify, merge PRs, compile): CoD WAD/fastfile modding tools, https://github.com/Laupetin/OpenAssetTools — supports **T5** as well; T5-related PRs at https://github.com/Laupetin/OpenAssetTools/pulls — use once needed |
| `C:\dev\projects\github\raw_pdb` | do NOT edit: PDB tool, https://github.com/MolecularMatters/raw_pdb |
| `C:\dev\projects\github\DumpPDB` | do NOT edit: PDB tool, https://github.com/Baromir19/DumpPDB |

## Toolchain (build machine)

- **REA MCP** — reverse-engineering MCP server is available in this environment
  (disassembly / PDB analysis). Use it for anything that needs the retail exe or the
  PDBs in `C:\dev\projects\github\Call of Duty - Black Ops PC Server`.
- **PDB tools** (cloned, do not edit) — for reading/dumping the retail PDBs:
  - `C:\dev\projects\github\raw_pdb` — https://github.com/MolecularMatters/raw_pdb
  - `C:\dev\projects\github\DumpPDB` — https://github.com/Baromir19/DumpPDB
- **GSC decompilers** (cloned; **full access rights granted by the user**, 2026-11-25:
  read, write, modify, merge PRs, compile — use upstream GitHub PRs to fix bugs) —
  for reading the retail zombie scripts in the install's zones (Task 3, step 5):
  - `C:\dev\projects\github\gsc-tool` — https://github.com/xensik/gsc-tool
  - `C:\dev\projects\github\gsctool` — https://github.com/lunar-sh/gsctool — README:
    supports **T5** (BO1), so prefer it for the retail zombie scripts
- **CoD WAD/fastfile modding tools** (cloned) — for reading/editing the install's
  WADs and fastfiles (Task 3: retail `_zombiemode.gsc`, menu data):
  - `C:\dev\projects\github\OpenAssetTools` — https://github.com/Laupetin/OpenAssetTools
    — supports **T5** as well. **Full access rights granted by the user** (2026-11-25):
    read, write, modify, merge PRs, compile. T5-related PRs at
    https://github.com/Laupetin/OpenAssetTools/pulls — merge/use once needed.
- **Capstone 6.0.0** — disassembly framework installed at
  `C:\dev\software\capstone` (x64 SDK): `bin\cstool.exe` (CLI disassembler for
  x86/x64/arm/arm64/mips/ppc/riscv/...), `bin\capstone.dll`, a static
  `lib\capstone.lib`, `include\capstone\*.h`, and the CMake package
  `lib\cmake\capstone` (`capstone::capstone_shared`, `capstone::capstone_static`,
  `capstone::cstool`). Use it for standalone disassembly and 64-bit tooling. The
  shipped binaries are **x64 only**, so they cannot link into the 32-bit
  `BO1Zombies.exe`; build a 32-bit Capstone separately if in-engine use is ever
  needed. Not required for the game build.
- **7-Zip 25.01 (x64)** - archiver installed at `C:\Program Files\7-Zip`:
  `7z.exe` (CLI), `7zG.exe`/`7zFM.exe` (GUI/file manager), `7z.dll`. Use it to
  build and inspect the mod `.iwd` archives (zip layout: deflate, forward
  slashes, no leading slash - Task 10 `mods\task10lobby\task10lobby.iwd`) and to
  package/verify release trees, e.g. `7z a -tzip out.iwd *` and `7z l out.iwd`.
  Host tool only; nothing in the game links against it.
- Visual Studio 2022 Community, MSVC 19.44 — developer prompt:
  `C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat`
- CMake 4.4.4
- DirectX SDK (June 2010): `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)`
  (verified: `Include\d3dx9.h`, `Lib\x86\d3dx9.lib` present)
- Game data: `C:\dev\projects\github\pluto_t5_full_game`

Build:

```
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

MSVC is 19.44, so the `rb_draw3d.cpp` optimizer workaround in `CMakeLists.txt` does not
trigger. A configure-only test already succeeded (see `handoff.md`).

Run: `setup.ps1 -GameDir "C:\dev\projects\github\pluto_t5_full_game"`, then `Play.bat`.

**Do not copy the game files** into the project or the build dir — the set is too big.
Run the exe against the game data in place:
- `+set fs_cdpath "C:\dev\projects\github\pluto_t5_full_game"` — `main\` (iwds),
  `zone\` (fastfiles), `main\video` are read from there
- `+set fs_basepath` / `+set fs_homepath` — the build dir (`build\Release`), where
  only the small per-run files live (exe, engine DLLs, `localization.txt`,
  `codlogo.bmp`, logs)

`setup.ps1` + `Play.bat` already do exactly this (they record the game dir in
`gamedir.txt` and pass `fs_cdpath`; nothing from the install is copied).

## Rules

- Initialize the project dir with the necessary files (done: engine copied from
  `bo1-zombies-decompiled`, `.git` excluded).
- `README.md` with credits (done); **do not remove licenses** (`LICENSE` = GPLv3 from
  KisakBlack, the upstream code base).
- Commit each bigger change to the project dir (`bo1zm10`).
- **Detailed commit messages** — every future commit in this repo must say what
  actually happened, not just name the change. A one-line subject alone is **not
  acceptable** for any commit that fixes a bug/regression or changes behavior; the
  body must be understandable without the chat history. Documentation-only or
  trivial typo commits may stay short, but must still say why.
  - Subject: `taskN: what changed`, <= ~72 characters.
  - Body must cover: **what happened** (symptom, exact error/log lines where
    applicable), **under which conditions** (map, player count, round, timing,
    hardware/OS, input path), **root cause** (file:line / mechanism when known),
    **how it was fixed** (what changed and why, alternatives rejected),
    **validation** (runs, before/after numbers, logs, JPG paths), and
    **side effects/limitations**.
  - This applies to all future commits. Do not rewrite history for past commits.

  Template (copy into the commit message):

  ```
  taskN: short summary

  What happened:
  - symptom, exact error/log lines
  Conditions:
  - map / players / round / timing / input path
  Root cause:
  - file:line, mechanism
  Fix:
  - what changed and why
  Validation:
  - runs, before/after numbers, logs, JPGs
  Files/evidence:
  - changed files, log/screenshot paths
  Limitations:
  - what is not covered
  ```
- **Subagent bootstrap: compact only when there is history (user verdict
  2026-11-26)** — compaction is for reused/continued subagent sessions, not fresh
  ones.
  - **Fresh subagent** — a compact handoff prompt is already the compaction. Do not
    force a pre-work compact call: it adds a turn and can summarize the task prompt
    itself. Fresh subagents are explicitly exempt.
  - **Reused or continued subagent session with meaningful history** — the
    spawning/main agent compacts that session before sending the follow-up; that is
    the preferred, deterministic path. Only if the spawning agent did not do it, the
    subagent compacts itself once before starting.
  - Work must not start until the compaction is confirmed: the API returns a
    `type:"compaction"` message. If the compact call fails or the API is unavailable,
    STOP and report; do not work uncompacted.
  - Do not hardcode the CLI version — resolve it dynamically, or use `opencode` when
    it is on PATH:

    ```powershell
    $cli = (Get-Command opencode-cli -ErrorAction SilentlyContinue).Source
    if (-not $cli) { $cli = Get-ChildItem "$env:APPDATA\ai.opencode.desktop\cli" -Recurse -Filter opencode-cli.exe | Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName }
    & $cli api post "/api/session/$env:OPENCODE_SESSION_ID/compact" --data '{}'
    ```
  - **Auto-compaction threshold: keep the default.** Do not lower it for this rule;
    frequent summaries cost tokens and lose exact logs/numbers in this
    debugging-heavy project. A modest ~70% is acceptable only if context overflows are
    actually observed. Compact at task boundaries and keep durable state in
    `PROGRESS.md` / `handoff.md`.
- **450k context notice (user instruction 2026-11-26)** — when the current session
  context exceeds **450,000 tokens** (the token-tracker sidebar / the session's current
  prompt size; if only the cumulative "sent total" is visible, use it as the trigger —
  the intent is an early warning), post a short notice to the user, e.g.
  `context >450k tokens; I'll compact at the next task boundary`, and request
  compaction at the next safe boundary.
  - Do not interrupt an atomic fix/test/commit. First persist durable state to
    `PROGRESS.md` / `handoff.md`, then compact.
  - This is a notice, not a threshold change: keep `compaction.buffer`,
    `compaction.keep` and the default auto-compaction behavior as they are. The notice
    fires earlier than auto-compaction.
  - Applies to main sessions and subagents. A subagent that crosses 450k reports it in
    its result/notice; the spawning/main agent decides when to compact.
- **One task = one fresh subagent (user instruction 2026-11-27, ALWAYS)** — every
  numbered task is executed by its **own separate, fresh subagent**. Never combine two
  tasks in one agent, never let an agent start the next task after finishing its own,
  and never reuse a previous task's session for a new task. The coordinator spawns one
  child per task, reviews its result, closes it, and only then spawns the next fresh
  child. A subagent's prompt names exactly one task and forbids touching any other.
- **Headless first, then headed (user instruction 2026-11-27)** — every new task's
  verification must first pass in **headless/log-only** mode, then be repeated in
  **headed** mode (visible 800x600 window), because earlier work passed headless
  while the headed path was broken. A task is not done on headless evidence alone;
  the headed run, its log and its JPG are required. Automation/pokes for the
  2026-11-27 coordinator chain use this order too.
- **Unattended headed runs (user instruction 2026-11-26)** — the user may be off. A
  headed run must never require the user to move, aim, fire, press keys, hold Tab,
  take screenshots or confirm anything.
  - Automate the input (SendInput + AppActivate/AttachThreadInput; the local helper
    is `%TEMP%\opencode\task8-input.ps1`) or use a headless/log-only run.
  - If focused input or a screenshot cannot be automated after sensible retries,
    record the limitation and continue; do not wait for the user or block the task.
  - Do not use `bo1_testclient_*` or `bo1_clientCommands` on the playable headed
    host; a headless client is acceptable for a log-only check.
- **After every git commit: push to origin** (remote added 2026-11-25:
  `git@github.com:lstolcman/bo1zm.git`).
- **Stuck-helper rule (user instruction 2026-11-26):** poll every **60 s**. If
  there is no game/helper progress, kill only **agent-started** stale
  helper/wait-probe processes (never a user process), verify the committed
  outcome, and continue. Never wait indefinitely on a session whose outcome is
  already `succeeded` - a succeeded outcome is final; clean up only its local
  leftovers and move on.
- `handoff.md` carries state to the next session.

## Why the native port is small

The web build is the same engine with the Win32 layer compiled out; `bo1z-mp`'s
`mp/patch-wasm.mjs` fills those gaps in the browser. Mapped against the native source:

| browser patch | missing in web build | native equivalent | native work |
|---|---|---|---|
| `kb_net_send` in 5 senders (`NET_OutOfBandData/Print`, `Netchan_Transmit/NextFragment/Process`) | socket send compiled out (`netadr_t.type >= 3` is a no-op) | real UDP `NET_SendPacket` (win32) | none |
| `kb_net_recv` first in `NET_GetLoopPacket` | no socket read | `NET_GetPacket` + loopback | none |
| `kb_net_resolve` first in `NET_StringToAdr` | stub: only `localhost` | full `NET_StringToAdr` (IP/LAN) | none |
| `CL_Connect_f` gate `type==2` to `type==2 or 4` | loopback-only connect | already accepts IP/LAN (`client_mp/cl_main_pc_mp.cpp:397`; Steam auth only when a Steam client is running) | none |
| `kb_net_expected` wraps `G_f_getnumexpectedplayers` | no party | `game_sp/g_scr_sp_players.cpp:138`: offline = connected count, online = `Scr_Error("SP party count is not ported")` (retail `Party_CountMembers`, SP 0x005ae190) | **port the party count** (dvar-based). Also `numremoteclients` (:156) hardcodes `partyMembers = 1` |
| assert patches: `UnitQuatToAxis`, `Material_GetTechnique`, `CachedTag_*`, `CL_KeyEvent` escape, `Assert_MyHandler` carry-on | web build runs asserts; retail had them compiled out | Release = `NDEBUG` = retail | none (verify late-join once) |
| `kb_pad_frame` + `KB_Pad_*` exports | `IN_GamepadsMove` (XInput feeder) gone with the Win32 layer | `win_input.cpp` `IN_GamepadsMove` present | none |
| `KB_Cbuf` export | no console | console present | none |
| `kbcoop` GSC mod (late joiners spectate, respawn at round end) | — | same `_modstack` hooks exist in native `mods/` | copy `mp/mods/kbcoop` to `mods/kbcoop`, start with `+set fs_mods kbcoop` |
| `net.js`/`coop.js` WebRTC mesh, lobby UI, signaling, TURN, QR | browser-only | Steam/DW front end, or direct `connect <ip>` | not ported — native uses direct connect |
| JSPI polyfill, `sw.js` offline, cinematic worker, `?cvar.` | browser-only | — | none |

Bottom line: the only retail functions genuinely missing from the native engine for
co-op are the **party count** (`getnumexpectedplayers`/`numremoteclients`) and the
lobby UI (skippable via `devmap` + `connect`).

## Task 1 — compile, make the .exe work

1. `cmake -S . -B build -G "Visual Studio 17 2022"` (default `DXSDK_DIR` matches the
   installed SDK).
2. `cmake --build build --config Release`.
3. `setup.ps1 -GameDir "C:\dev\projects\github\pluto_t5_full_game"`.
4. `Play.bat` — solo zombies on a map must run.
5. Commit.

## Task 2 — stock 4-player zombies (LAN)

1. Host: start with
   `+set bo1_zombies 1 +set sv_maxclients 4 +devmap zombie_pentagon`
   (open question: private-match menu flow vs `devmap` — the menus are data in the
   install, so `devmap` from the command line is the likely clean path; resolve here).
2. Friends: start with
   `+set bo1_zombies 1 +connect <host-lan-ip>`
   (default port 3074, set in `CL_Connect_f`). No Steam client running =
   ticketless connect works (`CL_CDKeyValidate` skips auth when `g_steamInitialized`
   is 0; the server admits ticketless clients only when it runs without Steam too).
3. Verify: 2 to 3 to 4 players, late join, host disconnect.
4. Commit.

## Task 3 — 10 players (the goal)

In `bo1zm10`, in order:

1. `+set sv_maxclients 10 +set com_maxclients 10`.
   Engine arrays are `[32]` (`g_clients[32]`, `clientinfo[32]`, `svs.clients`,
   `g_spPlayerGravity[32]`); `sv_maxclients` range is 1..30, `com_maxclients` 1..32.
   No size changes.
2. Port the missing retail party count:
   `G_f_getnumexpectedplayers` (`game_sp/g_scr_sp_players.cpp:138`) currently
   `Scr_Error`s in online mode; `numremoteclients` (:156) hardcodes 1.
   Replace with a dvar-based expected count.
3. Fix `G_f_snapshotacknowledged`
   (`game_sp/g_scr_sp_entity.cpp:1141`): hardcodes 4 client slots (index >= 4 = time
   entry). With >4 players, the extra slots' sequence numbers flip
   `acknowledged` to true early. Use the array's last entry as the time index.
4. HUD: `cgame/cg_sp_hud.cpp` zombie scorebars — only `scorebar_zom_1..4`
   materials and 4 color cases (clientNum 0..3). Extend to 10 (reused
   materials, new layout) or accept 4 visible bars.
5. GSC: add `mods/kbcoop` (copied from `bo1z-mp`) for late join, plus a small
   max-players mod if retail `_zombiemode.gsc` spawn/expected logic caps at 4
   (find out at runtime with 5+ players; retail scripts live in the install's
   zones, not in the repo).
6. Test: `tools/headless.ps1` launches N listen-server clients on one PC
   (per-slot private desktops, ports 29060+100*slot), so a 10-player smoke test
   needs no real friends; then LAN + dedi.
7. Commit.

## Iteration 2 tasks (added 2026-11-25 by the user — in order, each in its own
subagent, strictly sequential; no parallel runs, not enough resources)

**Current mainline order (user instruction 2026-11-26):** `Task 14b ->
Task 19 (ping) -> Task 14c -> Task 15 -> Task 16 -> Task 16c -> Task 16b ->
Task 17 -> Task 18 (STOPPED / parked feature) -> Task 20 -> Task 21`.
Every item in that order is **DONE** except Task 18, which is stopped/parked.
**Task 18 (points persistence) is STOPPED and parked as a future feature
(user instruction 2026-11-26); do not start it without an explicit user
request.** `main` has no Task 18 implementation; the WIP stays on branch
`task18-points-persistence` (`e56df26`, handoff
`docs/task18-points-handoff.md`) and the reference note is
`todos/feature/points-persistence-and-loadout.md` (reference-only, never
staged). **Task 11b Part B is STOPPED / parked with Task 18**; Part A remains
DONE. **Task 20 (full build verification) is DONE (2026-11-26) and Task 21
(packaging, LAST) is DONE (2026-11-26)**; neither includes the stopped Task 18
WIP: Task 20 wrote
`bo1zmax_full_game\build_verification\2026-11-26-16-43-48-0b329ed\`, Task 21
`bo1zmax_full_game\distribution\2026-11-26-16-43-48-0b329ed\`.
**Task 16 is DONE (2026-11-26): the `0xC0000005` crash and the remaining
headless `Timing out client` flake are both fixed** (details in the Task 16
section; the last fix is headless-only and the Task 21 package predates it).
Task 11b is a lettered track (Part B parked with Task 18). **Task 11c (Linux
dedicated server) is STOPPED / WIP** and **Task 11d (full Linux client) is
STOPPED / DEFERRED** - both
only start again on an explicit user request, not on this Windows chain; their
work stays off `main` (11c: branch `task11c-linux-dedicated`). **Task 14 (the heavy
C++ loading/waiting status screen) is MOVED off `main` to branch
`task14-loading-screen`** (last commit `d5467d1`; feature commits `373495d`,
`8db0d04`, `d5467d1`); `main` no longer carries that C++ or its evidence. Task 14b
is **DONE (2026-11-26)**; **Task 19 (ping) is DONE (2026-11-26)**; Task 14c
(window minimize button) is **DONE (2026-11-26)**; **Task 16 is DONE
(2026-11-26)** (the crash fix `78bef4b` plus the headless `Present` stall fix;
10 consecutive clean 10-player loads).
Task 16c (generated build info) is **DONE (2026-11-26, commit `14c389a`)**;
Task 16b (crash report bundle) is **DONE (2026-11-26, code commit `a951fd5`,
`docs/task16b-crash-report.md`, JPG `docs/shots/task16b-crash-report.jpg`)**;
Task 17 (player colours) is **DONE (2026-11-26)**; Task 18 (points persistence)
is **STOPPED / parked as a future feature (2026-11-26)**. **Task 20 (full build
verification) and Task 21 (packaging) are DONE (2026-11-26)**; **Task 16 is also
DONE (2026-11-26)**, so the Windows chain has no open item. The Task 21
distribution predates the Task 16 headless fix and needs a repackage.

**New task set (user instruction 2026-11-27, saved only - NOT STARTED):**
`Task 23 -> Task 24 -> Task 25 -> Task 26 -> Task 27 -> Task 28 -> Task 29 ->
Task 30 -> Task 31`, strictly sequential, each in its own fresh subagent. Task
23 (the 36 host-only client animations) is top priority and must be iterated
until fixed (user: "ITERATE TILL FIXED, IT MUST BE FIXED!"); Task 24's exact
title text was supplied on 2026-11-27. These are new entries 24-32 in the
numbered list below. **Task 32 (player-name row visual parity, Option A) is
QUEUED as entry 33 (user instruction 2026-11-27)**; it refines the DONE Task 31.
Saving these changed no code, config, mod or runner default; nothing was built or
run.

**Current state (2026-11-26): Tasks 1-13, 14b, 19, 14c, 15 and 16 DONE on `main`, Task 11b Part A
DONE; Task 16's crash and headless `Present` stall are both fixed.** Task 14's C++ status screen is MOVED to branch `task14-loading-screen` (not
on main). Task 11c is STOPPED / WIP on branch `task11c-linux-dedicated` (not
main); Task 11d is STOPPED / DEFERRED.** Task 11 built/ran
the real dedicated Windows server (10 players in a zombie round) and verified the
running-game late join (9 players + a 10th spectator spawned after the round). Task 11b
Part A adds the empty-server reset, the configurable first-join window and the
`bo1_late_join_initial_score` money cvar; its matrix (1/2/9+1 players, empty reset, late
join, cvar override) passed. Task 12 dumped the retail zombie GSC and audited the
4-player assumptions (`docs/task12-risks.md`, JPG `docs/shots/task12-risks-10p.jpg`):
spawn/model breaks already fixed by `task8shots`, 10p start money 3000 (game fallback),
zombie budget 19 at 10p. Task 13 measured the scaling and snapshots
(`docs/task13-scaling.md`, JPGs `docs/shots/task13-{6p,8p,10p}-scoreboard.jpg` and
`task13-10p-scaling.jpg`): 10p reached round 6 with budget **88** (not 78; the float
multiplier correction), kept the retail **24-live** AI cap (decision: keep 24), held
the cap in a 20 s drain (`zt 64->52`), peaked at **258/1024** snapshot entities and
541-1,238 B compressed per client, and drew all 6/8/10 Tab rows correctly. Task 14
built an in-between loading/waiting status screen, but its heavy C++ was **MOVED
off `main`** to branch `task14-loading-screen` (`d5467d1`; commits `373495d`,
`8db0d04`, `d5467d1`); the doc and JPGs (`docs/task14-loading.md`,
`docs/shots/task14-*.jpg`) live on that branch, not on `main`. The mainline
waiting screen is the lightweight Task 14b, **DONE (2026-11-26)**
(`docs/task14b-waiting-list.md`, JPG `docs/shots/task14b-waiting-list.jpg`):
`SV_BO1UpdateWaitNames` supplies the real `svs.clients[]` names, the client
applies `bo1_waitnames` in `CL_ParseCommandString` before cgame exists, and
`SCR_DrawWaitNames` draws only the exact header `waiting for players to load:`
plus one name per connected client; 1p/2p/10p checked. Task 15
fixed Options -> Audio (`docs/task15-audio.md`, JPG
`docs/shots/task15-audio-device.jpg`): the port never registered the menu's
`ui_sd_xa2_device_name`, so the dropdown went nowhere; it is now registered, the
retail Apply script works, and a UI-only change is applied on `snd_restart` or
at the next level load. Menu- and level-load switches to GO:PODCAST were verified
by the device log; the `+set sd_xa2_device_guid` workaround and the default
device still work. **Part B
(GUID/HWID restore, cvar on/off, per identity) is NOT IMPLEMENTED and NOT
TESTED; it is STOPPED / parked with Task 18 (2026-11-26) and must not be
claimed as passing.**
Task 14b (names-only waiting list) is **DONE (2026-11-26)**; **Task 19 (ping) is
DONE (2026-11-26)** (`docs/task19-ping.md`, JPG
`docs/shots/task19-ping-scoreboard.jpg`); Task 14c (window minimize button) is
**DONE (2026-11-26)** (`docs/task14c-window.md`, JPGs
`docs/shots/task14c-window-minimize.jpg` and
`docs/shots/task14c-titlebar.jpg`; the `R_ResizeWindow` follow-up now keeps the
button across `vid_restart`, JPG `docs/shots/task14c-titlebar-vidrestart.jpg`),
and **Task 16 is DONE (2026-11-26)** (crash and the headless `Present` stall
fixed; see the Task 16 section). **Task 16c (generated build info) is DONE (2026-11-26, commit
`14c389a`, `docs/task16c-build-info.md`, JPG `docs/shots/task16c-build-info.jpg`);
Task 16b (crash report bundle) is DONE (2026-11-26, code commit `a951fd5`,
`docs/task16b-crash-report.md`, JPG `docs/shots/task16b-crash-report.jpg`);
Task 17 (overhead/Tab player colours) is DONE (2026-11-26,
`docs/task17-player-colors.md`, JPGs `docs/shots/task17-player-colors.jpg` and
`docs/shots/task17-overhead-colors.jpg`, plus the toggle-0 pair
`task17-tab-green.jpg` / `task17-overhead-green.jpg`); Task 18 (points
persistence) is **STOPPED / parked as a future feature (2026-11-26)**, and Task
11b Part B is **STOPPED / parked with it.** Task 11c is
**STOPPED / WIP** on branch `task11c-linux-dedicated` (not main; resumable
handoff `docs/task11c-linux-handoff.md` there); Task 11d (full Linux client) is
**STOPPED / DEFERRED**. No Linux work is running; it is not a blocker for the
Windows chain. Task 20 (full build -> `bo1zmax_full_game\build_verification\<id>\`)
and Task 21 (packaging -> `bo1zmax_full_game\distribution\<id>\`) are **DONE
(2026-11-26)**; the layout was refined and approved with the user. Task 18 is
stopped; Task 16 is **DONE (2026-11-26)**, so there is no open Windows item left
on this chain.

**Current state (2026-11-25):** Tasks 1-3 DONE. **Task 4 DONE** on **Nacht der
Untoten** (`zombie_cod5_prototype`, fast final run "task4-fast3"): 2-player
zombies with names **Player 1** (slot 0, headed host) and **Player 2** (slot 1,
headless client); one visible 800x600 client on the user's desktop that walked
106.6 units, turned exactly 180.0 degrees and screenshotted Player 2 - no round
wait (the sequence starts on `start_of_round` at ~29.4 s; the screenshot is at
level 34.4 s, ~52 s wall clock from the launcher start). Evidence, exact
command lines and the screenshot path are in `handoff.md` "Task 4 result".
**Task 5 DONE** (2026-11-25, fast final run "task5-final", Nacht der Untoten):
4 players - **Player 1** (slot 0, headed host) + **Player 2/3/4** (headless pure
clients, ascending join order); the visible client walked ~375 units through four
camera stops, turned exactly 180.0 degrees onto the group at every stop, and the
committed JPGs show the other three players with green name tags plus the zombie
scoreboard with Player 1-4 (`docs/shots/task5-4players-nacht.jpg`,
`docs/shots/task5-4players-scoreboard.jpg`). Evidence, command lines and the
findings for Tasks 6-9 are in `handoff.md` "Task 5 result". Pre-round movement
does NOT work (usercmds are ignored until SESS_STATE_PLAYING at round 1). The
map loads cleanly in this port. Tasks 6-21 stay queued, with **Task 15 (sound
device selection does not apply)**, **Task 16 (stuck player / client-load
`0xC0000005` crash)**, **Task 17 (player colours)**, **Task 18 (points
persistence)** and **Task 21 (packaging, on hold, the LAST task)** named behind
them in order; **Task 20 (full build verification) is also on hold**. *(This is a
2026-11-25 snapshot; the current mainline order is the one stated above. Updated
2026-11-26: Task 18 and Task 11b Part B are STOPPED / parked as a future feature;
Task 20 and Task 21 are DONE (2026-11-26).)* Current
version: last commit in `git log` (pushed to origin =
git@github.com:lstolcman/bo1zm.git).
**Task 6 DONE** (2026-11-25, run "task6-final", Nacht der Untoten): 6 players -
Player 1 (headed host) + Player 2-6 (headless pure clients); **Player 2 and Player 3
started on the SAME spawn point (origin distance 0.000 logged), the engine's player
push separated them to body contact (33.59 units) in 0.6 s, Player 3 walked out of
the shared point (185.7 units away), Player 1 walked INTO Player 2 and was stopped
at 31.125 units (never 0), turned exactly 180.0 degrees (-74.9323 -> 105.068) and
screenshotted both states (`docs/shots/task6-same-spawn-nacht.jpg`,
`docs/shots/task6-no-overlap-nacht.jpg`, `docs/shots/task6-6players-scoreboard.jpg`).
The retail spawn function (4 structs, players indexed 1:1) is replaced through
level.Player_Spawn_func by `mods/task6shots` with a safe wrap assignment. Evidence,
the command lines and the findings for Task 7 are in `handoff.md` "Task 6 result".
**Task 7 DONE** (2026-11-25, run "task7-final" = final13, Nacht der Untoten):
10 players - Player 1 (headed host) + Players 2-10 (headless pure clients);
**Players 2, 3 AND 4 started on the SAME spawn point (stack d23=d24=d34=0.000
logged)**, the engine push separated them to body contact (31.1-31.9 units) in
~0.9 s, Players 3 and 4 walked out of the stack (197.3 and 49.2 units from the
spawn point, then to the west wall), Player 1 walked INTO Player 2 and was stopped
at **31.125 units (minimum of the whole run, never 0)**, turned **exactly 180.0
degrees** (-105.04 -> 74.9597) and the 10-row Tab scoreboard rendered completely
(`docs/shots/task7-same-spawn-nacht.jpg`,
`docs/shots/task7-no-overlap-nacht.jpg`, `docs/shots/task7-180turn-nacht.jpg`,
`docs/shots/task7-10players-scoreboard.jpg`). `mods/task7shots` replaces the retail
spawn function with a name-keyed 1/3/3/3 layout and neutralises the retail
anti-body-stacking kill (`track_players_intersection_tracker`) with an
invulnerability window. Evidence and the findings for Task 8 are in `handoff.md`
"Task 7 result".
**Task 8 is next.**

**Task 5 dispatched and done (2026-11-25):** the earlier "STOP AFTER TASK 4"
instruction was superseded; Task 5 ran in its own subagent and is complete.
Tasks 6-14 stay queued for later sessions, in order.

**Global testing rule:** in every test run, ONE client runs in **headed** mode —
visible window on the user's screen, **800x600**, all effects disabled, minimal
low-resource settings — its job is to observe and take screenshots (engine
command `+screenshotJpeg name`, lands in `main\screenshots\`). The other players
run headless as before.

**Screenshot evidence rule (user instruction 2026-11-25):** every one of the
next tasks (5-14) must deliver at least one **JPG screenshot committed to the
repo** that confirms the task's success, plus a copy under
`C:\Users\Dell\AppData\Local\Temp\opencode\` for quick review. Store them as
`docs/shots/task<N>-<what>.jpg` (800x600, JPEG, keep them small), reference
them in `handoff.md` and `PROGRESS.md` with a one-line description of what they
show, and put the path in the task's result entry. Headless-only runs still
take the shots through the harness: `bo1_shots`, `bo1_clientCommands
"...:+screenshotJpeg name"`, or a GSC probe `clientCommand(
"screenshotJpeg name")`. For analysis tasks (12, 13) the JPG must show the
concrete in-game evidence (e.g. scoreboard, HUD, 10-player zombie count) next
to the logs. A task is NOT done until its JPG(s) exist, are committed and are
linked in the docs.

**Player naming rule (user instruction 2026-11-25):** every test names its
players **Player 1, Player 2, Player 3, ...** — host = Player 1, the joining
clients get the next numbers in join order. Set the engine dvar on the command
line: `+set name "Player 2"` (the `name` dvar is userinfo, default "Unknown
Soldier"; without it every client is indistinguishable in logs/screenshots).
The test evidence records the slot -> name table, the probe prints names where
GSC allows it, and a scoreboard screenshot (`+scores`) can show them.

**Fast test rule (user instruction 2026-11-25):** do NOT wait for the zombie
round / the ~88 s lobby countdown in tests that only need players visible and
moving. Drive the visible client as soon as all players are loaded and
`SESS_STATE_PLAYING` — the test-client harness already gates every usercmd on
`CS_ACTIVE` + player + health > 0 + `SESS_STATE_PLAYING`, so
`bo1_testclient_passive` is a floor, not a sleep: use a small settle
(0-1000 ms) instead of 88000+. Take the move + 180-degree-turn + screenshot
evidence in the pre-round phase. Applies to Tasks 4-7 and 9 (visibility,
movement, spawn conflicts). Exceptions that genuinely need zombies/rounds:
Task 8 (10-minute crash resistance) and Task 13 (zombie scaling). If a map's
scripts block player movement before round start, record the earliest moment
movement is possible and use that instead of a fixed 88 s guess.

**Map policy (user instruction 2026-11-25):** Tasks 4-8 run on **Nacht der
Untoten** — `+devmap zombie_cod5_prototype` (WAW-remake zone, 585 KB English
asset file, the smallest zombie map in the install: cheapest to load for the
repeated headed screenshot and spawn-conflict runs). Task 9 then covers every
zombie map: the four classic maps first — `zombie_cod5_prototype` (Nacht der
Untoten), `zombie_cod5_asylum` (Verrueckt), `zombie_cod5_sumpf` (Shi No Numa),
`zombie_cod5_factory` (Der Riese) — then all remaining maps **sorted by zone
file size, smallest to biggest** (see Task 9). If a map cannot load in the
port, record it and continue with the next.

1. **Task 4 — 2 players, visible + screenshot**: create a game on **Nacht der
   Untoten** (`zombie_cod5_prototype`), 2 players join, one game visible on
   screen. The visible client moves and rotates 180°, then a screenshot is taken
   that shows the other player.
2. **Task 5 — 4 players, visible + screenshot**: same as Task 4 with 4 players
   (Nacht der Untoten). **JPG evidence:** all 4 players visible / named
   scoreboard shot. **DONE (2026-11-25)** - Player 1 headed host + Player 2/3/4
   headless pure clients, four camera stops with exactly 180.0 degree turns,
   `docs/shots/task5-4players-nacht.jpg` + `task5-4players-scoreboard.jpg`;
   evidence in `handoff.md` "Task 5 result".
3. **Task 6 — 6 players, spawn-point conflict** ("two gamers on one spawn
   point", Nacht der Untoten): two players start on the SAME spawn point — at
   spawning they must be able to start from one position despite the body-vs-body
   conflict, players can move, the game does not crash. Later in the game players
   must NOT be able to enter inside each other's bodies. Visible client +
   screenshot after moving and rotating 180°. **JPG evidence:** the two players
   on the same spawn at start, and the no-overlap state later in the game.
   **DONE (2026-11-25)** — Player 2 + Player 3 at origin distance 0.000 at the
   spawn, engine push to body contact (33.59) in 0.6 s, Player 3 walks 185.7 units
   off the spawn point, Player 1 stopped at 31.125 units from Player 2 (min over
   the run, never 0), exactly 180.0 degree turn (-74.9323 -> 105.068);
   `docs/shots/task6-same-spawn-nacht.jpg`,
   `docs/shots/task6-no-overlap-nacht.jpg`,
   `docs/shots/task6-6players-scoreboard.jpg`; evidence in `handoff.md`
   "Task 6 result".
4. **Task 7 — 10 players, spawn-point conflict** ("two or three gamers on one
   spawn point", Nacht der Untoten): same checks as Task 6 at 10 players.
   Visible client + screenshot. **JPG evidence:** 10 players, the 2-3 on one
   spawn point at start, and the no-overlap state later. **DONE (2026-11-25)** —
   Players 2 + 3 + 4 at the identical origin `(72, 496, 1.125)` at the spawn
   (stack d23=d24=d34 = 0.000), engine push to body contact (31.1-31.9) in ~0.9 s,
   Players 3 and 4 walk out of the stack (197.3 / 49.2 units from the spawn point),
   Player 1 stopped at **31.125 units** from Player 2 (min over the run, never 0),
   exactly 180.0 degree turn (-105.04 -> 74.9597), all 10 Tab scoreboard rows
   rendered; `docs/shots/task7-same-spawn-nacht.jpg`,
   `docs/shots/task7-no-overlap-nacht.jpg`,
   `docs/shots/task7-180turn-nacht.jpg`,
   `docs/shots/task7-10players-scoreboard.jpg`; evidence in `handoff.md`
   "Task 7 result".
5. **Task 8 — devmap + infinite life, 10-minute crash resistance**: examine
   `devmap` and the development infinite-life command, then USE infinite life
   to test **10-minute crash resistance** on **Nacht der Untoten** with **6, 8
   and 10 players** joining. In that test **every player must move** so they are
   not stacked body to body. **JPG evidence:** HUD/scoreboard shots at 6, 8 and
   10 players during the 10-minute run, plus the logs.

   **Playable "user" client (user instruction 2026-11-25) — addition to Task 8;
   every requirement above stays:**
   - ONE of the participants in every Task 8 run (6, 8 and 10 players) is the
     human user's client: a **real, playable, headed client** — a visible game
     window on the user's desktop that the person at the computer controls with
     the real **keyboard and mouse**. It is NOT the `bo1_testclient`
     auto-harness: no auto-move / auto-aim / goto-look, the normal input path
     only. The user actually plays the character during the 10-minute run.
   - **Resolution 800x600** (`r_customMode 800x600`, `r_fullscreen 0`, e.g.
     `tools\headed.ps1 -Mode 800x600 ...`). **Changed by user instruction
     2026-11-25:** the earlier 1440x900 requirement was replaced with 800x600
     because 1440x900 showed a **black screen** on this machine. This also
     matches the global 800x600 screenshot-evidence rule; the playable client's
     JPGs are 800x600 (no 1440x900 originals, no scaled copies).
   - **Player name `User 1`** (`+set name User 1` on that client's command
     line). The other participants keep the Player 2..N naming rule; record the
     slot -> name table.
   - The user's client is one of the 6/8/10 participants; the remaining players
     are the usual headless pure clients. Preferred setup: the user's client is
     the headed host/listen server (slot 0, no `bo1_pureclient`) so the normal
     local-client input applies; the headless clients join it with `+connect`.
     If the actual run uses the user as a joining pure client instead, that is
     acceptable — record it.
   - The test must verify with the user's own hands/feedback that the **actual
     controls work**: move (WASD), mouse look/aim, fire (LMB), aim (RMB),
     reload (R), use/interact (F), sprint, jump/crouch/prone, scoreboard (Tab),
     and the console. Record the checked controls and the user's confirmation in
     `PROGRESS.md` / `handoff.md` when Task 8 runs.
   - The user is visible in the Tab scoreboard as **User 1** (and can be the
     person who verifies the 10-row scoreboard from Task 13's checks).
   - Infinite life / god mode still applies during the soak (so the user is not
     downed and can keep playing) — server-side, through the `devmap`
     development command Task 8 examines; do NOT turn the `bo1_testclient`
     harness on to get it. The user must MOVE so the players are not stacked
     body to body (the "every player must move" rule above).
   - The playable client takes its JPGs the normal way: the user opens the
     console and runs `screenshotJpeg <name>` (which also checks the console).
     Do NOT set `bo1_testclient_realwindow 1` on this client: in a real window
     that dvar activates the whole auto-harness (`G_SP_TestHarness`,
     `g_sp_client.cpp:60`) and is the only way `bo1_shots` /
     `bo1_clientCommands` run in a real window — both are harness paths, not
     the normal input path.
   - The 10-minute crash-resistance run needs the user present at the machine
     for its duration — no unattended run for this one.
   - Task 8 JPG evidence must include the user's playable client at 800x600:
     the user playing among the other players, the HUD/scoreboard at 6/8/10
     players, plus the usual logs.
   - **Sound (first 6-player run, 2026-11-25):** the test cfgs do **NOT**
     disable sound (they disable the visual effects only). If the run is
     silent, the engine may have picked the NVIDIA HDMI monitor (`EA271U`) as
     the XAudio2 device — the log line `sd_xa2_device_name` shows the
     selection. Pick the headphones/speakers in Options -> Audio (or set
     `sd_xa2_device_name` / `sd_xa2_device_guid` before launch) and check the
     Windows volume mixer. Record the selected device in the run notes.
   - **Controls checklist (first 6-player run, 2026-11-25):** the first run
     tested WASD, mouse look/aim, LMB, RMB, R, F, sprint and Tab; the rerun must
     also test the **console (`~`)**, **crouch (C)**, **prone (Ctrl)** and
     **jump (Space)**.
    - **A failed/hung client must not deadlock the run (live 6-player run,
      2026-11-25):** Player 5 hung in its map load, was `EXE_TIMEDOUT` by the
      server, and the retail lobby then waited for it forever (black intro
      screen, every survivor stuck as a spectator, only the Tab scoreboard
      drawing). `mods/task8shots` now waits at most 30 s without a new join,
      starts the round with the connected players, logs
      `task8_spawn_timeout ... missing= Player N`, lowers
      `bo1_expectedplayers` and raises the retail `all_players_connected` /
      `all_players_spawned` gates itself; the launcher restarts a dead/hung
      client. The on-screen "waiting for Player N to finish loading" text was
      folded into Task 14 (now on branch `task14-loading-screen`); the mainline
      version is Task 14b, **DONE (2026-11-26)** (names-only list,
      `docs/task14b-waiting-list.md`).

     **Task 8 status (2026-11-26): DONE.** The 10-minute evidence exists for 6, 8
     and 10 players: `task8-6d` (6p, no JPG), `task8-6e` (6p 4-minute JPG),
     `task8-8a` (8p JPG `docs/shots/task8-8players-nacht.jpg`) and `task8-10a`
     (10p pre-fix JPG `docs/shots/task8-10players-scoreboard.jpg`; Player 3's 0
     points there is the late-join bug fixed in `c546d4d`). Finalization
     (unattended, 2026-11-26): the probe anchors a missing late spawn on first
     observation and accepts a 50 ms probe interval; `corpseFields[68]` no longer
     claims `un3` never changes (Release rebuild OK); the short `task8-final10`
     reconnect produced `kbcoop_points apply ... player=Player 3
     source=restore points=3000`, Player 3 probe movement `d=289.807
     m=289.807`, no `Field un3 changed`/Com_ERROR/assert, and the corrected
     10-row JPG `docs/shots/task8-10players-scoreboard-fixed.jpg` (800x600);
     Space jump was verified at runtime (probe z 3.125 -> 41.918 -> 3.125 over
     three jumps). Headshots were verified end-to-end; the 0/18 was melee/body
     kills, not a column bug. Task 18 plan is Win10/11-first with Win7
     alternatives as research (`85cef5d`); Task 18 is now **STOPPED / parked as
     a future feature (2026-11-26)**. Task 20 (full build verification) and
     Task 21 (packaging) are **DONE (2026-11-26)**; Task 16 is also **DONE
     (2026-11-26)**, so there is no open item on the Windows chain.
6. **Task 9 — all zombie maps, 10 players**: test EVERY zombie map in the
    install with 10 players joining. **Completeness check:** `zone\Common`
    holds exactly these zombie zones — `zombie_cod5_prototype`,
    `zombie_cod5_asylum`, `zombie_cod5_factory`, `zombie_cod5_sumpf`,
    `zombie_theater`, `zombie_pentagon`, `zombie_cosmodrome`, `zombie_coast`,
    `zombie_temple`, `zombie_moon`, `zombietron` (+ `common_zombie`). That is
    the full queue. **Order (user instruction 2026-11-25):** the four classic
    maps first — Nacht der Untoten (`zombie_cod5_prototype`), Verrueckt
    (`zombie_cod5_asylum`), Shi No Numa (`zombie_cod5_sumpf`), Der Riese
    (`zombie_cod5_factory`) — then **all remaining maps sorted by zone file
    size, smallest to biggest** (size = `zone\Common\<zone>.ff`):
    1. Five (`zombie_pentagon`, 45.99 MB)
    2. Kino der Toten (`zombie_theater`, 46.58 MB)
    3. Moon (`zombie_moon`, 49.17 MB)
    4. Ascension (`zombie_cosmodrome`, 50.64 MB)
    5. Call of the Dead (`zombie_coast`, 51.05 MB)
    6. Shangri-La (`zombie_temple`, 54.29 MB)
    7. Zombietron / Dead Ops Arcade (`zombietron`, 87.49 MB) — top-down
       arcade zone; try it last, record whether it loads as a normal zombie
       map at all.
    Can be tested **headless**; the check is that there is **no crash related
    to stacked players** (players sharing spawn points / bodies overlapping)
    on any map. If a map cannot load in the port, record the exact error and
    continue with the next one. **JPG evidence:** one JPG per map showing the
    10-player state (`task9-<zone>.jpg`), shot through the harness even in the
    headless runs.

    **DONE (2026-11-26).** All eleven zones were run with 10 players:
    Nacht, asylum, sumpf, factory, Five, Kino, Moon, Ascension, Call of the
    Dead and Shangri-La each reached `task8_spawn n=10` (three players per
    struct, `counts=1/3/3/3`; asylum has 8 structs and reports
    `1/3/3/3/0/0/0/0`) and `start_of_round rn=1 n=10`; all ten players were
    `h=100 al=1 ss=playing` and moved up to 227.9-1257.4 units from their
    spawn origins. No server assert, no `Com_ERROR:` and no crash related to
    the stacked players; every host/client exited 0. The 800x600 JPGs are
    committed as `docs/shots/task9-<zone>.jpg`. Asylum/sumpf need the
    **dedicated-server** path: their listen-server host hangs at
    `LOADING... game media` (dedicated loads both). `zombietron` is Dead Ops
    Arcade, not a normal zombie map: it loads, the 10 clients join, but it
    never runs `_zombiemode_ffotd`/`start_of_round` and uses the top-down
    arcade HUD (JPG `docs/shots/task9-zombietron.jpg`). The full per-map
    table and known non-fatal issues (Moon's 18,643 pure-client
    `cscr_animtree.cpp(1979)` asserts, the `_gameskill.gsc:573` errors and the
    client "Server Disconnected" exit message) are in
    `docs/task9-results.md`.
7. **Task 10 — SP front-end lobby menu, 10 players**: 10 players must be able to
   join the lobby and all 10 must be visible in the lobby list. Edit the menu
   data; the client needs additional patched GSC files for that. Create a
   detailed README of what the user needs — best if it is **only adding new
   .iwd files** that override the stock GSC (the "mod" approach). Easy
   copy+paste distribution: copy the .exe, copy the modded files, the asset
   .iwd-s, a launcher .bat or .ps1 — and the gamers can play. **Relative paths
   only** (no absolute paths: every gamer has a different layout). Pick the best
   path approach (fs_homepath / fs_basepath / fs_cdpath / fs_mods).
   **JPG evidence:** the SP lobby list with all 10 players visible.

   **DONE (2026-11-26).** The stock front end never opened its menu: its
   `frontend.gsc` calls the retail `wait_for_first_player()` builtin, which this
   port does not register, so the `frontend_player_connect` thread died before
   `OpenMainMenu("main")`; once past that, the retail chair/cinematic path asserts
   at `g_utils_mp.cpp(982): ent->flags & FL_SUPPORTS_LINKTO`. A patched
   `maps/frontend.gsc` lives in a new `.iwd` (`mods/task10lobby/task10lobby.iwd`):
   it replaces the missing builtin, opens `main` first (retrying until
   `sess.connected == CON_CONNECTED`) and skips the chair path. The lobby list is
   the stock `menu_players/players_list` listbox repointed at feeder 7
   (`UI_BuildPlayerList`: every connected client, `com_maxclients` slots) by the
   new host command `bo1_lobbylist`, laid out as 10 rows and retitled `LOBBY`.
   `POOLSIZE_FONT` is raised 16 → 32 so 10 clients can load the front-end UI fonts.
   `bo1_lobbystart <map>` sets the ROM `mapname` and calls `SV_MapRestart`, so the
   clients are reconnected into the zombie map instead of dropped by `map`.
   Evidence: `docs/shots/task10-lobby-10players.jpg` (800x600, 77,820 B) shows
   Player 1-10; `t10-10trans` then moved all 10 to `zombie_cod5_prototype`
   (`Server: zombie_cod5_prototype`, all 10 `CS_CLIENTLOADING`, every client
   reached state 10, no Com_ERROR/assert). Distribution and relative `fs_*`
   layout: `docs/task10-lobby.md`. Limitation: this is a LAN list, not the retail
   Steam/Xbox Live party; `bo1_lobbylist`/`bo1_lobbystart` are in the patched exe.
8. **Task 11 — dedicated server (Windows)**: build a separate dedicated server;
   clients join it and play together with the zombies. Must be in line with the
   SP-lobby model — gather in the lobby, start the game together. PLUS the
   option to **join a game that is already running**: an additionally joined
   gamer is spawned **once the current round finishes** (all zombies killed).
   **JPG evidence:** clients playing through the dedicated server, and the late
   joiner spawned after the round ends.

   **DONE (2026-11-26).** No new build target was needed: the port already has a
   real dedicated path. `BO1Zombies.exe +set dedicated 1` runs without a
   renderer, without a local client and (in the `bo1_headless` form used by Task 9)
   without a window; `tools\headless.ps1` without `-Client` is the windowless
   dedicated server, and the plain `dedicated 1` run has only a server console.
   The incremental Win32 Release build succeeded (`BO1Zombies.exe` 11,480,576 B,
   unchanged from Task 10; `copy_mods` copied the new test mod). The dedicated
   server does not need a separate executable; the client exe is unchanged.
   **Gather/start:** the dedicated server loads `zombie_cod5_prototype`; clients
   `+connect` and the retail `difficulty_init` waits for `all_players_connected`
   with `bo1_expectedplayers` (server-side gather). With 10 expected clients all
   ten reached `CS_CLIENTLOADING`, `task8_spawn` placed all ten (`n=10`,
   `counts=1/3/3/3`), and `start_of_round rn=1 n=10` fired; 19 zombies ran
   (`ec=19`), so there is no 4-player cap. The admin can force a start with the
   server-console `bo1_lobbystart <map>` (`SV_MapRestart` keeps the clients).
   **Late join:** with `bo1_expectedplayers 9`, round 1 ran with nine players;
   Player 10 connected at t=66.75 s, `mods/kbcoop` made it a spectator
   (`late_join ... ss=spectator`), it did not spawn mid-round, and after the
   round's remaining zombies were killed `end_of_round` fired at t=102.5 s and
   `late_spawn ... ss=playing ... score=3000` followed in that server frame
   (`kbcoop_points apply source=initial points=3000`); round 2 started with
   `n=10` and the late joiner later moved 200.797 units (`d=m=200.797`).
   **Evidence:** `docs/shots/task11-dedicated-play.jpg` (800x600, 128,502 B; 10-row
   scoreboard, zombie world, HUD) and `docs/shots/task11-late-join.jpg` (800x600,
   124,873 B; late joiner's view, all 10 rows, Player 10 3000). Full commands,
   logs, the test-only `mods/task11ded` round cleaner, distribution layout
   (relative paths) and limitations: `docs/task11-dedicated.md`. Zero
   `BO1_HEADLESS ASSERT`/`Com_ERROR:` on both evidence runs; all processes exited
   0. Task 11b (empty reset/join window/scoring matrix) was NOT implemented.
9. **Task 11b - late-joining test on the dedicated server** (user instruction
    2026-11-26; after Task 11; its scoring/GUID restore part is parked with
    Task 18):

    **Goal:** prove the dedicated server starts a clean game, gives a joining
    window, handles late joiners, and never leaks scores from a previous game -
    while allowing a mid-game dropped/crashed player to recover their score.

    **Part A status (2026-11-26): DONE. Part B: STOPPED / parked with Task 18
    (2026-11-26) - not implemented, not tested, do not claim it passed.**
    Full write-up and the per-scenario table: `docs/task11b-late-join.md`; JPG
    `docs/shots/task11b-late-join.jpg` (800x600, 119,500 B: 10-row scoreboard,
    Player 10 3000, `SPECTATING`). What was added: (1) a dedicated-only empty
    reset in `SV_Frame` (`bo1_empty_reset`, `bo1_empty_reset_delay_ms` 2000) that
    queues `map <name>` when the last client leaves, so the next game is round 1
    with the fresh `difficulty_init` grant; (2) `bo1_join_freeze_ms` (default
    20000) in `task8shots`' `task8_spawn`: the window opens on the first player,
    the retail `all_players_connected` still closes it early for a full group,
    and on expiry the connected players start round 1 (no deadlock with one
    player); the lowered `bo1_expectedplayers` is restored at once so the next
    game does not start on the first connect; (3) `bo1_late_join_initial_score`
    in `kbcoop_apply_join_points`: unset/0/-1 uses the captured
    `difficulty_init` money (500 at 1-2 players, 3000 at 9), a positive value
    overrides it (`source=initial-cvar`), a saved session record still wins, and
    a no-record joiner is never left at 0. Evidence runs:
    `t11b-reset-055603` (1p 500->550 earned, empty reset, 2p 500/500; window
    20,000 ms), `t11b-two-055941` (2p round 1; Player 3 spectator at 97.45 s,
    next round 500), `t11b-cvar-060239` (override 1234), `t11b-ten-060921`
    (9/9 window closed at 36.95 s, round 1 3000; Player 10 late, round 2 n=10
    3000), `t11b-ten-062023` (empty reset after all ten left), and
    `t11b-control-061619` (`bo1_empty_reset 0`: the next client joined the same
    level, no new round/spawn). Zero `BO1_HEADLESS ASSERT`/`Com_ERROR` in the
    evidence runs; the 6 `_gameskill.gsc:573/578` runtime errors in the ten run
    are the known Task 8/9 class. Part B (Task 18: GUID/HWID, restore cvar
    on/off, per identity) is **not implemented and not tested**; it is
    **STOPPED / parked with Task 18 (2026-11-26)**. Do not claim it passed and
    do not start it without an explicit user request.

    - **Empty server -> initial state:** when the server has no players, reset
      the game to a fresh initial state: **round 1**, all scores at the normal
      initial value for the player count (the retail
      `difficulty_init`/`zombie_score_start_<N>p` value; 10p 3000 (5p+ fallback;
      the old 10a 3200 was not reproduced), 6p 3000, 1p 500 - capture the actual
      value, do not hardcode one number), no points,
      kills or headshots carried over from the previous game. Verify this after
      a game with earned points ends and the last player leaves; the next game
      must show the initial scores, not the old ones.
    - **First-join freeze / join window:** once the first player joins an empty
      server, wait an initial window of about **20 s** (the exact block after
      loading a game is unknown; investigate the real loading/
      `all_players_connected`/`all_players_spawned` gate and make the window
      configurable, e.g. `bo1_join_freeze_ms`, default 20000). Then start the
      game. The idea matters more than the exact 20 s: a short grace period so
      a group can join together. If other players join **within** the window,
      they also start in round 1. If a player joins **after** the game has
      started/round 1, they wait as a spectator (kbcoop late-join path) and
      join at the next round. Do not deadlock if only one player joins; the
      window must expire and start.
    - **Scoring rules (must be explicit):**
      - **Fresh game after an empty reset:** everyone gets the same initial
        score; no scores from previous games; no GUID/HWID restore on a fresh
        game.
      - **Mid-game reconnect/crash only:** if a game is running and a player
        was in the game, and that player drops/crashes/disconnects, their score
        can be restored from their GUID/HWID record when they rejoin. This is
        controlled by a cvar, **enabled by default** (suggest
        `bo1_restore_points_on_reconnect 1`; Task 18 owns the final cvar name).
        With the cvar off, the rejoin must use the fresh/initial or late-join
        value, not the saved score.
      - **No GUID/HWID + late join:** if no GUID/HWID identity was found for
        a client and that client is late joining, they must receive the
        **initial score/money** - the same amount as a round-1 joiner - so
        they can buy any weapon; never leave them at 0. This is a new
        cvar-controlled value, **default = the current initial score (money)
        given** (the retail `zombie_score_start_<N>p`: 10p 3000 (5p+ fallback;
        the old 10a 3200 was not reproduced), 6p 3000, 1p 500 - capture the
        actual value, do not hardcode a single number).
        Suggested cvar `bo1_late_join_initial_score` (or `bo1_initial_score`);
        Task 18/implementation may finalize the name. If the cvar is
        unset/sentinel (-1/0), use the captured current initial score for the
        active player count; a set value overrides it. This is intentionally
        permissive because a missing GUID means no trustworthy saved score.
      - The restore is per player identity (GUID/HWID), not display name; a
        different player/identity must not inherit the score.
    - **Test matrix (record exact logs):**
      1. Empty server -> reset to round 1 + initial scores (after a previous
         game with earned points).
      2. One player joins -> ~20 s window -> round 1 starts, no deadlock.
      3. Two or more players join within the window -> all start round 1
         together.
      4. A player joins after round 1 starts -> spectator/wait -> joins next
         round.
      5. A late joiner with no GUID/HWID gets the full initial score/money
         (not 0), the same as a round-1 joiner; a cvar override changes the
         amount, and the default matches the current starting money for the
         player count.
      6. During a running game, earn points, drop/crash a player, rejoin ->
         score restored by GUID/HWID (cvar on); repeat with cvar off -> no
         restore.
      7. Empty the server again -> next game has initial scores, not the
         previous game's.
      8. Repeat the core scenarios at 2 and 10 players; record the 20 s window
         behavior and any map/round-transition reconnects that look like late
         joins.
    - **Files/areas:** dedicated-server setup from Task 11, `mods/kbcoop`
      late-join spectator/respawn path, the Task 18 points store/cvar and
      GUID/HWID key, the spawn/loading gates in `mods/task8shots`
      (`task8_spawn_timeout`, `all_players_connected`/`all_players_spawned`,
      `bo1_expectedplayers`), and the round reset/`difficulty_init` grant. Do
      not implement Task 11 or Task 18 here; this task verifies and fixes the
      integration if a test exposes a gap.
    - **Acceptance:** all eight scenarios pass; a per-scenario table with
      server state, join timing, round, score source (initial/saved/none), cvar
      value, and log paths; one 800x600 JPG
      `docs/shots/task11b-late-join.jpg` showing the waiting/late-join state
      (and optionally a scoreboard), committed and linked from
      `handoff.md`/`PROGRESS.md`. The global JPG rule applies. JPGs must not be
      faked; if a scenario cannot be automated, record the blocker.
    - **Order:** `Task 11 -> Task 11b (Part A, server empty reset/freeze/late
      join) -> Task 12 ...`; **Part B (GUID/HWID restore) is STOPPED / parked
      with Task 18 (points persistence, stopped 2026-11-26)**. Do not claim Part
      B passed and do not start it without an explicit user request. Task 20
      (full build) and Task 21 (packaging) are **DONE (2026-11-26)** and do not
      include the Task 18 WIP.
    - **Non-goals:** implementing the dedicated server (Task 11), implementing
      GUID persistence (Task 18), packaging (Task 21), full build
      (Task 20). No deletion outside `%TEMP%\opencode` without user
      confirmation. The user is off; automate everything.
10. **Task 11c - Linux dedicated server for Ubuntu WSL (extends Task 11; user
    instruction 2026-11-26):**

    **Status: STOPPED / WIP - do not start without an explicit user request
    (user instruction 2026-11-26).** Linux work was stopped deliberately; it is
    **not** a blocker for the Windows task chain. Work is preserved on branch
    `task11c-linux-dedicated` (based on `2ed934e`) with a detailed resumable
    handoff at `docs/task11c-linux-handoff.md` on that branch. `main` keeps only
    this plan entry; do not merge or push the branch to `main`. No result is
    verified yet - do not claim the Linux build is green or that a client
    connected.

    **Goal:** build a native **Linux dedicated server** from this source and run
    a zombie server in **Ubuntu WSL** with gcc/g++ and CMake (Unix Makefiles), so
    the Windows clients from Task 11 can join it. It must compile and run, and
    the task must document the dedicated-server options, the compile steps, the
    run command, the ports to open and the exact zombie files needed.

    **Environment (user-provided):** WSL Ubuntu; the project is
    `/mnt/c/dev/projects/github/bo1zm10/`; the game data is
    `/mnt/c/dev/projects/github/pluto_t5_full_game/`; the PDBs are
    `/mnt/c/dev/projects/github/Call\ of\ Duty\ -\ Black\ Ops\ PC\ Server/`
    (escape the spaces). **Do not copy game files.** Use symlinks and
    `fs_basepath` / `fs_homepath` / `fs_cdpath` / `fs_game` / `fs_mods` to the
    `/mnt/c` data; the Linux build can live in `build-linux/` (already ignored
    by the `build-*/` rule) or a WSL-native path. The user wrote "apk install";
    Ubuntu/WSL uses **apt** (`sudo apt-get install ...`), not apk - note the
    correction in the doc and install only the missing build deps (gcc, g++,
    make, cmake, libc6-dev, and `gcc-multilib` / `g++-multilib` /
    `libc6-dev-i386` if the 32-bit decision below is taken). Do not copy or
    edit the Windows install.

    **Build:** add a Linux/dedicated CMake option and target (e.g.
    `BO1_PLATFORM=linux`, `BO1_DEDICATED=ON`, target `BO1ZombiesDed`) and use
    the **Unix Makefiles** generator:

    ```sh
    cmake -S . -B build-linux -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
      -DBO1_PLATFORM=linux -DBO1_DEDICATED=ON
    cmake --build build-linux -j"$(nproc)"
    ```

    Exclude/guard the Win32-only code: window/message loop (`src/win32`, esp.
    `win_main.cpp`, `win_wndproc.cpp`, `win_input.cpp`, `win_gamepad.cpp`,
    `win_syscon.cpp`), the DirectX/D3D renderer (`src/gfx_d3d`, DXSDK
    headers/libs, `d3d9`/`d3dx9`/`dxguid`/`dxerr`), audio (`xapobase`, XAudio2,
    DirectSound, `winmm`, `xinput`), Bink/NVAPI/Steam DLL imports
    (`binkw32.lib`, `nvapi.lib`, `steam_api.lib`), the crash dumper (Task 16b)
    and the client-only modules (cgame/UI/demo/live). Keep the
    server/game/qcommon core and the GSC interpreter, and add a minimal POSIX
    layer for sockets (`win_net.cpp` -> BSD `socket`/`sendto`/`recvfrom`),
    threads/timing (`pthread`, `clock_gettime`/`nanosleep`), filesystem
    (`fs_*` paths, `opendir`/`readdir`, case sensitivity) and a stdin/stdout
    server console; link `pthread`, `dl`, `m`. No renderer, audio, local client
    or X11. Keep the Windows build working unchanged (`BO1_PLATFORM` defaults
    to win32). Decide 32-bit vs 64-bit early: the Windows engine is Win32/x86
    with inline asm and pointer-sized structures, so `-m32` (multilib) is the
    low-risk first try; only go native 64-bit if multilib is unavailable and
    then guard every asm/pointer-size assumption. Record the compiler version,
    flags and WSL kernel in the doc.

    **Run:** a documented command with `+set dedicated 1`, `fs_basepath` /
    `fs_homepath` / `fs_cdpath` pointing at the symlinked `/mnt/c` data,
    `net_port 3074`, `sv_maxclients 10`, `bo1_zombies 1`,
    `fs_mods kbcoop,task8shots`, `+devmap zombie_cod5_prototype` (or another
    zombie map). Suggested layout: a writable `build-linux/run/` holding the
    binary and `main -> /mnt/c/.../pluto_t5_full_game/main`, `zone -> .../zone`,
    `mods -> /mnt/c/dev/projects/github/bo1zm10/mods`; `fs_basepath` and
    `fs_cdpath` point at that run dir, `fs_homepath` is the same writable dir so
    logs/cfg do not land in the Windows install:

    ```sh
    cd build-linux/run
    ln -sfn /mnt/c/dev/projects/github/pluto_t5_full_game/main main
    ln -sfn /mnt/c/dev/projects/github/pluto_t5_full_game/zone zone
    ln -sfn /mnt/c/dev/projects/github/bo1zm10/mods mods
    ./BO1ZombiesDed +set dedicated 1 +set bo1_zombies 1 \
      +set fs_basepath "$PWD" +set fs_homepath "$PWD" +set fs_cdpath "$PWD" \
      +set net_ip 0.0.0.0 +set net_port 3074 \
      +set sv_maxclients 10 +set com_maxclients 10 \
      +set bo1_expectedplayers 10 +set fs_mods kbcoop,task8shots \
      +set logfile 2 +devmap zombie_cod5_prototype
    ```

    Client: `connect <host>:3074` with the Task 11 Windows exe. Document the
    server options at least: `dedicated`, `bo1_zombies`, `net_ip`, `net_port`,
    `sv_maxclients`, `com_maxclients`, `bo1_expectedplayers`, `fs_basepath`,
    `fs_homepath`, `fs_cdpath`, `fs_game`, `fs_mods`, `logfile`, `bo1_autoquit`
    (test), `bo1_empty_reset`/`bo1_empty_reset_delay_ms`,
    `bo1_join_freeze_ms`, `bo1_late_join_initial_score`, and the server console
    commands (`status`, `say`, `kick`, `map`, `bo1_lobbystart`).

    **Ports/firewall:** document **UDP 3074** as the game port (the only port a
    direct `connect` needs; no Steam ports). Cover the WSL networking traps:
    - **WSL2 default NAT:** LAN clients cannot reach the WSL address directly.
      `netsh interface portproxy` forwards **TCP only**, so it is not a UDP
      solution. Use Windows 11 `networkingMode=mirrored` in
      `%UserProfile%\.wslconfig` (then a Windows Firewall inbound UDP 3074 rule,
      and the Hyper-V firewall if it blocks inbound), or a UDP relay on the
      Windows host to the WSL IP, or run the client on the Windows host and
      verify `localhost:3074` (UDP localhost forwarding is not guaranteed in NAT
      mode - test it).
    - **WSL1** shares the Windows network stack: `net_ip 0.0.0.0` plus the
      firewall rule should be LAN-reachable; record the WSL version used.
    - **Windows Firewall:** allow inbound UDP 3074 for the server; if `ufw` is
      enabled in WSL, `sudo ufw allow 3074/udp`. Record the exact `connect`
      address used in the evidence.

    **Exact zombie files:** document and verify what the Linux server opens:
    - the `BO1ZombiesDed` binary and its own Linux debug info (ELF/DWARF); the
      Windows `.pdb` files cannot symbolize it - the PDB folder is for retail/
      Windows symbolization and crash work only (Task 16/16b);
    - `main/`: the `iw_*.iwd` set and `localized_English_iw*.iwd` the engine
      maps, plus `localization.txt` (on Windows it is read from the working
      directory - verify the Linux equivalent); `main/video` is not needed by a
      dedicated server;
    - `zone/Common/`: the likely set (confirm each in the FS open log) is
      `code_pre_gfx_mp.ff`, `code_post_gfx_mp.ff`, `common_mp.ff`,
      `common_zombie.ff`,
      `common_zombie_patch.ff`, `ui_mp.ff`, `patch_mp.ff`, `patch_ui_mp.ff`,
      plus the map zone `zombie_cod5_prototype.ff` +
      `zombie_cod5_prototype_patch.ff`; `zone/English/` needs the matching
      `en_code_pre_gfx_mp.ff`, `en_code_post_gfx_mp.ff`, `en_common_zombie.ff`
      and `en_zombie_cod5_prototype.ff`;
    - `mods/kbcoop` and `mods/task8shots` GSC from the repo `mods/` tree (no
      copy); `mp/zombiemode.csv`/the score table and the UI/menu data the
      server reads come from the game's fastfiles/iwds, not from loose files
      in the install root - confirm with the FS open log;
    - **no Windows DLLs** (`binkw32`, `steam*`, `d3dx9_43`, `xinput1_3`,
      `msvcp140`, `vcruntime140`) and no `.pdb` at runtime.
    Verify by logging every `FS_` open (or `strace -f -e openat`) that the
    server reads only through the symlinked `fs_*` paths and writes only to
    `fs_homepath`; compare the Windows install's mtimes/hashes before and after
    to prove it was not modified. The final exact list goes into
    `docs/task11c-linux-dedicated.md`, not "the whole install".

    **Acceptance:** compiles cleanly in Ubuntu WSL (record gcc/g++/CMake
    versions and warnings); the server starts and logs
    `Server: zombie_cod5_prototype`; a **Windows client** (Task 11's
    `BO1Zombies.exe`, same commit) connects with `connect <host>:3074` and plays
    zombies - round 1 starts, zombies spawn, the player can move and shoot; 10
    players if practical (at least 2 otherwise; record the actual count and why);
    no crash, assert or `Com_ERROR` on the Linux server; the game data is
    referenced through symlinks, not copied, and the Windows install is not
    modified. Evidence: one committed 800x600 JPG
    `docs/shots/task11c-linux-dedicated.jpg` showing a client playing through the
    Linux server, plus a server-console/log excerpt committed as text in the doc
    (or a second JPG of the console - never a faked/composited screenshot), and a
    separate `docs/task11c-linux-dedicated.md` with the dedicated-server options,
    compile steps, run command, ports and exact file list. The global JPG rule
    applies.

    **Order:** after Task 11b Part A in the plan; this is a **lettered task**
    and is **not** part of Task 20's full build or Task 21 packaging (both ON
    HOLD). It extends Task 11; no existing task numbers change (11c is
    lettered). **Separate-branch, stopped track (user instruction 2026-11-26):**
    all its code, docs and JPG commits stay on branch `task11c-linux-dedicated`,
    never on `main`; `main` keeps only this plan entry. Do not merge or push the
    branch to `main`, do not restart the work, and do not assume a parallel
    Linux run is active. If a Linux-specific port change is needed later, keep
    it minimal and guard the Windows build; do not regress Task 11's Windows
    dedicated server. No deletion outside `%TEMP%\opencode` without user
    confirmation; never edit `bo1z-mp`, `bo1-zombies-decompiled`, `KisakBlack`,
    the PDB folder or `pluto_t5_full_game`.

    **Remaining work (resume from the branch handoff; do not start now):**
    - Finish the CMake `BO1ZombiesDed` / Linux dedicated target and the POSIX
      layer (sockets, threads, filesystem, console, timing).
    - Get a clean gcc/CMake build in Ubuntu WSL.
    - Symlinked `main` / `zone` / `mods` with `fs_basepath` / `fs_cdpath` /
      `fs_homepath` under `/mnt/c` (no copies).
    - Server start (`Server: zombie_cod5_prototype`, `sv_running 1`), then a
      Windows client `connect` and round 1.
    - Docs: compile/run, UDP 3074, WSL2 forwarding/firewall, exact zombie files.
    - 800x600 evidence JPG.

11. **Task 11d - Linux executable / full Linux client build (STOPPED /
    DEFERRED - only start on an explicit user request; user instruction
    2026-11-26):**

    **Status: STOPPED / DEFERRED.** No implementation, no build and no JPG
    requirement yet. This is separate from Task 11c's Linux dedicated server. A
    full Linux client would need the renderer/window, input, audio (there is no
    XAudio2 on Linux), shaders and Steam integration; do not assume it is a
    build flag on Task 11c. Only an explicit user request can start it.

    **Why:** the user stopped Linux work on 2026-11-26; the Windows task chain
    continues. Do not start this task, do not add it to Task 20's full build,
    and do not claim any part of it done.

    **Order/process:** lettered task after Task 11c (no renumbering of existing
    task IDs); if the user ever starts it, own fresh subagent on a separate
    Linux branch, no simultaneous Windows game runs, no deletion outside
    `%TEMP%\opencode` without confirmation; never edit `bo1z-mp`,
    `bo1-zombies-decompiled`, `KisakBlack`, the PDB folder or
    `pluto_t5_full_game`.
12. **Task 12 — known risks + GSC check**: go through the "Known risks" section
   and check the GSC scripts (retail zones via OpenAssetTools / gsctool — both
   have full access). **JPG evidence:** the in-game state that shows each
   checked risk (e.g. 10-player scoreboard/HUD) alongside the GSC/log proof.

   **DONE (2026-11-26).** Retail GSC was dumped read-only from the install's
   fastfiles with OpenAssetTools `Unlinker.exe` (`common_zombie.ff`,
   `common_zombie_patch.ff`, the map patch zones and `mp/zombiemode.csv`). The
   full risk table, source snippets and live log lines are in
   `docs/task12-risks.md`. The clear 4-player breaks were already fixed:
   `_zombiemode::coop_player_spawn_placement` indexes four
   `initial_spawn_points` 1:1 (`_zombiemode.gsc:5414-5439`) -> `mods/task8shots`
   `% nstruct` spawn; `_loadout::give_model` / the map
   `give_player_model_override` switches only have cases 0..3 -> the
   `task8shots` `% 4` model/viewmodel wrapper; the `all_players_spawned` gate
   deadlock -> Task 8's bounded spawn wait. The 10p start money is the game's
   own fallback: `zombie_score_start_<N>p` only exists for 1-4p in
   `mp/zombiemode.csv` (500 in the MEDIUM column), so 5p+ uses the 3000 argument
   at `_zombiemode.gsc:1421`; the live audit logged
   `score_key=zombie_score_start_10p score_start=3000`, all ten players 3000.
   Zombie scaling is the retail formula `24 + (players-1)*6`, round 1 x0.25
   (`_zombiemode.gsc:3075-3175`): 6/8/10 players = 13/16/19; the live run reached
   `zt=0 ec=19`. Open scaling items for Task 13: `setailimit 24`
   (`_zombiemode.gsc:82-87`) caps live AI below the 32 actor pool, and the
   Ascension monkey / Five thief only get their "4-player" health at exactly 4
   (`_zombiemode_ai_ape.gsc:280-293,842-848`,
   `_zombiemode_ai_thief.gsc:1237-1259`; 10p falls to the solo 25% thief value).
   The `g_entsInSnapshot=1024` Known-risk bullet is a **debug dvar**
   (`sv_init_mp.cpp:402-403`), not the limit: the client snapshot holds 1024
   entities and `SV_BO1TrimSnapshot` trims with priority
   (`sv_snapshot_mp.cpp:2375-2447`); Task 13 measures the counters. Evidence:
   `docs/shots/task12-risks-10p.jpg` (800x600, 128,341 B, 10-row scoreboard,
   Player 1-10 3000) from `t12-audit-1` (dedicated, 10 clients, zero
   assert/Com_ERROR/Timing out; host + 9 clients exit 0, Player 10 stopped by the
   launcher at the host autoquit). Test-only logger `mods/task12audit`; no engine
   build and no gameplay fix in Task 12.
13. **Task 13 — snapshot/bandwidth/zombie scaling**: snapshot and bandwidth
   assumptions; zombie scaling per number of players must work (10 players =>
   lots more zombies than the 4-player scenario); observe the max-value
   assumptions in the scripts; the game must not fail when 10 players are in
   game with the scaled zombie count. **JPG evidence:** a 10-player scene/HUD
   with the scaled zombie count (and the bandwidth numbers alongside).

   **DONE (2026-11-26).** Full write-up and tables: `docs/task13-scaling.md`.
   Evidence JPGs (800x600): `docs/shots/task13-10p-scaling.jpg` (144,665 B:
   10 rows + zinfo **24 zombies alive / 88 left** at round 6),
   `task13-10p-scoreboard.jpg` (128,804 B), `task13-8p-scoreboard.jpg`
   (121,338 B) and `task13-6p-scoreboard.jpg` (114,137 B). Runs: dedicated +
   6/8/10 pure clients on Nacht, `t13-6p-a`/`t13-8p-a`/`t13-10p-e`; the 10p run
   reached **round 6** (`start_of_round rn=1..6 n=10`), all ten exited 0, zero
   `Timing out client`/`BO1_HEADLESS ASSERT`/`Com_ERROR:`/`BO1_SNAPFULL`/
   `BO1_FARENT`/archive overflow (only the 6 known `_gameskill.gsc:573/578`
   errors). **Scaling:** the live budgets are 10p 19/23/39/54/70/**88** for
   rounds 1-6 (6p 13/16, 8p 16/19 live; 4p baseline 10/12/21/29/37/45 by the
   same formula). **Task 12 correction:** 78 is the 10p round-5 value; GSC `/`
   is float, so round 6 is `24 + int(54*1.2) = 88`, confirmed by the live
   `budget=88` and `expected=88`. **AI limit decision: keep 24.** It is the
   retail cap and is also reached at 4p (r4 29), 6p (r3 27) and 8p (r3 33); it
   is a concurrency throttle, not starvation: at 10p r6 the cap was reached in
   37 s with `zt=64`, and a 20 s kill drain took `zt 64->52` while 24 stayed
   live. The 32-slot actor pool is shared with dogs/specials (24 leaves 8
   slots), and the measured 10-client bandwidth at 24 live is ~108-136 KB/s
   (peak corpse frame ~248 KB/s) against the retail 12,800 B/frame / ~256 KB/s
   dedicated budget; 32 would add ~1/3 and likely cross it on a WAN. No
   `zombie_ai_limit`/`bo1_mod_maxactors` change; `mods/spawnrate`
   (`spawnrate_max_zombies`) / `mods/horde` (`horde_max_zombies`) remain the
   test-only path for a later 32-live trial. **Snapshot:** `snap_ents` peaked
   at **258 of the 1024** cap (4x headroom, `SV_BO1TrimSnapshot` never
   trimmed); the steady 24-live snapshot is 541-682 B / 237-244 entities and
   the drain/corpse peak 1,238 B / 258 entities; server frame mean 4.86-5.31 ms
   at 24 live (20 fps, 50 ms budget). **Scoreboard:** 6/8/10 rows all visible
   at 800x600, no clipping (Player 10 just above the bottom edge), correct
   name/points/kills/headshots (Player 1 3100/1/1 from a scripted real
   headshot, others 3000/0/0) and the existing `clientNum % 4`
   white/blue/yellow/green repeat. The only code change is the optional zinfo
   label fit in `CG_SP_DrawTabInfo` (`src/cgame/cg_sp_hud.cpp`), so the test
   overlay stays in the left margin; the stock board is unchanged. Test-only
   `mods/task13scale` (round sampler/cleaner/cap-drain + shot scheduler) and
   `mods/zinfo` were used; normal play stays `fs_mods kbcoop,task8shots`.
   Harness findings: `g_inactivity 120` kicks passive clients (use 500 ms
   `+back` pulses every 20 s); the 10p round-6 budget is 88, not 78; one
   10p attempt hit the known client-load flake. Task 17 (colour identity),
   Task 18 (GUID/HWID) and Task 11b Part B were not touched; Task 18 and Part
   B are now **STOPPED / parked (2026-11-26)**. Task 20 (full build) and Task
   21 (packaging) are **DONE (2026-11-26)**.

    **Tab player list with more than 4 players (scoreboard checks):**
    - The client-side scorebar colours were fixed in Task 3:
      `CG_ScoreBarZombieColor` (`cgame/cg_sp_hud.cpp`) cycles the four colour
      dvars for `clientNum >= 4` (was uninitialised / white), and the scorebar
      materials reuse `scorebar_zom_4` / `scorebar_zom_long_4` for
      `clientNum >= 3`. The Task 5 JPG
      `docs/shots/task5-4players-scoreboard.jpg` proves the Tab list renders
      Player 1-4 correctly.
    - **VERIFIED (Task 13, 2026-11-26):** whether the Tab list actually lays
      out and shows ALL 6/8 rows in the real window. **Task 7 verified the 10-row
      case** (10-player run, `docs/shots/task7-10players-scoreboard.jpg`): all 10
      rows Player 1-10 render at 800x600, correct names/points, colours cycle
      white/yellow/green/blue, no blank or clipped rows (Player 10 sits just above
      the backdrop's bottom edge); the red zombie HUD score column overlaps the
      board backdrop's right edge but no row text. Task 13 verified 6 and 8 with
      `docs/shots/task13-6p-scoreboard.jpg` and `task13-8p-scoreboard.jpg` (all
      rows visible, no clipping, one real 3100/1/1 row and the rest 3000/0/0).
      In this source the zombie list is not
      capped at 4: `CG_SP_DrawTeamOfClientScore` walks `com_maxclients`
      clientinfo slots into `s_scoreBarRows[32]` and draws `cgameGlob->numScores`
      rows (`CG_UpdateScoreData`, `cgame_mp/cg_snapshot_mp.cpp`, `scoreOrder` up
      to 32); the board is a fixed 330-unit backdrop (`cg_scoreboardHeight`) and
      the rows stack down until the clip line (`scoresOffBottom`,
      `cg_scoreboardItemHeight` 18 => 10 rows fit at the defaults). The
      install's menu/UI data and the clip can still cut rows 5-10. Task 7
      (10 players) and especially Task 10 (lobby list with all 10 visible) will
      expose it; Task 13's scoreboard/HUD shots are the evidence point.
    - Task 13 must therefore verify with 6, 8 and 10 players: press Tab
      (`+scores`) and confirm every row Player 1..N is visible - correct name,
      colour, points, kills/headshots, no clipping or missing/blank rows, no
      overlap with the HUD; and record whether the layout is a fixed 4-row
      stack or grows with the player count (row count and row height; the four
      colours repeat every 4 players, so do not expect 10 distinct colours).
    - **Colour identity is Task 17:** Task 13 verified the row layout,
      visibility and the four-colour repetition; Task 17 (inserted before the
      points-persistence and packaging tasks) makes the overhead name tag and
      the Tab row use the same per-client colour - the colour-identity
      follow-up, not a duplicate of the row-count/layout work.
    - If rows 5-10 are missing, clipped or mis-coloured, the fix is the
      menu/scoreboard data from the install or the cgame score bar layout
      (`CG_ScoreBarZombieColor` / `CG_SP_DrawTeamOfClientScore`,
      `cgame/cg_sp_hud.cpp`) - not yet done; record exactly what breaks.
    - JPG evidence: at least one Tab scoreboard shot at 10 players showing all
      10 rows (plus 6/8 if cheap), alongside the existing Task 13 HUD/scaling
      shots.

14. **Task 14 — loading screen hand-off (no black screen)** (user instruction
    2026-11-25): the loading progress bar tracks only the front-end/fastfile
    part of the load. At 100% the assets are in memory, but the game world does
    not exist yet and the client has no snapshot to draw, so the screen goes
    **black for ~1-3 s** before the game appears — misleading for the gamer.
    **Observed by the user in the first 6-player Task 8 run (2026-11-25):** the
    black gap appears **after the loading/fastfile progress screen finishes and
    before the first game frame** — on the client, and on the host's listen
    server while the level builds (and while the remaining players are still
    loading). **Goal: the player is never shown an unexplained black screen.**
    Any black screen that remains must carry text saying what the game is doing.

    What runs in that gap: (a) server level build on the host/listen server —
    `SV_SpawnServer` / `CM_LoadMap` (BSP, collision, map entities),
    `G_InitGame` + `G_SpawnEntities`, GSC compile + `main()` of the map
    scripts (`_zombiemode`, map scripts), precache of models/sounds/FX;
    (b) client state transition — leaves the loading screen at
    `CA_CONNECTING`/`CA_CHALLENGING`, sits in `CA_LOADING` until the first
    server snapshot arrives, then `CL_InitCGame` (cgame init, config strings,
    baseline entities); (c) first render — shaders/materials bound lazily, so
    early frames can also flash black/partial. Retail covers this with the
    intro movie / a waiting screen; this SP-derived port dismisses the loading
    UI as soon as the fastfile progress completes and exposes the gap as a
    black screen.

    **Fix — BOTH options are acceptable (user instruction 2026-11-25):**
    (a) **Keep the loading/waiting screen visible** from the fastfile progress
    screen until the client reaches `CA_ACTIVE` AND presents its first real
    world frame, instead of hiding it at 100%, with per-stage status text:
    fastfiles, server level build/map entities, GSC/precache, waiting for the
    first snapshot, cgame init, first frame. No black frame at all.
    (b) **Keep the black screen but draw a centered status text** naming the
    current stage/cause, e.g. `loading map data...`,
    `waiting for Player 5 to finish loading...` (the user's wording: "loading -
    some player is loading, etc."), so the player knows the game is not stuck;
    swap straight to the game when the first frame is ready.
    **Task 8 deadlock finding (2026-11-25):** a client that hangs in its map load
    must not hold the screen; the Task 8 mod now logs
    `task8_spawn_timeout ... missing= Player 5` and starts the round with the
    connected players. The Task 14 status text must therefore name the missing
    player (`waiting for Player 5 to finish loading...`) and, once the 30 s
    no-join timeout passes, say that the game is starting without them (a late
    joiner spectates until the round ends via kbcoop).
    Either way the screen must show **what is loading, what has loaded, and what
    is left** (the per-stage status list above), then swap straight to the game
    — no black frames without status text and none between the last status
    frame and the first game frame. This is a cgame/front-end + client-state
    change, not a loading-speed change (the black time is genuine
    initialization); do not hide it by skipping work. **JPG evidence:** the
    waiting screen mid-load (with the loading/loaded/left status) and the frame
    immediately after the hand-off showing the game — no black frame between
    them.

    **Task 14 status (2026-11-26): MOVED off `main` to branch
    `task14-loading-screen`** (branch head `d5467d1`; feature commits `373495d`,
    `8db0d04`, `d5467d1`). The user asked to keep this heavy C++ engine change
    (too many engine files) off `main`. On the branch: option (b), a centred
    `SCR_DrawLoadStatus` screen over the black gap, swapped at the first HUD
    frame; `SV_BO1UpdateWaitStatus` lists the real `svs.clients[]` names and the
    Task 8 timeout as "starting without Player N"; test-only
    `bo1_loadstatus_hold_ms`; evidence `docs/task14-loading.md` and JPGs
    `docs/shots/task14-{loading-status,first-frame,10p-startup}.jpg`. None of
    that code, doc or evidence is on `main` (the three commits were reverted).
    The mainline waiting screen is **Task 14b, DONE (2026-11-26)**, the
    lightweight names-only list below.
15. **Task 14b - minimal names-only "waiting for players to load:" list**
    (DONE 2026-11-26; doc `docs/task14b-waiting-list.md`, JPG
    `docs/shots/task14b-waiting-list.jpg`):

    **Goal:** during the black loading screen, show a Tab/scoreboard-style
    window with **only the connected player names**; no Points/Kills/Headshots
    columns and no score column.

    - Header exactly: **"waiting for players to load:"**; list the names as
      they connect/load; handle 1/2/10 players and no duplicate names.
    - Use minimal changes; prefer **GSC/UI/menu** (the Task 10 lobby list /
      front-end GSC / `bo1_waitstatus`) and **avoid C++ if possible**; only
      minimal cgame/client code if the UI cannot stay up through the load.
    - This is the lightweight mainline replacement for the heavy Task 14 C++
      status screen. Task 14's C++ changes were **moved** to branch
      `task14-loading-screen` on 2026-11-26 (`d5467d1`; commits `373495d`,
      `8db0d04`, `d5467d1`) and are no longer on `main`.
    - Evidence: 800x600 `docs/shots/task14b-waiting-list.jpg` (14,657 B) shows
      only the exact header and `Player 1`/`Player 2`; the 1p/2p/10p logs are in
      `docs/task14b-waiting-list.md`. No JPG was faked.
    - Status: **DONE (2026-11-26)**. Implementation: `SV_BO1UpdateWaitNames`
      (`sv_main_mp.cpp`) broadcasts the real `svs.clients[]` names as
      `bo1_waitnames`; `CL_ParseCommandString` applies it before cgame exists;
      `SCR_DrawWaitNames` (`cl_scrn_mp.cpp`) draws only the header + names and
      latches off at the first HUD frame + clear intro fade. 9 source files,
      315 inserted lines (Task 14 was 852/16); no Task 14 branch content was
      merged. 1p/2p/10p verified (10 names + `start_of_round rn=1 n=10`, all
      exit 0; only the 6 known `_gameskill.gsc` errors). Commit `eb61fe6`;
      doc/JPG `docs/task14b-waiting-list.md`,
      `docs/shots/task14b-waiting-list.jpg`.

    **Order/process:** before Task 19 (ping); own fresh subagent,
    strictly sequential - **no parallel game runs**; no deletion outside
    `%TEMP%\opencode` without explicit user confirmation; all edits/commits in
    `bo1zm10`; never edit `bo1z-mp`, `bo1-zombies-decompiled`, `KisakBlack`, the
    PDB folder or `pluto_t5_full_game`.

16. **Task 19 - ping of each player on the zombie-mode Tab scoreboard** (user
    instruction 2026-11-26). User request:

    > "add task to add Ping of each player to scoreboard in zombie mode (you can
    > shring a place reserved for a name a little, and put ping on the most right
    > side)"

    **Goal:** the SP/zombie Tab scoreboard shows each player's current ping in
    **ms** as the **rightmost column**, header `Ping`, right-aligned. The
    local/host player may show `0` or its real ping; every remote player must
    show its own ping.

    **Status: DONE (2026-11-26).** `s_sbColumnsZombieSolo` is now 5 columns:
    name `0.525f`, Points `0.125f`, Kills `0.125f`, Headshots `0.125f`, Ping
    `0.1f` (`CGAME_SB_PING`, alignment 2; widths sum to 1.0).
    `CG_SP_GetScoreboardInfo` returns `5` for the solo zombie path and logs
    `CG_SP scoreboard: 5 fields, zombie solo table, ping right` once per table
    change. The header draw now honours alignment 2, and the ping column keeps
    a 20-unit extra right inset so its header/values clear the zombie score
    bars' own `3000` points at the board's right edge. The online table and the
    server/network were not changed. Data path confirmed: server
    `SV_GetClientPing / g_ScoresPing_Interval` -> `clientState.score.ping` ->
    `CG_CopyScoreFromClientState` -> `ci->score.ping` -> scoreboard case 3;
    both intervals are fixed at 1, so the value is ms, refreshed at snapshot
    rate. Evidence (all clean, all processes exit 0, zero Com_ERROR/assert/
    timeout/Exceeded limit, only the 6 known `_gameskill.gsc:573/578` errors):
    10p `t19-10p-d` (10/10, ping 24/39/33/48/38/27/50/32/49/43, JPG
    **`docs/shots/task19-ping-scoreboard.jpg`**, 800x600, 132,017 B),
    8p `t19-8p-c` (8/8, ping 22/12/49/48/42/41/25/40, 800x600 123,777 B),
    6p `t19-6p-b` (6/6, ping 25/21/48/48/13/25, 800x600 116,565 B). Failed
    attempts (`t19-8p`, `t19-10p-b`, `t19-10p-c`) were the known Task 16
    client-load flake (CS_CLIENTLOADING timeout / 0xC0000005) and were rerun;
    they are not the evidence. Full write-up: `docs/task19-ping.md`. Build:
    incremental Win32 Release exit 0, `BO1Zombies.exe` 11,490,816 B. Commit
    `275443c`.

    **Layout:** shrink the name column a little to make room; keep the existing
    Points, Kills and Headshots columns and the Task 17 row colours. Names may
    be truncated with an ellipsis if needed; the ping column must not overlap
    the other columns or clip at 800x600, and the 10-row board must still fit
    (`cg_scoreboardItemHeight` 18 / `cg_scoreboardHeight` 330 at the defaults).

    **Data path — investigate before changing anything:**
    - `src/cgame/cg_sp_hud.cpp` is the SP/zombie scoreboard row and column
      drawing. `CG_SP_GetScoreboardInfo` (around line 683) picks
      `s_sbColumnsZombieSolo` (4 columns: name/points/kills/headshots) for the
      LAN/`devmap` zombie game; `s_sbColumnsZombieOnline` (8 columns, used only
      when `onlinegame`/`systemlink` is set) already carries a right-aligned
      ping column `{ 3, 0.1f, "CGAME_SB_PING", 2 }`, and `CG_SP_DrawClientScore`
      case 3 already prints `va("%i", score->ping)`. So this is most likely a
      column-table/layout change, not a new column type - confirm which table is
      active at runtime.
    - The value likely already reaches cgame: `clientInfo_t.score.ping`
      (`cgame_mp/cg_scoreboard_mp.h:43`) is filled by
      `CG_CopyScoreFromClientState` (`cgame_mp/cg_snapshot_mp.cpp:1536`) from
      the networked `clientState_s.score.ping`; the server writes it at
      `game_mp/g_active_mp.cpp:2422` as
      `SV_GetClientPing(clientNum) / g_ScoresPing_Interval` (field `score.ping`,
      `qcommon/msg_mp.cpp:1991`), and cgame multiplies it back by
      `cg_ScoresPing_Interval`. Check the host/local value (`SV_GetClientPing`
      for the host) and the refresh rate (`CG_UpdateScoreData`).
    - Prefer that existing field; **do not add a network field unless none
      exists**. If a new scoreboard column is needed, add it to the column table
      with the correct type/width/alignment and the server fill. Check
      `src/cgame/cg_drawtools.cpp` for the colour/name width helpers (the
      scoreboard code also uses `UI_TextWidth`/`UI_DrawText` directly).
      Relevant headers: `cgame_mp/cg_scoreboard_mp.h`, `cgame_mp/cg_local_mp.h`.
    - A one-line dvar toggle for the ping column is optional, not required.

    **Acceptance:** at **6, 8 and 10 players** the Tab board shows a `Ping`
    column at the far right with a plausible value on every row (header plus
    Player 1..N); values update, or refresh at the normal scoreboard/snapshot
    rate; no overlap or clipping at 800x600 and the 10-row board still fits; the
    existing Points/Kills/Headshots values and the Task 17 colours are unchanged;
    the host/local value is sane (0 or real).

    **JPG evidence (global rule: every task from 5 on commits at least one
    JPG):** a committed 800x600 JPG `docs/shots/task19-ping-scoreboard.jpg` with
    all 10 rows and the `Ping` column (optionally 6/8-player shots too), linked
    from `handoff.md` / `PROGRESS.md` when the task runs; plus a short log line
    of the value source and refresh rate.

    **Order/process:** own fresh subagent **after Task 14b (names-only waiting
    list) and before Task 14c (window minimize button)**; the user moved the
    ping column forward on 2026-11-26, so it no longer waits for Task 18. Main
    order: `Task 14b -> Task 19 (ping) -> Task 14c -> Task 15 -> Task 16 ->
    Task 16c -> Task 16b -> Task 17 ...` (Task 14 is
    on branch `task14-loading-screen`, not main).
    Strictly sequential - **no parallel game runs**; no deletion outside
    `%TEMP%\opencode` without explicit user confirmation; all edits/commits in
    `bo1zm10`; never edit `bo1z-mp`, `bo1-zombies-decompiled`, `KisakBlack`, the
    PDB folder or `pluto_t5_full_game`.

    **Cross-references:** Task 13 (scoreboard columns/visibility and the
    bandwidth checks, which still apply if a new field is added), Task 17 (runs
    later; it must keep this column's colours/layout), Task 18 (runs later; the
    restored points must still show correctly next to the ping column), Task 7
    (the 10-row fit at 800x600).
17. **Task 14c - minimize button on the CoD window** (DONE 2026-11-26, commit
    `edf53a2`; resize-path follow-up DONE 2026-11-26, commit `3847095`):

    **Goal:** the Windows CoD window currently has only close (X); add a
    **minimize** button while preserving 800x600 windowed mode,
    borderless/fullscreen behavior, alt-tab and the close path.

    **Status: DONE (2026-11-26); resize-path follow-up DONE (2026-11-26).** The
    normal-window `else` branch in
    `R_CreateWindow` (`src/gfx_d3d/r_init.cpp:1795`) now sets
    `WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX` (code style
    `0x10C80000` -> `0x10CA0000`; runtime `GWL_STYLE` `0x14C80000` ->
    `0x14CA0000` because Windows adds the pre-existing `WS_CLIPSIBLINGS`
    `0x04000000`). Only that branch changed; the borderless
    (`WS_POPUP|WS_VISIBLE`) and fullscreen (`0x80000000`, exStyle 8) branches
    are untouched. No handler was added: `MainWndProc` already forwards
    `WM_SYSCOMMAND` to `DefWindowProc` except 61760
    (`win_wndproc.cpp:323-329`), and `WM_ACTIVATE` -> `VID_AppActivate`
    (`:443`, `:499-511`) handles the iconic/minimized state.
    **Follow-up:** `R_ResizeWindow`'s windowed branch (`r_init.cpp:796-801`)
    also sets `WS_MINIMIZEBOX` now (`13107200 | WS_MINIMIZEBOX`, `0x00C80000` ->
    `0x00CA0000`), so a `vid_restart`/resolution change keeps the button. A
    headed unattended run changed `r_mode` 800x600 -> 1024x768 -> 800x600 with
    two `vid_restart`s: runtime style `0x14CA0000` after both resizes, client
    `1024x768` then `800x600`, one `Game window successfully created.` line (the
    HWND was not re-created), two `Resizing … window` lines; two 3 s
    minimize/restore cycles held; exit 0, no errors. A pre-fix control build
    lost the bit (`0x14C80000`) on the same test.
    **Evidence:** `docs/task14c-window.md`; JPGs
    `docs/shots/task14c-window-minimize.jpg` (800x600, 93,472 B, in-game Nacht
    frame after restore), `docs/shots/task14c-titlebar.jpg`
    (816x639 full window, 102,434 B, minimize dash + disabled maximize + close
    X) and `docs/shots/task14c-titlebar-vidrestart.jpg` (816x639, 98,919 B,
    same title bar after the 1024x768 -> 800x600 `vid_restart` resize). Run
    `t14c-c` (headed 800x600, `bo1_expectedplayers 1`, Nacht):
    minimize (`WM_SYSCOMMAND`/`SC_MINIMIZE`) `IsIconic` true in 109/104 ms,
    still iconic after 3 s, process alive; `SW_RESTORE` back to exactly
    800x600, style `0x14CA0000`, CPU 78/125 ms/s, frames differ; two cycles;
    `WM_CLOSE` exited 0 after 1 s. Zero `Com_ERROR`/assert/`0xC0000005`/
    device-lost/timeout. Build exit 0, `BO1Zombies.exe` 11,490,816 B. Borderless
    `0x94000000`/exstyle 0 and fullscreen `0x14000000`/exStyle 8 unchanged, no
    minimize box. Maximize was not added; minimize behaves like alt-tab (engine
    `isMinimized` sleep).
    **Next executable task: Task 16.**

    **Order/process:** after Task 19 (ping) and before Task 15; own fresh
    subagent, strictly sequential - **no parallel game runs**; no deletion
    outside `%TEMP%\opencode` without explicit user confirmation; all
    edits/commits in `bo1zm10`; never edit `bo1z-mp`, `bo1-zombies-decompiled`,
    `KisakBlack`, the PDB folder or `pluto_t5_full_game`.

18. **Task 15 — sound device selection (Options -> Audio) does not apply** (user
    instruction 2026-11-25): changing the sound device in **Options -> Audio**
    does not change the actual output device — the game keeps playing on the
    previous/default device. Observed during the Task 8 runs (2026-11-25): the
    game stayed on the **EA271U** (NVIDIA HDMI monitor) while the **GO:PODCAST**
    headphones were selected, and a device change appeared only once, late,
    around `t=180 s` in the log. `snd_restart` and a level load do not apply the
    selection either.

    **Root cause (already traced — record it, re-verify during the fix):** the SP
    menu writes the **`ui_sd_xa2_device_name`** dvar, but the engine's apply path
    is `CL_Snd_Restart_f` (`client_mp/cl_main_mp.cpp`, around line 1647, the
    `snd_restart` command): it copies `sd_xa2_device_name` ->
    `sd_xa2_device_guid` and restarts SND/voice. The menu never sets
    `sd_xa2_device_name`, so the selection is dropped. Confirm during the fix
    whether the menu also exposes `ui_sd_xa2_device_guid`, and which dvar holds
    the actual selection.

    **Workaround (temporary — used by the Task 8 launcher, NOT a fix):** put
    `+set sd_xa2_device_guid {1ba12087-1817-4504-83c6-928622013f90}` (the
    GO:PODCAST headphones) on the command line, or run
    `set sd_xa2_device_name "<device name>"; snd_restart`. **Not yet confirmed
    audible by the user.**

    **Fix approach — decide during the task:** (a) **preferred: menu/data fix**, so
    the Options selection writes `sd_xa2_device_name` and/or
    `sd_xa2_device_guid` — inspect the install's menu data with
    OpenAssetTools/unlinker for the exact menu and dvar names; or (b) **engine
    fix** in `CL_Snd_Restart_f` to honour the `ui_` dvar(s) when they changed,
    keeping the retail behaviour for empty/unknown selections and the "default
    device" sentinel. The install's menu data may live inside zone/iwd files and
    must **not** be edited in place — copy/override per the mod approach.

    **Acceptance criteria:** pick device A in Options -> Audio and apply -> the
    active device becomes A (the log shows `sd_xa2_device_name` /
    `sd_xa2_device_guid` = A and the **user hears the game there**); switch to B
    and back; the selection survives `snd_restart`, a map load/level restart and
    an app restart if the dvar is archived; the menu path and the command-line
    path agree; no crash/assert when the selected device is missing/unplugged.
    **The user's audible confirmation is required.**

    **JPG evidence (global rule: every task from 5 on commits at least one
    JPG):** at least one committed 800x600 JPG
    `docs/shots/task15-audio-device.jpg` showing the Options -> Audio menu with
    the selected device, plus the log lines of both dvars **before and after**
    the switch, linked from `handoff.md` / `PROGRESS.md`.

    **Task 15 status (2026-11-26): DONE.** Full write-up: `docs/task15-audio.md`;
    JPG `docs/shots/task15-audio-device.jpg` (800x600, 113,651 B: `SOUND DEVICE`
    row reads `Słuchawki (2 – GO:PODCAST)` after a menu-driven NVIDIA -> GO
    switch). Root cause re-verified: the menu's `options_sound/123` dropdown is
    `dvar ui_sd_xa2_device_name` and `onOpen` does
    `setfromdvar ui_sd_xa2_device_name sd_xa2_device_name`, but this port never
    registered the `ui_` dvar (`bo1_dvardump` had no entry), so every dropdown
    write was dropped; there is no `ui_sd_xa2_device_guid` in the menu.
    `options_sound/128` (Apply) opens `snd_restart_popmenu`; its item 6 does
    `setfromdvar sd_xa2_device_name ui_sd_xa2_device_name; ...; snd_restart`.
    Fix: register `ui_sd_xa2_device_name` with the same device enum list
    (`SD_XAudio2EnumerateDevices`), so the retail menu path works; the engine
    `CL_Snd_Restart_f` applies a pending menu selection (`SD_BO1SyncDeviceFromUI`),
    and `CL_InitCGame`/`CL_Frame` apply one at the next level load. An in-game
    listen host may now restart its local SND too (retail refused it; the pause
    menu was a no-op). `SD_SwitchDevice` bounds-checks the list index, falls back
    to the first usable device, logs the active name/GUID, and the mastering
    voice retries the default XAudio2 device. Evidence (final build): menu
    NVIDIA -> GO apply `snd_restart: device 2 'Słuchawki (2 – GO:PODCAST)'`,
    `active device 2/5 ... guid {1ba12087-...}`; level-load UI device 4 while
    GO was active -> `level load picked up UI device 4` then `active device 4/5`;
    manual `set sd_xa2_device_name 0; snd_restart` -> NVIDIA (the UI default does
    not override it); invalid GUID -> default device 0 (NVIDIA); the
    `+set sd_xa2_device_guid {1ba12087-...}` workaround starts on GO. No
    Com_ERROR/assert/crash; config left on the GO GUID. Limitation: the user was
    off, so no listening test; the proof is the engine's active-device log.

    **Order/process:** in the 2026-11-26 order it sits **after Task 14c**,
    before Task 16; it ran in its own fresh subagent and is DONE (`2ed934e`).
    Strictly sequential — **no parallel game runs**; no deletion outside
    `%TEMP%\opencode`; all edits/commits in `bo1zm10`; never edit `bo1z-mp`,
    `bo1-zombies-decompiled`, `KisakBlack`, the PDB folder or
    `pluto_t5_full_game`.
19. **Task 16 — stuck player / client-load `0xC0000005` crash** (user
    instruction 2026-11-25): one client hangs while loading and never reaches
    the game — the run is kept alive by Task 8's fallbacks, but the crash itself
    remains.

    **Status: DONE (2026-11-26).** Two root causes, both fixed:
    1. **The `0xC0000005` crash** (commit `78bef4b`):
    `Unlock_Bink_textures2` (`src/gfx_d3d/r_cinematic.cpp`) ignored the
    `IDirect3DTexture9::LockRect` HRESULT and copied through the uninitialised
    `_D3DLOCKED_RECT` when the device could not lock (the crash is a **write to
    address 0** in the local 32-bit `VCRUNTIME140.dll` `memcpy+0xECE3`, called
    from the Bink unlock callback on the render thread). The fix guards all four
    plane locks; the crash filter now scans the exe range for a DLL fault.
    2. **The remaining headless `Timing out client` flake** (this session): the
    timeouts were **not** an asset wait. The headless client's Direct3D 9Ex
    `IDirect3DSwapChain9::Present`, called from `RB_SwapBuffers` inside the
    render thread's remote-screen-update `SCR_UpdateScreen` (which holds
    `CRITSECT_DBHASH`), blocked inside the driver on the private desktop. The
    client's main thread then waited on `CRITSECT_DBHASH`
    (`DB_FindXAssetHeader`) or on the same D3D device
    (`CreateVertexBuffer`/`R_LoadWorld`), never finished `CG_Init`, and the
    server timed it out (`Timing out client #N, state was 4`). Fix: headless
    clients skip `Present` (nothing can see their frames; screenshots read the
    back buffer), skip the invisible loading video, and use a non-blocking Bink
    plane lock; headed clients keep the retail path. Full evidence (thread
    dumps, failing runs, the intermediate fixes that did not work) is in
    `docs/task16-crash.md` section 8.
    **Acceptance:** 10 consecutive 10-player loads, every one 10/10, zero
    `Timing out client`/`Com_ERROR`/assert/`0xC0000005`; 6p and 8p clean; a
    killed client frees its slot without a lobby deadlock, and late join works
    (a fresh 7th client reached the running lobby as a spectator); JPG
    `docs/shots/task16-asset-wait-fix.jpg` (800x600,
    132,088 B, ten Tab rows). Build `BO1Zombies.exe` 11,556,864 B, SHA-256
    `4BFD2F5B...894FC4`. The Task 21 distribution predates this fix and needs a
    repackage. Fix commit **`e559c71`**.

    **Symptom (observed during the Task 8 runs, 2026-11-25):** one client
    (observed: **Player 5, slot 4 / num 4**) hangs in the load. The server log
    shows `Going from CS_CONNECTED to CS_CLIENTLOADING`, then
    `Timing out client #4(Player 5), state was 4` / `4:Player 5 EXE_TIMEDOUT`.
    The client log stops inside the **graphics preload** (last lines around
    `vertex stream 2: needs 150620 bytes`) and the process never reaches
    `CA_ACTIVE` while staying alive. The Tab list then shows every player
    except Player 5. With the old unconditional `all_players_connected` wait
    this deadlocked the whole lobby (black screen); Task 8's spawn-timeout
    fallback + launcher watchdog now keep the run alive, but the crash itself
    is **not fixed**.

    **Known history (pre-existing — NOT caused by the spawn/model GSC mod):**
    Task 7 already documented the same `0xC0000005` access violation in
    `VCRUNTIME140.dll+0xECE3` (memcpy) during `CL_InitCGame`, and the port has
    been seen to produce it intermittently at 6/8/10 players (sometimes one
    client short of the expected count; a retry passes).

    **Goal:** find and fix the root cause so a client load does not crash/hang.
    A failed client must at worst be **retried by the launcher**, never time
    out silently and never deadlock the server.

    **Method (suggested):** enable Windows Error Reporting LocalDumps (or the
    port's crash handler) for `BO1Zombies.exe`; reproduce with repeated 6/8/10
    player loads; get the faulting stack and the memcpy
    source/destination/size with a debugger or the REA MCP against the PDBs in
    `C:\dev\projects\github\Call of Duty - Black Ops PC Server` (**READ-ONLY —
    never edit the PDB folder**); inspect the port's `CL_InitCGame` /
    `CL_ParseServerData` / baseline + config-string parse path
    (`client_mp/cl_main_mp.cpp`) and cgame init; compare with the retail
    binary/PDB to see what the decompiled path does differently (uninitialised
    pointer, size taken from a config string, race with the first snapshot,
    missing null check). Check whether the **hang** and the `0xC0000005` are the
    same bug (crash before the log line) or two failure modes.

    **Acceptance:** a stress test of at least **10 consecutive 10-player client
    loads** (and 6/8-player loads) with **ZERO client-load crashes/hangs** and
    zero `Timing out client` lines; if a client is deliberately killed, the
    launcher watchdog still recovers it and the lobby never deadlocks; late
    join still works. No `0xC0000005` in any log.

    **JPG evidence (global rule: every task from 5 on commits at least one
    JPG):** logs of the stress runs before/after plus at least one committed
    800x600 JPG `docs/shots/task16-<what>.jpg` showing the fixed state (e.g.
    the full 10-player Tab scoreboard after a load that previously failed, or
    the crash dump alongside the fixed run), linked from `handoff.md` /
    `PROGRESS.md`.

    **Order/process:** own fresh subagent **after Task 15** unless the user
    reorders; may be pulled forward if the flake blocks the Task 8 sign-off.
    Task 16c (generated build info) and Task 16b (crash report bundle) follow
    it in that order; 16c runs first because 16b quotes its values.
    Strictly sequential — **no parallel game runs**; no deletion outside
    `%TEMP%\opencode`; all edits/commits in `bo1zm10`; never edit `bo1z-mp`,
    `bo1-zombies-decompiled`, `KisakBlack`, the PDB folder or
    `pluto_t5_full_game`.

    **Task 16c - generated build info: git SHA + build date in every binary
    (DONE 2026-11-26 - commit `14c389a`):**

    - **Status:** **DONE (2026-11-26)**. Implemented, built and verified clean,
      dirty and missing-git; docs `docs/task16c-build-info.md`, JPG
      `docs/shots/task16c-build-info.jpg` (800x600, 106,312 B). Task 16b consumes
      these values and runs after this task; the retail 2010/2011 strings stay for
      compatibility, clearly separated from the generated line.
    - **Result:** `cmake/build_info.cmake` + `cmake/bo1_build_info.h.in` generate
      `<build>/generated/bo1_build_info.h`; the `bo1_build_info` build target
      refreshes it from `git rev-parse HEAD`/`--short=7`/`--abbrev-ref HEAD` and
      `git status --porcelain --untracked-files=no` on every build and only
      rewrites on content change; `com_buildinfo.cpp` recompiles via
      `OBJECT_DEPENDS`. Clean build at `14c389a`: SHA
      `14c389a1d448033c3548341981cf44f72869127f`, short `14c389a`, branch `main`,
      dirty 0, UTC `2026-11-26T13:41:35Z`, Release, Win32, MSVC 19.44.35230.0
      (CMake 4.5.1); `BO1Zombies.exe` 11,493,376 B. A tracked docs edit without a
      CMake re-run rebuilt as `14c389a-dirty` (`BO1_BUILD_GIT_DIRTY 1`); removing
      it returned dirty 0. `-DBO1_BI_GIT=`/`-DBO1_GIT_EXECUTABLE=` gives
      SHA/short/branch `unknown`, dirty 0 and
      `BO1_BUILD_GIT_STATUS "git unavailable: BO1_GIT_EXECUTABLE is empty"`.
      Runtime: second startup line `BO1 <short>[-dirty] <UTC> <config> <arch>`,
      `bo1_buildinfo` (all fields), `bo1_version` and the `version` suffix
      `| port build ...`, `BO1 build: ...` first in `main\bo1_emergency.log`, and
      the menu label `COD_T5_R MP.61 [CL:794515] 14c389a 2026-11-26`. Task 16b
      must call `Com_GetBO1BuildInfo()`/the `BO1_BUILD_*` macros at crash time,
      never run git.
    - **Problem:** the build identity is fixed retail data, so no report can say
      which port commit produced the binary:
      - `src/universal/com_buildinfo.h:3-6`:
        `CHANGELIST_NUMBER = 794515`, `BUILD_NUMBER = 61`,
        `BUILD_MACHINE = "CODPCAB-V64"`,
        `BUILD_TIME = "Fri Nov 05 11:33:52 2010"`.
      - `src/universal/com_buildinfo.cpp:7-14` prints
        `7.0.61 CL(794515) CODPCAB-V64 Fri Nov 05 11:33:52 2010`;
        `:48-51` returns `COD_T5_R MP`.
      - `src/qcommon/common.cpp:1950-1952` prints
        `<build> COD_T5_R MP build win-x86 Nov    5 2010`;
        `:2066` registers the `version` dvar and `:2067-2078` fills it, with a
        zombie branch that hardcodes the 2011 SP string
        `7.0.152 CL(966072) CODPCAB-V64 CEG Thu Sep 01 16:06:17 2011`.
      - `src/win32/win_mini_dumper.cpp:6-9` duplicates the same constants and
        `:67-81` names a would-be dump with them (`...#61.CL#794515...`).
      - `src/universal/assertive.cpp:744-747` puts the same build string in
        every assert message; `src/ui/ui_main.cpp:292-305`
        (`UI_DrawBuildNumber`) draws `COD_T5_R MP.61 [CL:794515]` as the
        main-menu build label.
    - **Goal:** at build/configure time generate and embed: full git SHA, short
      SHA (7+), a `-dirty` marker when tracked files are modified/uncommitted,
      branch, build date/time (UTC + local), config (Release/Debug), arch
      (Win32), compiler and CMake versions. If git is unavailable, store
      `unknown` and say so in the log/report; never guess.
    - **Git commands and rules:** `git rev-parse HEAD`,
      `git rev-parse --short=7 HEAD`,
      `git rev-parse --abbrev-ref HEAD` (`HEAD` on a detached checkout is a
      valid answer), and `git status --porcelain --untracked-files=no` for the
      dirty flag. **Untracked build artifacts, `todos/` and the generated header
      must not force `-dirty`**; only a tracked modification/staged change does.
      Timestamps: `string(TIMESTAMP ... "%Y-%m-%dT%H:%M:%SZ" UTC)` plus a local
      form (record the zone). Resolve git via `find_package(Git QUIET)` /
      `find_program` and allow an override for tests.
    - **Implementation direction:** add `cmake/build_info.cmake` and
      `cmake/bo1_build_info.h.in`, run `configure_file()` into
      `${CMAKE_BINARY_DIR}/generated/bo1_build_info.h` (not the source tree),
      and include that header from `src/universal/com_buildinfo.cpp`/`.h` with
      `BO1_BUILD_GIT_SHA`, `BO1_BUILD_GIT_SHORT`, `BO1_BUILD_GIT_DIRTY`,
      `BO1_BUILD_GIT_BRANCH`, `BO1_BUILD_DATE_UTC`, `BO1_BUILD_DATE_LOCAL`,
      `BO1_BUILD_CONFIG`, `BO1_BUILD_ARCH`, `BO1_BUILD_COMPILER`.
      `configure_file` cannot expand `$<CONFIG>`; pass the config as
      `target_compile_definitions(... BO1_BUILD_CONFIG="$<CONFIG>")` (or use
      `file(GENERATE)`) so Release and Debug are labelled correctly. Keep
      `BO1_BUILD_COMPILER` a short string (compiler id/version + CMake version).
    - **Regeneration:** either a build-time custom target that re-runs the git
      query and rewrites the generated header only when its content changes
      (plus a source dependency so `com_buildinfo.cpp` recompiles), or document
      clearly that CMake must be re-run after a commit. The acceptance below
      allows either, but a stale SHA must never be presented as current. Do not
      make every build `-dirty` through the generated file itself.
    - **Expose it:** a second startup `Com_Printf` line after
      `src/qcommon/common.cpp:1950-1952`, e.g.
      `BO1 <short>[-dirty] <build date> <config>`; the `version` dvar (append
      the generated line, or add `bo1_version`); a `bo1_buildinfo` command that
      prints every field; optionally the main-menu build label
      (`UI_DrawBuildNumber`). Keep the retail `7.0.61 CL(...)` string and its
      protocol/version semantics untouched; do **not** silently replace it and
      do **not** overflow the 128-byte `buf` in `com_buildinfo.cpp:6` - return
      the retail string unchanged and expose the generated line through a new
      accessor, or enlarge the buffer and re-check every caller.
    - **Acceptance:**
      1. A clean build's `BO1_BUILD_GIT_SHA` equals `git rev-parse HEAD` and
         `BO1_BUILD_GIT_SHORT` is its 7+ character prefix; the branch is
         recorded; the dirty flag is `0`.
      2. Modify one tracked file and build -> `-dirty` / `BO1_BUILD_GIT_DIRTY=1`;
         untracked `todos/` or a build artifact alone does not set it.
      3. Commit, then build again -> the new SHA appears without editing any
         source file.
      4. Simulate a missing git (`-DBO1_GIT_EXECUTABLE=` or a PATH without git)
         -> `unknown`, and the log/report says git was unavailable.
      5. `version` and the startup log show the build date and hash; no
         hardcoded 2010/2011 date is presented as the current build (retail
         strings stay only where compatibility requires them).
      6. Task 16b's `crash.txt` calls the same values (it must not run git at
         crash time).
      7. Global JPG rule: an 800x600 JPG `docs/shots/task16c-build-info.jpg`
         showing the version/startup line with the generated hash/date (or the
         main-menu build label). Do not fake it.
    - **Files/areas:** `CMakeLists.txt`, new `cmake/build_info.cmake` +
      `cmake/bo1_build_info.h.in`, `src/universal/com_buildinfo.cpp/.h`,
      `src/qcommon/common.cpp`, `src/win32/win_main.cpp`; doc
      `docs/task16c-build-info.md`.
    - **Order/process:** after Task 16 and **before Task 16b** (16b needs the
      values); own fresh subagent, strictly sequential, **no parallel game
      runs**, no Task 20/21 work. No deletion outside `%TEMP%\opencode` without
      user confirmation. Do not present the 2010 retail date as this port's
      build date anywhere.

    **Task 16b - readable crash dump + easy send + agent handoff on every game
    crash (user instruction 2026-11-26; extended 2026-11-26):**

    - **Status:** **DONE (2026-11-26)**, code commit `a951fd5`
      (`task16b: readable crash bundle (dump, crash.txt, zip, handoff)`); full
      write-up, bundle/header tables, test matrix, failure injection, retention
      and limitations in `docs/task16b-crash-report.md`; sanitized real sample
      `docs/task16b-crash-report-sample.txt`; 800x600 JPG
      `docs/shots/task16b-crash-report.jpg` (150,831 B). Clean build `a951fd5`,
      dirty 0, `BO1Zombies.exe` 11,549,696 B. Task 17 is next.
    - **Goal:** every game crash (client **and** dedicated server) produces a
      self-contained, readable crash report bundle that another agent can use to
      find the bug, its origin and the fix, and that a non-technical player can
      send in one step. No crash may be silent, and no report may be overwritten.
    - **Original state (before `a951fd5`; kept as the audit trail):**
      `Sys_StartMiniDump(1)` is called by default
      (`src/win32/win_main.cpp:2359-2360`, unless the command line has
      `nodump`); `miniDumper::miniDumper`
      (`src/win32/win_mini_dumper.cpp:35-43`) installs
      `miniDumper::unhandledExceptionHandler` (`:54-65`), but
      `miniDumper::writeMiniDump` (`:127-132`) is stubbed (`return 0;`, the real
      body sits behind `#if 0`), so **no `.dmp` is ever written**.
      `PrivateUnhandledExceptionFilter` (`src/win32/win_main.cpp:2172-2323`)
      only builds the text `g_ExceptionStr` (exception name/address, registers,
      stack bytes) and then calls `Com_Error(ERR_FATAL)` at `:2320-2322`; the
      headless path `Sys_HeadlessExceptionFilter` (`:240-301`) adds
      `BO1_HEADLESS CRASH`/`STACK`/`FRAMES` lines to `main\bo1_emergency.log`
      (`Sys_HeadlessEmergencyLog`, `:131-160`), and the normal-launch wrapper
      `Sys_LoggingExceptionFilter` (`:307-313`) logs the same and chains to the
      minidumper. Revive/replace this one path; do not add a second unrelated
      handler. The recursion guard must also cover
      `PrivateUnhandledExceptionFilter -> Com_Error -> ...`.
    - **Trigger coverage:** unhandled C++ exceptions/access violations
      (`SetUnhandledExceptionFilter`, `MiniDumpWriteDump`), fatal `Com_Error`,
      assertions (`Assert_MyHandler` in `src/universal/assertive.cpp`, `Assert`),
      `std::terminate`, pure-call/invalid-parameter handlers, and the
      dedicated-server crash path. Use a recursion guard so a crash inside the
      crash handler does not loop; the process must exit after one report.
    - **Bundle location - user path (replaces the old examples):** save under
      the user's Documents known folder:
      `C:\Users\<username>\Documents\BO1Zombies\crashdumps\<YYYYMMDD-HHMMSS>-<shortsha>[-dirty]-<client|server>\`.
      Resolve it with
      `SHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_DEFAULT, NULL, &path)`
      so a OneDrive-redirected Documents works; `CoTaskMemFree` the result,
      create the folders (`SHCreateDirectoryExW` or `CreateDirectoryW` per
      component), no admin rights. Fallbacks, in order: if the known folder
      fails, `%USERPROFILE%\Documents\BO1Zombies\crashdumps`; if that cannot be
      created, `%LOCALAPPDATA%\BO1Zombies\crashdumps`. `bo1_crash_dump_dir`
      overrides the root (absolute, or relative to `fs_homepath`). The old
      `build\Release\crashdumps` and `%LOCALAPPDATA%\bo1zm10` paths are **no
      longer the primary location** and must not be documented as such. One
      subfolder per crash, never overwrite: on a name collision add `-2`, `-3`,
      etc. If the shell API is unsafe this early in startup, fall back without
      crashing.
    - **What the dump is - binary, not text:** the `.dmp` is a **binary Windows
      minidump** written by `MiniDumpWriteDump` (load `dbghelp.dll` dynamically,
      as the disabled body already does), not a human-readable file. It carries
      the exception record, thread stacks, the module list and the selected
      memory. The readable part is a separate `crash.txt` (plain text) and
      `report.md`; do not try to make the dump itself text and do not tell the
      user to open it in Notepad. Record the dump file size, the first bytes /
      `MDMP` signature check, an optional SHA-256, and the dump type flags
      (`MiniDumpNormal` by default; full memory only behind
      `bo1_crash_dump_full 1`). If `MiniDumpWriteDump` fails, record
      `GetLastError` and still write `crash.txt`.
    - **`crash.txt` header (first lines, before any stack):** a stable,
      machine-readable block so the next agent can triage without the chat:
      `report_format: 1`; local + UTC timestamp; build date/time + **full and
      short git SHA + dirty/clean + branch** from Task 16c; config
      (Release/Debug, Win32), compiler/CMake versions; product version/build;
      exe path/size and PDB path; OS name/version/build/arch; CPU model/cores;
      RAM; **GPU name/vendor/driver version/VRAM**; sound device; game mode (SP
      zombie/dedicated) and role (client/listen/dedicated/headless), map/zone,
      gametype, player count, round/level time; exception code, faulting
      address, module+offset, thread id; `.dmp` path/size/magic and a short
      `how_to_send:` block (README.txt + crash-report.zip); command line;
      `fs_mods`; loaded modules. Then the existing exception/register/context
      summary, symbolized call stack (fallback module+offset list), key dvars
      (`bo1_*`, task8/task19/persistence cvars), and the last ~200 console log
      lines.
      - GPU direction: `D3DADAPTER_IDENTIFIER9` via
        `dx.d3d9->GetAdapterIdentifier(dx.adapterIndex, 0, &id)` already used at
        `src/gfx_d3d/r_init.cpp:553,1187,1503` and
        `src/gfx_d3d/r_rendertarget.cpp:1018-1046` gives
        `Description`/`VendorId`/`DeviceId`/`DriverVersion`; the DXGI adapter
        desc (when available) gives dedicated VRAM. Sound: the active
        `sd_xa2_device_name`/GUID from Task 15's device log.
      - The **complete handoff procedure** stays: what happened, exact
        reproduction steps/observations, where the `.dmp`, exe, PDB and logs
        are, exact symbolization/analysis commands (e.g.
        `cdb -z crash.dmp -y "<pdb path>;srv*..." -c "!analyze -v; kb; lm; .ecxr"`),
        how to map the faulting address to source (`dumpbin`/PDB/REA), how to
        identify the origin, a fix/verification checklist, and a fill-in
        template for the agent (symptom, conditions, root cause, fix,
        validation, limitations), plus a short "start here" section so the
        next agent does not need this chat. `report.md` is the Markdown copy;
        `system.txt`, `dvars.txt`, `mods.txt` and `log-tail.txt` are separate
        files.
    - **Easy send:** write a `README.txt` and a `crash-report.zip` in the crash
      folder. The zip contains `crash.txt`, `report.md`, `system.txt`,
      `dvars.txt`, `mods.txt`, `log-tail.txt`, the console/`games_mp.log`
      copies, and the `.dmp` when it is under a size cap (e.g. 200 MB,
      `bo1_crash_zip_max_mb`); otherwise zip the text files and keep the `.dmp`
      beside it. Use a small store-only (or deflate) ZIP writer in the new
      crash module - `src/qcommon/unzip.cpp` is a reader only, and the crash
      handler must not spawn PowerShell, 7-Zip or any external tool. The
      `README.txt` tells the user, in plain language, to send **only**
      `crash-report.zip` to the developer (Discord/email/GitHub issue), to
      include what they were doing, and **not** to send the whole game folder;
      it also says the dump may contain memory, user names and paths.
    - **Message box / shortcuts:** on a non-headless crash show
      `Crash report saved to <folder>` with **Open folder**, **Copy path** and
      **Close** (`TaskDialogIndirect` custom buttons when comctl32 v6 is
      available; a `MessageBox` mapping otherwise). Open the folder and select
      the zip with `explorer.exe /select,<zip>`; copy the path to the clipboard.
      The dialog must be bounded (e.g. a helper thread with a ~60 s timeout) so
      an unattended headed crash still exits; **dedicated/headless must never
      block on a message box**. Add `bo1_crashreport_open` (opens the latest
      folder and selects the zip) and `bo1_crashreport_zip` (rebuilds the zip
      for the latest report); both log a line and no-op when there is none.
      Optionally a main-menu "Report a crash" button, not required.
    - **Retention/privacy:** keep the last 20 reports or ~2 GB, whichever is
      reached first. Prune only inside the crashdumps root, only directories
      that match the generated naming pattern and carry a marker file written
      by this feature, oldest first; never follow junctions/reparse points,
      never delete the report being written, and log every prune (path, size).
      Warn in `README.txt` that a dump can contain memory, user names and
      paths. Keep the existing no-raw-HWID/Steam-ID/serial rule: only the short
      identity prefix, no `MachineGuid`, volume serial or full HWID hash.
    - **Recursion/robustness:** a `static volatile LONG` + `InterlockedCompareExchange`
      guard must cover report writing, system info, the dump, the zip, the
      message box, `Com_Error` and the exception filter re-entry; a second
      entry writes one line to `bo1_emergency.log`/stderr and terminates. If
      the dump fails, still write `crash.txt`; if the zip fails, still leave the
      folder and `README.txt`; if the text write fails, still attempt the dump.
      Keep the handler allocation-light and lock-free where practical (it runs
      on a corrupted process), use fixed buffers and no C++ iostream/`std::string`.
      One report per process, then exit; never loop.
    - **Build SHA:** use the Task 16c generated `BO1_BUILD_*` values; the report
      quotes the exact SHA the binary was built from, **not** the working tree
      at crash time. Keep the dirty/clean flag: a `-dirty` binary says it is
      not reproducible from the SHA alone. If the value is `unknown`, say so.
    - **Cvars/defaults:** `bo1_crash_dump 1` (enabled by default),
      `bo1_crash_dump_dir` (empty = Documents default), `bo1_crash_dump_full 0`
      for full-memory dumps, optional `bo1_crash_zip 1`,
      `bo1_crash_zip_max_mb 200`, `bo1_crash_keep_reports 20`,
      `bo1_crash_keep_mb 2048`. Disabling the dump must not disable the text
      report; disabling the zip must not remove the folder.
    - **Test/acceptance:**
      1. A deliberate test crash (`bo1_crash_test` / `+crash_test`, or an
         equivalent dev-only command) creates the folder under **Documents**
         with a **binary** `.dmp` whose first bytes are `MDMP`, a `crash.txt`
         whose header has local+UTC timestamp, build SHA, OS and GPU driver, the
         logs, `README.txt` and `crash-report.zip`; the SHA matches
         `git rev-parse HEAD`; a dirty build shows `-dirty`; the stack points at
         the intentional fault; the process exits (no loop).
      2. The zip opens and contains the listed files; the `.dmp` is inside when
         under the cap, otherwise beside the text-only zip; `bo1_crashreport_open`
         and `bo1_crashreport_zip` work; the dump size and `MDMP` magic in
         `crash.txt` match the file.
      3. A `Com_Error`/assert path produces the same bundle (or at least the
         text report + dump) and still exits as before.
      4. Dedicated server and client both produce a bundle; dedicated/headless
         never show the message box.
      5. A second agent can follow `README.txt`/`report.md`/`crash.txt` to reach
         the faulting source line (use the deliberate crash as the dry run) and
         fill in the template; the first lines alone identify the exact build.
      6. No raw HWID/guid/serial or other PII is written; only the short
         hash/identity prefix. The command line/README privacy warning is
         present.
      7. Failure injection: unwritable Documents -> fallback folder;
         `MiniDumpWriteDump` failure -> text report still exists; zip failure ->
         folder/README still exist; pruning keeps <=20 reports and only touches
         the crashdumps root, with a log line.
      8. Global JPG rule: commit an 800x600 JPG
         `docs/shots/task16b-crash-report.jpg` showing the generated report
         (e.g. the `crash.txt`/`report.md` header plus the folder/zip, or a
         rendered summary); plus the text report/manifest as evidence. Do not
         fake it.
    - **Files/areas (investigate first):** the existing dump path
      (`Sys_StartMiniDump` / `miniDumper` in `src/win32/win_mini_dumper.cpp`,
      `PrivateUnhandledExceptionFilter` / `Sys_LoggingExceptionFilter` /
      `Sys_HeadlessExceptionFilter` in `src/win32/win_main.cpp`; there is no
      `src/qcommon/sys_win.cpp` - the Win32 sys layer lives in `src/win32/`),
      `Com_Error` and `Assert_MyHandler` (`src/qcommon/common.cpp`,
      `src/universal/assertive.cpp`), the dedicated-server startup path
      (`StartingDedicatedServer`), `CMakeLists.txt` for the new sources/libs
      (`dbghelp`, `shell32`, `ole32`, `psapi`, `version` only if used), and a
      new `src/win32/win_crashdump.cpp`/`.h` plus a `docs/crash-handoff.md`
      template if useful. Reuse the existing PDB paths; do not require WinDbg
      installed to generate the dump (only to analyze).
    - **Order:** runs **after Task 16c** (whose generated build info it quotes)
      and before Task 17; no renumbering. Task 16c in turn runs after Task 16.
      Task 20 (full build) and Task 21 (packaging) were enabled at plan time
      and are now **DONE (2026-11-26)**; this task does not touch them. The
      user is off; this is a plan task only, no execution now.

20. **Task 17 - match the Tab stats colours to the overhead player-name
    colours** (user instruction 2026-11-25). **Status: DONE (2026-11-26).**
    Implemented plan option (b) with option (a) kept behind a toggle: a shared
    `CG_ZombieClientColor(clientNum, color)` (`src/cgame/cg_drawtools.cpp/.h`)
    reads `cg_ScoresColor_Gamertag_0..9` and is used by both
    `CG_RelativeTeamColor`'s zombie my-team branch and `CG_ScoreBarZombieColor`'s
    Gamertag path. `cg_ScoresColor_Gamertag_0..3` keep their retail SP values
    (white/pale blue/gold/pale green); new `_4.._9` defaults are cyan/orange/
    magenta/lime/pink/lavender. `cg_zombieClientColors` (default **1**) selects
    the shared palette; **0** is the literal match (both overhead and Tab use
    `g_TeamColor_MyTeam` green). Spectator/alt-team/enemy colours, the
    `cg_ScoresColor_Player` bar path, the scorebar materials and the layout are
    unchanged. A one-time tag-16 `bo1_clientcolors:` line logs the live
    0..9 RGB table on the first Tab draw. Evidence: 10p/8p/6p runs with ten/eight/
    six distinct rows and real overhead tags (Player 2 pale blue, Player 3 gold)
    in the same run, plus a 6p toggle-0 run with all-green Tab rows and overhead
    names. JPGs `docs/shots/task17-player-colors.jpg` (10p Tab, 800x600,
    131,792 B), `task17-overhead-colors.jpg` (10p overhead, 102,868 B),
    `task17-tab-green.jpg` and `task17-overhead-green.jpg` (toggle 0); full
    write-up `docs/task17-player-colors.md`. Build `BO1Zombies.exe` 11,552,256 B
    (incremental Win32 Release exit 0), commit `7e98695`. Test-only
    `mods/task17shots` stages the overhead frame (inert without
    `task17_overhead 1`). The original entry follows. User request:

    > "every player has green color name above the palyer model. however in
    > 'stats' (tab) - each player has different color. pls can colors in stats
    > be matched to color above head? it is easier to distinguish the player"

    **Symptom:** every player's overhead name tag is the same green, while the
    Tab (stats) scoreboard gives each player a different colour, so a colour
    does not identify the same player in the two places. The user wants the
    colours matched, for easier identification.

    **Where the two colours come from - two independent paths:**
    - Overhead name tags: `CG_DrawNames` (`cgame/cg_draw_names.cpp`, around
      line 169) colours each name with
      `CG_RelativeTeamColor(entnum, color, localClientNum)`. In this co-op port
      every player is on the same team, so `CG_RelativeTeamColor`
      (`cgame/cg_drawtools.cpp:661`) returns `cg_TeamColor_MyTeam` - the green
      overhead name the user sees - for all of them.
    - Tab scoreboard rows: `CG_ScoreBarZombieColor` (`cgame/cg_sp_hud.cpp:107`)
      picks `cg_ScoresColor_Gamertag_0..3` by `clientNum % 4`, so the four
      colours repeat every 4 clients; `CG_DrawClientScore` uses it for the row
      text/bar (around lines 323/883 and 979). This is the "each player has a
      different color" in stats.
    - The four `scorebar_zom_N` / `scorebar_zom_long_N` materials are row
      textures, not the text colours; the text colour comes from the dvars
      above.

    **Root cause:** the overhead tag is team-based (one colour for the whole
    co-op team) and the Tab row is `clientNum % 4`-based; the two colour paths
    are independent, so nothing ties a player's overhead colour to their Tab
    row colour.

    **Fix approach - evaluate both during the task and pick one:**
    (a) **literal match:** make the Tab row use `CG_RelativeTeamColor` (all rows
    green like the overhead names) - simple, but all rows the same colour, so it
    does not distinguish players;
    (b) **recommended for the user's "easier to distinguish" goal:** give each
    client a stable palette colour (extend the 4 colours to 10 distinct colours
    if needed) and use the same `CG_ClientColor(clientNum)` helper in
    `CG_RelativeTeamColor` (zombie/co-op path only) and
    `CG_ScoreBarZombieColor`, so a player's overhead name and Tab row share one
    colour and are unique per client. **Confirm the desired palette/behaviour
    with the user during the task - do not silently pick one.**

    **Acceptance:** for every client 0..9 the overhead name colour and the Tab
    row colour are identical (same RGB); with (b) the 10 colours are stable and
    as distinguishable as the palette allows; spectator/enemy/zombie colours and
    the scorebar materials/layout are not regressed; Tab still shows all 6/8/10
    rows; works on Nacht der Untoten at 6/8/10 players.

    **Relation to earlier tasks:** the Task 3 fix (`CG_ScoreBarZombieColor`
    cycles the colours for `clientNum >= 4`) and Task 13's scoreboard checks
    stay valid; this is the colour-identity follow-up, not a duplicate of the
    10-row layout/visibility work.

    **JPG evidence (global rule: every task from 5 on commits at least one
    JPG):** at least one committed 800x600 JPG
    `docs/shots/task17-player-colors.jpg` showing a player's overhead name and
    the Tab scoreboard with the matching colour (ideally the same player
    identified twice), linked from `handoff.md` / `PROGRESS.md`; plus a short
    log/notes line of the chosen palette and the clientNum -> colour table.

    **Order/process:** own fresh subagent **after Task 16b (which follows
    Task 16c)**; it ran before the now-stopped **Task 18 (points
    persistence)**; **Task 20 (full build verification) and Task 21 (packaging)
    are DONE (2026-11-26)**, strictly sequential - **no parallel game
    runs**; no deletion
    outside `%TEMP%\opencode` without explicit user confirmation; all
    edits/commits in `bo1zm10`; never edit `bo1z-mp`,
    `bo1-zombies-decompiled`, `KisakBlack`, the PDB folder or
    `pluto_t5_full_game`.
21. **Task 18 - persistent player points across disconnect/rejoin (GUID-keyed,
    cvar-controlled)** (user instruction 2026-11-25).

    **Status: STOPPED - future feature (user instruction 2026-11-26). Do not
    start without an explicit user request.** Task 18 and Task 11b Part B are
    parked together as a future feature; this is a deliberate stop, not a claim
    that the feature works. `main` has **no** Task 18 implementation.

    **Current behavior on `main` (unchanged, session-only):** the kbcoop GSC
    keeps a name-keyed, points-only in-memory record
    (`mods/kbcoop/maps/kbcoop/_kbcoop.gsc`, `level.kbcoop_saved_points`), saved
    on a ~1 s heartbeat and restored only if the player is still at 0 points. A
    server restart loses it; duplicate names collide; the observed Player 3
    rejoin in the 10-player `task8-10a` run showed **0** points. Kills,
    headshots and downs are not persisted. Weapons, perks and ammo are not saved
    at all: a rejoin is a new entity with the normal zombie spawn loadout, and
    mid-round the player usually spectates until the round ends. Points are
    kept; gear is lost exactly like a normal death - this is not a full
    character save.

    **The detailed spec below is reference material for the future feature, not
    an active task.** Do not start it, do not merge the WIP into `main`, and do
    not claim any part of it DONE.

    **WIP (separate branch, not merged):** branch
    **`task18-points-persistence`** at **`e56df26`**, pushed to origin, **not
    merged to `main`**; the resumable handoff is
    **`docs/task18-points-handoff.md`** on that branch (exact changed files,
    build green at the stopped state `BO1Zombies.exe` **11,572,224 B**, the
    `t18-smoke-a` dedicated smoke, HWID
    `source=computed name=smbios+disk hash8=b8055d42` and the override/fallback
    tests, and the full untested list). **Untested at the stop:** client->server
    `bo1_hwid` userinfo, store save/load, restore, rejoin, server restart,
    brand-new player, `bo1_persist_points 0`, corrupt/missing file, normal
    death/round respawn, 6/8/10 players, and the JPG/evidence run. None of those
    passed; do not say otherwise.

    **Reference note:** `todos/feature/points-persistence-and-loadout.md`
    (reference-only, not part of the task set, never staged).

    **Open decision:** the user default of **3200** for a brand-new player vs
    the captured **3000** `difficulty_init` audit value is unresolved and
    belongs to the future implementation; do not hardcode one number.

    User request:

    > "sorry, the game should use some kind of guid saving and if player is
    > disconnect, the game should remember the points, and when they rejoin the
    > game should re-add the points they had (this is to be under thecvar?)
    > maybe add it as a task to investigate and implement"

    **Score-value audit (Task 12, 2026-11-26):** the loaded 10p
    `difficulty_init` grant is **3000**, not 3200 (only the 1p-4p
    `zombie_score_start_*` rows exist; 5p+ uses the 3000 fallback). The 3200 in
    this task is the **user-specified brand-new-player default** and must be
    reconciled in implementation: round-1 joiners get the captured 3000, while a
    brand-new persisted identity may use 3200; document the choice and do not
    hardcode one number.

    **Goal:** the **server** remembers each player's zombie stats by a stable
    identity (GUID) and restores them when that player rejoins. At minimum
    **points**; kills/headshots/downs too if the scoreboard fields carry correct
    values. A **brand-new player** gets the initial points (user-specified 3200;
    see the audit note above); a **returning player** gets their saved values; a **normal
    death/round respawn** keeps the current points (no reset, no refarm of the
    initial points). The feature is **cvar-controlled** and server-authoritative
    (a client must not be able to set or spoof the saved values; the restore
    happens on the server side). Server-restart persistence if it fits the
    storage design - otherwise document the exact scope (rejoin within the same
    server process only).

    **Why (evidence, live 10-player run `task8-10a`, Nacht der Untoten,
    2026-11-26, User 1 host + 9 headless):** Player 3's client helper exited
    early, the watchdog restarted it, it rejoined at 114 s and spectated round 1;
    after `start_of_round rn=2` it respawned `ss=playing`, but the Tab scoreboard
    showed **Player 3 = 0 points** while every other bot had the initial **3200**
    (User 1: 5540 points / 18 kills). The immediate late-join fix (separate
    change, 2026-11-26) can give a **first-time** late joiner the initial points,
    but it cannot remember a player who already played - exactly what the user
    asks for here. **That first-join fallback is not this feature**; Task 18
    generalises it and must keep the first-join case intact. Note: the Tab
    **headshot column shows 0 for everyone**, even User 1 with 18 kills - a
    separate finding; persist at least points, and extend to kills/headshots/
    downs only when those fields are verified correct.

    **Investigate first (unknowns - record the answers in the task entry):**
    - **Identity:** what stable identifier exists in this port - `guid` userinfo,
      `clientinfo.guid`, `client_t.guid`, `ps.guid`, Steam XUID / SteamID,
      netchan identity, the `CS_PLAYERS`/`CS_PLAYERS2` configstring? Check the
      headless clients (`+set name "Player N"` only, no Steam) and a LAN direct
      `connect`; if no client supplies a GUID, define a documented fallback
      (e.g. name + IP, or name only) and state its spoof/collision caveats. The
      user explicitly says "some kind of guid saving", so prefer a real
      GUID/XUID when present and fall back only when it is empty.
    - **Where points live and how they reach the Tab:** `player.points` /
      `ps.points` / `clientinfo` / `score_s`; the source of the initial **3200**
      (dvar / level var / GSC constant) and the kbcoop late-join/spectator
      respawn path (`mods/kbcoop/maps/kbcoop/_kbcoop.gsc`, `spawn_client` /
      `respawn_between_rounds`, plus the `mods/task8shots` additions): how to
      restore the values before/at spawn without double counting, and what the
      retail round-start code writes to the score fields.
    - **Storage:** a server-side file under `fs_homepath` (the per-run
      `build\Release` dir - **never** the game install `pluto_t5_full_game`),
      text/JSON keyed by GUID, atomic write (temp file + rename), load on server
      start, save on disconnect / round end / level shutdown / periodically;
      behaviour for a missing/corrupt file (start empty, log it, keep a `.bak`),
      duplicate GUIDs (last write wins or max merge - decide and document). Check
      whether a GSC mod can do file I/O at all in T5 (it likely cannot); if not,
      a small C++ change (e.g. `FS_ReadFile`/`FS_WriteFile` in `g_sp`/`sv` plus a
      GSC builtin or an engine command) is the expected path - document the
      exact files/functions.
    - **Cvars:** propose names (e.g. `bo1_persist_points` on/off, plus a path
      cvar such as `bo1_persist_points_file`), the default (decide with the
      user: off during development, on for the packaged build), server-only
      authority, and the behaviour when the file is missing or the cvar is off
      (exactly the current behaviour). A clear/reset command
      (`bo1_persist_clear` or equivalent) must be documented.

    **GUID / HWID identity investigation (added 2026-11-26, user instruction):**
    the user asked to investigate the GUID more deeply and supplied the Windows
    HWID techniques below. The Microsoft Learn pages were fetched on 2026-11-26;
    the semantics quoted here (RSMB provider, `RawSMBIOSData`,
    `STORAGE_DEVICE_DESCRIPTOR::SerialNumberOffset`, `szHwProfileGuid`,
    `RRF_RT_REG_SZ`, volume-serial origin, `BCryptHashData`) are confirmed there.
    This subsection answers "when the port has no usable GUID, which stable
    Windows identifier can it use, and how" - it refines, not replaces, the
    **Identity** and **Storage** bullets above.

    **Candidate Windows user-mode sources (pros/cons, elevation):**

    - **Raw SMBIOS - motherboard serial + system UUID.** Call
      `GetSystemFirmwareTable('RSMB', 0, NULL, 0)` to get the required size,
      then call it again with a buffer of that size. The buffer begins with
      `RawSMBIOSData` (`Used20CallingMethod`, `SMBIOSMajorVersion`,
      `SMBIOSMinorVersion`, `DmiRevision`, `DWORD Length`, then
      `SMBIOSTableData[]`); walk the SMBIOS structures and read Type 1 (System
      UUID) and Type 2 (Baseboard serial number). Pure user mode, **no admin**.
      Caveats: cheap boards return blank fields or the placeholders
      `To Be Filled By O.E.M.` / `Default string`; VMs and some firmware expose
      no table; the UUID may be all `00`/`FF`. Link:
      https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getsystemfirmwaretable
    - **Physical disk serial - `IOCTL_STORAGE_QUERY_PROPERTY`.** Open the disk
      with `CreateFileW(L"\\\\.\\PhysicalDrive0", 0, ...)`: `dwDesiredAccess = 0`
      (with `FILE_SHARE_READ | FILE_SHARE_WRITE`) is enough for this IOCTL and
      avoids elevation. Then call `DeviceIoControl`
      with `IOCTL_STORAGE_QUERY_PROPERTY`, a `STORAGE_PROPERTY_QUERY` of
      `PropertyId = StorageDeviceProperty`, `QueryType = PropertyStandardQuery`
      and an output buffer. The output is a `STORAGE_DEVICE_DESCRIPTOR` whose
      `Size` gives the real descriptor length and whose `SerialNumberOffset`
      points at a null-terminated ASCII serial (`0` = the device reports none).
      Caveats: USB sticks, some NVMe/RAID and virtual disks report no serial;
      `PhysicalDrive0` is not always the system disk - target the system
      volume's disk, or hash the sorted serials of the fixed disks. Links:
      https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddstor/ni-ntddstor-ioctl_storage_query_property
      https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ns-winioctl-storage_device_descriptor
    - **Hardware profile GUID - `GetCurrentHwProfileW`.** Fills
      `HW_PROFILE_INFOW.szHwProfileGuid`, a GUID string the system generates per
      hardware profile and stores in the registry. Stable across reboots but it
      identifies the profile, not the hardware, and is shared by every user on
      the machine. **Fallback only.** Link:
      https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getcurrenthwprofilew
    - **Volume serial - `GetVolumeInformationW`.** Pass a root path such as
      `L"C:\\"` and read `lpVolumeSerialNumber`. The serial is assigned by the
      OS **when the volume is formatted**, so it survives reboots but changes on
      reformat/reinstall and can be changed with tools. **Fallback only.** Link:
      https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getvolumeinformationw
    - **Windows installation GUID - `MachineGuid`.** `RegGetValueW` on
      `HKEY_LOCAL_MACHINE`, `L"SOFTWARE\\Microsoft\\Cryptography"`,
      `L"MachineGuid"` with `RRF_RT_REG_SZ` returns a `REG_SZ` GUID created at
      Windows setup; it changes on reinstall and can be copied between machines.
      **Fallback only.** Link:
      https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-reggetvaluew
    - **Hashing - `BCryptHashData`.** Open SHA-256 with
      `BCryptOpenAlgorithmProvider(BCRYPT_SHA256_ALGORITHM)` and
      `BCryptCreateHash`, feed the normalized concatenation with
      `BCryptHashData` (it may be called repeatedly instead of concatenating),
      then finish with `BCryptFinishHash`. Store/log only the digest, never the
      raw serials. The docs note the handle cannot be reused after
      `BCryptFinishHash` unless it was created with
      `BCRYPT_HASH_REUSABLE_FLAG` - that flag is fine on Win10/11 but **not
      supported on Win7** (see the Win7 future-portability note), so a fresh
      handle per hash is the portable choice. Link:
      https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcrypthashdata

    **Recommended combination:** all sources below are available on Windows
    10/11 (see **Portability**; Win7 is future research only). Concatenate and
    SHA-256 the **SMBIOS Type 2 baseboard serial + SMBIOS Type 1 system UUID +
    the system fixed disk's serial**, in a fixed order and with a
    version/domain tag such as
    `bo1hwid:v1:` in front so that a later change of inputs cannot silently
    collide with old records. Normalize each component first: trim, uppercase,
    collapse inner whitespace, and treat as absent: empty, all spaces,
    `To Be Filled By O.E.M.`, `Default string`, `None`, `N/A`, an all-zero or
    all-FF UUID, and `SerialNumberOffset == 0`. If no strong component remains,
    use the fallback chain `szHwProfileGuid` -> `MachineGuid` -> volume serial
    and record which source was used. Every fallback changes on
    reinstall/reformat, so they are last resort and must be logged as such. Log
    only a short hash prefix (e.g. the first 8 hex chars) plus the source name,
    never the raw values.

    **Port integration investigation:** compute the HWID **client-side at
    startup** (in the Windows port next to the existing identity/Steam init, or
    in the launcher that injects it with `+set`) and send it to the server as a
    userinfo/dvar (`hwid` / `bo1_hwid`). Prefer an existing `guid`/Steam/XUID
    whenever the port fills one; HWID is the fallback for **direct-connect LAN
    with no Steam**, which is exactly the headless test setup. The server must
    validate length and charset before using the value as a store key. To
    determine in code: where the port already computes a per-client identity,
    whether userinfo survives `connect`, and where the server can read the value
    before the first spawn (so the restore happens at/before spawn, not after
    the first frame). **Test override (required):** all 9 headless clients on
    one PC share the same HWID, so add `bo1_hwid_override` (or
    `+set hwid test-player-N` in the test launcher) and log
    `hwid source=computed|override name=... hash8=...`; without it the 6/8/10
    local tests would all hit one shared record.

    **Security/privacy limits:** a client-supplied HWID is **spoofable** and is
    a persistence convenience, not anti-cheat; do not present it as identity
    proof. Do not store or log raw serials (they are identifiable hardware
    data); optionally salt the hash server-side and keep the salt out of logs.
    `bo1_persist_points 0` must fully disable collection and storage. If the
    port turns out to expose no stable identifier at all, document that the
    feature keys on the override/name fallback for LAN.

    **Acceptance additions (HWID):**
    - HWID is computed on this machine with **no admin prompt** and yields the
      same value across two process starts (see **Portability** for the
      Win10/11 target and the Win7 future-portability note).
    - Same machine, disconnect + rejoin -> points restored (the main Task 18
      acceptance, now against the HWID key).
    - A new machine (or a different `bo1_hwid_override`) starts at the
      brand-new initial (3200 user default / 3000 captured; see the audit note),
      with no cross-contamination of the first machine's record.
    - 6/8/10 local headless clients get **distinct** identities via the
      override, and each keeps its own points across a rejoin.
    - Logs show `source`, `name` and `hash8` only - no raw serials and no full
      hash when the prefix suffices.
    - The fallback path (no SMBIOS/disk serial) still produces a stable key and
      logs which fallback was used.

    **References (fetched 2026-11-26; used for the current Win10/11 API set
    and the Win7 future-portability research):**
    - `GetSystemFirmwareTable` - RSMB provider, `RawSMBIOSData`:
      https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getsystemfirmwaretable
    - `IOCTL_STORAGE_QUERY_PROPERTY`:
      https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddstor/ni-ntddstor-ioctl_storage_query_property
    - `STORAGE_DEVICE_DESCRIPTOR` - `SerialNumberOffset`, `Size`:
      https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ns-winioctl-storage_device_descriptor
    - `GetCurrentHwProfileW` - `szHwProfileGuid`:
      https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getcurrenthwprofilew
    - `GetVolumeInformationW` - volume serial is assigned at format:
      https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getvolumeinformationw
    - `RegGetValueW` - `RRF_RT_REG_SZ`:
      https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-reggetvaluew
    - `BCryptHashData` - append-to-hash semantics:
      https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcrypthashdata
    - `IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS` - XP; system-disk resolution:
      https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ni-winioctl-ioctl_volume_get_volume_disk_extents
    - `BCryptOpenAlgorithmProvider` - Vista; notes
      `BCRYPT_HASH_REUSABLE_FLAG` is not supported on Windows 7/Server 2008 R2:
      https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptopenalgorithmprovider
    - `BCryptCreateHash` / `BCryptFinishHash` - Vista:
      https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptcreatehash
      https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptfinishhash
    - `CreateFileW` - `dwDesiredAccess = 0` queries metadata without read
      access:
      https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew
    - Win7 SP1 NVMe hotfix (KB2990941 + KB3087873) - no inbox NVMe driver:
      https://support.microsoft.com/help/2990941
    - WMI `Win32_BaseBoard` / `Win32_ComputerSystemProduct` - Win7 fallback for
      baseboard serial / system UUID (Vista+):
      https://learn.microsoft.com/en-us/windows/win32/cimwin32prov/win32-baseboard
      https://learn.microsoft.com/en-us/windows/win32/cimwin32prov/win32-computersystemproduct

    **Portability: Windows 10/11 target (user correction 2026-11-26; Win7
    research kept for a future port):**
    the current target is **Windows 10 and Windows 11**, and the HWID/GUID code
    is implemented and accepted there. **Windows 7 is not a hard requirement
    and must not be the acceptance bar.** The game is a 32-bit Win32 .exe, so
    it runs as x86 on Win10 x86 and under WoW64 on Win10/11 x64; the HWID unit
    must not require admin and must not assume a 64-bit process. Win10/11 APIs
    are allowed - do not ban them and do **not** require
    `_WIN32_WINNT=0x0601` as the build bar. If a Win10/11-only API is added
    beyond the list below, name it explicitly here with its purpose. Win11
    ARM64 is out of scope. The Win7 material is retained at the end as
    **research only, not current acceptance**.

    **Target matrix (current):**
    - **Win10 x86** (native) and **Win10 x64** (WoW64 for the 32-bit exe).
    - **Win11 x64** (WoW64). Win11 ARM64 out of scope.
    - **Win7/8/8.1**: not supported now; see the future-portability note.

    **Win10/11 API set (the implementation uses only these):**

    | API | Header / lib | Win10/11 | Role / caveat |
    |---|---|---|---|
    | `GetSystemFirmwareTable('RSMB', 0, ...)` | `sysinfoapi.h`, kernel32 | Available | SMBIOS Type 1 UUID + Type 2 baseboard serial. Parse 2.0+ generically (next paragraph); Win10/11 often expose 3.x - no fixed offsets. User mode, no admin. |
    | `CreateFileW` + `DeviceIoControl(IOCTL_STORAGE_QUERY_PROPERTY)` + `StorageDeviceProperty` / `STORAGE_DEVICE_DESCRIPTOR` | `fileapi.h`, `winioctl.h`, `ntddstor.h`; kernel32 | Available | System/physical disk serial. Open `\\.\PhysicalDriveN` with `dwDesiredAccess = 0`, `FILE_SHARE_READ + FILE_SHARE_WRITE`, `OPEN_EXISTING`; no elevation. If denied, skip the disk source - do not elevate. Check `Size`, `SerialNumberOffset` (0 = none, must be < `Size`, string NUL inside `Size`). `PhysicalDrive0` is not always the system disk - resolve it (next row) or hash sorted fixed-disk serials. |
    | `IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS` | `winioctl.h`, kernel32 | Available | Resolve `\\.\C:` to its disk number; open with 0 access. If denied, do not elevate - hash the sorted serials of fixed, non-removable disks instead (skip `RemovableMedia`). |
    | `GetCurrentHwProfileW` | `winbase.h` via Windows.h, **Advapi32.lib** | Available | Fallback only. Hardware-profile GUID; per profile, shared by all users, not unique hardware. **Correction:** current Learn and the local SDK list `winbase.h`/`Advapi32.lib`; the earlier `userenv.h`/`Userenv.lib` note was wrong. |
    | `GetVolumeInformationW` | `fileapi.h`, kernel32 | Available | Fallback only. Volume serial is assigned at format; changes on reformat/reinstall. |
    | `RegGetValueW` + `RRF_RT_REG_SZ` | `winreg.h`, advapi32 | Available | Fallback only. `HKLM\SOFTWARE\Microsoft\Cryptography\MachineGuid`; changes on OS reinstall. |
    | `BCryptOpenAlgorithmProvider` / `BCryptCreateHash` / `BCryptHashData` / `BCryptFinishHash` | `bcrypt.h`, bcrypt.lib | Available | SHA-256 of the normalized components; store/log only the digest. A fresh hash handle per computation is the portable choice (see the Win7 note for the reusable-flag caveat). |

    No other Win10/11-only API is required for the HWID path. If one is added
    later (e.g. a WinRT helper or a Win10-only storage API), add it to this
    table and say why; do not silently depend on it.

    Build as **x86/Win32**; include `<windows.h>`, `<sysinfoapi.h>`,
    `<winioctl.h>`, `<ntddstor.h>`, `<winreg.h>`, `<bcrypt.h>`; link
    `bcrypt.lib` and `advapi32.lib` (kernel32 is default). No specific
    `_WIN32_WINNT` value is required for the Win10/11 target.

    **SMBIOS 2.x/3.x parsing rules (Win10/11):** the RSMB buffer starts with
    `RawSMBIOSData` (`BYTE Used20CallingMethod`, `BYTE SMBIOSMajorVersion`,
    `BYTE SMBIOSMinorVersion`, `BYTE DmiRevision`, `DWORD Length`, then
    `SMBIOSTableData[]`). The function's return value is the total buffer
    (header + table); reject the table if `8 + Length` exceeds that value, and
    use `Length` to bound the table part. Walk structures by their
    `type/length/handle` header; stop at type `0x7F`; bound every structure,
    string and jump by `Length`, and treat a bad length/offset as "skip this
    source", not a crash. Read the Type 1 UUID at `+0x08` only when the Type 1
    structure length is at least `0x19`; read the Type 2 serial-number string
    index at `+0x07` only when the length is at least `0x08`. String index 0
    means absent; strings are null-terminated and the set ends with a double
    NUL. Do not assume SMBIOS 3.0, a fixed table offset, a fixed string count,
    or that Type 1/2 exist at all. The same walker handles 2.x and 3.x tables
    (SMBIOS 2.0+ structure format, DMTF:
    https://www.dmtf.org/standards/smbios).

    **Win7 future portability: research only, not in the current acceptance.**
    This section is kept so a later Win7 port has a starting point; it does not
    constrain the Win10/11 implementation and no Win7 run/build is required
    now. The 2026-11-26 findings:

    | API / area | Win7 status | Win7-supported alternative or fallback (future) |
    |---|---|---|
    | `GetSystemFirmwareTable('RSMB')` | Vista+/Win7-compatible (no replacement needed) | If the firmware table is missing or blank on a particular Win7 box, WMI `Win32_BaseBoard` (serial) and `Win32_ComputerSystemProduct` (UUID) are the fallback. WMI is slower and depends on the WMI service; prefer raw SMBIOS when it works. |
    | `IOCTL_STORAGE_QUERY_PROPERTY` + `STORAGE_DEVICE_DESCRIPTOR` | XP+/Win7-compatible (no replacement needed) | If a Win7 driver blocks the IOCTL or returns no serial, use `GetVolumeInformationW` volume serial or `GetCurrentHwProfileW`; no newer disk/storage API is required. Win7 SP1 has no inbox NVMe driver (KB2990941 + KB3087873); SATA/ATA disks normally report serials. |
    | `IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS` | XP+/Win7-compatible | If the volume handle is denied, hash the sorted serials of fixed, non-removable disks, or use the volume serial fallback. Do not elevate. |
    | `GetCurrentHwProfileW` | Windows 2000+ | Fallback only; per-profile GUID, shared by all users, not unique hardware. |
    | `GetVolumeInformationW` | XP+ | Fallback only; volume serial changes on format/reinstall. |
    | `RegGetValueW` + `RRF_RT_REG_SZ` (MachineGuid) | Vista+ (needs `_WIN32_WINNT >= 0x0600`) | Last resort; changes on reinstall and can be copied between machines. |
    | BCrypt SHA-256 | Vista+ (no replacement needed) | On Win7, **`BCRYPT_HASH_REUSABLE_FLAG` is not supported** - create, finish and destroy a fresh hash handle per computation. `BCryptCreateHash(NULL, 0)` is documented as available beginning with Win7. |
    | Win8+/Win10+-only helpers | Not available on Win7 | The current HWID path does not need them. For a future Win7 port, avoid `GetSystemTimePreciseAsFileTime` (Win8), `CreateFile2` (Win8), `PathCch*` (Win8), `RoOriginateError` (Win8), `SetThreadDescription` (Win10 1607), `GetDpiForWindow` (Win10 1607), `GetSystemCpuSetInformation` (Win10), and `wil` helpers that pull them in; use the Win7-era Win32 form. These are allowed on Win10/11 and are not banned now. |

    If a Win7 port is ever funded, its acceptance would be: build with
    `_WIN32_WINNT=0x0601` / `WINVER=0x0601`, `dumpbin /imports` clean of
    Win8+/Win10+ imports, and a Win7 SP1 x86/x64 run. That is **future work**,
    not part of the current Task 18 acceptance.

    **Graceful degradation (required on Win10/11):** even on Win10/11, the
    SMBIOS Type 1 UUID can be absent, the baseboard serial can be a placeholder
    (`To Be Filled By O.E.M.`, `Default string`, `None`, `N/A`, blank), an
    NVMe/RAID/virtual disk can report no serial, or policy can block the raw
    disk IOCTL. Feature-test each source with `GetLastError`; treat
    `ERROR_ACCESS_DENIED`, `ERROR_NOT_SUPPORTED`, `ERROR_INVALID_FUNCTION`,
    `ERROR_FILE_NOT_FOUND`, `ERROR_INVALID_DATA`, `ERROR_NOT_ENOUGH_MEMORY` and
    `ERROR_OUTOFMEMORY` as "source unavailable". Every source is optional: on
    failure, blank or placeholder, log the skipped source name, continue down
    the chain **SMBIOS serial + UUID + system-disk serial -> HW profile GUID ->
    MachineGuid -> volume serial -> per-install local ID**, and never fail
    startup, never show a UAC prompt, never block the game. For tests,
    `bo1_hwid_override` takes precedence. In normal use, if every Windows
    source fails, generate a random per-install ID once and persist it under
    `fs_homepath` (document: survives restarts, not reinstall; all 10 local
    clients on one install share it unless the override is set), or fall back
    to the documented name key. Log only `source=` and `hash8=` - no raw
    serial, UUID, `MachineGuid`, volume serial or full hash. The feature must
    start and key on the fallback, not crash, when every source is missing.

    **Acceptance additions (portability, current Win10/11 target):**
    - Builds and runs on **Win10 x64 and Win11 x64** (and Win10 x86 if that
      build exists), with **no admin prompt** for HWID.
    - Same machine, two process starts -> the same `hash8`; the hash is
      non-empty.
    - Forced-failure tests for each source (`bo1_hwid_disable_smbios`,
      `bo1_hwid_disable_disk`, `bo1_hwid_disable_hwprofile`,
      `bo1_hwid_disable_machineguid`, `bo1_hwid_disable_volume`) fall through
      to the next source and log it; with all disabled, the per-install
      fallback/override still starts the game.
    - `bo1_hwid_override` gives the 10 local headless test clients **distinct**
      identities (`+set hwid test-player-N`), and each keeps its own points
      across a rejoin.
    - Logs show only `source=` and `hash8=` - no raw serials, UUID,
      `MachineGuid`, volume serial or full hash.
    - SMBIOS parser test with captured 2.x and 3.x buffers plus a
      truncated/placeholder table; it skips bad data without crashing.
    - The Win7 alternatives above are documented in code comments/PLAN as
      future work; **no Win7 run is required for this task**.

    **Behaviour / acceptance:**
    - Disconnect a player with **N** points, reconnect -> the **same N** points
      (points earned after the restore are saved again on the next save); **not
      0** and not a fresh initial grant (3200 user default / 3000 captured - see
      the Task 12 audit note).
    - A **brand-new** player (no saved record) -> the initial points (3200
      user-specified default / 3000 captured retail; see the audit note),
      exactly once.
    - A normal **death / round respawn** keeps the current points - no reset and
      no refarm of the initial points.
    - **Server restart** restores the saved values when persistence is on (or
      the task entry states the documented narrower scope); map change /
      `devmap` reload handled without losing or duplicating records.
    - Works at **6, 8 and 10 players**, no crash/desync, no new timeout lines;
      the server log shows a **GUID -> saved points -> restored points** line
      for each leave/join pair.
    - **JPG evidence (global rule: every task from 5 on commits at least one
      JPG):** at least one committed 800x600 JPG
      `docs/shots/task18-points-rejoin.jpg` showing the rejoined player's Tab
      row with the restored points (ideally the same player before the
      disconnect and after the rejoin, or two crops in one image), plus the log
      lines; linked from `handoff.md` / `PROGRESS.md`.

    **Order/process:** **STOPPED / parked (2026-11-26) after Task 17; do not
    start it without an explicit user request.** With Task 18 stopped, **Task
    20 (full build verification) and Task 21 (packaging, LAST) are DONE
    (2026-11-26)**; neither includes any Task 18 code. Task 16 is **DONE
    (2026-11-26)**; there is no open Windows item left on this chain.
    If the user ever restarts Task 18, it runs in its own fresh subagent,
    strictly sequential - **no parallel game runs**; all edits/commits in
    `bo1zm10`; never edit `bo1z-mp`, `bo1-zombies-decompiled`, `KisakBlack`, the
    PDB folder or `pluto_t5_full_game`; no deletion outside `%TEMP%\opencode`
    without explicit user confirmation.

    **Cross-references:** Task 11 (late join - a returning late joiner must get
    their saved points, not a fresh initial grant), Task 16 (watchdog/client-load
    crash - a client restarted by the launcher after a crash is a reconnect and
    must get its points back), Task 17 (the Tab row colours must still identify
    the same player after the rejoin), Task 13 (scoreboard fields/columns). The
    current late-join fix only covers the first-join fallback; this task owns the
    persistence.
22. **Task 20 - full "build everything" verification -> `bo1zmax_full_game`**
    (**DONE (2026-11-26)**; build id `2026-11-26-16-43-48-0b329ed`; Task 21
    shipped that exact id and is also **DONE**; does **not** include the parked
    Task 18 WIP).

    **Status: DONE (2026-11-26).** Build id **`2026-11-26-16-43-48-0b329ed`**
    (source `main` @ **`0b329ed`**, clean, step-0 loose-file fallback
    `0b329ed`; evidence commit is this Task 20 doc/JPG/PLAN change). Output:
    `C:\dev\projects\github\bo1zmax_full_game\build_verification\2026-11-26-16-43-48-0b329ed\`.
    Fresh out-of-tree configure and build both **exit 0** (MSVC 19.44.35230.0,
    CMake 4.5.1, DirectX SDK June 2010, Win32); `BO1Zombies.exe` **11,317,760 B**
    SHA-256 `e2f1d854...d56e7`, `BO1Zombies.pdb` **13,725,696 B**. `runtime\`
    (80 files, 36,697,976 B) has the exe/PDB, runtime DLLs only, the 12 shipped
    mods + `mods\README.md`, and `main\playlists_sp.info`, with **no game data**
    (no `localization.txt`/`codlogo.bmp`/`cod.bmp`/`main\*.iwd`/`zone\*.ff`).
    All **11/11 zones boot PASS** from `pluto_t5_full_game` through `fs_cdpath`,
    each log has `Server: <zone>`, the
    `bo1_loosefile: 'localization.txt' ... using the game install copy` line and
    no `Com_ERROR:`/`BO1_HEADLESS ASSERT`; 10 zones print both
    `fs_mods: hooks` lines, `zombietron` (Dead Ops) does not run the zombie
    hook chain (Task 9 behaviour). `pluto_t5_full_game` before/after: 427 files,
    12,138,748,288 B, listing SHA-256 identical, 0 diffs - never copied or
    modified. JPG **`docs/shots/task20-build-smoke.jpg`** (800x600, 97,369 B,
    SHA-256 `c0668c4f...c58c`, real headed runtime frame) + copy
    `smoke\task20-build-smoke.jpg`. `manifest.md`/`build-info.txt` complete with
    every runtime file hash. Full write-up `docs/task20-build-verification.md`.
    **Task 21 (packaging) shipped this exact `<id>` and is DONE
    (2026-11-26); see the Task 21 status below.**

    Original layout (kept for Task 21): the old "ON HOLD" marker is lifted.
    **Task 18 is STOPPED / parked as a future feature (2026-11-26)** and is not
    part of this build. User instructions that fixed the layout:

    > "task 20 output - final goes to bo1zmax - build_verification/timestamp/..."
    > "the folder name should have short git hash and time stamp date yyyy-mm-dd,
    > and time hh-mm-ss - of build"
    > "just files, no git repo, this to be distributed to gamers"

    **Output root:** `C:\dev\projects\github\bo1zmax_full_game\build_verification\<id>\`
    where `<id> = YYYY-MM-DD-HH-MM-SS-<shortsha>` of the **build** (local date
    and time the configure starts, short git hash of the `bo1zm10` source
    commit), e.g. `2026-11-26-14-30-05-ebb5cc0`; append `-dirty` when the tree
    has uncommitted changes. Task 21 reuses this exact `<id>` for the package it
    ships. `bo1zmax_full_game` is a **plain file tree, not a git repo**: write
    files only, never `git init`/`add`/`commit` there. All source edits and
    commits stay in `bo1zm10`.

    **Tree:**
    ```
    build_verification\<id>\
      logs\configure.log, logs\build.log
      build\                      (fresh out-of-tree MSVC build; never bo1zm10\build)
      runtime\                    (exe + DLLs + our mods + main\playlists_sp.info)
      smoke\<zone>.log, smoke\<zone>.jpg
      manifest.md
      build-info.txt
    ```

    **Prerequisite (step 0, before the build): the loose-file fallback + the
    mods doc.** (a) `localization.txt` is opened with a plain `fopen` in the
    working directory (`src/win32/win_localize.cpp:27`) and the game asserts
    without it; `codlogo.bmp` is only the syscon icon
    (`src/win32/win_syscon.cpp:104`, optional); `cod.bmp` is not read by this
    codebase at all (0 references). Add a fallback so none of them has to be
    copied into our folder: working directory first, then `<install>\<file>`,
    with `<install>` taken from `fs_cdpath` when the dvar is registered, else
    parsed from the command line exactly like `DB_CmdlineInstallDir`
    (`src/database/db_registry.cpp:3127`); best effort and silent for the
    optional files, never an assert. This keeps `pluto_t5_full_game` read in
    place and also covers a future Steam install. (b) `mods/README.md` exists
    with the per-mod detail (the user asked for it: "detailed describe the mods
    ... in bo1zm10 development directory"). Commit both in `bo1zm10` before
    configuring.

    **Steps:**
    1. **Fresh build dir** `<root>\build\`:
       `cmake -S C:\dev\projects\github\bo1zm10 -B <root>\build -G "Visual Studio 17 2022"`
       (CMakeLists forces the Win32/x86 platform; DirectX SDK June 2010 as in
       `COMPILING.md`), log to `logs\configure.log`. Do **NOT** delete, clean,
       reuse or `--clean-first` the existing `bo1zm10\build` (it holds user
       files and `setup.ps1` output).
    2. **Build** `cmake --build <root>\build --config Release` into
       `logs\build.log`; no compiler/linker errors; verify
       `<root>\build\Release\BO1Zombies.exe` and the `.pdb`.
    3. **Assemble `<root>\runtime\`** (what Task 21 ships, and what runs first):
       - `BO1Zombies.exe` + `BO1Zombies.pdb`;
       - runtime DLLs (never game data): `binkw32.dll` (`src\binklib`), the
         Steam set (`src\steam\redistributable_bin`: `steam_api.dll`,
         `Steam.dll`, `steamclient.dll`, `tier0_s.dll`, `vstdlib_s.dll`),
         `d3dx9_43.dll` + `xinput1_3.dll` (DirectX June 2010 SDK or the
         install's `redist\DirectX` cabs), `msvcp140.dll` + `vcruntime140.dll`
         (VS 2022 x86 redist);
       - `main\playlists_sp.info` (from `data\main`);
       - `mods\` copied **from the repo** `mods\` tree: default `kbcoop`,
         `task8shots`, `task10lobby`, `_stack`; optional `hitmarker`, `zinfo`,
         `horde`, `spawnrate`, `unlimitedpap`, `noperks`, `nightmare`,
         `sandbox`. **Excluded:** `mapkit` (map-authoring tool, user: "mapkit
         out") and every test mod (`task4shots`..`task7shots`, `task11ded`,
         `task12audit`, `task13scale`). Never copy `bo1zm10\build\Release\mods`
         (stale test folders `t10iwdtest`/`t10probe` live there);
       - **no** `localization.txt`/`codlogo.bmp`/`cod.bmp` and no game assets:
         those are read from `<fs_cdpath>` (step 0 proves it).

       Record the exact file list + sizes + SHA-256 in `manifest.md`.
    4. **Smoke-boot every zombie zone** one at a time with the fresh exe, from
       `<root>\runtime`, `fs_basepath`/`fs_homepath` = the runtime (or a per-run
       slot dir), `fs_cdpath` = `C:\dev\projects\github\pluto_t5_full_game`, the
       default `fs_mods`, `bo1_zombies 1`, headless/dedicated:
       `zombie_cod5_prototype`, `zombie_cod5_asylum`, `zombie_cod5_factory`,
       `zombie_cod5_sumpf`, `zombie_theater`, `zombie_pentagon`,
       `zombie_cosmodrome`, `zombie_coast`, `zombie_temple`, `zombie_moon`,
       `zombietron` (the Task 9 zone list). Boot / return-to-menu check only, not
       the 10-player soak (Task 9). Per zone: `smoke\<zone>.log` (must contain
       `Server: <zone>`, the `fs_mods: hooks of mods/...` lines, no
       `Com_ERROR`/`BO1_HEADLESS ASSERT`) and one 800x600 JPG where a window is
       used; record pass/fail.
    5. **Manifest + build info:**
       - `manifest.md`: build id, source SHA (full/short/branch/dirty), configure
         + build commands and exit codes, toolchain versions (MSVC, CMake,
         DirectX SDK), exe path/size/SHA-256, PDB, runtime tree with hashes, mod
         list, per-zone table with log paths, `git status` note, and the
         statement that no `pluto_t5_full_game` file was copied or modified.
       - `build-info.txt`: the same facts as `key=value` lines for scripts
         (`build_id`, `date`, `sha`, `short_sha`, `dirty`, `exe_sha256`,
         `toolchain`), quoting Task 16c's generated build info.
       - One 800x600 JPG **committed in `bo1zm10`** as
         `docs/shots/task20-build-smoke.jpg` (global JPG rule) plus its copy
         under `smoke\`.
    6. **Check:** `git status` in `bo1zm10` shows only the step-0 source/doc
       change (plus the JPG/doc), no build output; the `build_verification`
       tree contains no game assets.

    **Acceptance:** configure and build exit 0 with no compiler/linker errors;
    the runtime tree is complete and boots all eleven zones from the assets
    folder with **no game data inside it** and with no `localization.txt` (the
    step-0 fallback must be visible in the log); every zone prints
    `Server: <zone>` and exits/returns cleanly with no `Com_ERROR`/assert;
    `manifest.md` + `build-info.txt` complete with correct hashes;
    `pluto_t5_full_game` unchanged (timestamp/metadata snapshot before/after);
    the JPG is committed.

    **Out of scope:** packaging/README (Task 21), the 10-player map soak and
    per-map JPG sets (Task 9), clearing the existing `build/`, and any change to
    `mapkit` or the test mods.

    **Order/process:** own fresh subagent **next, after Task 17/the stopped
    Task 18 (points persistence is parked and not part of this build)**, and
    **before Task 21**, strictly sequential - **no parallel game runs**; all
    source edits/commits in `bo1zm10`, release files only in
    `bo1zmax_full_game`; never edit `bo1z-mp`, `bo1-zombies-decompiled`,
    `KisakBlack`, the PDB folder or `pluto_t5_full_game`; no deletion outside
    `%TEMP%\opencode` without explicit user confirmation.

    **Cross-references:** Task 9 (the zone list), Task 10 (the mod/iwd
    distribution approach), Task 16c (build info), Task 11 (dedicated run
    flags), Task 21 (ships `<root>\runtime` under the same `<id>`), Task 8
    (finalization and current build first), `mods/README.md` (the mod table and
    per-mod detail this release uses).
23. **Task 21 - final packaging + README -> `bo1zmax_full_game\distribution`**
    (**DONE (2026-11-26)**; LAST task, after Task 20; build id
    `2026-11-26-16-43-48-0b329ed`).

    **Status: DONE (2026-11-26).** Output
    `C:\dev\projects\github\bo1zmax_full_game\distribution\2026-11-26-16-43-48-0b329ed\`:
    **91 files / 37,149,507 B**, payload (90 files) SHA-256
    `3c31ea70...ac5b5`. 80/80 Task 20 runtime files are byte-identical, no game
    data and no absolute paths. Launcher modes Host/Join/Dedicated were tested
    from an `X:` subst copy with a junction to the real assets; the clean
    10-player run (`t21-10p-e`) was **10/10** (dedicated host + 10 headless pure
    clients, all Tab rows, all 11 logs with no `Com_ERROR:`/assert/`Timing out
    client`/`Exceeded limit`/`0xC0000005`, all exit 0). Retries, all recorded:
    9/10 shared-local-port (`-LocalPort`), 10/10 but inactivity kicks
    (`-NoInactivity`), and one known Task 16 asset-wait flake. `pluto_t5_full_game`
    unchanged (427 files, 12,138,748,288 B, listing hash identical, 0 diffs).
    JPGs `docs/shots/task21-package.jpg` (800x600, 135,104 B) and
    `task21-package-layout.jpg`; full write-up `docs/task21-package.md`.
    The layout below was refined with the user on 2026-11-26 and approved.
    User instructions:

    > "task 21 output goes to distribution/timestamp, github hash/.... - and
    > the file structure is ready, but without copying the files from
    > C:\dev\projects\github\pluto_t5_full_game"
    > "players download pluto_t5_full_game, then they download our distribution
    > files, and place them near 'pluto t5 full game' ... pluto t5 fullgame
    > should stay intact, this is to be loaded. our files are near the exe and
    > we can just paste updated files, pluto t5 files are not changed, our files
    > changed, and updated."
    > "mapkit out."

    **Output:** `C:\dev\projects\github\bo1zmax_full_game\distribution\<id>\`,
    **the same `<id>` as the Task 20 build it ships**
    (`YYYY-MM-DD-HH-MM-SS-<shortsha>[-dirty]` of that build). Plain files, no
    git repo. Contents = Task 20's `runtime\` plus the launcher layer:

    ```
    <id>\
      README.md                  (the gamer instructions)
      build-info.txt             (copied from Task 20 + packaging timestamp)
      bo1zmax.cfg                (default asset path, relative)
      Play.bat  Host 10 Players.bat  Join Game.bat  Dedicated Server.bat
      tools\launch.ps1           (resolves package + assets, builds the +set line)
      BO1Zombies.exe  BO1Zombies.pdb
      binkw32.dll  steam_api.dll  Steam.dll  steamclient.dll  tier0_s.dll
      vstdlib_s.dll  d3dx9_43.dll  xinput1_3.dll  msvcp140.dll  vcruntime140.dll
      main\playlists_sp.info
      mods\kbcoop  task8shots  task10lobby  _stack
      mods\hitmarker  zinfo  horde  spawnrate  unlimitedpap  noperks  nightmare  sandbox
    ```

    **Hard rule - our files only:** the package contains **no file from
    `pluto_t5_full_game`** (no `main\*.iwd`, no `zone\*.ff`, no `main\video`, no
    `localization.txt`, no `codlogo.bmp`/`cod.bmp`) and no MapKit/test mods. The
    game reads the assets **in place** through `fs_cdpath`
    (`db_registry.cpp:3154-3173` for `zone\`, `com_files.cpp:2482-2483` for
    `main\*.iwd`); our exe folder is `fs_basepath`/`fs_homepath`, so `mods\`,
    config, logs and screenshots stay in our folder and pluto stays untouched
    (`mods\` is only read from `fs_basepath`, `com_files.cpp:2527-2535`).

    **Player layout (documented default):**
    ```
    <wherever the gamer likes>\
      pluto_t5_full_game\   <- downloaded separately, never modified
      bo1zmax\              <- this package, any folder name, next to the assets
    ```
    Also supported: the package extracted **inside** the assets folder (assets
    next to the exe); the launcher validates both.

    **`bo1zmax.cfg` (the "default config" the user asked for):** a launcher
    config, not an engine cfg - `fs_*` must be on the process command line
    because `FS_Startup` runs before the game config is read.
    ```
    # relative to this package folder
    GameDir=..\pluto_t5_full_game
    FsMods=kbcoop task8shots task10lobby
    ```
    No absolute paths anywhere.

    **`tools\launch.ps1`:** derives its own folder (`$PSScriptRoot`) and resolves
    the assets in this order: `-GameDir` parameter -> `bo1zmax.cfg` `GameDir=` ->
    `gamedir.txt` (one line, `setup.ps1` compatibility) ->
    `<package>\..\pluto_t5_full_game` (documented default) ->
    `<package>\pluto_t5_full_game`; a future Steam install
    (registry/`libraryfolders.vdf`, as `setup.ps1:23-40`) is documented as the
    next candidate, not implemented. Validate each candidate with `zone\Common` +
    `main\iw_00.iwd`; otherwise stop with a plain message naming
    `pluto_t5_full_game`. Then `cd` to the package and start:
    `fs_basepath`/`fs_homepath` = package, `fs_cdpath` = assets, `fs_mods` from
    the cfg, `bo1_zombies 1`, host:
    `sv_maxclients 10 com_maxclients 10 bo1_expectedplayers 10 net_port 3074`,
    `+devmap zombie_cod5_prototype`; join: `+connect <host>[:3074]`;
    `r_fullscreen 0`, 800x600 windowed default. Nothing is copied: no first-run
    extraction or game-file write.

    **Update / uninstall:** an update is pasting the new exe/DLL/mod files over
    the package (gamers keep `players\`, config, screenshots); the assets folder
    is never touched. Uninstall = delete our folder.

    **README.md must cover:** what to download (pluto_t5_full_game + this
    package), the sibling layout and the folder-name rules, first launch,
    host/join (LAN/IP, UDP 3074, firewall), 10 players, `name` dvars, the mods
    (defaults + optional, pointing at `mods/README.md`), controls, sound device
    (Task 15 is fixed; document the menu path), troubleshooting (black/loading
    screen Task 14b, client-load crash Task 16, missing assets, wrong working
    directory, 800x600), what not to edit, uninstall, and the licensing note
    (game data stays Activision's; none is shipped).

    **Testing (acceptance):**
    - from a **different absolute path and drive letter**, with a directory
      junction/symlink named `pluto_t5_full_game` to the real assets (a link,
      never a 20 GB copy; links under `%TEMP%` are exempt from the deletion
      rule);
    - a **10-player game started from the package** (host + 9 clients, or the
      headless harness with per-slot `fs_homepath` so configs/logs do not
      collide), 10 rows on Tab, no `Com_ERROR`/assert/timeout, all exit 0;
    - the game runs with **no `localization.txt` in the package** (the step-0
      fallback must show in the log);
    - no absolute paths: grep every script/README for drive letters; only
      relative paths;
    - `pluto_t5_full_game` unchanged: metadata snapshot before/after, and the
      engine log shows reads from `fs_cdpath` and writes only under the package;
    - `git status` in `bo1zm10` shows only docs/JPG; `bo1zmax_full_game` stays
      plain files.
    - **JPG evidence:** committed 800x600 `docs/shots/task21-package.jpg`
      (package folder layout + the game running from the package with 10 rows),
      copies under the distribution folder; referenced from
      `handoff.md`/`PROGRESS.md`.

    **Out of scope:** any game asset in the package, MapKit, test mods, an
    installer/updater, Steam distribution, and code changes (Task 20's step 0
    owns the only one).

    **Order/process:** **LAST task, after Task 20**, own fresh subagent,
    strictly sequential - **no parallel game runs**; source edits/commits in
    `bo1zm10`, package files only in `bo1zmax_full_game`; no deletion outside
    `%TEMP%\opencode` without confirmation; never edit `bo1z-mp`,
    `bo1-zombies-decompiled`, `KisakBlack`, the PDB folder or
    `pluto_t5_full_game`.

    **Cross-references:** Task 20 (build, runtime tree and `<id>`), Task 10
    (lobby `.iwd` + relative-path rules), Task 18 (points persistence is
    STOPPED/parked; no Task 18 code is in this package), Task 16c (build info
    quoted in `build-info.txt`), Task 15 (sound),
    Task 14b/16 (troubleshooting), Task 9 (map coverage), `mods/README.md` (the
    mod table the package README links).
24. **Task 23 - the 36 host-only zombie animations are missing on a pure client**
    (**DONE 2026-11-27**; the user's instruction was "ITERATE TILL FIXED, IT MUST BE FIXED!".
    Result: the `.atr` copies are byte-identical (282432 B, FNV `e4b8ec4c`); `ParseNode` pruned
    34 AI-only leaves + 2 groups because cgame's script set does not name them. On a pure SP
    client `CGScr_LoadScripts` now seeds those 34 names before `Scr_PrecacheAnimTrees(SERVER,
    ..., user=0)` (`bo1_animtree_preload`, default 1): client tree **824 -> 860**,
    `resolved=3/37 -> 37/37` (node + parts), leaf list identical to the host's. Complete parse
    was rejected (7378 nodes, `Exceeded limit of 6000 'xanim' assets`). Write-up
    `docs/bug-client-zombie-anims.md`, JPGs `docs/shots/task23-*.jpg`. The entry below is the
    original queue text, kept as history.)

    Top-priority item of the 2026-11-27 task set. The name-hash anim wire
    (`95e7c48`, `ff61107`, `2ba4838`) made the animations that exist on both
    sides correct, but a pure client still builds a smaller actor animtree, so
    36 special animations are logged once and skipped.

    **Established (2026-11-27 investigation; keep these numbers exact):**
    - Both sides load the same rawfile `animtrees/generic_human.atr`,
      **282432 bytes** (instrumented in `Scr_ReadFile_FastFile`). It is not a
      missing or different file by size - but the **contents** of the two copies
      have never been compared.
    - The server builds **860** nodes from the game-server script instance at
      level start; the client builds **824** from
      `Scr_FindAnimTree(SCRIPTINSTANCE_CLIENT, "generic_human")` (SP `0x004BD6F0`,
      called from `CGScr_LoadClientScripts_SP` in
      `src/cgame_mp/cg_main_mp.cpp`) during client script load. Same file,
      different script instance/order.
    - Calling `DB_SyncXAssets()` before `CG_Init` (the server's order) did
      **not** change 824 and was reverted.
    - Missing names on the client (36; each command is logged once and skipped):
      - idle/exposed: `ai_zombie_idle_v1`, `ai_zombie_idle_base`,
        `ai_zombie_idle_crawl`, `ai_zombie_idle_crawl_base`,
        `exposed_idle_alert_v1..v3`, `exposed_crouch_idle_alert_v1..v3`,
        `exposed_crouch_2_stand`;
      - traversal: `ai_zombie_traverse_v1..v7`, `ai_zombie_traverse_crawl_v1`;
      - special moves: `ai_zombie_spets_roll_a/b/c`,
        `ai_zombie_spets_sidestep_left/right_a/b`,
        `ai_zombie_shot_leg_left/right_2_crawl`, `bog_melee_r_attack`,
        `bog_melee_r_defend`;
      - boss/quad: `ai_zombie_boss_idle_a/b`, `ai_zombie_quad_idle`,
        `ai_zombie_quad_idle_2`.
    - They form a consistent "special moves / extra idle variants" set, not the
      normal walk/run/attack/boardtear/window set (that set exists on both
      sides, which is why the animation fix does not depend on them).
    - Visually the worst are `idle_v1`/`idle_base` (a standing zombie can keep
      the previous pose) and the crawl/traverse/melee variants.

    **Why they cannot simply be shipped now:** the client would have to build
    the same node layout as the server, or receive the server's layout
    explicitly; the current client tree has different indices, which is exactly
    why the wire switched to names. Shipping the server's 860-node tree also
    needs the matching `xanim` parts preloaded on the client, otherwise those
    nodes exist but play a default/T-pose, which is worse than skipping them.

    **Next step (do it, then iterate to a fix):**
    1. Dump the `.atr` each realm actually parses (there is a working
       fastfile-source dump path) and diff the two copies.
    2. If they differ: fix the zone/load order before
       `Scr_PrecacheAnimTrees(CLIENT, ...)`.
    3. If identical: instrument the tree parse (`src/xanim/xanim.cpp`, node
       insertion / `XAnim_InitTree`) and find which `xanim` lines the client
       drops, and whether the client script set precaches them at all.
    4. Make the client tree contain the same names (or make the preload set
       explicit), then verify the animations actually play on the client.

    **Files/areas:** `src/xanim/xanim.cpp/.h`,
    `src/cgame_mp/cg_main_mp.cpp` (`CGScr_LoadClientScripts_SP`),
    `src/cgame_mp/cg_actors_mp.cpp` (`CG_SP_GetActorClientAnims`),
    `src/cgame_mp/cg_anim_commands.cpp`, `src/qcommon/msg_anim_commands.cpp/.h`,
    `src/game_sp/g_anim_commands_sp.cpp`, `docs/bug-client-zombie-anims.md`.

    **Acceptance:** a headed host + headed pure client
    (`+connect 127.0.0.1:<port>`, separate `-HomePath`) produce the same actor
    tree size, or every one of the 36 names resolves on the client; no
    "unknown anim name" skip lines for them; visual/`bo1_measure` checks for
    idle, crawl, traverse, melee and boss/quad idle; planks, walking and the
    window attack stay correct; no `Com_ERROR`/assert/crash. Both ends must run
    the same build. **Iterate until fixed - a quiet "skipped" log is not a
    fix.**

    **Order/process:** first item of the 2026-11-27 set, own fresh subagent,
    strictly sequential; do not weaken the name-hash wire to "make the log
    quiet".
25. **Task 24 - window title: `BO1Zombies Build YYYY-MM-DD HH:MM:SS (<short>[-dirty])`**
    (**QUEUED, user instruction 2026-11-27;** the user supplied the exact text:
    "window name should cotaine BO1Zombies Build YYYY-MM-DD HH:MM:SS (<git short
    tag -dirty optional>)".)

    Current title: `CreateWindowExA(..., "CoDBlackOps", BuildOfficialNameR, ...)`
    (`src/gfx_d3d/r_init.cpp:1812`), where `Com_GetBuildOfficialNameR()` returns
    the bare `"Call of Duty"` (`src/universal/com_buildinfo.cpp:27-36`). The
    window class is `CoDBlackOps`.

    **Required title (exact shape):**
    `BO1Zombies Build 2026-11-27 03:15:48 (2ba4838)` and, only on a build with
    tracked modifications, `BO1Zombies Build 2026-11-27 03:15:48 (2ba4838-dirty)`.
    - `BO1Zombies` is literal.
    - `YYYY-MM-DD HH:MM:SS` is the **local** build time; the Task 16c generated
      `BO1_BUILD_DATE_LOCAL` is `YYYY-MM-DDTHH:MM:SS+zzzz`, so take its first 19
      characters and replace the `T` at index 10 with a space (or add a
      `BO1_BUILD_DATE_TITLE` macro in `cmake/build_info.cmake` /
      `cmake/bo1_build_info.h.in` with `string(TIMESTAMP ... "%Y-%m-%d %H:%M:%S")`).
    - `(<short>[-dirty])` is `BO1_BUILD_GIT_SHORT`, plus `-dirty` only when
      `BO1_BUILD_GIT_DIRTY` is 1; both already exist (Task 16c).
    - No config/arch suffix in the title.

    **Implementation direction:** add `Com_GetBO1WindowTitle()` (static buffer,
    like `Com_GetBO1BuildInfo()` at `com_buildinfo.cpp:64-71`) and pass it to
    `CreateWindowExA` at `r_init.cpp:1812` in place of
    `Com_GetBuildOfficialNameR()`. A window re-created by a mode switch gets the
    same title; `R_ResizeWindow` does not re-create the HWND, so no extra
    `SetWindowText` is needed unless the task finds one.

    **Acceptance:** the title bar and taskbar show exactly the string above for a
    clean build, and the `-dirty` form for a dirty one; 4-digit year, 24-hour
    time, one space between date and time; the title survives `vid_restart` and a
    windowed/borderless/fullscreen switch; no localization/regression; headed JPG
    of the title bar; the generated time matches `bo1_buildinfo`'s "built local".

    **Status: DONE 2026-11-27** (code commit `8087fd2`). Clean build title
    `BO1Zombies Build 2026-11-27 05:15:18 (8087fd2)`; dirty build
    `BO1Zombies Build 2026-11-27 05:25:20 (8087fd2-dirty)`, both equal to
    `bo1_buildinfo` `built local` with `T` replaced by a space. Verified headless
    first (hidden client on the private desktop: HWND title read back exactly,
    exit 0) then headed (visible 800x600, title-bar JPG, WM_CLOSE exit 0). The
    engine re-styles/resizes the same HWND on `vid_restart` / `r_borderless` /
    `r_fullscreen`, so the title is identical after all 8 states and no
    `SetWindowText` was needed. `Com_GetBuildOfficialNameR()` is untouched; the
    dedicated console and crash text are unaffected. Write-up
    `docs/task24-window-title.md`; JPGs `docs/shots/task24-*`.
26. **Task 25 - zombie damage was changed; check and revert it** (**DONE
    2026-11-27 - VERIFIED-UNCHANGED; user instruction 2026-11-27**).

    Reported: "the damage from zombies were changed, check it and this is the
    case, revert it". The check is part of the task: confirm the current
    zombie-attack damage against the pre-change build and the retail reference,
    then revert only the damage change.

    **Starting points:**
    - Measure one zombie melee hit now and compare with the package build
      `2026-11-26-16-43-48-0b329ed` / the tree before the animation commits
      (`95e7c48`, `ff61107`, `2ba4838` touch animation commands only, so the
      damage source is more likely a GSC/dvar change).
    - Retail/port damage knobs: `_zombiemode` actor damage callback and the
      `zombie_damage` / melee values, `level.overrideActorDamage` (the
      `mods/hitmarker` and `mods/unlimitedpap` hooks wrap it), and
      `player_meleeDamageMultiplier` / `player_radiusDamageMultiplier` /
      `player_damageMultiplier` in `src/game_sp/g_sp_levelstart.cpp:69-99`.
    - Check `mods/kbcoop` and `mods/task8shots` for a damage edit and whether a
      test mod was active in the run that showed the change.
    - Record health before/after one zombie hit and the `meansofdeath` so the
      before/after numbers are exact; a `bo1_testclient` health log is an
      acceptable measurement path.

    **Fix:** revert the offending value/edit, not the animation work. Keep both
    ends on the same build.

    **Acceptance:** the measured zombie damage equals the pre-change/retail
    value on host and client; no animation or round-flow regression; logs and a
    short before/after table in the write-up.

    **Status: DONE 2026-11-27 (VERIFIED-UNCHANGED, no code change).** One zombie
    swipe removes **60 health** on round 1, `MOD_MELEE` (7), on host and pure
    client, in the current build (`f0c6730`) and in the package build
    (`ff61107-dirty`, package `2026-11-26-16-43-48-0b329ed`): current host
    `input 101 -> scaled 40 (x0.4)`, `damage 60`, health `100 -> 40`; current
    client `input 102 -> scaled 40`, `damage 60`; package host `input 104 ->
    scaled 41`, `damage 60`. Retail is 2 hits down at 100 HP / 4 survive + 5th
    down at 250 Jugg, i.e. 50 < d <= 62.5, so 60 fits. `g_combat_mp.cpp` and
    `g_sp_levelstart.cpp` are byte-identical to the package commit; the only
    damage-adjacent commits since are front-end/quit fixes. `task8_invuln` was
    off (no `task8_final`). Verified headless first (default mod set, host +
    headless client) then headed (a headed 800x600 pure client took the swipe;
    host log `task25_health before=100 after=40 delta=60`; WM_CLOSE exit 0, no
    Com_ERROR). The package client asserts in the pre-Task-23 animation path
    (`xanim.cpp(4395)`) and could not be measured; the package host was. No
    revert was made. Write-up `docs/task25-zombie-damage.md`; JPGs
    `docs/shots/task25-headed-client-hit.jpg`,
    `docs/shots/task25-headed-client-window.jpg`.
27. **Task 26 - crash report: keep only the zip, no extra files** (**QUEUED,
    user instruction 2026-11-27:** "same only zipped, no extra files in crash").

    Current Task 16b behaviour (`src/win32/win_crashdump.cpp`, commit
    `a951fd5`): one folder
    `Documents\BO1Zombies\crashdumps\<YYYYMMDD-HHMMSS>-<shortsha>[-dirty]-<client|server>\`
    with `crash.dmp`, `crash.txt`, `report.md`, `system.txt`, `dvars.txt`,
    `mods.txt`, `log-tail.txt`, `README.txt`, log copies and
    `crash-report.zip` (`CrashZipReportFolder`, `:1808-1934`; retention
    `:2130-2190`; the dialog selects the zip, `:2380-2402`).

    Requested: the report folder should contain **only** `crash-report.zip`
    after a successful crash.

    **Approach:** build the zip from the staging files, close/verify it, then
    delete the staging files (only the exact paths the handler just created), so
    the folder is just the zip. Keep a documented fallback for the two failure
    cases: zip disabled (`bo1_crashreport_zip 0`) and zip failed, plus the dump
    larger than `bo1_crash_zip_max_mb` (today it is left beside the zip and the
    README explains it). Decide and document whether an oversized dump is left
    alone, split, or the cap is raised. The crash dialog and
    `bo1_crashreport_open` must keep selecting something that exists; retention
    must keep working.

    **Acceptance:** a forced crash (`bo1_crash_test`) leaves exactly one folder
    with exactly `crash-report.zip`; the zip opens and contains the dump and the
    text report; a second crash still retains/prunes correctly; zip-disabled and
    zip-failure runs are documented and do not lose the report silently; no
    deletion outside the report folder.

    **Status: DONE 2026-11-27.** The zip is now verified (EOCD, entry count,
    central-directory bounds, local header per entry) before anything is removed;
    `CrashRemoveStaging` then deletes only the exact staging names inside the
    report folder and re-scans the folder to record the real layout. Measured on
    `a8613da-dirty` (exe 11,581,440 B): headless `+bo1_crash_test` and headless
    `bo1_crash_test_after_ms` each leave **1 file** `crash-report.zip` (11
    entries, `crash.dmp` MDMP inside); headed 800x600 leaves the same 1 file
    (zip 1,552,084 B, dump 93,519 B) and the dialog names the zip
    (`task26-crash-dialog.jpg`). Retention now recognises a marker-less zip-only
    folder by `crash-report.zip`; keep_reports 1 and keep_mb 1 pruned the older
    zip-only folders. Fallbacks: `bo1_crash_zip 0` and
    `bo1_crash_test_zip_fail 1` keep the whole 12-file folder with
    `zip_status: failed`; a dump over `bo1_crash_zip_max_mb` stays beside the
    zip (text staging removed, stated in the header/README) - not split and the
    cap is not raised. `bo1_crashreport_open`/`_zip` work on the zip-only folder
    (open selects the zip; zip logs "nothing to rebuild"). Write-up
    `docs/task26-crash-zip-only.md`; JPGs `docs/shots/task26-*`.
28. **Task 27 - windowed resize + maximize** (**QUEUED, user instruction
    2026-11-27;** promoted from the reference-only note
    `todos/feature/task14c-window-maximize-resize.md`, which stays the detailed
    design reference).

    Requested: "resize window when window mode, also enable maximize option of
    window". Task 14c added `WS_MINIMIZEBOX` only; maximize stays disabled and
    the frame cannot be dragged.

    **Scope:** normal windowed mode only. Add `WS_MAXIMIZEBOX` (and
    `WS_THICKFRAME` for mouse resize) to both `R_CreateWindow`
    (`src/gfx_d3d/r_init.cpp:1799`) and `R_ResizeWindow` (`:796-802`); handle
    `WM_SIZE` / `WM_GETMINMAXINFO` / `WM_ENTERSIZEMOVE` / `WM_EXITSIZEMOVE` in
    `MainWndProc` (`src/win32/win_wndproc.cpp:250-497`, today no size cases);
    make the renderer/back buffer and HUD follow the new client rect (the
    `r_customMode` + `vid_restart` path is least invasive; a direct
    `R_ResizeWindowToClient` is the alternative); re-apply the maximized state
    after `vid_restart`; keep the initial client 800x600. Borderless
    (`WS_POPUP`) and fullscreen (`0x80000000`/exStyle 8) stay unchanged.

    **Acceptance (automated, the existing `%TEMP%\opencode\task14c-window.ps1`
    harness):** maximize -> `IsZoomed`, client = monitor work area, HUD/viewport
    match, two frames differ; drag/`SetWindowPos` to 1024x768 and 1280x720;
    restore to 800x600; minimum tracking size guard; minimize and close still
    work; no `Com_ERROR`/assert/device-lost; headed JPG of the resized game.

    **Status: DONE 2026-11-27.** The normal windowed style is `0x10CF0000`
    (`WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_THICKFRAME` added) and `R_ResizeWindow`
    re-applies `0x00CF0000` while keeping the window's `WS_VISIBLE|WS_MAXIMIZE`;
    `MainWndProc` handles `WM_SIZE`/`WM_GETMINMAXINFO`/`WM_ENTERSIZEMOVE`/
    `WM_EXITSIZEMOVE` and records the client rect via `R_WindowOnSize*`, then
    `vid_restart` makes `R_ResizeWindow`/`R_ResetDevice` follow it instead of
    `r_mode` (no dvar changed, nothing archived). Measured on the current desktop
    (1920x1080, work area 1920x1019, exe 11,582,976 B, `59e72a4-dirty`):
    headless first (private desktop; the harness restarts itself there with
    `-Attach`) then headed 800x600 - maximize `IsZoomed` 1 and client 1920x996
    (work area minus the 23 px caption row; a stock WinForms sizable window gives
    the same), restore 800x600, 1024x768/1280x720/1120x630 exact,
    drag 1120x760 applied on release only, 640x480 minimum, minimize and
    WM_CLOSE exit 0; 8 log applies, 8 device resets, one window creation, no
    `Com_ERROR`/assert/device-lost. The minimum is 640x480, not 320x240: a
    320x240 client asserts in `rb_postfx.cpp(3928)`
    (`0.68313, 1.09545, 6, 240`, exit 3) because the DOF math divides by
    `sceneHeight`/480. Borderless (`0x94000000`) and fullscreen (`0x14000000`,
    exstyle 8) measured unchanged. Write-up `docs/task27-window-resize.md`; JPGs
    `docs/shots/task27-*`.
29. **Task 28 - the "waiting for players to load" panel hides later on a
    client than on the server** (**DONE 2026-11-27, user instruction 2026-11-27**).

    Reported: on the server the panel disappears at the beginning of the game
    appearing from black; on a client it stays while the game appears and
    disappears only after the reveal finishes. It should behave as on the server.

    Code: `SCR_BO1DrawWaitList` in `src/client_mp/cl_scrn_mp.cpp` (show condition
    `:803-804`):
    `show = connstate < CA_ACTIVE || !hudDrawn || fadeAlpha >= 0.12f;`
    with `fadeAlpha = CG_SP_GetScreenFadeAlpha(localClientNum)`
    (`src/cgame/cg_sp_hud.cpp:1338`). A pure client's `connstate`/`hudDrawn`
    latch, or its fade alpha, reaches the hide point later than the listen
    host's.

    **Fix direction:** latch the hide on the same signal the host uses (the
    intro fade alpha / first HUD frame) instead of requiring `CA_ACTIVE` and
    `hudDrawn`, or have the server communicate the exact hide moment. Do not
    re-show the panel after `CG_Init` (`s_bo1WaitDone`); keep the name list and
    the `bo1_waitnames:` diagnostics.

    **Acceptance:** headed host + headed pure client, timed captures around the
    reveal; the client hides within one frame of the host; the panel never
    covers the first visible game frame and does not hide early on a slow load;
    `bo1_waitnames: hidden t=...` shows the same shape on both; 1p/2p/10p.

    **Status: DONE 2026-11-27 (VERIFIED headless first, then headed 800x600).**
    Root cause: the hide waited for `CG_SP_GetScreenFadeAlpha() < 0.12f`, and
    `CL_FirstSnapshot` armed the intro fade with `delay = loopback ? 500 : 1000`,
    `duration = delay + 750`, so a pure client's fade was 500 ms longer *and*
    started 500 ms later. Alpha 0.11 is an almost clear game: the client hid
    1544-1555 ms after its own fade start (the host 1115 ms), i.e. ~1.5 s of panel
    over a visible level (`docs/shots/task28-before-client-panel-over-game.jpg`).
    The `hudDrawn` term alone could also hold it to the round start (19.5 s) or
    forever for a downed `pm_type 6` player. Fix (3 files, no new dvar): the zombie
    intro fade is `500 + 750 ms` on every role (retail SP is always loopback),
    `SCR_DrawWaitNames` hides on the first frame the fade leaves full black
    (`fade >= 1.0f`), and `CG_Draw2DInternal` also latches the HUD flag on
    `pm_type != 4` (spawned / downed / following local player) so a late HUD never
    keeps the panel over a live view, while the load gap, the group wait and the
    host's pre-spawn black gap still keep it up. Diagnostics kept and extended:
    `bo1_waitnames: shown|hidden t=.. sv=.. host|client conn=.. hud=.. fade=..` plus
    `bo1_introfade: sv=.. delay=..` (the server clock `sv` is comparable across
    processes, `t=` is not). Measured: 1p host 13 ms / client 14 ms after its own
    fade start (1 frame); 2p client 42 ms; slow join (client started 10 s late,
    15 fps) the host kept the panel through the wait and hid at its spawn
    `sv=18800`, the client 60 ms after its own fade start; 10p (9 clients at
    10 fps) every client 85-529 ms (1-5 of its own 100 ms frames) and the host at
    its spawn `sv=21160`; headed host `hidden sv=12462`, client
    `hidden sv=12901 fade=0.98` 19 ms after its fade start, the panel's last frame
    over pure black and the first clear frame without it. Write-up
    `docs/task28-waiting-panel-hide.md`; JPGs `docs/shots/task28-*`. Limitation:
    the host and a late joiner never reveal at the same server time (10-20 s
    apart), so "within one frame" is only measurable relative to each role's own
    first visible frame (520 ms apart on the raw server clock in 2p, which is the
    client's black intro-fade hold). Tasks 27/24/23 untouched.
30. **Task 29 - the "waiting for players to load" text overlaps the box corner**
    (**QUEUED, user instruction 2026-11-27**).

    Code: same function (`src/client_mp/cl_scrn_mp.cpp:841-876`). Panel
    `panelW = 320`, `panelH = 34 + 16 * count`; the 1.5-unit border is at `top`;
    the header is drawn at `top + 15.0f`, scale `0.40`, `vertAlign 3`; rows
    start at `top + 34.0f + 16 * i + 8`. The header sits too close to the top
    border, so the text overlaps the corner.

    **Fix:** reserve a header band (for example draw the header top-aligned at
    `top + 6..8` and start the rows below it) and grow `panelH` accordingly;
    keep the shrink-to-fit width (`innerW = panelW - 28`) for long text. Do not
    change the name list content.

    **Acceptance:** 1-, 2- and 10-player lists at 800x600 and 1024x768; the
    header has clear space from the top and side borders; rows stay inside the
    box; headed JPGs before/after.

    **Status: DONE 2026-11-27 (VERIFIED headless first, then headed 800x600 and
    1024x768).** Root cause: `UI_DrawText` anchors the *bottom* of a text cell at
    `y` (glyphs are drawn upwards from it), so the header's `y = top + 15` put its
    ink at `[top - 0.8, top + 13.6]` — 2.3 vu inside the 1.5-unit top border
    (measured: border row 259, header ink 258-276 at 800x600). Fix: the panel now
    reserves a header band — `panelH = padTop(5) + headerCell(`UI_TextHeight` 19) +
    headerGap(5) + 16n + padBottom(6)` = `35 + 16n`, header `y = top + 24`, rows
    centred in their 16-unit rows from `rowsTop = top + 29`; `innerW = panelW - 28`
    and the shrink-to-fit width are kept, the name list and Task 28's show/hide
    logic are untouched. One new `bo1_waitnames: layout panel=.. top=.. headerY=..`
    line per show. Measured header ink clear space under the border: before
    -2.3 vu at every list size/resolution (headed and headless); after +6.5 vu
    (800x600) / +6.6-7.3 vu (1024x768) for 1, 2 and 10 names, last row
    9.4-10 vu above the bottom border, every row inside the panel. Write-up
    `docs/task29-wait-panel-layout.md`; JPGs `docs/shots/task29-*`. Limitation:
    the vertical centring uses the nominal text cell, so a name without descenders
    keeps ~3.5 vu below its ink; the 10p runs can time out individual clients after
    the capture (10 renderers on one GPU, as in Task 28).
31. **Task 30 - the Tab board shows the server IP on a client but not on the
    server/host** (**QUEUED, user instruction 2026-11-27**).

    Code: `CG_DrawBackdropServerInfo` (`src/cgame/cg_sp_hud.cpp:733-763`) draws
    the host name bottom-left and `CL_GetServerIPAddress()` bottom-right, and
    blanks the IP when it is `"0.0.0.0:0"` (`:746-747`).
    `CL_GetServerIPAddress` (`src/client_mp/cl_main_mp.cpp:5021-5043`) formats
    `clc->serverAddress`, which a listen host never fills (there is no
    self-connect), so the host shows nothing.

    **Fix:** when the local client is the listen host (`com_sv_running` / local
    client 0 on the local server), format the server's own bound address from
    the server netadr (for example `svs` / the listen socket) or the LAN
    address, and draw it in the same footer slot; keep the connected-client path
    unchanged. Dedicated server unchanged.

    **Acceptance:** host Tab shows the address bottom-right; a client shows it
    as before; the footer does not overlap the Task 19 ping column; 800x600 JPG
    and log evidence.

    **Status: DONE 2026-11-27 (VERIFIED headless first, then headed 800x600).**
    Root cause: a listen host's local client is the loopback channel
    (`cls.servername "localhost"` -> `NA_LOOPBACK`, zero IP/port), so
    `CL_GetServerIPAddress` formatted `"0.0.0.0:0"` and the cgame blanks it.
    Fix: `NET_GetHostBindAddressString` (`src/win32/win_net.cpp`) builds the host
    string — `net_ip` when concrete, else the default-route adapter's IPv4 (UDP
    `connect()` probe, route lookup only), else the first non-loopback
    `gethostbyname` IPv4 (169.254 last), else `0.0.0.0`; port = bound `net_port`
    — and `CL_GetServerIPAddress` uses it whenever `com_sv_running` is on, keeping
    `clc->serverAddress` for a remote client (its port now passes through
    `BigShort()`; it printed 5644 for a 3094 server, 524 for 3074 in the Task 19
    JPG). Permanent `bo1_serverinfo: role=.. address='..' source=..` line per
    change plus a cgame `bo1_serverinfo: footer ...` layout/worst-case line.
    Strings: host wildcard `192.168.1.21:3094` (`default-route`), host
    `net_ip 192.168.1.21` `source=net_ip`, client `127.0.0.1:3094` /
    `192.168.1.21:3094` (`server-address`). Overlap: footer cell `y=408` vs the
    `rowLimitY=395` row clamp (13 vu), measured 10-row 800x600 footer ink
    `y=500..507` vs the last Ping ink `y=462..481` (19 px clear); worst string
    138 vu of 486, `worstFits=1`. Headless: host+client 2p and a 10p board, Tab
    JPGs, exit 0; headed: wildcard host + a client `+connect 192.168.1.21:3094`
    that connected, `start_of_round n=3`, WM_CLOSE exit 0, dedicated server
    unchanged (no line, exit 0). Write-up `docs/task30-server-address.md`; JPGs
    `docs/shots/task30-*`. Limitation: machine address only (NAT port forward
    still needed), headless always prints 127.0.0.1 (the exe pins `net_ip`).
32. **Task 31 - Options > Game: player name edit box under "Enable Console"**
    (**QUEUED, user instruction 2026-11-27**).

    Requested: Esc > Settings > Game, under the "Enable Console" option, add
    `Player Name:` and an edit box that sets the player name.

    **Starting points:** the stock `options_game` menu comes from the UI
    fastfile; the port loads a patch list (`ui/menus.txt`, `ui/patch_menus.txt`,
    `src/ui/ui_main.cpp:4004-4044`), so the item can be added in the patch
    rather than in the C++ menu data. The UI already supports text fields:
    `Item_IsTextField` (`ui_shared.cpp:4312`), `Item_TextField_BeginEdit`
    (`:4333`), `Item_TextField_HandleKey` (`:5475`), `editFieldDef_s` /
    `typeData.textDef`. Bind the field to the `name` dvar, sanitize/limit it
    (stock name limit; reject empty -> fall back to `Player`), apply/save so it
    survives a restart, and update the lobby list, overhead names and Tab rows
    immediately.

    **Acceptance:** change the name in the menu, back out, and Tab/overhead/lobby
    show it; reconnect keeps it; host and client; keyboard and gamepad; long and
    empty names handled; no `Unknown cmd`/menu focus assert; JPG evidence.

    **Status: DONE 2026-11-27 (verified headless first, then headed 800x600).** The
    T5 menu asset cannot be unlinked/rebuilt (no menu dumper in the T5 tools), so the
    row is built on the loaded `menuDef`: `UI_BO1PlayerName_PatchMenus`
    (`src/ui/ui_main.cpp`) inserts one `ITEM_TYPE_EDITFIELD` (type 5) after the
    `monkeytoy` "Enable Console" item (gated by `ui_allowConsole`), item 83 at
    `rect -75.4664 -77 290 17`, `dvar "name"`, `text "Player Name:"`, `maxChars 31`,
    with that row's `visibleExp`, the label's geometry/colors,
    `dynamicFlags[0]=0x10004` and an empty `onFocus` event (the keyboard/pad
    next-cursor path only accepts rows with one). Edit end ->
    `CL_BO1ApplyPlayerName` -> `CL_BO1SanitizePlayerName` (`SV_SanitizeName` rule:
    alnum + spaces, first alnum, 31 chars, >=4 alnum, `^` colour codes stripped,
    empty -> `Player`) -> `Dvar_SetStringByName("name")`; the dvar is
    `ARCHIVE|USERINFO`, so the userinfo is resent like the console `name` command.
    `src/qcommon/common.cpp:3711` keeps the userinfo bit pending while `cl_paused`
    (the Esc menu pauses the SP game; the old unconditional clear dropped the
    change). Headless: row/next-cursor diagnostic, `TestPilot`, `abc`->`Player`,
    40 chars->31, `A!B@C#D`->`ABCD`, empty->`Player`, spaces kept, pad Start
    (`K_BUTTON_START 0x0E`) began/committed, console `set name ConsoleName` still
    reached `bo1_waitnames`/`task8_headshots`. Headed: Esc > Settings > Game edited
    `task31 name`, Tab row `task31 name`, `Player1 renamed to task31 name`; a fresh
    start without `+set name` read `seta name "task31 name"` from
    `players\config.cfg`; 2p client `ClientPlayer` -> `client two` and the host's Tab
    showed `client two`; no `Unknown cmd`/focus assert/`Com_ERROR`, WM_CLOSE exit 0.
    Write-up `docs/task31-player-name.md`; JPGs `docs/shots/task31-*`. Limitations:
    no physical gamepad (pad Start tested at the UI boundary), overhead/lobby
    screens not captured (same `bgs.clientinfo[].name` / server name as Tab), the
    row is text-only like the stock rows. Visual follow-up queued as Task 32.
33. **Task 32 - Options > Game: player name row visual parity (Option A)**
    (**DONE, 2026-11-27**). Refines DONE Task 31; its data path was not changed.

    Requested: the Task 31 row currently renders as one mixed-case line with no bar
    (`Player Name: Player1`). Make it look like the other Game-tab rows, e.g.
    `ENABLE CONSOLE  YES`: label `PLAYER NAME` in all caps with no colon, white text on
    the same darker bar, and the value left-aligned in the same column as `YES`.

    **Stock row composition** (from the `bo1_menudump` output saved as
    `%TEMP%\opencode\t31-items.txt` / `t31-explore2.log`, and the 800x600 JPG
    `docs/shots/task31-game-menu.jpg`), menu `options_game` at the `-77` slot:
    - bar: type 0, style 3, bg `white`, rect `-75.4664 -77 170 17` (pixels 306..517);
      style 3 tints the bar with `window.foreColor` (not `backColor`), which is why the
      earlier style-1/backColor attempt did not render;
    - label: type 1, right-aligned, white; its text is a text expression, right edge
      ~504 px;
    - value: type 10 item, rect `-75.4664 -77 290 17`; `YES` starts ~544 px, i.e.
      ~190.7 virtual units from the item x.
    The Task 31 row has its label at ~427..506 and value at ~519..560, no bar.

    **Fix (Option A, user-confirmed 2026-11-27):** in
    `UI_BO1PlayerName_PatchMenus` (`src/ui/ui_main.cpp`) insert three items immediately
    after the `monkeytoy` row, all at `consoleRow->rect.y + 19` (`-77`) and all with
    `consoleRow->visibleExp` (same show conditions):
    1. bar (`bo1_player_name_bar`): type 0, windowDef cloned from the stock type 0
       style 3 `white` item at `-77` (foreColor, style, background, dynamicFlags
       `0x10004`); 170x17; no events, so it is not focusable;
    2. label (`bo1_player_name_label`): type 1, text literal `PLAYER NAME` (no colon),
       textDef cloned from the stock type 1 label at `-77` (font, scale, right
       alignment, foreColor); do not use `textExpData`; clear the cached `textRect`
       (`w = 0`) so it re-measures; no events;
    3. edit field (keep the name `bo1_player_name`): type 5, dvar `name`, inline label
       text empty, textDef from the stock value item for font/scale/vertical alignment,
       horizontal alignment forced right with `textalignx = stockValueLeft - 290` so the
       value starts at the `YES` column (~190.7 vu); keep `maxChars 31`, the empty
       `onFocus` (Down/Up), and the existing `CL_BO1ApplyPlayerName` commit path.
    Insert in that order (paint order bar, label, value; the edit field's 290-wide rect
    keeps mouse focus working), bump `menu->cursorItem[0]` by 3, and keep the
    `Menu_FindItemByName(menu, "bo1_player_name")` duplicate guard. Do NOT add the
    focused bar/label duplicates: the user chose Option A, and the yellow value + `_`
    edit cursor remain the selection/editing cue. Extend `bo1_playername_dump` to log
    `textalignx` / `textAlignMode` / foreColor of the stock bar, label and value items
    and the computed value column, so the alignment is evidenced.

    **Acceptance:** headless patch log shows the three items and `bo1_playername_focus`
    still reaches `bo1_player_name`; `bo1_playername_test`/`_pad` results unchanged.
    Headed 800x600 (reuse `%TEMP%\opencode\t31-headed.ps1`): new JPG
    `docs/shots/task32-player-name-row.jpg` shows the same bar (306..517), label right
    edge (~504) and value start (~544) as `ENABLE CONSOLE`; editing still shows the
    yellow text and `_`, Enter commits, Tab/persistence unchanged; no
    `Com_ERROR`/focus assert/`Application Error`, WM_CLOSE exit 0. Update
    `docs/task31-player-name.md` (the "text-only row" limitation no longer applies) and
    `PROGRESS.md`/`handoff.md`.

    **Constraints/scope:** runtime patch only (no fastfile rebuild, no new menu asset);
    no new dvar; `bo1_playername_menu 0` still removes the row; stock items and order
    untouched. Out of scope: focused bar/label duplicates, and a long name's painted
    overflow past the value column (existing `maxPaintChars 31` behavior).

    **Result (DONE 2026-11-27).** `UI_BO1PlayerName_PatchMenus` now inserts three items at
    `y-77`: `bo1_player_name_bar` (type 0 style 3 white, foreColor `0 0 0 0.3`, 170x17),
    `bo1_player_name_label` (type 1, `PLAYER NAME`, stock `textalignx -10` / mode 10, right
    edge 84.5336 vu = 505.7 px) and the type 5 `bo1_player_name` value. Both decoration items
    carry `staticFlags 0x100000`, so Down/Up still reaches only the value. The value uses a
    one-space inline label and `textalignx 179` (column 190 vu = 543.2 px): an empty or
    right-aligned field would place the value by its own width because
    `Item_SetTextExtents` subtracts a text field's dvar width twice, and
    `Item_SetScreenCoords` clears a cached `textRect` width every update. Headless: dump shows
    the three items, stock template bar/label/value `alignx -10/190`, new label right 84.5336,
    value column 190; focus reaches `bo1_player_name`; `_test`/`_pad` unchanged; `menu 0`
    removes the row; exit 0. Headed 800x600: JPG ink label 419..505 vs stock 395..504, value
    544 vs 543, same bar 306..517, yellow value + `_` while editing, Enter commits,
    `config.cfg` `seta name "task32 name"`, WM_CLOSE exit 0, no Com_ERROR/assert. Write-up
    `docs/task32-player-name-row.md`; JPGs `docs/shots/task32-{player-name-row,editing,focused}.jpg`.

34. **Task 33 - Settings > Sound: Polish/Unicode device names draw as '.'**
    (**DONE 2026-11-27**, user instruction 2026-11-27). Implements the portable
    Unicode->ASCII fold; result and evidence at the end of this entry.

    **Symptom.** On this Polish-locale machine (`ACP=1250`) the Settings > SOUND row
    reads `S.uchawki (2 . GO:PODCAST)` instead of `Sluchawki (2 - GO:PODCAST)`; the
    committed Task 15 JPG `docs/shots/task15-audio-device.jpg` shows it. The five
    devices on this machine are `28E850 (NVIDIA High Definition Audio)`,
    `Głośniki (Steam Streaming Speakers)` -> `Glosniki (Steam Streaming Speakers)`,
    `Słuchawki (2 – GO:PODCAST)` -> `Sluchawki (2 - GO:PODCAST)`,
    `Głośniki (Nahimic mirroring device)` -> `Glosniki (Nahimic mirroring device)`,
    `Głośniki (Realtek(R) Audio)` -> `Glosniki (Realtek(R) Audio)`.

    **Root cause (already traced; do not re-investigate).**
    `SD_XAudio2EnumerateDevices` converts `XAUDIO2_DEVICE_DETAILS.DisplayName` with
    `WideCharToMultiByte(CP_ACP, 0, ...)` at `src/sound/snd_driver_xaudio2.cpp:821`,
    and `SD_XAudio2DeviceNameA` (`:641`) does the same for the log lines. With ACP 1250
    the Polish letters survive as CP1250 bytes (`ł` 0xB3, `ś` 0x9C, `–` 0x96), but the
    retail fonts carry ASCII glyphs only: `R_GetCharacterGlyph`
    (`src/gfx_d3d/r_font.cpp:94-108`) binary-searches the glyph list and returns
    `font->glyphs + 14` for any letter outside 0x20..0x7F - glyph index 14 is `.`
    (letter 46), which is exactly the dot on screen. The text pipeline is not UTF-8:
    `SEH_DecodeLetter` (`src/stringed/stringed_hooks.cpp:649-687`) returns one byte per
    character for non-Asian languages, so UTF-8 input would draw two dots per letter.
    The Task 15 claim "the Polish device name in the console is only a log encoding
    artifact; the menu and the device are correct" is wrong - fix that sentence in
    `docs/task15-audio.md`.

    **Decision (user, 2026-11-27): one portable fold, no OS dependency, future-proof
    for Linux.** Rejected alternatives (measured on 2026-11-27, do not re-litigate):
    - `WideCharToMultiByte(20127, 0, ...)` best-fit (2-line change): Polish/Croatian/
      Czech/French/Spanish/Portuguese/Turkish OK, but `Straße` -> `Stra?e`,
      `Ștefan` -> `?tefan`, Vietnamese `ế` -> `?`, `Ærø` -> `Aro`, and the MS docs
      say best-fit tables are approximate and may change between Windows versions.
    - `NormalizeString(NormalizationKD)` + `normaliz.lib`: correct today on Windows,
      but it is a Windows-only import and would need a second implementation on
      Linux.
    - ICU / `iconv//TRANSLIT`: too heavy and non-deterministic across libc.
    The chosen shape is a pure helper in `src/qcommon/` with a generated, compiled-in
    table; the Windows driver converts `WCHAR` -> UTF-8 and calls it, and a future
    Linux sound driver passes its UTF-8 sink description straight in. No `normaliz.lib`,
    no ICU, no runtime table file.

    **Files.**
    | path | role |
    |---|---|
    | `src/qcommon/str_fold.h` | `void Str_FoldToAscii(const char *utf8, char *out, int outSize);` |
    | `src/qcommon/str_fold.cpp` | UTF-8 decoder + binary search over the table (~90 lines) |
    | `src/qcommon/str_fold_table.inc` | generated, committed, ~600 `{ 0xXXXX, "ascii" },` lines |
    | `tools/gen_str_fold_table.py` | generator; run once, commit the output; header records the Unicode version |
    | `cmake_files.cmake` | add `str_fold.cpp` / `str_fold.h` to `SRC_QCOMMON` (2 lines) |
    | `src/sound/snd_driver_xaudio2.cpp` | `SD_XAudio2DeviceNameA` converts to UTF-8 then folds; line 821 calls it |

    The table is compiled in (no file I/O, no load-order or deployment problem), sorted
    by code point, and its comments are ASCII-only (`// LATIN SMALL LETTER L WITH
    STROKE`) so no MSVC codepage warning and no `/utf-8` build flag is needed.

    The code fences below are indented to sit inside this list item; **dedent them by
    four spaces** when creating the files.

    **Generator (`tools/gen_str_fold_table.py`, the whole rule in ~40 lines):**
    ```
    #!/usr/bin/env python3
    """Generate src/qcommon/str_fold_table.inc. Run once, commit the output."""
    import sys, unicodedata

    RANGES = [
        (0x00A0, 0x024F),   # Latin-1 Supplement, Latin Extended-A/B
        (0x1E00, 0x1EFF),   # Latin Extended Additional (Vietnamese, ...)
        (0x2C60, 0x2C7F),   # Latin Extended-C
        (0xA720, 0xA7FF),   # Latin Extended-D
        (0x2000, 0x206F),   # dashes, quotes, ellipsis
        (0xFF01, 0xFF5E),   # fullwidth ASCII
    ]
    MARKS = ("Mn", "Mc", "Me")

    # Letters Unicode never decomposes + punctuation NFKD keeps.
    EXPLICIT = {
        0x00C6: "AE", 0x00E6: "ae", 0x0152: "OE", 0x0153: "oe", 0x00DF: "ss",
        0x0141: "L",  0x0142: "l",  0x00D8: "O",  0x00F8: "o",
        0x0110: "D",  0x0111: "d",  0x00D0: "D",  0x00F0: "d",
        0x00DE: "Th", 0x00FE: "th", 0x0131: "i",
        0x0126: "H",  0x0127: "h",  0x0166: "T",  0x0167: "t",
        0x014A: "N",  0x014B: "n",  0x0192: "f",  0x017F: "s",
        0x2010: "-", 0x2011: "-", 0x2012: "-", 0x2013: "-",
        0x2014: "-", 0x2015: "-",
        0x2018: "'", 0x2019: "'", 0x201A: "'", 0x201B: "'", 0x2032: "'",
        0x201C: '"', 0x201D: '"', 0x201E: '"', 0x201F: '"', 0x2033: '"',
        0x00AB: '"', 0x00BB: '"', 0x00BF: "?", 0x00A1: "!", 0x00B7: ".", 0x00D7: "x",
    }

    def fold(cp):
        ch = chr(cp)
        s = unicodedata.normalize("NFKD", ch)
        base = "".join(c for c in s if unicodedata.category(c) not in MARKS)
        if not base or base == ch or any(ord(c) >= 0x80 for c in base):
            return None
        return base

    table = {}
    for lo, hi in RANGES:
        for cp in range(lo, hi + 1):
            rep = fold(cp)
            if rep:
                table[cp] = rep
    for cp, rep in EXPLICIT.items():
        table.setdefault(cp, rep)

    out = ["// Generated by tools/gen_str_fold_table.py from Unicode %s."
           % unicodedata.unidata_version,
           "// One entry per code point: the ASCII replacement for the ASCII-only fonts.",
           ""]
    for cp in sorted(table):
        name = unicodedata.name(chr(cp), "?")
        rep = table[cp].replace("\\", "\\\\").replace('"', '\\"')
        out.append('{ 0x%04X, "%s" }, // %s' % (cp, rep, name))
    sys.stdout.write("\n".join(out) + "\n")
    ```
    The generator must self-test these vectors (assert exact output):
    `Głośniki` -> `Glosniki`, `čćđšž ČĆĐŠŽ` -> `ccdsz CCDSZ`,
    `Kopfhörer` -> `Kopfhorer`, `Straße` -> `Strasse`, `ếộữ` -> `eou`,
    `Ærø` -> `AEro`, `Ștefan` -> `Stefan`, `Наушники` -> `????????`.

    **`src/qcommon/str_fold.h`:**
    ```
    #ifndef STR_FOLD_H
    #define STR_FOLD_H

    // Fold UTF-8 to printable ASCII for the ASCII-only retail fonts. Accented Latin
    // letters lose their diacritics (Głosniki -> Glosniki, ế -> e), typographic
    // punctuation becomes ASCII, everything else becomes '?'. outSize includes the
    // terminating NUL; the output is always NUL-terminated.
    void Str_FoldToAscii(const char *utf8, char *out, int outSize);

    #endif
    ```

    **`src/qcommon/str_fold.cpp`:** table included inside the array initializer; no OS
    headers.
    ```
    #include "str_fold.h"

    struct StrFoldEntry { unsigned int code; const char *ascii; };
    static const StrFoldEntry str_fold_table[] = {
    #include "str_fold_table.inc"
    };

    // Decode one UTF-8 code point; malformed bytes yield U+FFFD and advance one byte.
    static void Str_FoldNext(const unsigned char **p, unsigned int *code)
    {
        const unsigned char *s = *p;
        unsigned int c = 0xFFFD, v;
        int n, i;

        if (s[0] < 0x80)                { *code = s[0]; *p = s + 1; return; }
        else if ((s[0] & 0xE0) == 0xC0) { v = s[0] & 0x1F; n = 1; }
        else if ((s[0] & 0xF0) == 0xE0) { v = s[0] & 0x0F; n = 2; }
        else if ((s[0] & 0xF8) == 0xF0) { v = s[0] & 0x07; n = 3; }
        else                            { *p = s + 1; *code = c; return; }
        for (i = 1; i <= n; ++i) {
            if (!s[i] || (s[i] & 0xC0) != 0x80) { *p = s + i; *code = c; return; }
            v = (v << 6) | (s[i] & 0x3F);
        }
        *p = s + n + 1;
        *code = v;
    }

    static const char *Str_FoldLookup(unsigned int code)
    {
        int lo = 0, hi = (int)(sizeof(str_fold_table) / sizeof(str_fold_table[0])) - 1;

        while (lo <= hi) {
            int mid = (lo + hi) / 2;
            if (str_fold_table[mid].code == code) return str_fold_table[mid].ascii;
            if (str_fold_table[mid].code < code) lo = mid + 1; else hi = mid - 1;
        }
        return 0;
    }

    void Str_FoldToAscii(const char *utf8, char *out, int outSize)
    {
        const unsigned char *p;
        int o = 0;

        if (!out || outSize <= 0) return;
        out[0] = 0;
        if (!utf8) return;
        p = (const unsigned char *)utf8;
        while (*p && o < outSize - 1) {
            unsigned int code;
            const char *rep;
            Str_FoldNext(&p, &code);
            if (code < 0x80) { out[o++] = (char)code; continue; }
            rep = Str_FoldLookup(code);
            if (!rep) rep = "?";
            while (*rep && o < outSize - 1) out[o++] = *rep++;
        }
        out[o] = 0;
    }
    ```

    **Wiring (`src/sound/snd_driver_xaudio2.cpp`):**
    ```
    +#include <qcommon/str_fold.h>

     static const char *SD_XAudio2DeviceNameA(const WCHAR *name, char *buffer, int size)
     {
    +    char utf8[1024];
         if ( buffer && size > 0 )
         {
             buffer[0] = 0;
             if ( name && name[0] )
    -            WideCharToMultiByte(0, 0, name, -1, buffer, size, 0, 0);
    +        {
    +            if ( WideCharToMultiByte(CP_UTF8, 0, name, -1, utf8, sizeof(utf8), 0, 0) > 0 )
    +                Str_FoldToAscii(utf8, buffer, size);
    +        }
         }
         return (buffer && buffer[0]) ? buffer : "?";
     }
    ...
    -            WideCharToMultiByte(0, 0, details.DisplayName, -1, newNames[n], 256, 0, 0);
    +            SD_XAudio2DeviceNameA(details.DisplayName, newNames[n], 256);
    ```
    `XAUDIO2_DEVICE_DETAILS.DisplayName` is `WCHAR[256]`; the UTF-8 buffer is at most
    255*3+1 bytes, so 1024 is safe. Do not change the GUID path
    (`SD_XAudio2GetDeviceGUID`) - GUID text is ASCII. The enum lists, indices and
    `sd_xa2_device_guid` semantics stay exactly as in Task 15/Task 22; only the display
    strings change, and they are transliterated identically on every scan, so
    `SD_FindListIndexByName`/`Apply` keep working.

    **Acceptance / validation (headless first, then headed, per repo rule):**
    - generator self-test vectors pass; `str_fold_table.inc` is committed and sorted;
    - build `build\Release\BO1Zombies.exe`;
    - headless `tools\headless.ps1 -Client -ClientSound`: `bo1_snd: XAudio2 device N
      role=... 'Glosniki ...'` / `'Sluchawki (2 - GO:PODCAST)'`, no byte >0x7F in the
      device lines and no `Com_ERROR`/assert;
    - headed 800x600 front end (reuse the Task 15 harness): open Settings > Sound; the
      row shows `Sluchawki (2 - GO:PODCAST)` (no dots); JPG
      `docs/shots/task33-sound-device-ascii.jpg`;
    - menu Apply / `set sd_xa2_device_name 2; snd_restart` still opens the same XAudio2
      GUID, and a `snd_restart` rescan keeps the saved selection by name;
    - write `docs/task33-sound-device-names.md` (before/after, mapping table, the
      best-fit/NormalizeString comparison, limitations) and correct the misleading
      sentence in `docs/task15-audio.md`; update `PROGRESS.md`/`handoff.md`; commit with
      the detailed template and push.

    **Constraints / out of scope.** Do not add glyphs to the retail fonts, do not edit
    fastfiles, do not add ICU or `normaliz.lib`, do not ship or parse a table at
    runtime, do not change `SEH_DecodeLetter`/`R_GetCharacterGlyph`. Non-Latin scripts
    (Cyrillic, Greek, CJK) still render as `?` because the fonts have no glyphs; that
    is a known limitation of this task, not a regression. The helper is expected to be
    reused unchanged by the Linux sound driver (Task 11c/11d) on its UTF-8 sink
    descriptions.

    **Result (DONE 2026-11-27).** `tools/gen_str_fold_table.py` ran on Python 3.15.2 /
    Unicode 17.0.0 (self-test vectors pass) and produced
    `src/qcommon/str_fold_table.inc` (681 sorted entries, ASCII comments); the pure
    helper `src/qcommon/str_fold.{h,cpp}` does UTF-8 -> binary search -> ASCII with a
    `?` fallback. `cmake_files.cmake` lists both files; `SD_XAudio2DeviceNameA` now
    converts with `CP_UTF8` into a 1024-byte buffer and folds, and the enumeration
    stores that folded name (`src/sound/snd_driver_xaudio2.cpp:14,636-650,827`). The
    GUID/open path was untouched. Build `build\Release\BO1Zombies.exe` 11,607,552 B
    (2026-11-27 14:39:36), no new warning. Headless `t33-headless1.log` /
    `t33-headless3.log`: every `bo1_snd:` device line is ASCII-only, the device list
    reads `EA271U ...`, `Glosniki (Nahimic mirroring device)`,
    `Glosniki (Steam Streaming Speakers)`; the menu Apply + popup path selected Steam
    and a second `snd_restart` rescanned and reopened the same GUID
    `{39e4408b-...}` at list index 2, with `saved device ... (list 2) overrides the
    Windows default` still logged. Headed 800x600 (`build\run\t33-h4`, real input):
    `docs/shots/task33-sound-device-ascii.jpg` shows `Glosniki (Steam Streaming
    Speakers)` with no dots (before: `docs/shots/task15-audio-device.jpg` shows
    `S.uchawki (2 . GO:PODCAST)`); WM_CLOSE exit 0, no Com_ERROR/assert. A compiled
    13-case helper test also verifies all five Task 15 names byte-for-byte
    (`Sluchawki (2 - GO:PODCAST)` etc.). The GO:PODCAST and Realtek endpoints were
    not present in Windows during this verification (only three XAudio2 devices), so
    their rows are evidenced by that test, not by a new screenshot. Write-up
    `docs/task33-sound-device-names.md`; the wrong Task 15 "log artifact" sentence is
    corrected there. Non-Latin scripts still render `?` (expected).

35. **Task 35 - `onlinegame` = network session (private-match client assert)**
    (**DONE**, 2026-11-27). Spec:
    `dev/tasks/task35-onlinegame-session/task35-onlinegame-session.md`; write-up
    `docs/task35-onlinegame-session.md`.

    Fix the `com_gamemodes.cpp(52)` assert and make `onlinegame` mean "this process
    is in a network session": solo 0, online/private host 1, console-created server
    (`map`/`devmap`, incl. `Host 10 Players.bat`) 1, remote join 1, front end 0.
    Keep `xblive_privatematch` and the private/wager/basic mirror. The full change
    list, decision table and test matrix are in the task file; the post-run summary
    goes at its bottom after the `---`.

    **Result:** new idempotent `Com_GameMode_SetOnlineSession` logs
    `bo1_onlinegame: online|offline (reason)` on transitions; 1 from
    `CL_Connect_f`, `CL_Connect`, `CG_ParseServerInfo` and an unmarked console
    `map`/`devmap`, 0 from `Com_LoadFrontEnd_SP` and `CL_Disconnect` without a
    local server; a new `bo1_scripted_map` dvar (set by `G_SP_ExitLevel` and the
    empty-server reload, consumed at the top of `SV_Map_f`) keeps the current
    type for scripted maps. `CL_Disconnect` also skips while
    `cl_serverLoadingMap` is set (a listen-server map load reset the local
    client before `sv_running` and undid the devmap decision). Build
    `BO1 1ed1e7f-dirty 2026-11-27T17:10:15Z Release Win32`, exe 11,609,600 B,
    SHA-256 `7A95963430DE56A8B1155D82BA212B6EB4994623B5980ADAE9B39CEF3EF3B0DE`,
    no new warning. Headless H1-H9 cover the rows (front end 0, console map/devmap
    1, marked map 0, host+guest 1/1, private-flag host+guest 1/1 with the old
    `CA_LOADING` + `xblive_privatematch 1` sequence and no assert, guest
    disconnect 0, scripted menu solo marker 1 -> 0, empty-server reload keeps 0).
    Headed 800x600: private host+guest, `Host 10 Players` + `Join Game` on 3074,
    and solo menu start + pause + quit to the menu; JPGs `docs/shots/task35-*.jpg`.
    Not covered: server-browser/quickmatch (no backend to drive), the remote-info
    guard standalone, and the solo game over (the port's `exitlevel()` ->
    `map_rotate` path is unmarked); the 1024 rawfile limit still hits a long host
    run (Task 36).

36. **Task 36 - rawfile pool 1024 -> 2048 + two-map stress** (**DONE**, 2026-11-27).
    Spec: `dev/tasks/task36-rawfile-pool-2048/task36-rawfile-pool-2048.md`; write-up
    `docs/task36-rawfile-pool-2048.md`.

    Raised `POOLSIZE_RAWFILE` to 2048 (`src/database/db_registry.cpp:99`; the pool array
    was already `POOLSIZE_RAWFILE_MOD`, 2048, so no memory) and stressed Kino/Five and
    the `mp_array` transition with `cg_drawBudgets 2`. Build
    `BO1 91722e2-dirty 2026-11-27T18:26:55Z Release Win32`, exe 11,609,600 B, SHA-256
    `2C06E5751680848E0D37EEA52339F4A9D9DDCBB48C51E6E15DB482AF57722574`, no new warning.

    **Result:** max rawfile **1031/2048 (50.3%)** from `listassetpool 36` at the
    `mp_array` transition; overlay values Kino 674/2048, Five 672/2048, host + guest
    674/2048, `mp_array` 872/2048. Front end 659, Kino 778, Five 771, dedicated 778,
    host/guest 778/778. No `Exceeded limit` for any asset type; comfortable (< 1400), the
    pool was not raised further. Heaviest other pool `fx 387/500` on Kino (`fx 368/500`
    on Five); the `mp_array` overlay reads `image 4268/4608` yellow, 92.6% (the
    count includes hash/override entries; no pool error) and `stringtable 536/576`
    yellow. The Task 36 write-up's `4268/4096` red is a transcription error
    (4096 is the material pool); Task 37 corrects it. The `cscr_stringlist.cpp(142)`
    teardown assert (reports 193152-203647; same on `6d978c5`) and the independent
    `r_image.cpp(225)` image-list assert (new signature 195647, A/B reproduced on base
    `1ed1e7f` 200127; `data->xmodelPieces++` advances by 12 so the 7168 cap trips after
    ~598 images, only via `cg_drawFPS 2`) are pre-existing, not from this change; the
    overlay uses `cg_drawFPS 1`. JPGs `docs/shots/task36-*.jpg`; the debug-overlay
    command is in `README.md` (uncommitted, owner WIP) and the doc.

37. **Task 37 - other-pool budgets + `r_image` list fix** (**TO BE STARTED**,
    2026-11-27). Spec:
    `dev/tasks/task37-pool-budget-followups/task37-pool-budget-followups.md`.

    Task 36 changed only `POOLSIZE_RAWFILE` (1024 -> 2048); it did not fix or
    change any other pool. This task closes the four residual observations from
    the Task 36 `cg_drawBudgets 2` overlay:

    - `image`: the capture reads **4268/4608 (92.6%, yellow)**, not 4268/4096 red;
      the docs/plan/handoff number is a transcription error and is corrected here.
      340 entries free; no `Exceeded limit`; the real pool dump on Five is
      3949/4608 (85.7%), while the overlay counts entries (including overrides).
      Measure the worst case and raise 4608 -> 8192 (free; the pool array is
      already 8192) only on evidence and with the user's decision.
    - `stringtable`: 536/576 (93.1%, yellow, 40 free) at `mp_array`, 382/576 on
      Kino. `g_StringTablePool` is already 768, so 576 -> 768 is free; recommend
      it, but report first.
    - `fx`: 387/500 Kino, 368/500 Five, 415/500 `mp_array` (77-83%, white).
      Record and close; no change expected.
    - `r_image.cpp(225)`: a real decompilation bug at
      `src/gfx_d3d/r_image.cpp:101` (`data[(int)data->xmodelPieces++ + 1]` treats
      the count as a pointer and advances it by 12). It trips after ~598 images
      and blocks `cg_drawFPS 2`; A/B proven on the base `1ed1e7f` binary. Fix it,
      and reconcile `ImageList::image[7168]` with `POOLSIZE_IMAGE_MOD` (8192).

    Do not touch `POOLSIZE_RAWFILE`; the rawfile max stays 1031/2048.

40. **Task 40 - headed private-match rename to "CREATE MATCH"** (**TO BE
    STARTED**, 2026-11-28). Spec:
    `dev/tasks/task40-create-match-rename/task40-create-match-rename.md`.
    (Tasks 38 and 39 are documented in `docs/task38-console-connect-local-server.md`
    and `docs/task39-client-actor-anims-after-join.md`; they are not numbered
    in this list.)

    Run the owner's headed command (`fs_b`/`fs_h` of the agent's choice,
    `fs_cdpath` = the install, `fs_mods "kbcoop task8shots task10lobby"`), press
    any key, then drive Zombies -> Online -> Private Match with real SendInput
    key events (pattern: `%TEMP%\opencode\bo1-private-input.ps1`). Rename the
    private-match entry to `CREATE MATCH` and verify it on screen and in the
    log. The stock private lobby has no name field, so the working reading is
    a runtime UI label override (`MENU_PRIVATE_MATCH` -> `CREATE MATCH`) beside
    the other patches in `src/ui/ui_shared.cpp`; confirm the target before
    editing code. Evidence: 800x600 shots of the Online menu and the lobby plus
    the `onlinegame 1` / `xblive_privatematch 1` log lines.

41. **Task 41 - warning-free Release build + `/god` late-join 3-minute soak**
    (**TO BE STARTED**, 2026-11-28). One branch
    `task41-warning-free-build-and-god-soak` off `main` (`806c6ac`); do not stage
    the owner's uncommitted Task 40 WIP (`PLAN.md`, `dev/tasks/README.md`,
    `dev/tasks/task40-create-match-rename/`).

    **A. Build warnings.** The last full Release log
    (`%TEMP%\opencode\t36-build-1.log`) has **1360** warnings: C4244×600,
    C4359×207, C4002×108, LNK4099×100, C4305×82, C4369×56, C4273×54, C4099×43,
    C4018×40, C4101×30, C4005×24, C4056×12, C4302×2, C4477×1, LNK4075×1.
    `CMakeLists.txt:112-113` already expands `${MSVC_WARNING_DISABLES}` but the
    variable is never set. Compare each warning site with the read-only upstream
    `bo1-zombies-decompiled`: the heavy ones (`cm_trace.h` 396, `phys_local.h`
    216, `rigid_body.h`, `r_material.h`, `tomcrypt_cfg.h`, `sv_client_mp.cpp`)
    are byte-identical, as are the C4477 `%08x`/`PVOID` line
    (`win_main.cpp:2183` upstream) and the C4302 pointer-to-byte cast
    (`snd_driver_xaudio2.h:82`). Define `MSVC_WARNING_DISABLES` in
    `CMakeLists.txt` with one `/wdXXXX` per code and a comment naming the
    upstream reason: C4244/C4305/C4056 (float-double rounding — NEVER rewrite
    literals), C4359/C4369/C4099 (alignment/enum/struct-class ABI — NEVER
    change struct declarations), C4002/C4101/C4273/C4005/C4018/C4302/C4477
    (decompiler/third-party/header noise). Linker: `/ignore:4099` for prebuilt
    `libvpx.lib` without PDB; for LNK4075 remove the already-ignored
    `/INCREMENTAL` on Release/Profile instead of a blanket ignore. **Zero source
    edits** (`git diff -- src/` must be empty) — suppression changes only
    diagnostics, so no rounding, layout or game behavior can change. Changing
    compiler flags forces a full recompile; require **0 warnings** in
    `%TEMP%\opencode\t41-build.log`, exe and build banner unchanged.

    **B. Stability soak (headless smoke first, then headed).** Adapt
    `%TEMP%\opencode\t39-join.ps1` into `%TEMP%\opencode\t41-god-soak.ps1`
    (`GodWaitSec 20`, `PostConnectSec 180`; no `bo1_testclient_*` on the headed
    host). Headed host, 800x600, `+devmap zombie_pentagon`,
    `fs_mods "kbcoop task8shots task10lobby"`, `net_port 3074`,
    `sv_maxclients 10`, `bo1_expectedplayers 1`, `sv_cheats 1`. Wait for
    `bo1_waitnames: hidden` (the "waiting for players" panel is gone), wait
    **2 s**, then type literally **`/god` with the leading slash** in the
    console via SendInput (`cl_keys.cpp:519` strips the `/`); check the `]/god`
    echo. **20 s** later start a new player and send `/connect
    127.0.0.1:3074` in its console (host headed, joiner headless/log-only per
    the one-headed-client rule). After the join completes (`Server:
    zombie_pentagon`, `start_of_round n=2`, connection state 10), wait **3
    minutes**. Acceptance: god host still alive with HUD health 100, no
    `bo1_playerdamage`/`task8_hurt` health loss, no down/death, no `Com_ERROR`
    or assert, no new crash-dump folder, both processes alive, exit 0. JPGs at
    ~30/90/180 s after join. Assumption: the 3-minute survival check is for the
    god host (the joiner is not given `/god`); confirm before implementation.

    Evidence: `docs/task41-warning-free-build-and-god-soak.md`,
    `docs/shots/task41-god-soak-*.jpg` (800x600), logs under `build\run\task41-*`,
    `handoff.md` updated; one detailed commit message then push to origin.

42. **Task 42 - restore the front-end seated-player camera (camera inside the model)**
    (**TO BE STARTED**, 2026-11-28). Owner report: the headed command
    `.\BO1Zombies.exe +set fs_b "...\build\Release2" +set fs_h "...\build\Release2"
    +set fs_cdpath "...\pluto_t5_full_game"` loads, the splash takes a key and the
    main menu opens, but the view is **inside the seated player model** — looking
    down shows the feet/body sitting on the chair and the model does not move.
    Expected: the third-person interrogation-room view of the model sitting on the
    chair with its hands moving, the TV in front showing
    `ZOMBIES / SETTINGS / QUIT`, and keydown/keyup navigating those items. The
    report is identical with and without
    `+set fs_mods "kbcoop task8shots task10lobby"`, so treat this as an engine-side
    camera regression, not a mod/GSC problem.

    **Latest known-good commit: `1ed1e7f-dirty`** (Task 35 build,
    2026-11-27T17:10:15Z; the front-end frame
    `docs/shots/task35-solo-frontend.jpg` is the newest captured working view of
    that room and TV menu). An earlier good frame is
    `docs/shots/bug-frontend-black-screen-after.jpg` (`3179c0b`). The owner
    confirms the feature worked before but could not bisect the exact commit;
    `1ed1e7f` is the newest commit with direct front-end evidence. The broken exe
    used for the report is banner `BO1 806c6ac 2026-11-27T22:43:58Z Release Win32`
    in `build\Release2`.

    Leading hypothesis: the script camera entity set by `isextracam` from
    `clientscripts/frontend.csc` (`CScr_IsExtraCam`,
    `src/cgame/cg_scr_sp_client.cpp:1135`) is ignored because four sites in
    `src/cgame/cg_camera.cpp` gate it behind `zombiemode` while the SP front end
    runs with `zombiemode 0`: `CG_UpdateExtraCamMode` (:693-713),
    `CG_ExtraCam_GetViewOrigin` (:3034-3058), `CG_ExtraCamIsActive` (:3073-3095)
    and `CG_CalcFov_ExtraCam` (:2989-3012). Alternatives to rule out first: the
    idle-anim threads in `maps/frontend_anim.gsc` never start because
    `frontend_top_menu_start()` waits on `first_interstitial_go`
    (`mods/task10lobby/maps/frontend.gsc:1482`), or the chair-link path aborts at
    `g_utils_mp.cpp(982): FL_SUPPORTS_LINKTO`.

    Steps:
    1. **A/B, not a manual bisect.** Run the identical reported command against
       the archived exes `build\run\t35-solo\BO1Zombies.exe` (`1ed1e7f`),
       `build\run\t36a-solo\`, `build\run\t39f-client\` / `t39f-host\`, and
       `build\Release2\BO1Zombies.exe` (`806c6ac`). Press the key at the splash,
       take `screenshotJpeg` on each, and log `dec20_Enabled 1`,
       `bo1_openmainmenu: builtin 'main'`, view angles and `zombiemode` to place
       the break without guessing.
    2. Add a temporary `bo1_extracam:` probe (headless first) printing
       `extraCamEntity`, `zombiemode`, `CG_ExtraCamViewActive`,
       `CG_ExtraCamIsActive`, the returned `CameraMode`, view origin and FOV.
       Confirm whether the script camera is set but ignored or never set. Only
       then change code: if ignored, make the non-zombie branch honour
       `extraCamEntity != 1023` and `cameraData.extraCamFov` in the four
       `cg_camera.cpp` functions, preserving missile/MP-style-cam precedence and
       leaving the zombie-map branch intact; if never set, fix the front-end
       client-script/flag path; if an anim thread is dead, fix that path; if the
       chair-link assert fires, replace only the unsafe link.
    3. Verify headless/log-only first, then headed 800x600 with before/after JPGs:
       the default view must show the seated model from outside with hands
       animating and the TV menu in front, keyboard navigation still works, and
       looking down still shows the feet/body on the chair. Regression-check one
       zombie map load and QUIT -> main menu; no `Com_ERROR`, assert, device loss,
       exit 0.
    4. Evidence: `docs/task42-front-end-camera.md`,
       `docs/shots/task42-*.jpg` (800x600, plus `%TEMP%\opencode` copies), logs
       under `build\run\task42-*`, `handoff.md` updated; one detailed commit
       message then push to origin.

43. **Task 43 - skip the boot "Press Any Key" splash by default** (**TO BE
    STARTED**, 2026-11-28). Owner report: when the game loads it shows a
    "Press Any Key" screen; it should open the main menu immediately, with a
    cfg variable to keep the splash for anyone who wants it.

    Mechanism: the SP front end's `main.menu` `onOpen` runs
    `openMenuOnDvar "ui_skipMainLockout" 0 "main_lockout"` /
    `openMenuOnDvar "ui_skipMainLockout" 1 "main_text"`. `ui_skipMainLockout`
    is registered in `Com_Init` at `src/qcommon/common.cpp:2215` with default
    0. `Com_SPFrontEndSkipSplash()` (`:611`) sets it to 1, but only on the
    level-end paths (`Com_Shutdown` `:625`, `Com_CheckFrontEndAfterError`
    `:3439`, `Com_Error` cleanup `:3553`); boot is deliberately left at 0
    (`docs/bug-quit-main-menu.md:42-43`, `PROGRESS.md:842`).

    New dvar: **`bo1_skip_press_any_key`** (bool, default **1**, snake case
    with the `bo1_` prefix, no archive flag). Register it in
    `Com_InitDvars()` next to `bo1_zombies` (`common.cpp:2364`), i.e. before
    `config.cfg` is executed at `:2032` (`Com_StartupConfigs` ->
    `Com_ExecStartupConfigs`, which calls `Cbuf_Execute`). It is not
    auto-saved; the opt-out is one line in `players\config.cfg`:
    `set bo1_skip_press_any_key "0"` (or `+set bo1_skip_press_any_key 0` on
    the command line). **Do not use `ui_skipMainLockout` itself as the cfg
    knob**: it is registered at `:2215`, after config.cfg runs at `:2032`, so
    a `set ui_skipMainLockout 0` in cfg would be ignored.

    Code: after registering `ui_skipMainLockout` (`:2215-2216`), when
    `bo1_zombies` is enabled and this is not a dedicated server, set it from
    `bo1_skip_press_any_key->current.enabled` (1 = skip = open `main_text`
    immediately, 0 = keep the splash) with a null guard on the new dvar, and
    log one permanent `bo1_frontend:` line so headless runs can assert which
    path was taken. Leave the `Com_SPFrontEndSkipSplash()` level-end calls
    unchanged: quitting a game must still land on the main menu even when
    the boot splash is kept. MP (`bo1_zombies 0`), dedicated, and the boot
    `+connect` path (which skips the front end entirely) must be unaffected.
    Update the now-stale "boot unchanged" comments in `common.cpp:605-610`
    and `docs/bug-quit-main-menu.md:42-43` / `PROGRESS.md:842`.

    Verification (headless first, then headed): bare headless launch (no
    `+devmap`) with autoquit must log the new line, `Server: frontend`,
    `dec20_Enabled 1`, `bo1_openmainmenu: builtin 'main'`, and
    `bo1_menu: UI_SetActiveMenu(...) top 'main_text'` with no `main_lockout`,
    exit 0, no `Com_ERROR`/assert. Repeat with
    `+set bo1_skip_press_any_key 0`: the splash path stays as before
    (`ui_skipMainLockout 0`). Headed 800x600: a bare launch shows
    CAMPAIGN/MULTIPLAYER/ZOMBIES/SETTINGS/QUIT before any key press, and
    `set bo1_skip_press_any_key "0"` in config.cfg restores the splash.
    Regression-check `+devmap zombie_cod5_prototype`, QUIT -> main menu,
    a boot `+connect`, and the MP path. Evidence:
    `docs/task43-skip-press-any-key.md`, `docs/shots/task43-*.jpg` (800x600,
    plus `%TEMP%\opencode` copies), logs under `build\run\task43-*`,
    `handoff.md` updated; one detailed commit message then push to origin.

44. **Task 44 - restore mouse/keyboard input in Settings > Game (both menus)**
    (**TO BE STARTED**, 2026-11-28). Owner report: after selecting Settings and
    then Game, mouse no longer selects other options (Voice Chat, Sound, etc.)
    and a hovered option no longer turns white. Keyboard Up/Down and Enter are
    dead too; **only ESC works**. This happens in **both** the in-game pause
    menu (Esc > Settings > Game, Task 31) and the front-end TV menu
    (ZOMBIES / SETTINGS / QUIT, Task 42). No build was changed by this report.

    Shared cause candidate: both flows load a patched `options_game` menuDef.
    `UI_BO1PlayerName_PatchMenuList` patches every freshly loaded menu list,
    including the front-end `ui/menus.txt` / `ui/patch_menus.txt` and the
    in-game `ui/ingame_options.txt` (`src/ui/ui_main.cpp:4496,4520,4529`). Task 34
    made the patch build a UI-hunk **copy** of the menuDef and swap it into
    `dc->Menus` (`ui_main.cpp:4140-4151,4382-4390`), so a stale copy or leftover
    transient state is plausible. The symptom itself is the signature of the
    input guard, not a paint bug:

        // src/ui/ui_shared.cpp:4773, Menu_HandleKey
        if ((Window_GetDynamicFlags(..., &menu->window) & 0xE2000) != 0
            || Menu_ItemsAreAnimating(localClientNum, dc, menu))
            return;                       // all keys ignored

    The hover handler has the same `Menu_ItemsAreAnimating` guard and an early
    return for a 3D menu / missing visible flag (`ui_shared.cpp:7544-7556`).
    ESC still works because `UI_KeyEvent_CancelButtonPressed` closes all menus
    before `Menu_HandleKey` is reached (`ui_main.cpp:3680-3681`). Because the
    keyboard dies as well, `UI_IsFocusedMenu3D` mouse routing
    (`cl_input_mp.cpp:96-126`) is a secondary theory only: a 3D menu still
    accepts translated keys. Also check `ui_ignoreMousePos` /
    `ui_prevTextEntryBox` (`ui_shared.cpp:4596-4647`, `ui_main_mp.cpp:113-124`),
    which can strand Up/Down between text entries.

    Steps:
    1. Reproduce both flows in a headed 800x600 client with automated input
       (no user needed): splash key > SETTINGS > GAME on the front end; Esc >
       Settings > Game on `zombie_cod5_prototype`. Save the broken frames first.
    2. **Headless diagnosis before any code change**, using the existing probes:
       `bo1_openmenu options_game`, `bo1_uimouse stack` (prints each open
       menu's `ui3dWindowId`, `dyn 0x…`, `static 0x…`, `animating` —
       `src/win32/win_main.cpp:1914-1936`), `bo1_uimouse moveitem options_game
       <index>` + `bo1_uimouse state`, `bo1_uikey 154/155/13` (Up/Down/Enter),
       `bo1_itemkey`, `bo1_menudump "options_game"` and
       `bo1_playername_focus`. Identify which guard fires and which
       `options_game` instance is focused vs painted.
    3. **A/B to prove causality:** rerun with `bo1_playername_menu 0` (drops the
       row and the menuDef copy without a rebuild) and, if still ambiguous,
       against the archived known-good `build\run\t35-solo\BO1Zombies.exe`
       (`1ed1e7f-dirty`). If the toggle clears it, fix
       `UI_BO1PlayerName_PatchMenu`; otherwise fix the guard or whatever sets
       its stale state, independent of the name row.
    4. Minimal fix chosen by the log: clear transient window flags
       (`0xE2000`, `0x20000`, `0x80000`) and any `animInfo->animating` when the
       copy is installed, and make focus/stack/paint use one menuDef instance;
       or clear a stale focused/animating menu when `options_game` opens (next
       to the existing stale-focus cleanup in `Menus_Open`,
       `ui_shared.cpp:4412-4418`); or reset `ui_ignoreMousePos` / give the new
       field `maxCharsGotoNext` if the entry-box path strands the cursor.
       Keep the Player Name row and the `bo1_playername_menu 0` fallback; no
       fastfile rebuild and no change to the name/userinfo path.
    5. Verify headless first, then headed 800x600 in **both** flows: hovering a
       Sound / Voice Chat option turns it white, a mouse click and Up/Down/
       Enter switch tabs, ESC exits, no `Com_ERROR`/assert, exit 0. Evidence:
       `docs/task44-settings-game-input.md`, `docs/shots/task44-*.jpg` (800x600,
       plus `%TEMP%\opencode` copies), logs under `build\run\task44-*`,
       `handoff.md` updated; one detailed commit message then push to origin.

45. **Task 45 - shorten and reposition the front-end version text** (**TO BE
    STARTED**, 2026-11-28). Owner report: on the front-end menus (ZOMBIES ->
    ONLINE -> PRIVATE MATCH and the lobby below it) a **blue build line** is
    drawn across the bottom of the screen. It is too long (clipped at the left
    edge, runs almost to the right edge) and overlaps the bottom menu buttons.
    Owner wants it (1) **centered**, (2) **shortened**, and (3) **moved a bit
    lower** so it clears the PRIVATE MATCH button.

    **Where it comes from:** the line is the `version` dvar, built in
    `src/qcommon/common.cpp:2103-2115`. The zombies branch (`:2104-2113`)
    currently sets it to
    `Call of Duty Singleplayer - Ship COD_T5_S SP build 7.0.152 CL(966072) CODPCAB-V64 CEG Thu Sep 01 16:06:17 2011 win-x86 | port build BO1 <sha> <UTC> <config> <arch>`.
    The `7.0.152 ...` part is a hardcoded retail SP identity at `:2109-2110`;
    the `| port build ...` tail is appended by Task 16c through
    `Com_GetBO1BuildInfo()` (`src/universal/com_buildinfo.cpp:65-72`).
    It is drawn by a menu text item whose `dvar` is `version`; the generic
    renderer resolves it at `src/ui/ui_shared.cpp:10504-10509`
    (`Dvar_GetVariantString(item->dvar)`), with position/alignment from the
    compiled menu asset. Visibility is controlled by the stock menu-script
    dvar `ui_version_show` (`main_text`/`main_sp` set 0, `ingameoptions` sets
    1, `menu_xboxlive` leaves it on) — no C++ registration exists for it.
    `docs/task16c-build-info.md:113` confirms nothing parses `version` for
    protocol/version checks, so changing its text is display-only.

    Owner's exact replacement (drop the `Call of Duty Singleplayer - Ship `
    prefix, the ` CODPCAB-V64 CEG Thu Sep 01 16:06:17 2011` machine/time and
    the ` win-x86` suffix):

        COD_T5_S SP build 7.0.152 CL(966072) | port build BO1 <sha> <UTC> <config> <arch>

    Steps:
    1. **Discover the exact menu item first (no code change).** Headless run
       with `+set bo1_menudump "*"` and grep the log for `dvar 'version'`
       (the dumper in `src/win32/win_main.cpp:735-789` prints each item's
       menu name, index, rect, style, dvar and text). Record the owning menu,
       item index, `rect x/y/w/h`, `horzAlign`/`vertAlign`,
       `textAlignMode`/`textalignx`/`textaligny`, `textscale`, `foreColor`,
       and which front-end menus contain it. Capture a before JPG at 800x600
       of ZOMBIES -> ONLINE -> PRIVATE MATCH.
    2. **Shorten the string.** Edit only the zombies branch at
       `src/qcommon/common.cpp:2108-2112`:

           Com_sprintf(spBuildVersion, sizeof(spBuildVersion), "%s.%s.%d CL(%d)", "7", "0", 152, 966072);
           Dvar_SetString((dvar_s *)version, va("%s build %s | port build %s", "COD_T5_S SP",
               spBuildVersion, Com_GetBO1BuildInfo()));

       Leave the MP branch (`:2115`), `Com_GetBuildVersion()`, `bo1_version`,
       `bo1_buildinfo` and the window title untouched: full build identity
       stays in logs/crash reports. Do **not** add a separate short dvar —
       the shortened `version` is what the item already reads.
    3. **Center it and move it lower.** Centering/shortening alone does not
       fix the overlap, so patch the loaded menuDef at runtime following the
       proven Task 31/32 approach (this T5 toolchain cannot unlink menu
       assets). Add `UI_BO1VersionText_PatchMenus` in `src/ui/ui_main.cpp`,
       called from the existing menu-load patch point, and apply it to both
       `UI_GetInfo(0)->uiDC` and `cgDC`: for every item whose `dvar` is
       `version`, set a full-width centered rect / `textAlignMode` and
       increase `rect.y`/`textaligny` by a measured delta (~16-24 virtual
       units) so the line clears the bottom buttons. Guard with a
       `bo1_version_ui` dvar (default 1) and add a `bo1_versionui_dump`
       diagnostic line for headless assertions.
    4. **Doc fix.** Update `docs/task16c-build-info.md:111-112` and `:117-118`:
       they still quote the old long `version` example and the "Press Any Key"
       full-line JPG note; make them match the new shorter value.
    5. **Verify headless first, then headed 800x600.** Headless: `version`
       prints exactly the owner's string, `bo1_version` / `bo1_buildinfo`
       unchanged, dump shows the centered/lowered rect, exit 0, no
       `Com_ERROR`/assert. Headed: drive ZOMBIES -> ONLINE -> PRIVATE MATCH
       with automated real input; JPGs must show the short line centered
       below the buttons, menu navigation unaffected.

    Evidence: `docs/task45-version-text-ui.md`, `docs/shots/task45-*.jpg`
    (800x600, plus `%TEMP%\opencode` copies), logs under `build\run\task45-*`,
    `handoff.md` updated; one detailed commit message then push to origin.

46. **Task 46 - "left the game" message must show the current player name**
    (**TO BE STARTED**, 2026-11-28). Owner report: when a player disconnects
    the game message reads `Unknown Soldier <n> left the game` instead of the
    nickname that player used. It must show the player's current name in both
    cases: a name set once at connect (`+set name`, config, Steam persona) and
    a name changed during gameplay (pause-menu Player Name row, console
    `set name`).

    **Where the message comes from:** `SV_DropClient`
    (`src/client_mp/sv_client_mp.cpp:1225-1361`) copies
    `Com_DisplayName(drop->name, drop->clanAbbrev, 3)` into
    `droppedClientName` (`:1269`) and broadcasts `EXE_LEFTGAME` as server
    command `0x65`/`'e'` (`:1316-1343`); the client renders it as a game
    message (`CG_GameMessage`, `cgame_mp/cg_servercmds_mp.cpp:1086-1091`).
    Zombies can also emit the same message from GSC via
    `GScrSP_reportclientdisconnected`
    (`game_sp/g_scr_sp_players_x1.cpp:744-750`), which takes the name from
    script. `client_t->name` is kept in sync with the `name` userinfo by
    `SV_UserinfoChanged` (`:2402-2448`), and the Tab board / overhead read the
    same userinfo through `ClientUserinfoChanged`
    (`client_mp/g_client_mp.cpp:275-327`), so the in-game name and the drop
    name normally agree.

    **Root cause:** a rename can still be pending at disconnect.
    `CL_CheckUserinfo` (`src/client_mp/cl_main_mp.cpp:3413-3427`) only sends
    the reliable `userinfo` command when `!cl_paused &&
    !UI_BO1PlayerName_IsEditing()`; Task 31/34 made `Com_Frame` hold the
    userinfo bit while paused so a commit in Esc > Game is deferred until
    unpause. `CL_Disconnect` (`:1328-1409`) queues the reliable `disconnect`
    command at `:1405` **without flushing that bit**, so the server drops the
    client with its connect-time name (the refused default becomes
    `Unknown Soldier <n>` through `SV_ValidateName`) and builds `EXE_LEFTGAME`
    from that stale value.

    **Fix:** in `CL_Disconnect`, before adding `disconnect`, flush a pending
    userinfo change: when `dvar_modifiedFlags & 2` is set, queue
    `userinfo "<Dvar_InfoString(localClientNum, 2)>"` and clear the bit, using
    the same shape as `CL_CheckUserinfo` (reliable ordering guarantees the
    name arrives before the drop). Leave the guards in `CL_CheckUserinfo`
    unchanged. No GSC/fastfile change: both emitters read the server name,
    which is current once the flush runs. Only if the headless check shows
    the GSC emitter still carries a stale name, make `SV_DropClient` prefer
    `level.clients[clientNum].sess.cs.name` captured before `SV_FreeClient`
    clears it (`:1296`, `g_client_mp.cpp:820`).

    **Verification (headless first, then headed):** listen host + guest,
    three cases - (A) guest connects with a nick and never renames; (B) guest
    renames in the pause menu and quits without unpausing; (C) guest renames,
    unpauses, then quits. Assert the server log `N:<name> EXE_DISCONNECTED`
    and the in-game game message show the current name in all three, no
    duplicate `userinfo`, no `EXE_CANNOTUSENAME`, exit 0, no assert. Headed
    800x600: change the name in the Game tab, quit straight to menu, capture
    the host's "X left the game" frame. Evidence:
    `docs/task46-disconnect-name.md`, `docs/shots/task46-*.jpg` (800x600,
    plus `%TEMP%\opencode` copies), logs under `build\run\task46-*`,
    `handoff.md` updated; one detailed commit message then push to origin.

47. **Task 47 - rare "zombie anim is STILL" on host and joined client**
    (**TO BE STARTED**, 2026-11-28). Owner report: rarely a zombie's animation
    freezes in place, observed on both the listen-server host and the joined
    client. Follow-up to Task 23 (`c5422d5b`: a pure client builds the full
    860-node `generic_human` tree) and Task 39 (`3ab4d31`: actor trees built on
    freed front-end memory, script-mover index assert). Fix it on the current
    tree at the current 24-live cap: do NOT change `zombie_ai_limit`,
    `bo1_mod_maxactors`, `mods/spawnrate` or `mods/horde` defaults here (Task 13
    deliberately kept the retail 24 cap).

    **Leading hypotheses (prove before changing anything):**
    1. Anim-command pool exhaustion. `G_StoreAnimCommand`
       (`src/game_sp/g_anim_commands_sp.cpp:202-261`) uses a 1024-slot ring
       (`commands[1025]`, `commandAnimHashes[1025]`, `references[1025]`,
       `deferred[32][1025]` at `:32-37`). When no slot is free it logs
       `G_StoreAnimCommand: T-Pose potential. No available animation slots`
       (`:260`) and returns `-1`; callers still apply XAnim with `cmdIndex = -1`
       (`src/game_sp/g_scr_sp_anim.cpp:109,209`, `src/game/actor_scripted.cpp`),
       so the server pose can stick and no command reaches the client.
       Clear/knob slots stay protected until every client acknowledges
       (`AcknowledgedTime` `:64`, `G_AnimCmdRefCount` `:74`) and are deferred
       when the entity is out of a client's snapshot
       (`SV_SP_WriteAnimCommands:475-493`), so 24 live zombies plus a slow/late
       ack can fill the ring.
    2. Client-side drops: an unresolved name hash (`553455173` is already known
       to be in neither tree), `ResolveAnimHash` returning 0
       (`src/cgame_mp/cg_anim_commands.cpp:54-94`), the type-5 `anim == root`
       guard (`:242`), an index-encoded non-leaf landing on a leaf (`:228`),
       the `parsed.count == 1024` overflow (`:318`) or the 4096 ring (`:39`).
    3. Task 39's remaining static cases: a zombie script mover with
       `animtreeIndex` gets no tree on a network client; a non-zero dog-tree
       index is unresolved.
    4. Tree/asset validity after join (`CG_SP_GetActorAnimsForClient`) or the
       6000-xanim cap.

    **Steps:**
    1. Build current `main`; record banner/exe hash; re-run the Task 23 control
       (`bo1_animtree_preload 0/1`: 824 -> 860 nodes, `resolved=37/37`).
    2. Headless first: dedicated/listen host + pure client on loopback, private
       desktops, separate `fs_h`, `bo1_expectedplayers 1`, `bo1_measure 1`,
       `bo1_measure_animents 1`; confirm a clean baseline (no T-Pose log, no
       `not in this tree`, no assert).
    3. Headed reproduction (the owner's flow): adapt
       `%TEMP%\opencode\t39-join.ps1` into
       `%TEMP%\opencode\t47-god-anim-soak.ps1`. Host 800x600,
       `+devmap zombie_pentagon`, `fs_mods "kbcoop task8shots task10lobby"`,
       `net_port 3074`, `sv_maxclients 10`, `bo1_expectedplayers 1`,
       `sv_cheats 1`; wait for `bo1_waitnames: hidden`, +2 s, type literal
       `/god` via SendInput and check the `]/god` echo; +20 s start a client
       and send `/connect 127.0.0.1:3074` in its console (client log-only per
       the one-headed-client rule). Soak **at least 3 minutes** into round 2+
       with the AI cap reached, sampling every 250 ms.
    4. Instrument both ends under `bo1_measure` (temporary probes, dvar-gated
       or removed before commit): server in-use/protected/free command counts,
       each `G_StoreAnimCommand` failure with entnum/eType/anim name, deferred
       counts per client, per-entity weighted leaves; client tree pointer/size,
       every skipped command with reason, `bo1_anim_snapshot` read/replay/
       watermark. On a freeze, dump that entity's server and client anim name /
       weight / time and last N commands, aligned on server time. Compare both
       ends to localize which side drops the command.
    5. Minimal fix for the confirmed cause. If the pool exhausts, raise all four
       server arrays together and the **matching client caps**
       (`SnapshotCommands.commands/hashes/done[1024]`, the `parsed.count == 1024`
       check and `ring[4096]` in `src/cgame_mp/cg_anim_commands.cpp:28-41`);
       `AnimCommand.index` is not written to the wire
       (`src/qcommon/msg_anim_commands.cpp`) and the save record stays 44 bytes,
       so wire/save layouts are unchanged. Keep a permanent headroom diagnostic.
    6. Verify headless first (including a forced-stress variant if exhaustion is
       confirmed: many zombies, multiple rounds, delayed client ack), then
       headed 800x600 with `/god` + join + 3-minute soak. Assert the freeze is
       gone, `resolved=37/37`, no `T-Pose potential`, no `not in this tree`, no
       assert/`Com_ERROR`/new crash folder, exit 0. JPGs at ~30/90/180 s after
       join.
    7. **Durable notes for the later more-zombies work:** the docs must record
       the exact symptom, conditions, root cause (`file:line` + log lines), fix,
       before/after numbers, JPG paths and limitations ("the pool is bigger,
       not infinite"). Append a caveat to
       `todos/feature/zombie-live-cap-and-actor-pool.md` (REFERENCE ONLY - do
       not change any `bo1_mod_maxactors`/`spawnrate`/`horde` default and do not
       promote the item): raising the live-AI cap increases anim-command
       traffic and can fail with frozen anims when the pool exhausts; measure
       headroom at 28/32/48/60 live with the new probe before raising the cap.
       Put short pointers in `handoff.md`, `PROGRESS.md` and this entry.

    Evidence: `docs/task47-zombie-anim-still.md`, `docs/shots/task47-*.jpg`
    (800x600, plus `%TEMP%\opencode` copies), logs under `build\run\task47-*`,
    `handoff.md` and `PROGRESS.md` updated; one detailed commit message then
    push to origin.

48. **Task 48 - zombie game over: scoreboard, "Press R to restart", same-map
    restart, no next map** (**TO BE STARTED**, 2026-11-28). Owner report: after a
    zombie map is game over the scoreboard shows, but the ported game-over path
    waits ~5 s and then runs the MP rotation into `mp_array` (a "next map").
    Wanted: scoreboard, a ~3 s wait, then the "Press R to restart" hint; R
    restarts the SAME map with the same settings and **no next map is ever
    executed** (the private match lobby has only one game). Must work in zombie
    solo and zombie online (private match co-op), and be future-proof for a
    dedicated server, including a server with no players where a joining player
    sees the scoreboard + hint and R starts the game.

    **Confirmed decisions (owner, 2026-11-28):** wait for R indefinitely
    (suppress the auto-restart); hint-delay dvar default **3000 ms** (not 5000);
    keep the existing text `"Press R to restart"`; `bo1_mod_quickrestart`
    **default on**; implement and verify the dedicated-server case (a real
    dedicated path exists: `+set dedicated 1` / `tools/headless.ps1` without
    `-Client`). `bo1_expectedplayers` defaults to **1**
    (`src/qcommon/common.cpp:2377`), so one joining player is enough to see the
    hint and restart.

    **Current code (read-only findings):**
    - `src/cgame/cg_sp_hud.cpp:1206-1238` `CG_SP_DrawIntermission` already draws
      the scoreboard and the hint, but only when `bo1_mod_quickrestart` is
      enabled (dvar defaults off; only `tools/mod-launcher.hta:135,194` sets it).
      Called from `src/cgame_mp/cg_draw_mp.cpp:451-461` on `pm_type == 5`;
      shown immediately, no delay gate.
    - `src/client/cl_keys.cpp:1845-1857,2153-2154` routes a `+reload` key after
      game over to `SP_QuickRestart`.
    - `src/game_sp/g_sp_loadgame.cpp:363-427`: `SP_QuickRestart` checks dvar +
      `G_SP_IsSPLevel()` (true for every zombie level, dedicated/online included,
      `src/qcommon/common.cpp:365-370`) + `sv_running` + game over (`g_reloading`
      or any client `pm_type 5`), then `SP_LoadGameContinue_f` ->
      `SP_TemporaryReloadMap` (`:101-141`) -> `fast_restart` (same map, keeps
      zones) or `devmap/map` if `bo1_restart_full 1`. `bo1_quickrestart` is
      registered local-only, so R on a pure client is not server-authoritative.
    - `src/game_sp/g_scr_sp_players.cpp:44-69` `missionfailed` sets
      `g_deathDelay` 4000 + 1000 = ~5000 ms;
      `src/game_sp/g_sp_level_exit.cpp:117-121` fires `loadgame_continue` ->
      same-map auto-restart.
    - `src/game_mp/g_main_mp.cpp:2723-2734` `ExitLevel` (GSC `end_game` ->
      `exitlevel()`) queues `map_rotate`; `src/server_mp/sv_ccmds_mp.cpp:515-639`
      `SV_MapRotate_f` uses playlist rotation -> `map mp_array` (MP team
      select). This is the unwanted "next map".
    - `src/server_mp/sv_ccmds_mp.cpp:245-246` shows the client+server command
      registration pattern (`fast_restart`) used to forward R to the server.

    **Steps:**
    1. Default `bo1_mod_quickrestart` on (`g_sp_loadgame.cpp:367`), still gated
       to zombies, dvar can disable it. Keep the hint text unchanged.
    2. Suppress both auto-transitions in zombie game-over state:
       `G_SP_CheckLevelExit` (`g_sp_level_exit.cpp:117-121`) does not queue
       `loadgame_continue` from `g_spLevelExit.loadGameTime` (clear the deadline,
       log); `ExitLevel` (`g_main_mp.cpp:2723`) skips
       `Cbuf_AddText("map_rotate")` and the `CON_CONNECTING` loop and logs
       `waiting for R (no map_rotate)`; backstop in `SV_MapRotate_f`
       (`sv_ccmds_mp.cpp:515`) logs and returns before playlist logic. No
       `mp_array` at game over. Reject "set `sv_mapRotation` to the current
       map": that auto-restarts and the hint would never be seen.
    3. Add dvar `bo1_gameover_hint_delay_ms` default **3000**; in
       `CG_SP_DrawIntermission` latch the first intermission frame per local
       client and draw the hint only after the delay (scoreboard from frame 0).
    4. Make R server-authoritative: register `bo1_quickrestart` as a server
       command (same pattern as `fast_restart`, `sv_ccmds_mp.cpp:245-246`) and
       change `CL_ModQuickRestartKey` (`cl_keys.cpp:1847`) to forward the request
       to the server instead of running client-local `SP_LoadGameContinue_f`
       with its `Dvar_ResetDvars`/`cl_paused` side effects. Same map, same
       settings.
    5. Dedicated server: keep the server loaded in intermission; verify a late
       joiner. kbcoop calls `spawnSpectator()` for a joiner after
       `level.kbcoop_started` (`mods/kbcoop/maps/kbcoop/_kbcoop.gsc:56-74`), so
       they may not be `pm_type 5` and would miss the screen; first try to put
       them into intermission server-side, and if that is not clean, network a
       "game over" flag to clients (reliable server command handled in
       `src/cgame_mp/cg_servercmds_mp.cpp`) and let `CG_Draw2DInternal` draw the
       intermission when `pm_type == 5 || gameOverFlag`, initializing the score
       fade for that case. With `bo1_expectedplayers 1` one joined player sees
       the hint and R starts the game for everyone.

    **Verification (headless first, then headed 800x600):** solo, 2p host+pure
    client, and dedicated+client. Force game over with the existing replay/
    `missionfailed` probe or a new diagnostic `bo1_gameover_force 1`. Assert in
    logs: no `map_rotate`/`map mp_array`, the "waiting for R" lines, hint only
    after 3000 ms, R -> `bo1_quickrestart: restarting <map>` -> `fast_restart` ->
    `Server: <same map>` -> `start_of_round rn=1`. Dedicated case: game over with
    zero players -> one client joins -> scoreboard + hint -> R restarts for all.
    Headed JPGs: scoreboard before the hint, hint visible after 3 s, round 1
    after R, and no MP team-select screen. Incremental Release build; record
    banner and check for new warnings.

    Evidence: `docs/task48-gameover-r-restart.md`, `docs/shots/task48-*.jpg`
    (800x600, plus `%TEMP%\opencode` copies), logs under `build\run\task48-*`,
    `handoff.md` and `PROGRESS.md` updated; one detailed commit message then
    push to origin.

49. **Task 49 - loading screen: keep `MENU_INTEL` header, fix the black background**
    (**TO BE STARTED**, 2026-11-28). Owner report: during a zombie map load the
    screen shows the raw key `MENU_INTEL` as the header, often over a black
    background. The owner confirmed the header text should stay **exactly
    `MENU_INTEL`** (underscore included) — this is not a request to translate or
    rename it — and that the black background is the bug to fix.

    Root cause: `UI_DrawMapLevelshot` (`src/ui/ui_main.cpp:3838-3889`) opens and
    paints the stock MP `connect` menu during `CA_LOADING`. Its header item uses
    the localize reference `MENU_INTEL`, which the SP/zombie zones do not have,
    so `SEH_SafeTranslateString` returns the key verbatim
    (`src/stringed/stringed_hooks.cpp:175-188`). `db_registry.cpp:1429-1436`
    already stops the render thread waiting for that missing localize asset
    (it deadlocked with the database thread), which is why the raw key is stable
    today. The black background has two possible sources: (a)
    `UI_SetLoadingScreenMaterial` (`src/ui/ui_shared.cpp:11340-11354`) resolves
    `loadscreen_<map>` once at load start, and the connect menu's type-7 art
    item (`src/ui/ui_shared.cpp:8631-8648`) draws nothing when that lookup gives
    a default/stub, leaving the `SCR_ClearScreen()` black
    (`src/client_mp/cl_scrn_mp.cpp:1004-1013`); (b) a genuine black gap after
    fastfile progress ends and before the first cgame/world frame — mainline
    Task 14b draws only the names panel over it
    (`docs/task14b-waiting-list.md:17-32`).

    Steps:
    1. Reproduce headless first, then headed 800x600: `+devmap
       zombie_cod5_prototype` plus one DLC map. Use `loc_warnings 1` and
       `bo1_menudump connect` to confirm the header item's raw reference, and
       log `sharedUiInfo.loadingScreen`'s material name/default state per
       `CA_LOADING` frame. Record `loading screen still art for ...`, the
       loading-video lines and `bo1_waitnames` so each black interval is
       classified before any code change.
    2. Pin the header: in `SE_GetString_FastFile` / `SEH_SafeTranslateString`
       return the literal `"MENU_INTEL"` for that reference **before** the DB
       lookup. Guard with `bo1_loading_header` (default 1) and one
       `bo1_loadingheader:` diagnostic line. This keeps the exact requested
       text even if a zone later supplies a translation, and avoids the
       deadlock-prone missing-asset wait. No menu-asset mutation, no fastfile
       rebuild, no MP comparison run.
    3. Fix the background: make `UI_SetLoadingScreenMaterial` remember the
       requested map and retry `loadscreen_<map>` each loading frame (from
       `UI_DrawMapLevelshot` / `Com_UpdateLevelBriefingMaterial`) until a real
       material is found, using the same missing-material test as
       `Com_IsMissingMaterial` (`src/qcommon/common.cpp:2979-2985`); log
       `bo1_loadscreen: <map> resolved ...`. If a map genuinely has no loading
       art, keep black only there and show a short status line so the wait is
       explained. If it is only the post-progress gap, keep a header/status
       visible. Do not merge the heavy `task14-loading-screen` branch.
    4. Verify headless first, then headed 800x600 with automated input:
       header prints `MENU_INTEL` exactly, no `WARNING: Could not translate`,
       `loadscreen_<map>` resolves on Nacht and a DLC map, 1p/2p/10p, exit 0,
       no `Com_ERROR`/assert. Headed JPGs of the loading frame (header + art)
       and the first game frame; no black-only frame where art should be and
       no black frame between the last loading frame and the game.
       Regression: MP path (`bo1_zombies 0`), front end, QUIT -> main menu,
       one scripted map load; no device loss.

    Evidence: `docs/task49-loading-header-background.md`,
    `docs/shots/task49-*.jpg` (800x600, plus `%TEMP%\opencode` copies), logs
    under `build\run\task49-*`, `handoff.md` updated; one detailed commit
    message then push to origin.

50. **Task 50 - configurable zombie budget and live cap (players x 6)**
    (**ON HOLD / TO BE STARTED**, 2026-11-28). Owner report: 1p/2p/4p show
    more zombies as the group grows, but 8p looks like 4p; the amount must
    scale to 10 (and later 12). Decision: this is the **simultaneous alive
    cap** (`level.zombie_ai_limit` / `SetAILimit`, retail **24** at every
    player count), not the round budget, which already scales (10p r6 = 88,
    `docs/task13-scaling.md:70-106`). `todos/feature/zombie-live-cap-and-actor-pool.md`
    is the reference note; this entry promotes it. **Parked: do not start
    without an explicit unhold from the owner.** No code, mod, config or
    runner default may change because of this entry.

    **Hard dependency: Task 47 (rare "zombie anim is STILL") must be DONE
    first.** Raising the live cap increases anim-command traffic; Task 47 owns
    the 1024-slot server ring (`src/game_sp/g_anim_commands_sp.cpp:32-37,
    202-261`) and the matching client caps (`src/cgame_mp/cg_anim_commands.cpp:
    28-41`) plus the headroom probe. This task consumes that probe; it does
    not raise anim arrays itself and must not change `zombie_ai_limit` or
    `bo1_mod_maxactors` before Task 47's numbers exist.

    Target rule (owner-approved): `live cap = players.size * zm10_live_per_player`,
    default `6` -> 1p **6**, 2p **12**, 4p **24**, 6p **36**, 8p **48**,
    10p **60**, 12p **72** (72 is the 12p value, not 10p). Keep
    `bo1_mod_maxactors` = cap + specials reserve (32/32/32/48/64/80/96 for
    those counts), set before map load on the host **and every client**: above
    32 the actor wire widths change (5/6 -> 8/8 bits,
    `src/game_mp/actor_mp.h:14-17`), so a mismatch desyncs actor messages.
    `bo1_mod_netents` stays 0 with clients (client side not ported,
    `src/game_mp/g_main_mp.cpp:761-765`). Keep 8+ spare slots for dogs/monkey/
    thief (`src/game/actor_spawner.cpp:124-131,180-195`). At 1-3p the cap
    rarely binds early, so high rounds must be checked (`horde_start_round`,
    `mods/task13scale`).

    Both knobs go behind dvars in a new stacked `fs_mods` mod (no engine
    change). Live cap: a 0.5 s watcher sets `level.zombie_ai_limit` and calls
    `SetAILimit`, as in `mods/horde/maps/horde/_horde.gsc:633-660` and
    `mods/spawnrate/maps/spawnrate/_spawnrate.gsc:271-307`. Round budget:
    `zm10_budget_base` / `zm10_budget_per_player` write
    `level.zombie_vars["zombie_max_ai"]` / `["zombie_ai_per_player"]` before
    the budget is computed; confirm the live hook at `_zombiemode.gsc:
    3141-3175` (wrap `level.round_spawn_func` as horde does at `_horde.gsc:514`,
    or `level.zombie_total_set_func`). The retail formula is reproduced at
    `mods/task13scale/maps/task13scale/_task13scale.gsc:142-167`:
    `max = zombie_max_ai + (n-1)*zombie_ai_per_player*multiplier`, float
    `multiplier = max(1, rn/5)` (x `rn*0.15` at rn>=10), r1-r5 factors
    0.25/0.3/0.5/0.7/0.9, then `int()`. Setting base 6 / per 6 gives exactly
    `n*6` for n>=2, but the n==1 branch yields 9 -- accept or override it
    explicitly.

    Dvars (defaults reproduce today's round budget; only the live-cap mode
    is new):

    | dvar | default | effect |
    |---|---|---|
    | `zm10_live_cap_mode` | 1 | 0 = retail 24; 1 = `max(zm10_live_min, players.size * zm10_live_per_player)` |
    | `zm10_live_per_player` | 6 | multiplier for the live cap |
    | `zm10_live_min` | 0 | floor; 0 gives 6/12/24/36/48/60/72 |
    | `zm10_reserve` | 8 | slots kept for specials; cap clamped to `bo1_mod_maxactors - reserve` |
    | `zm10_budget_mode` | 0 | 0 = current retail formula; 1 = `players*6` max with retail round factors; 2 = `players*6` flat |
    | `zm10_budget_base` | 24 | writes `zombie_max_ai` |
    | `zm10_budget_per_player` | 6 | writes `zombie_ai_per_player` |
    | `zm10_budget_flat` | 0 | 1 skips the r1-r5 round factors |

    One permanent diagnostic line per round and per cap change:
    `zm10: n=<players> mode=<..> cap=<n> engine=<maxactors> reserve=<n>
    budget=<n> zt=<n> ec=<n>`.

    Headless test recipe (owner-specified): launch 10 headless clients on
    `zombie_cod5_prototype` with `sv_maxclients 10`, `com_maxclients 10`,
    `bo1_expectedplayers 10`, `devmap`, mods
    `kbcoop,task8shots,task13scale,zinfo`, `bo1_mod_svprof 1`. After joining,
    wait for the waiting-for-players panel to hide (`bo1_waitnames: hidden`),
    wait **1 s**, then send the literal console command **`/god`** to each of
    the 10 clients (`bo1_clientCommands "/god"`). Every console command must
    start with `/`: without it the console sends the text as chat
    (`mods/horde/README.md:46`). `sv_cheats` defaults to 1 here, so the cheat
    is allowed -- verify `GAME_GODMODE_ON` / `isgodmode` per player, do not
    assume. Send `+back` pulses every ~20 s so `g_inactivity 120` does not
    kick idle clients (Task 13 harness finding; god mode does not reset it).
    Drive rounds 1/3/6/10 with `task13scale`; log `task13_round` (`budget`,
    `zt`, `ec`, `ai_limit`, `max_ai`, `per`), `zinfo` alive/left,
    `BO1_SVPROF` (`snap_ents`, `snap_bytes`, frame mean/max), and grep for
    `Exceeded limit`, `Com_ERROR:`, asserts, `BO1_SNAPFULL`,
    `code_warning_bandwidthlimited`, refused spawns and stalled rounds. Do
    **not** set `bo1_crash_dump_dir`: leave it empty so any crash writes to
    `C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps\<YYYYMMDD-HHMMSS>-<shortsha>[-dirty]-<client|server>\crash-report.zip`
    (`src/win32/win_crashdump.cpp:2507-2518,2561,3163`). After every run,
    list that folder for new report directories, copy each
    `crash-report.zip` to `%TEMP%\opencode\task50-crash\` for review, and
    record the original paths in the write-up. Do not delete anything from
    the crashdumps root (retention may prune older folders on its own,
    `bo1_crash_keep_reports 20` / `bo1_crash_keep_mb 2048`). At every cap
    step, use Task 47's probe to record server in-use/protected/free
    anim-command counts, any `G_StoreAnimCommand: T-Pose potential. No
    available animation slots`, deferred counts, client skipped commands and
    `resolved=37/37`; stop if the ring fills or an anim freezes and go back
    to Task 47. Headless first, then headed 800x600 if promoted.

    Step ladder: (1) Task 47 DONE with baseline headroom at 24 live;
    (2) `zm10_live_cap_mode 0` baseline 24 at 4/8/10p; (3) mode 1 at 4p ->
    6p 36 -> 8p 48 -> 10p 60 with matching `bo1_mod_maxactors` on host +
    all clients; (4) `zm10_budget_mode 1` and `2`, compare `zt+ec` to the
    expected table; (5) Five/Ascension/Kino with specials reserve; (6) only
    then 12p: `sv_maxclients/com_maxclients/bo1_expectedplayers 12`, lobby
    rows 10 -> 12 (`src/win32/win_main.cpp:2099,2129`), Tab 12-row layout
    (`src/cgame/cg_sp_hud.cpp:1045-1046`; 10 rows already fit tightly). Stop
    and report at any `Exceeded limit`, assert, anim freeze/T-Pose log,
    bandwidth warning, snapshot trim or dvar mismatch. No blind pool raises:
    Task 36's rawfile 1024 -> 2048 left residual work (Task 37), which must
    not be duplicated here.

    Evidence when unheld: `docs/task50-zombie-scale-dvars.md`,
    `docs/shots/task50-*.jpg` (800x600, plus `%TEMP%\opencode` copies), logs
    under `build\run\task50-*`, task spec under
    `dev/tasks/task50-zombie-scale-dvars/`, `handoff.md` and `PROGRESS.md`
    updated; one detailed commit message then push to origin. Branch:
    `task50-zombie-scale-dvars` off `main`.

## Dedicated server (earlier plan — superseded by Task 11)

Server box runs the exe in `bo1_headless` **dedicated** mode (no player on the server
machine) with the same `+set` line — pattern from `tools/headless.ps1` without
`-Client`. Clients connect as in Task 2.

## Known risks

- Retail `_zombiemode.gsc` assumptions (spawn points, expected players, HUD dvars)
  are inside the install's zones — inspect at runtime, cover with GSC mods.
  **Task 12 audit (2026-11-26):** dumped and checked; the 4-struct 1:1 spawn
  (`_zombiemode.gsc:5414-5439`) and the 0..3 model/viewmodel switches
  (`_loadout.gsc:846+`, map `give_player_model_override`) are fixed by
  `mods/task8shots` (`% nstruct`, `% 4`); `zombie_score_start_<N>p` has only
  1p-4p rows, 5p+ uses the 3000 fallback. Open scaling items are listed in
  `docs/task12-risks.md` (Task 13).
- Snapshot/bandwidth at 10 players: `g_entsInSnapshot` is 1024
  (`sv_init_mp.cpp:403`); actor cap is 32 (`bo1_mod_maxactors` raises it) — more
  players means more zombies, keep an eye on round scaling.
  **Task 12 correction:** the 1024 at `sv_init_mp.cpp:403` is the value of a
  debug dvar (printed by `CG_DrawDebug`), not a limit. The real client snapshot
  holds 1024 entities (`cg_local_mp.h:43`) and `SV_BO1TrimSnapshot`
  (`sv_snapshot_mp.cpp:2375-2447`) trims with priority; the server rings scale
  with `maxClients` (`sv_init_mp.cpp:864-899`). Task 13 measures the counters
  (`g_maxEntsInSnapshot`, `g_bo1SnapDropped`, `BO1_SNAPFULL`).
- The SP front-end lobby menu (data in the install) caps at 4 — bypass with
  `devmap` + `connect` instead of editing menu data.
  **Task 10 (2026-11-26):** `bo1_lobbylist` repoints the stock listbox at feeder 7
  with 10 rows (`win_main.cpp:1899-1945`), and `bo1_lobbystart` uses
  `SV_MapRestart` (`sv_ccmds_mp.cpp:432-449`). Covered; the Steam/Xbox party
  remains unported by design.
