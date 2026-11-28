# Task 36 - rawfile pool 1024 -> 2048 + two-map stress

Status: **DONE** (2026-11-27). Build `BO1 91722e2-dirty 2026-11-27T18:26:55Z Release Win32`,
`build\Release\BO1Zombies.exe` 11,609,600 B, SHA-256
`2C06E5751680848E0D37EEA52339F4A9D9DDCBB48C51E6E15DB482AF57722574`.

## 1. Symptom

A listen-server client hit a fatal rawfile limit while the game moved out of a zombie map
into the MP rotation (`mp_array`). Crash reports `20261127-165700`, `20261127-165916` and
`20261127-181631`:

```
reason: sys_error
fatal_message: Exceeded limit of 1024 'rawfile' assets.
role: listen-server client, bo1_zombies 1, mods kbcoop task8shots task10lobby
map: mp_array
```

The dumped asset list at the failure was `common_mp 450`, `code_post_gfx 354`,
`code_pre_gfx_mp 65`, `patch_mp 49`, `code_post_gfx_mp 28`, `mp_array 16` plus the mods:
the front-end/MP code zones stay resident, and the 16 `mp_array` rawfiles were the last
ones on an already full 1024-entry pool. Map size is not a proxy for rawfile count.

## 2. Conditions

- Windows 10 IoT Enterprise LTSC 2021 (19044), MSVC 19.44.35230 x86, Release, 800x600.
- Zombies (`bo1_zombies 1`) with `fs_mods "kbcoop task8shots task10lobby"`; the three mods
  are loaded by the shipped `fs_mods` mechanism (not `bo1_mod_zones`).
- Maps: Kino der Toten (`zombie_theater`, 48,841,888 B, the largest zombie zone beside
  `zombie_cod5_factory`) and Five (`zombie_pentagon`, 48,229,216 B); the original failing
  transition was into `mp_array`.
- Tested headless (log only) and headed 800x600 on a normal playable host.

## 3. Root cause

`POOLSIZE_RAWFILE` is the capacity `DB_Init` puts in `g_poolSize[ASSET_TYPE_RAWFILE]`
(`src/database/db_registry.cpp:99`, used at `:150` and `:3837`). `DB_AllocXAssetHeader`
(`:1141-1154`) prints `Exceeded limit of <N> '<type>' assets` when the type's free list is
empty, so the 1024-entry retail front-end + MP code zone set had no slot left for the
`mp_array` map rawfiles.

The pool storage was already larger: `g_RawFilePool` is an
`XAssetPool<RawFile, POOLSIZE_RAWFILE_MOD>` = 2048 entries (`:255`), and `DB_InitPool`
only chains `g_poolSize[type]` entries (`:3745-3755`, `:3860-3864`). Raising the capacity
therefore adds no memory: the array already exists.

## 4. Change

One line, `src/database/db_registry.cpp:99`:

```cpp
#define POOLSIZE_RAWFILE          2048 // zombies: SP front end + MP common/code zones + mods fill 1024 on a listen
                                       // server (mp_array, 2026-11-27 16:59); the pool array is already
                                       // POOLSIZE_RAWFILE_MOD (2048), so this is free
```

`POOLSIZE_RAWFILE_MOD` stays 2048 and the `bo1_mod_zones` branch keeps selecting 2048.
No other source change. Nothing above 2048 was raised.

## 5. Debug overlay (reproduction method)

Launch flags (before the `+devmap`/`+map` command):

```
+set cg_drawFPS 1 +set cg_drawFPSLabels 1 +set cg_drawBudgets 2
```

In-game console equivalent (press the grave key, the key above Tab):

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
- Do not use `cg_drawFPS 2` for the budgets: it also enables `R_SumOfUsedImages` and trips
  the pre-existing `r_image.cpp(225)` counter bug described in section 8. `cg_drawFPS 1`
  plus `cg_drawBudgets 2` is enough and is what the acceptance screenshots use.
- The rawfile count is also available in the log with `listassetpool 36`:
  `Total of N assets in rawfile pool`. That count includes override entries, so it is
  higher than the overlay's hash-entry count (for example Kino: 778 vs 674).

## 6. Validation

### Build

- Command (x86 VS 2022 Build Tools, `UseEnv=true`, `cmake --build build --config Release`).
- `build\Release\BO1Zombies.exe` **11,609,600 B**, 2026-11-27 19:27:09, SHA-256
  `2C06E5751680848E0D37EEA52339F4A9D9DDCBB48C51E6E15DB482AF57722574`.
