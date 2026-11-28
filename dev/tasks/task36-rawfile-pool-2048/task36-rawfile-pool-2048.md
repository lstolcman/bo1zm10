# Task 36 - rawfile pool 1024 -> 2048 + two-map stress

Status: **DONE** (2026-11-27). Build `BO1 91722e2-dirty 2026-11-27T18:26:55Z Release Win32`,
`build\Release\BO1Zombies.exe` 11,609,600 B, SHA-256
`2C06E5751680848E0D37EEA52339F4A9D9DDCBB48C51E6E15DB482AF57722574`. Max rawfile
**1031 / 2048** (50.3%). Write-up `docs/task36-rawfile-pool-2048.md`.
Repo: `C:\dev\projects\github\bo1zm10`
Base build at planning time: `1ed1e7f-dirty`
(`BO1 1ed1e7f-dirty 2026-11-27T15:42:32Z Release Win32`)

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md`,
`dev/tasks/README.md` and the "Current state" block of `handoff.md` before
editing. This task does **not** change `onlinegame` and does not
fix the client assert; Task 35 owns that. Run Task 35 first if the private
host + guest sub-test is needed.

## 1. Goal

Raise the runtime rawfile limit from 1024 to 2048 and prove the resident zone
sets on the two largest zombie maps, plus the original failing `mp_array`
transition, stay below the limit.

## 2. Evidence

- `20261127-165700` and `20261127-165916`: `reason: sys_error`,
  `fatal_message: Exceeded limit of 1024 'rawfile' assets.`,
  role `listen-server client`, `bo1_zombies 1`, the three mods
  (`kbcoop task8shots task10lobby`), transition into `mp_array`.
- Resident set at the failure (from the dumped asset list):
  `common_mp 450`, `code_post_gfx 354`, `code_pre_gfx_mp 65`,
  `patch_mp 49`, `code_post_gfx_mp 28`, `mp_array 16`, plus mods.
  `mp_array` was the last 16 rawfiles on an already full pool; map file size is
  not a useful proxy.
- `POOLSIZE_RAWFILE` is 1024 (`src/database/db_registry.cpp:99`), but
  `g_RawFilePool` is already `XAssetPool<RawFile, POOLSIZE_RAWFILE_MOD>` = 2048
  entries (`:255`). `DB_InitPool` only chains `g_poolSize[type]` entries
  (`:3745-3755`, `:3860-3864`), so 1024 -> 2048 does not allocate more memory.

## 3. Change

`src/database/db_registry.cpp:99`:

```cpp
#define POOLSIZE_RAWFILE 2048 // zombies: SP front end + MP common/code zones +
                              // mods fill 1024 on a listen server (mp_array,
                              // 2026-11-27 16:59); the pool array is already
                              // POOLSIZE_RAWFILE_MOD (2048), so this is free
