# Task 18 — persistent points across disconnect/rejoin (WIP STOP HANDOFF)

> **STATUS: STOPPED — future feature. Do not start without an explicit user request.
> WIP branch `task18-points-persistence`.**

Stopped: 2026-11-26, after the user's explicit stop instruction. Task 18 and
Task 11b Part B are parked as future features; this is a deliberate stop, not a
claim that the feature works. Task 18 is **not DONE** and must not be marked DONE
until the rejoin/server-restart/6-8-10 tests in “What is left” pass.

## Branch / base

- Branch: **`task18-points-persistence`**, WIP, **do not merge or push to `main`**.
- Created from current `main` at **`d1c6a7f`** (`task20/21: plan the bo1zmax release
  tree`). The Task 18 implementation started on `main` at **`2627b9a`**; while it
  was in progress another agent committed the unrelated Task 20/21 distribution-plan
  notes to `main`, so the branch base advanced to `d1c6a7f`. That commit is main
  history and contains no Task 18 code.
- The branch commit contains only the Task 18 files listed below plus this handoff.
  `README.md`, `PLAN.md`, `handoff.md`, `PROGRESS.md`, `mods/README.md` and any
  distribution docs are **not** part of the Task 18 commit.
- No Task 18 commit was made on `main`.

## What was implemented so far

This is a working WIP slice: the C++ store and HWID code build, and a dedicated
server loads the modified kbcoop GSC without a script compile error. The client→
server identity path, the restore path, the file save/load path, the test mod and
the acceptance runs are **not yet validated** (see “Tests already run”).

### 1. Client HWID (`src/win32/win_hwid.h`, `src/win32/win_hwid.cpp`)

New files, ~730 lines. Computed lazily at first use (first connect userinfo or
`bo1_hwid_print`), user mode, no admin/UAC.

- Sources, fixed order:
  - SMBIOS via `GetSystemFirmwareTable('RSMB', 0, ...)`: Type 2 baseboard serial
    (`HWID_ParseSmbios`, line 232) and Type 1 system UUID (`+0x08`, length `>= 0x19`);
    generic SMBIOS 2.x/3.x walker with bounds checks.
  - System fixed-disk serial via `\\.\C:` → `IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS` →
    `\\.\PhysicalDriveN` + `IOCTL_STORAGE_QUERY_PROPERTY` /
    `STORAGE_DEVICE_DESCRIPTOR::SerialNumberOffset` (`HWID_SystemDiskSerial`,
    line 303). Falls back to `PhysicalDrive0`.
  - Fallback chain: `GetCurrentHwProfileW` (`HWID_HwProfileGuid`, line 380) →
    `HKLM\SOFTWARE\Microsoft\Cryptography\MachineGuid` via `RegGetValueW`
    (`HWID_MachineGuid`, line 395) → volume serial (`HWID_VolumeSerial`, line 409) →
    per-install random ID persisted at `<fs_homepath>\bo1_hwid_local.dat`
    (`HWID_LocalId`, line 447).
- Normalisation: trim, uppercase, collapse whitespace; placeholders
  (`To Be Filled By O.E.M.`, `Default string`, `None`, `N/A`, `Unknown`, all-zero /
  all-FF UUID, etc.) are treated as absent. Only printable ASCII survives.
- Hashing: `bo1hwid:v1:` domain tag + fixed component order, SHA-256 through
  `BCryptOpenAlgorithmProvider`/`BCryptCreateHash`/`BCryptHashData`/`BCryptFinishHash`
  (`HWID_SHA256`, line 137); a fresh handle per hash (Win7 reusable-flag caveat).
  FNV-1a 64 fallback only if BCrypt is unavailable.
- Key formats:
  - computed: `hwid:v1:<64 lowercase hex>`
  - override: `hwid:v1:override:<sanitized override>`
  - log label: `hwid:<hash8>` (computed) or `hwid:override:<name>`.
- Logs only `bo1_hwid: source=computed|fallback|override name=... hash8=...`; no raw
  serial/UUID/MachineGuid/volume serial and no full hash in that line.
- Dvars registered in `BO1Hwid_Init` (line 654):
  - `bo1_hwid_override` (default `""`; required for 6/8/10 local clients)
  - test-only `bo1_hwid_disable_smbios`, `_disk`, `_hwprofile`, `_machineguid`,
    `_volume` (default 0)
  - `bo1_hwid_source`, `bo1_hwid_hash8` (diagnostics)