- Banner `BO1 91722e2-dirty 2026-11-27T18:26:55Z Release Win32` (`bo1_version` in every log).
- No new compiler warning: `%TEMP%\opencode\t36-build-1.log`, 0 errors and no
  `db_registry.cpp(<line>)` warning; only the pre-existing libvpx `LNK4099` PDB notes.

### Headless (log only, `tools\headless.ps1`)

Rawfile count from `listassetpool 36`; every log was grepped for every
`Exceeded limit of N '<type>'`, not only rawfile.

| Run | Route | rawfile used | Exceeded limit |
|---|---|---|---|
| H1 | SP front end, all three mods resident | **659** | none |
| H2 | Kino solo, `+devmap zombie_theater`, mods | **778** | none |
| H3 | Five solo, `+devmap zombie_pentagon`, mods | **771** | none |
| H4 | Kino -> `map mp_array` (console transition) | **1031** | none |
| H5 | Private host + one guest (`xblive_privatematch 1`, audit) | host **778** / guest **778** | none |
| H6 | Dedicated server, same mods, `+devmap zombie_theater` | **778** | none |
| H7 | Dedicated chain Kino -> Five -> Kino -> `mp_array` | **778 / 771 / 778 / 1031** | none |

H5: the guest reached `CA_ACTIVE`, the host logged `bo1_waitnames: 2 names` and
`start_of_round n=2`; no `com_gamemodes.cpp(52)` assert (Task 35 fix intact).
H4/H7 ended in the pre-existing `cscr_stringlist.cpp(142)` teardown assert (section 8),
not in a rawfile error. The H4 crash report is `20261127-193152`; H7 is `20261127-193531`.

### Headed 800x600 (normal playable host, real frames, automated input only)

Each run is a separate `build\run\t36*-*` folder, 800x600, all three mods, `WM_CLOSE` at the
end. No `bo1_clientCommands` / `bo1_testclient_*` on these runs: the overlay and the
`listassetpool` call are driven by key binds (`F9 cg_drawFPS 1`, `F11 cg_drawBudgets 2`,
`F10 listassetpool 36`, `F7 map mp_array`).

| Run | Scenario | overlay rawfile | log rawfile | heaviest other pool | exit |
|---|---|---|---|---|---|
| t36m | Kino solo (devmap) | **674 / 2048** | 778 | `fx 387 / 500` (77%) | 0 |
| t36k | Five solo (devmap) | **672 / 2048** | 771 | `fx 368 / 500` (74%) | 0 |
| t36n | Private host + one guest, Kino | **674 / 2048** | host 778 / guest 778 | `fx 387 / 500` | host 0, guest 0 |
| t36o | `Host 10 Players` + `Join Game` equivalent, port 3074, Kino | **674 / 2048** | 778 | `fx 387 / 500` | host 0, guest 0 |
| t36p | Kino -> `map mp_array` | **872 / 2048** | not captured (F10 lost) | `image 4268 / 4608` (yellow, 92.6%; see 7) | 3 (known teardown assert) |
| t36q | Kino pause menu, then the idle solo game over -> `mp_array` | 674 / 2048 before pause | 778 | `fx 387 / 500` | 3 (known teardown assert) |

- t36n: `xblive_privatematch 1`, guest `online (connect command)`, host and guest both
  `CA_ACTIVE`, `2 names`, `start_of_round n=2`, no assert, both exit 0.
- t36o: same join shape as `Host 10 Players.bat` (`sv_maxclients 10`, `com_maxclients 10`,
  `bo1_expectedplayers 10`, port 3074); only two players were present, so the round started
  when the host/test policy allowed it (`start_of_round n=2`) and the host overlay was
  captured after the join.
- t36q: the pause capture shows RESUME CARNAGE / SETTINGS / RESTART LEVEL / QUIT with the
  overlay; `bo1_audio 1` logged `snd_pause paused ... gamePaused=1` and
  `snd_pause resumed ... gamePaused=0`. The player was left idle, so the zombie game over
  ran `map_rotate` -> `map mp_array` (the original failing path) and did not hit a rawfile
  error. The exit then hit the known teardown assert.
- The scripted menu path was also measured on an isolated harness (`t36a`/`t36c`, run
  folder only, with `bo1_clientCommands`): Kino menu start, overlay **674 / 2048**,
  `listassetpool 36` **778**, ESC pause + sound pause/resume, Quit returned to
  `Server: frontend`. JPGs `docs/shots/task36-kino-menu-solo-budgets.jpg`,
  `docs/shots/task36-kino-solo-frontend.jpg`. Exit 3 is the same known teardown assert
  (report `20261127-193814` / `20261127-194430`).

### Threshold decision