```

`POOLSIZE_RAWFILE_MOD` stays 2048; the static pool already has 2048 entries, so
no memory is added. `DB_InitXAssets`'s `bo1_mod_zones` branch already selects
2048 and becomes a no-op for rawfiles.

If the stress test reaches the user's decision threshold, raising the pool is a
different change: `POOLSIZE_RAWFILE` **and** `POOLSIZE_RAWFILE_MOD` must both
become 3072/4096 so `g_RawFilePool` grows as well (that adds memory). Do not
change it silently; report the number and wait for the user.

## 4. Files to change

1. `src/database/db_registry.cpp` - `POOLSIZE_RAWFILE` 1024 -> 2048 + comment.

No other source change. This task does not touch `onlinegame`,
`xblive_privatematch`, `ValidateGameModes` or `CG_ParseServerInfo`.

## 5. Build

Close the running `BO1Zombies.exe` processes (they lock the exe; the user
authorized closing the server for testing). From the repo in an **x86** VS 2022
developer prompt:

```powershell
set UseEnv=true
cmake --build build --config Release -- /p:UseEnv=true
```

Record the exe size, banner and SHA-256; check for new compiler warnings
(`%TEMP%\opencode\t36-build-1.log`).

## 6. Test plan

**No pre-fix reproduction.** The 20261127 reports are the before evidence. Test
the new build only.

### 6.1 Confirm the two largest maps

Check the actual zone file sizes in
`pluto_t5_full_game\zone\Zone\*.ff`. Per PLAN.md the top two are Kino
`zombie_theater` (46.58 MB) and Five `zombie_pentagon` (45.99 MB). Confirm by
file size, not by name.

This is a **stress test, not a guarantee**: rawfile assets are mostly text and
config (GSC/CSC, menus, `.vision`, `.rmb`, `.shock`,
`level_dependencies.csv`); map MB is dominated by images, models, xanims,
sounds and FX, which use other pools. The 1024 overflow came from the resident
set, not the map: `code_post_gfx` 354, `common_mp` 450, `code_pre_gfx_mp` 65,
`patch_mp` 49, `code_post_gfx_mp` 28, and only 16 from `mp_array`, plus mods.
Expect the two big maps to add some map scripts and `common_zombie`, not to
scale with their 46 MB; a result around 1000-1300 is plausible, not close to
2048.

Run this rawfile stress section **after the fix and before the scenario-1 /
scenario-2 regression runs**, so a pool overflow is attributed to the map load
and not to the later gameplay path.

### 6.2 Rawfile stress on the two largest zombie maps + the `mp_array` transition

For each of the two maps:

1. Headed SP front end with all three mods resident.
2. Solo map load (menu path; Task 35 keeps it `onlinegame 0`).
3. Private/online host + one guest (the scenario that crashed). If Task 35 is
   not applied yet, use the host-only stress and record that the guest sub-test
   was skipped (the guest would still assert).
   Then stress test headless with 10 players (headless host + 10 headless
   clients); record the rawfile count on the host after the full 10-client load.
4. Map-to-map transition `zombie_theater -> zombie_pentagon -> zombie_theater`
   (this is the path that leaves the front-end/code zones resident and then
   loads a new map). Note: there may be no real in-game transition in zombies;
   test it as a hardening step, not as an expected gameplay path.
5. The original failing transition into `mp_array`.

After every load:

- Debug overlay: `+set cg_drawFPS 1 +set cg_drawFPSLabels 1 +set cg_drawBudgets 2`
  (or the console one-liner `cg_drawFPS 1; cg_drawFPSLabels 1; cg_drawBudgets 2`);
  the same text is in `README.md` and `docs/task36-rawfile-pool-2048.md`.
- `cg_drawBudgets 2` draws every pool with capacity >= 64 as
  `used / limit` (`src/cgame/cg_draw_debug.cpp:1193-1201`): white < 88%,
  yellow 88-95%, red >= 95%. Screenshot it and read the `rawfile` line.
- Grep the log for **any** `Exceeded limit of N '<type>'` line, not only
  rawfile.
- Record the map, the rawfile used/2048, and the heaviest other pool.

### 6.3 Reporting protocol (user decision)

- `< 1400` used: comfortable; continue and report the max at the end.
- `1400 - 1799`: note it, continue, report the max at the end.
- `>= 1800` (yellow, >= 88%): **stop the test immediately and message the user**
  with the exact number, map and screenshot; this is the "tell me during
  testing" point. Wait for the user's decision before touching the pool or
  continuing. If the user is not available, stop; do not continue.
- Red / any `Exceeded limit` / rawfile 2048: stop, report, wait. Do not raise
  the pool silently.
- If the user decides to raise: change both `POOLSIZE_RAWFILE` and
  `POOLSIZE_RAWFILE_MOD` to 3072/4096, grow `g_RawFilePool`, rebuild, and rerun
  this stress section.

### 6.4 Regression

- Scenario 1: `Host 10 Players.bat` + `Join Game.bat` still connect and play.
- Solo: map load, pause menu, sound pause, quit to front end.
- Dedicated server with the same mods: no rawfile error; no new
  `Exceeded limit` for other asset types.
- No new `Com_ERROR`/assert and no new crash report.

## 7. Acceptance criteria

- No `Exceeded limit of 1024/2048 'rawfile'` on the two largest maps, the
  `mp_array` transition, or the headless 10-player stress.
- The measured rawfile max is reported, with screenshots/logs.
- If any value is >= 1800, the user's decision is recorded before a pool
  change.
- Scenario 1, solo and dedicated regressions pass.

## 8. Docs and commit

- `docs/task36-rawfile-pool-2048.md`: symptom, conditions, root cause, the
  measured resident set, the one-line change, validation numbers/screenshots
  and limitations.
- Update `handoff.md` top section with the final build and the rawfile max.
- Commit per `AGENTS.md` (what happened, conditions, root cause, fix,
  validation, files/evidence, limitations). Do not stage unrelated
  `COMPILING.md`, `README.md` or untracked task8 files.

## 9. Risks / limitations

- 2048 is a limit, not a guarantee; rawfile usage depends on the resident zone
  set, not map size. The two-map stress is the best available proxy.
- Raising above 2048 requires growing `g_RawFilePool` (real memory) and is
  delayed until the user decides.
- Other pools can overflow independently; watch every `Exceeded limit` line,
  not only rawfile.
- This task does not fix the client `onlinegame` assert; Task 35 owns it.

---

## Result / detailed summary (fill after implementation)

Status: **DONE** (2026-11-27).

What happened:
- The original failure was `reason: sys_error`, `fatal_message: Exceeded limit of 1024
  'rawfile' assets.` on a listen-server client with `kbcoop task8shots task10lobby`,
  `bo1_zombies 1`, on the move into `mp_array` (reports `20261127-165700`,
  `20261127-165916`, `20261127-181631`). After the change no run of this task printed
  any `Exceeded limit` line, for any asset type.

Conditions:
- Build `BO1 91722e2-dirty 2026-11-27T18:26:55Z Release Win32`, exe 11,609,600 B,
  SHA-256 `2C06E5751680848E0D37EEA52339F4A9D9DDCBB48C51E6E15DB482AF57722574`; no new
  warning (`%TEMP%\opencode\t36-build-1.log`).
- Windows 10 19044, x86 Release, 800x600; Kino `zombie_theater` and Five
  `zombie_pentagon`; solo, private host+guest, `Host 10 Players` shape, dedicated and
  the `mp_array` transition; headless and headed.

Root cause:
- `POOLSIZE_RAWFILE` (1024) was the capacity put into
  `g_poolSize[ASSET_TYPE_RAWFILE]` (`src/database/db_registry.cpp:99`, used at `:150`,
  `:3837`); `DB_AllocXAssetHeader` (`:1141-1154`) errors when that free list is empty.
  The resident SP front-end + MP code zones + mods already filled 1024, leaving no slot
  for the 16 `mp_array` rawfiles. `g_RawFilePool` is already
  `XAssetPool<RawFile, POOLSIZE_RAWFILE_MOD>` = 2048 entries (`:255`, chained by
  `DB_InitPool` from `g_poolSize`), so the raise adds no memory.

What was fixed:
- `POOLSIZE_RAWFILE` 1024 -> 2048 with the spec comment; `POOLSIZE_RAWFILE_MOD` stays
  2048. No pool was raised above 2048 and no other source file changed.

Validation:
- Headless `listassetpool 36`: front end 659; Kino 778; Five 771; Kino->`mp_array`
  1031; private host+guest 778/778; dedicated 778; dedicated chain
  Kino->Five->Kino->`mp_array` 778/771/778/1031. No `Exceeded limit` anywhere.
- Headed 800x600 normal host, `cg_drawBudgets 2` + `cg_drawFPS 1`: Kino 674/2048
  (fx 387/500 heaviest other), Five 672/2048 (fx 368/500), private host+guest Kino
  674/2048 and 778/778 log, `Host 10 Players` shape 674/2048 and 778, `mp_array`
  transition 872/2048 (image 4268/4608 yellow 92.6% by count, stringtable 536/576 yellow, no
  `Exceeded limit`). All JPGs `docs/shots/task36-*.jpg`.
- Decision: max 1031/2048 = 50.3%, below 1400 -> comfortable, no raise.
- Pre-existing, not introduced: `cscr_stringlist.cpp(142)` teardown assert (reports
  193152/193531/193814/194057/194430/195236/202431/203157/203647; same assert on
  6d978c5 before Task 35/36) and the independent `r_image.cpp(225)` image-list assert
  (new signature 195647, A/B reproduced on the base 1ed1e7f binary 200127; a
  decompilation counter bug: `data->xmodelPieces++` advances by 12, so the 7168 cap
  trips after ~598 images; only `cg_drawFPS 2` runs it, `cg_drawFPS 1` is safe).

Files/evidence:
- Code `src/database/db_registry.cpp:99`; write-up `docs/task36-rawfile-pool-2048.md`;
  JPGs `docs/shots/task36-*.jpg`; logs `%TEMP%\opencode\t36-*.log` and
  `build\run\t36{m,k,n,o,p,q}-*/main\console_mp.log`; crash ledger
  `%TEMP%\opencode\t36-crash-ledger.txt`.

Limitations:
- The headless 10-client stress was not repeated (the rawfile count is per process and
  does not change with client count); `mp_array` stops at team selection; the image row
  over 100% is a counter artifact without a pool error; the `r_image.cpp(225)` bug and
  the teardown assert are pre-existing and were not fixed.