- `bo1_hwid_print` command (`BO1Hwid_PrintIdentity`, line 691) prints the identity
  so two process starts can be compared. Registered in `WinMain`/`Sys_Init`
  (`src/win32/win_main.cpp:1942`, `:2005`, `:2025`).
- The full key is sent in the connect userinfo as `bo1_hwid` by
  `Dvar_InfoString` (`src/qcommon/dvar_cmds.cpp:733-735`, inside the `bit & 2`
  branch). This is client-supplied and spoofable by design; the server only uses it
  as a store key, never as identity proof.

### 2. Server-side store (`src/server_mp/sv_persist.h`, `src/server_mp/sv_persist.cpp`)

New files, ~490 lines. Server-authoritative; a client cannot set a stored value.

- File: `bo1_persist_points_file` default `bo1_points.dat`, relative to
  `fs_homepath` (the per-run/build folder, never `pluto_t5_full_game`). The path is
  rejected if it contains `..`; an absolute path is allowed for a deliberate test.
- Format: first line `bo1_points 1`; then one `<key>\t<points>\n` line per record.
  `#` comments are ignored. Duplicate keys: **last line wins**. Max 256 records,
  key max 128 chars.
- Load: `SV_BO1Persist_Load` (line 236), called once from `SV_BO1Persist_Init`
  (line 371), which is called at the end of `SV_Init`
  (`src/server_mp/sv_init_mp.cpp:1273`). Missing file → start empty + log; bad
  header/size/read → start empty + log + keep the bad file as `<file>.bak`.