The user's protocol: `< 1400` comfortable, `1400-1799` note, `>= 1800` (yellow) stop.
The maximum measured rawfile value is **1031 / 2048 (50.3%)** from `listassetpool 36` at
the `mp_array` transition; the extra-pool overlay at the same transition reads 872 / 2048
and on the two maps 674 / 672. That is below 1400: **comfortable, no pool increase**.
No run printed any `Exceeded limit` line for any asset type. The pool was not raised above
2048.

## 7. Other-pool checks

`cg_drawBudgets 2` draws every pool with capacity >= 64. The heaviest non-rawfile pool on
Kino is `fx 387 / 500` (white), and on Five `fx 368 / 500`; `stringtable 382 / 576` (66%)
and `xmodel 534-710 / 1000` are next. At the `mp_array` team-select screen the overlay
shows `image 4268 / 4608` (yellow, 92.6%) and `stringtable 536 / 576` (yellow):
`DB_GetAssetTypeUsageInfo` counts hash/default/override entries, not just entries allocated
from the pool, so the image row can read above 100% while the allocation path logs no
`Exceeded limit of 4608 'image' assets`. It is recorded as the heaviest other pool at that
point, not as a pool failure; no image pool was raised. `xanim 3427 / 6000`,
`material 3040 / 4096`, `fx 415 / 500` and `xmodel 815 / 1000` follow.

## 8. Pre-existing issues (not introduced here, not fixed here)

### 8.1 `cscr_stringlist.cpp(142)` teardown assert

Every scripted front-end -> level run and every run that ends in a map change/teardown
asserts:

```
clientscript\cscr_stringlist.cpp(142): (!gScrStringDebugGlob[inst]->totalRefCount)
exception 0x80000003 (breakpoint), same address in each build
last lines: PMem_Free(en_code_pre_gfx_mp, Low/High) ... (no Exceeded limit)
```

Reports from this task: `20261127-193152` (H4), `193531` (H7 dedicated), `193814`
(t36a), `194057` (t36b), `194430` (t36c), `195236` (t36g isolated transition), `202431`
(t36l), `203157` (t36p), `203647` (t36q). It fires with `bo1_autoquit` and with
`WM_CLOSE`/quit, i.e. in the shutdown path, not during play. Task 35 documented it and
reproduced it on the pre-task build `6d978c5`; `20261127-183507-6d978c5-dirty-client`
still shows the same assert before Task 35 and before this change. A headed process can
show the crash dialog while the report is written (the owner saw this); the report is
`reason: assert`, not a rawfile error.

### 8.2 `r_image.cpp(225)` image-list assert (new signature for Task 36, proven pre-existing)

First seen in `20261127-195647` (headed, `+devmap zombie_pentagon`, 3 mods) while the
debug key path set `cg_drawFPS 2`:

```
gfx_d3d\r_image.cpp(225): imageList->count < ARRAY_COUNT( imageList->image )
exception 0x80000003, role listen-server client, map zombie_pentagon, players 1
no Exceeded limit in log or log-tail
```

Root cause (independent of the rawfile pool): `R_AddImageToList`
(`src/gfx_d3d/r_image.cpp:89-102`) does

```cpp
data[(int)data->xmodelPieces++ + 1] = header;
```

`data->xmodelPieces` is an `XModelPieces *`, so the post-increment advances the shared
4-byte count by `sizeof(XModelPieces)` = 12 instead of 1 (the compiled code is
`ADD dword ptr [ESI], 0xc`). The assert compares that count with
`ARRAY_COUNT(imageList->image)` = 7168 (`src/gfx_d3d/r_image.h:23`), so it trips after
about 598 images, not 7168; the real image count is 3917 (`listassetpool 8` on Five).
It runs only when `cg_drawFPS >= 2`: `CG_DrawFPS` calls `R_TrackStatistics(&rendererStats)`
(`src/cgame/cg_draw_debug.cpp:1157`), `RB_IssueRenderCommands` then calls
`R_SumOfUsedImages` (`src/gfx_d3d/rb_backend.cpp:361`) and that enumerates images. With
`cg_drawFPS 1` the budget block at `cg_draw_debug.cpp:1189` still draws and
`rg.globalstats` stays 0, so no image enumeration happens.

A/B proof (same `+devmap zombie_pentagon`, 3 mods, `bo1_clientCommands "18000:cg_drawFPS 2"`,
headless):
- current build (this change): `20261127-200010`, `20261127-200750` - same assert.
- base build without the change: exe `build\run\t35b-host\BO1Zombies.exe`, Task 35 binary
  `BO1 1ed1e7f-dirty 2026-11-27T17:10:15Z`, 11,609,600 B, SHA-256
  `7A95963430DE56A8B1155D82BA212B6EB4994623B5980ADAE9B39CEF3EF3B0DE` -
  `20261127-200127`, same assert.
