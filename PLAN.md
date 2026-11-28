# bo1zm10 — BO1 Zombies co-op, 10 players, native .exe only

Goal: play BO1 Zombies with friends like the original (connect together, play against
zombies), with max players raised from 4 to 10.

Scope: **the Windows .exe only.** The web/wasm build (vel.gg/bo1z, `bo1z-mp`) is out of
scope and stays unmodified — it is used as a read-only reference.

**Task registry and queue:** `dev/tasks/README.md`. It lists every task with status
(DONE / TO BE STARTED / parked), its spec path and its result link. Task specs live in
`dev/tasks/taskNN-*/`; detailed write-ups live in `docs/taskNN-*.md`. `PROGRESS.md` and
`handoff.md` are chronological logs. This file holds only the goal, scope, project
layout, toolchain and rules. Do not add task status or task specs here.

2026-11-28 (doc-only task registry migration): task status and specs moved out of
`PLAN.md` into `dev/tasks/`. No code, config, mod or runner default was changed.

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