- Save: `SV_BO1Persist_Write` (line 173) sorts by key, writes `<file>.tmp`,
  `FlushFileBuffers`, copies the previous file to `<file>.bak`, then
  `MoveFileExA(... MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.
- Save points:
  - periodic `SV_BO1Persist_Frame` (line 396) from `SV_Frame`
    (`src/server_mp/sv_main_mp.cpp:1691`), default `bo1_persist_save_ms 5000`;
  - client drop `SV_BO1Persist_OnClientDrop` (line 473) from `SV_DropClient`
    (`src/client_mp/sv_client_mp.cpp:1274`);
  - map/level shutdown `SV_BO1Persist_Flush(false)` in `SV_ShutdownGameProgs`
    (`src/server/sv_game.cpp:758`).
- Identity key `SV_BO1Persist_ClientKey` (line 406), precedence:
  1. `cl->steamID` → `steam:<id>`
  2. `cl->xuid` → `xuid:<id>` (Demonware online user)
  3. `cl->guid` → `guid:<int>`
  4. validated `bo1_hwid` userinfo → `hwid:v1:...` (charset/length checked)
  5. cleaned display name → `name:<name>` (documented last resort, collides/spoofable)
- Cvars (registered in `SV_BO1Persist_Init`, line 371):
  - `bo1_persist_points` default **1** (0 = no collection/store, pre-Task-18
    behaviour)
  - `bo1_persist_points_file` default `bo1_points.dat`
  - `bo1_persist_new_points` default **3200** (0 = use the captured
    `difficulty_init` grant)
  - `bo1_persist_save_ms` default 5000
- Commands: `bo1_persist_clear` (empty the store + file), `bo1_persist_dump`,
  `bo1_persist_save`.

### 3. GSC access (`src/game_mp/g_scr_main_mp.cpp`)

Server game-VM builtins only (not in the client script VM):

- methods `bo1_persist_key()` / `bo1_persist_label()` (lines 5132/5147, table
  `17478-17479`)
- functions `bo1_persist_get(key)` / `bo1_persist_set(key, points)` /
  `bo1_persist_save()` (lines 5164/5172/5179, table `16838-16840`).

`bo1_persist_key()` asks the server for `SV_BO1Persist_ClientKey` for the player's
entity number; `bo1_persist_get` returns `-1` for no record; `bo1_persist_set`
validates and clamps 0..100000000.

### 4. kbcoop hook (`mods/kbcoop/maps/kbcoop/_kbcoop.gsc`)

- `kbcoop_points_init` (line 133) now reads `bo1_persist_points` into
  `level.kbcoop_persist_enabled` and `bo1_persist_new_points` into the init log.
- `kbcoop_player_key` (line 206) calls `self bo1_persist_key()` first; the old
  `self.guid`/`playername` fallback remains for an old client or store-off path.
- `kbcoop_persist_label` (line 223) is the log-safe form.
- `kbcoop_apply_join_points` (line 249) priority:
  1. store record (`source=restore-store`) — authoritative even if
     `difficulty_init` just granted the round-1 amount again after a map reload;
  2. session-only record (`source=restore`) when the store is off — exactly the old
     Task 8/11b behaviour;
  3. existing `score > 0` from `difficulty_init` (`source=initial-captured`) — keep
     it and seed the store;
  4. brand-new no-record joiner: `bo1_late_join_initial_score` if > 0
     (`source=initial-cvar`), else `bo1_persist_new_points` if > 0
     (`source=new-persist`), else the captured initial, else the retail
     `zombie_score_start_<N>p` table.
- `kbcoop_track_points` (line 347) writes the session record and (when enabled)
  `bo1_persist_set` every 1 s.
- Brand-new vs captured reconciliation implemented as above: round-1 initial
  players keep the value the game actually granted (500 at 1-4p, 3000 at 5p+; Task
  12 audit) and seed the store; a **brand-new late joiner with no record gets
  `bo1_persist_new_points` 3200** unless `bo1_late_join_initial_score` overrides it
  or `bo1_persist_new_points` is 0. This choice is **not tested yet**.
- Normal death/round respawn runs no connect path, so it does not reset or refarm
  points. Only points are persisted; kills/headshots are written by the game but
  not restored by this WIP.

### 5. Test mod (`mods/task18shots/`)

New, test-only, **not yet loaded by a run**. `_task18shots.gsc`:

- `task18_earn` gives the subject one real scripted headshot kill
  (`DoDamage` with the player as attacker; 500 → 550 at 1-4p) at round 1.
- `task18_push_before_shot` pushes `+scores; screenshotJpeg task18-before; -scores`
  to the subject through `bo1_clientCommands`.
- `task18_restore_watch` polls `kbcoop_points` for
  `source=restore-store` / `source=restore` for the subject, then pushes
  `task18-points-rejoin`.
- `task18_new_watch` logs `source=new-persist` and pushes `task18-new` from
  Player 1.
- `task18_log_scores` writes `task18_scores` every 2 s with name/score/kills/
  headshots/sessionstate.
- Hook `_hooks.gsc` registers `main_start` through `maps\_modstack`.

### 6. Build/test plumbing

- `CMakeLists.txt`: added `bcrypt.lib` (Task 18 SHA-256/secure random).
- `cmake_files.cmake`: added `sv_persist.cpp/.h` and `win_hwid.cpp/.h`.
- No changes to `PLAN.md`, `handoff.md`, `PROGRESS.md`, `README.md`,
  `mods/README.md`, `todos/` or the Task 8 artifacts.

## Exact current build/run status

- **Build:** Win32 Release succeeds at the current C++ state.
  - First build `%TEMP%\opencode\t18-build-1.log` failed with:
    - `sv_persist.cpp(233,20): error C3861: "Sys_Milliseconds"` — fixed by
      including `<win32/win_shared.h>`.
    - `win_hwid.cpp(384,10): error C2039: "dwSize" is not a member of
      HW_PROFILE_INFOW` — this SDK's struct has no `dwSize`; removed.
    - `win_hwid.cpp(387,5): error C2664` WCHAR→char for `szHwProfileGuid`; fixed
      with `WideCharToMultiByte`.
  - Second build `%TEMP%\opencode\t18-build-2.log`: exit 0.
  - `build\Release\BO1Zombies.exe` **11,572,224 B**, 2026-11-26 16:23:25.
  - The generated build stamp was `BO1 2627b9a-dirty` because the tree was dirty
    at build time and `main` was still `2627b9a`; the current `main` doc commit
    `d1c6a7f` is docs-only and was not built.
- **Dedicated smoke** `t18-smoke-a`:
  - command: `tools\headless.ps1 -Zombies -RunDir build\run\t18-smoke-a
    -Commands "+set fs_mods kbcoop,task8shots +set bo1_expectedplayers 1 +set
    bo1_assert_nonfatal 1 +devmap zombie_cod5_prototype" -AutoQuitMs 30000`.
  - exit 0; `Server: zombie_cod5_prototype`; `bo1_autoquit: 30005 ms ... level.time
    32000. Quitting.`
  - `bo1_persist: no store file
    'C:\dev\projects\github\bo1zm10\build\run\t18-smoke-a\bo1_points.dat'; starting
    empty`
  - `kbcoop_points "init t=0 persist=1 store=1 initial_override=0 new_points=3200
    late_join_initial_score=0"` — the modified kbcoop GSC parsed; the C++
    `bo1_persist_*` builtins linked.
  - No `Com_ERROR`, `BO1_HEADLESS ASSERT`, script compile error, or Application
    Error. Log `%TEMP%\opencode\t18-smoke-a.log`.