The 2048 change only alters `g_poolSize[ASSET_TYPE_RAWFILE]`, an unrelated pool, and the
base binary shows the identical failure, so the change is **not implicated**. It was not
fixed here because Task 36 is a one-line rawfile task; the acceptance overlay uses
`cg_drawFPS 1`, which avoids the path. The code fix landed in Task 37
(`docs/task37-pool-budget-followups.md`).

## 9. Crashdumps ledger (Task 36 runs)

Per-run folders are under `C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps`. The folder
was listed before each run, once while the process was up, and once after exit+16 s; each
new report was extracted and classified. Full ledger in `%TEMP%\opencode\t36-crash-ledger.txt`.

| Report | Run | Signature | Classification |
|---|---|---|---|
| 20261127-193152 | H4 headless Kino->mp_array | cscr_stringlist(142) | pre-existing teardown |
| 20261127-193531 | H7 dedicated chain | cscr_stringlist(142) | pre-existing teardown |
| 20261127-193814 | t36a headed menu solo | cscr_stringlist(142) | pre-existing teardown |
| 20261127-194057 | t36b headed menu solo | cscr_stringlist(142) | pre-existing teardown |
| 20261127-194430 | t36c headed menu solo overlay | cscr_stringlist(142) | pre-existing teardown |
| 20261127-195236 | t36g isolated headed transition | cscr_stringlist(142) | pre-existing teardown |
| 20261127-195647 | t36i normal-host console attempt | r_image.cpp(225) | pre-existing decompilation bug (8.2) |
| 20261127-200010 | current build, cg_drawFPS 2 repro | r_image.cpp(225) | same, A/B current |
| 20261127-200127 | base build 1ed1e7f, cg_drawFPS 2 | r_image.cpp(225) | same, A/B base (proof) |
| 20261127-200750 | current build, late cg_drawFPS 2 | r_image.cpp(225) | same |
| 20261127-202431 | t36l aborted menu harness | cscr_stringlist(142) | pre-existing teardown |
| 20261127-203157 | t36p normal-host transition | cscr_stringlist(142) | pre-existing teardown |
| 20261127-203647 | t36q pause/game-over | cscr_stringlist(142) | pre-existing teardown |

No report contains an `Exceeded limit` line (the older `20261127-165700/181631` sys_error
reports are the original rawfile evidence this task fixes).

## 10. Files / evidence

- Code: `src/database/db_registry.cpp:99`.
- Logs: `%TEMP%\opencode\t36-h1-frontend.log`, `t36-h2-kino.log`, `t36-h3-five.log`,
  `t36-h4-mparray.log`, `t36-h5-host.log`, `t36-h5-guest.log`, `t36-h6-dedicated.log`,
  `t36-h7-transition.log`; headed `build\run\t36{m,k,n,o,p,q}-*/main\console_mp.log`;
  A/B `t36-ab-new.log`, `t36-imgcount-five.log`, `t36-imgcount-late.log`.
- JPGs: `docs/shots/task36-kino-budgets.jpg`, `task36-five-budgets.jpg`,
  `task36-host-guest-budgets.jpg`, `task36-host10-budgets.jpg`,
  `task36-mparray-budgets.jpg`, `task36-kino-pause.jpg`,
  `task36-kino-menu-solo-budgets.jpg`, `task36-kino-solo-frontend.jpg`
  (also copied to `%TEMP%\opencode`).
- Crash reports: the ids in section 9 under
  `C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps\`.

## 11. Limitations

- The spec's headless 10-client stress (section 6.2.3) was not repeated: the rawfile count
  is per process and does not grow with client count (solo, host+guest and the dedicated
  server all read 778), and 10-player joins were verified in Task 9. The 2-player private
  host+guest is the scenario that used to crash and it passed.
- The `mp_array` transition ends on the MP team-select screen; the match beyond team
  selection was not played, so rawfiles added after that point are not measured.
- The image row at `mp_array` reads 4268 / 4608 (yellow, 92.6%) because the overlay counts hash and
  override entries; no `Exceeded limit` was logged, but the color is recorded honestly.
  `stringtable` is yellow at 536 / 576.
- `r_image.cpp(225)` (section 8.2) is an independent, pre-existing decompilation bug. It
  blocks `cg_drawFPS 2`, not `cg_drawBudgets 2`; it was not fixed here (one-file task).
- The `cscr_stringlist.cpp(142)` teardown assert is pre-existing (section 8.1) and can
  leave a crash dialog on a headed exit; it is not a Task 36 regression.
- Loopback only: no Steam/back-end, no server-browser/quickmatch path.