- **HWID identity tests** (all headless, exit 0, no admin prompt; logs in
  `%TEMP%\opencode\`):
  - `t18-hwid-a.log` and `t18-hwid-b.log` (two separate process starts):
    `bo1_hwid: source=computed name=smbios+disk hash8=b8055d42` in both.
  - `t18-hwid-ovr.log` with `+set bo1_hwid_override test-player-A`:
    `source=override name=test-player-A hash8=5a378a7c`.
  - `t18-hwid-fb.log` with `bo1_hwid_disable_smbios 1` and
    `bo1_hwid_disable_disk 1`: `source=fallback name=hwprofile hash8=912b7e13`.
  - `t18-hwid-local1.log` / `t18-hwid-local2.log` (same RunDir, all five sources
    disabled): `source=fallback name=local hash8=6fe12219` in both.
    `build\run\t18-hwid-local\bo1_hwid_local.dat` is 32 bytes
    (`cad30740556574eeab1b9acf81651325`).
- **Not run (blocking DONE):** client connect/userinfo identity, the first
  `bo1_persist_set`, restore, rejoin, server restart, brand-new 3200, 6/8/10,
  persist 0, corrupt/missing file, normal death/round respawn, JPG, test mod
  `task18shots`, and `bo1_persist_*` command/runtime paths.

## Known limits (as stated by the user; do not lose these)

- The pre-Task-18 kbcoop record is **session-only, name-keyed, points-only**:
  `level.kbcoop_saved_points`, keyed by `self.guid` if it were exposed — in
  practice it is not — else `playername`; saved once per second; restored only
  if the player is still at 0. Server restart loses it; duplicate names collide.
- The observed Player 3 rejoin in the 10-player run showed **0**, which is the
  motivating evidence.
- Kills/headshots/downs are **not persisted**; weapons, perks and ammo are **not
  saved at all**. A rejoining player is a new entity with the normal zombie spawn
  loadout; mid-round they usually spectate until the round ends. Points are kept;
  gear is lost like a normal death.
- This WIP adds a disk store and an HWID key, but the current branch still has
  only points; the key is spoofable (persistence convenience, not anti-cheat); all
  local clients on one PC share the computed HWID unless `bo1_hwid_override` is
  set; Win7 HWID fallbacks are research-only (Win10/11 is the target); a
  direct-connect/no-Steam/LAN server has no real GUID/XUID.

## What is left (resume list)

1. **Client → server identity:** confirm a pure client sends `bo1_hwid` in the
   connect userinfo and `SV_BO1Persist_ClientKey` returns
   `hwid:v1:override:<value>` for `+set bo1_hwid_override ...`.
2. **First record / store write:** run 2 clients, wait for
   `source=initial-captured`, confirm the store has two distinct keys and the save
   logs `bo1_persist: saved N records to '<run>\bo1_points.dat'`.
3. **Rejoin restore (same server process):** earn points for Player 1 (Task 18
   test mod), kill/relaunch the same client with the same override, expect
   `source=restore-store points=<saved>` (not 0, no double grant). Take the Tab
   JPG `docs/shots/task18-points-rejoin.jpg` (800x600) and cite the log.
4. **Server restart:** stop/restart the dedicated server on the same RunDir and
   file, rejoin the same override, expect the disk restore. If the current
   implementation fails, fix the load/save or document the exact narrower scope.
5. **Brand-new:** a third client with a different override joins mid-round and
   gets `source=new-persist points=3200` (or the documented captured value when
   `bo1_persist_new_points 0`), with no cross-contamination.
6. **Normal death/round respawn:** points unchanged, no reset/refarm.
7. **Persist off:** `bo1_persist_points 0` reproduces the pre-Task-18 behaviour
   exactly (session-only restore, no file writes/collection).
8. **Corrupt/missing file:** starts empty, logs, keeps `.bak`; check the atomic
   temp+rename on a real save.
9. **6/8/10:** distinct keys via `bo1_hwid_override`, no cross-contamination, all
   clients exit cleanly, no `Com_ERROR`/crash; only the known `_gameskill.gsc`
   errors.
10. **JPG + docs:** commit the 800x600 evidence and a full
    `docs/task18-persist-points.md`; update `PLAN.md`/`handoff.md`/`PROGRESS.md`
    only on `main` (not in this branch, per the stop instruction).
11. Reconcile and document the brand-new 3200 vs captured 3000/500 choice above;
    do not hardcode a single number without the Task 12 audit note.

## Exact resume instructions

Paths:

- Repo: `C:\dev\projects\github\bo1zm10`
- Git: `C:\dev\software\git\cmd\git.exe` (not on `PATH`)
- CMake: `C:\dev\software\cmake-4.5.1-windows-x86_64\bin\cmake.exe`
- Exe: `build\Release\BO1Zombies.exe`
- Run root/fs_homepath: `build\run\t18-<tag>-host` (store file
  `<run>\bo1_points.dat`)
- Temp runner (not committed): `%TEMP%\opencode\task18-run.ps1`
- Test client override: `+set bo1_hwid_override "t18-<tag>-pN"`
- Logs: `%TEMP%\opencode\t18-*.log`, live
  `build\run\t18-<tag>-host\main\console_mp.log`

Build:

```powershell
$env:UCRTContentRoot='C:\Program Files (x86)\Windows Kits\10\'
C:\dev\software\cmake-4.5.1-windows-x86_64\bin\cmake.exe --build build --config Release
```

Identity smoke (two starts must print the same `hash8`):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\headless.ps1 -Zombies `
  -MaxSlots 4 -RunDir build\run\t18-hwid-a `
  -Commands "+bo1_hwid_print +set bo1_autoquit 4000" -AutoQuitMs 4000
```

Server/client runs (runner already written but **never executed**):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File $env:TEMP\opencode\task18-run.ps1 `
  -Players 2 -Rejoin 1 -Earn 1 -Tag t18-rejoin-a
powershell -NoProfile -ExecutionPolicy Bypass -File $env:TEMP\opencode\task18-run.ps1 `
  -Players 1 -Rejoin 1 -Earn 1 -ServerRestart 1 -Tag t18-restart-a
powershell -NoProfile -ExecutionPolicy Bypass -File $env:TEMP\opencode\task18-run.ps1 `
  -Players 10 -Tag t18-10p-a
```

The runner uses `fs_mods kbcoop,task8shots,task18shots`, `g_inactivity 0`,
`bo1_empty_reset 0`, `bo1_join_freeze_ms 120000`, `bo1_persist_save_ms 1000`,
and distinct `bo1_hwid_override` values. It is temp-only and must be re-checked
before reliance: `task18shots` was written after the only smoke run and has
**never been loaded or parsed by the game**.

Rules to keep:

- No parallel game runs; one server and its clients at a time.
- Do not stage `todos/` or the four 0-byte `task8*` artifacts.
- Do not stage `PLAN.md`, `README.md`, `mods/README.md` or the distribution
  agent's files. They are not Task 18 work.
- No deletion outside `%TEMP%\opencode` without explicit user confirmation.
- Task 16 stays WIP; Tasks 16b/16c/17 stay DONE; Tasks 20/21 stay ON HOLD.

## Files changed by Task 18 (this branch)

New:

- `src/win32/win_hwid.h`
- `src/win32/win_hwid.cpp`
- `src/server_mp/sv_persist.h`
- `src/server_mp/sv_persist.cpp`
- `mods/task18shots/maps/task18shots/_hooks.gsc`
- `mods/task18shots/maps/task18shots/_task18shots.gsc`
- `docs/task18-points-handoff.md` (this file)

Modified:

- `src/win32/win_main.cpp` (register `BO1Hwid_Init`, `bo1_hwid_print`)
- `src/qcommon/dvar_cmds.cpp` (`bo1_hwid` userinfo)
- `src/server_mp/sv_init_mp.cpp` (`SV_BO1Persist_Init` at end of `SV_Init`)
- `src/server_mp/sv_main_mp.cpp` (`SV_BO1Persist_Frame` in `SV_Frame`)
- `src/server/sv_game.cpp` (`SV_BO1Persist_Flush(false)` in
  `SV_ShutdownGameProgs`)
- `src/client_mp/sv_client_mp.cpp` (`SV_BO1Persist_OnClientDrop` in `SV_DropClient`)
- `src/game_mp/g_scr_main_mp.cpp` (`bo1_persist_*` builtins)
- `mods/kbcoop/maps/kbcoop/_kbcoop.gsc` (store-aware apply/track)
- `CMakeLists.txt` (`bcrypt.lib`)
- `cmake_files.cmake` (new source files)

No Task 18 changes were made to `PLAN.md`, `README.md`, `mods/README.md`,
`handoff.md`, `PROGRESS.md` or `todos/`.
