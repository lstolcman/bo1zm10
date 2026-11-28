# Task 37 - other-pool budgets and the `r_image` list fix

Status: **DONE** (2026-11-28). Build `BO1 fd14841-dirty 2026-11-28T02:12:39Z Release
Win32`, `build\Release\BO1Zombies.exe` 11,609,088 B, SHA-256
`0AA6F15226090FCD380A4A460B240191A3BDB22894C6AB582A6897A9C8B034EB`.
Base: `main` = `fd14841`. `POOLSIZE_RAWFILE` was not touched (2048, Task 36).

## 1. Symptom

`cg_drawFPS 2` crashed any zombie map with

```
gfx_d3d\r_image.cpp(225): imageList->count < ARRAY_COUNT( imageList->image )
exception 0x80000003, role listen-server client
```

Reports `20261127-195647` (pentagon), `20261127-200010`, `20261127-200750`; A/B on
the Task 35 binary `20261127-200127` showed the same assert, so it predates Task 36.
`cg_drawFPS 1` and `cg_drawBudgets 2` were unaffected, so the acceptance overlay hid
it.

Separately, the Task 36 write-up recorded `image 4268 / 4096` red at the `mp_array`
transition. The screenshot (`docs/shots/task36-mparray-budgets.jpg`) reads
`4268 / 4608`, and `POOLSIZE_IMAGE` is 4608 (`src/database/db_registry.cpp:61`);
4096 is `POOLSIZE_MATERIAL`. That transcription error is corrected in
`docs/task36-rawfile-pool-2048.md`, the Task 36 stub, `PROGRESS.md` and `handoff.md`
(item 4.1 of the spec).

## 2. Conditions

- Windows 10 19044, x86 Release, MSVC 19.44, 800x600 windowed headed host.
- Zombies (`bo1_zombies` default 1), `fs_mods "kbcoop task8shots task10lobby"`, plus
  one run with `bo1_mod_zones "zombie_temple zombie_coast zombie_moon"` (image pool
  8192).
- Maps: Kino der Toten (`zombie_theater`), Five (`zombie_pentagon`), the
  `map mp_array` transition, and the private host + guest path.
- The path is only reachable through `cg_drawFPS >= 2`: `CG_DrawFPS`
  (`src/cgame/cg_draw_debug.cpp:1157`) calls `R_TrackStatistics`, the backend calls
  `R_SumOfUsedImages` (`src/gfx_d3d/rb_backend.cpp:361`), and that enumerates every
  image through `R_GetImageList` -> `R_AddImageToList`.

## 3. Root cause

`R_AddImageToList` received the `ImageList` as its `void *` and the decompiled body
treated the first 4 bytes (`ImageList::count`) as an `XModelPieces *`:

```cpp
if ( (unsigned int)data->xmodelPieces >= sizeof(((ImageList *)0)->image) / sizeof(GfxImage *)
    && !Assert_MyHandler(..., "imageList->count < ARRAY_COUNT( imageList->image )") )
    __debugbreak();
data[(int)data->xmodelPieces++ + 1] = header;
```

`data->xmodelPieces++` reads `count` and adds `sizeof(XModelPieces)` = 12 (the retail
instruction is `ADD dword ptr [ESI], 0xC`), while each call appends one image. The
assert therefore compares `12 * images` with the array size and trips after about 598
images instead of at the real cap; with a non-fatal assert
(`bo1_assert_nonfatal`) the same expression then indexes 12x past the array and reads
and writes outside `ImageList`.

Second defect: `ImageList::image[7168]` (`src/gfx_d3d/r_image.h:23`) still carried the
comment `7168 = POOLSIZE_IMAGE_MOD`, but `POOLSIZE_IMAGE_MOD` is **8192**
(`src/database/db_registry.cpp:62`). Under `bo1_mod_zones` a full 8192-entry pool would
have asserted (or written past the array) at 7168.

## 4. Fix

`src/gfx_d3d/r_image.cpp:89` now treats the argument as an `ImageList *`, counts by
one, stores `header.image`, keeps the same `Assert_MyHandler` + `__debugbreak` message
at line 225, and returns instead of writing when the assert is non-fatal:

```cpp
ImageList *imageList = (ImageList *)data;
if ( imageList->count >= ARRAY_COUNT(imageList->image) )
{
    if ( !Assert_MyHandler(..., "imageList->count < ARRAY_COUNT( imageList->image )") )
        __debugbreak();
    return;
}
imageList->image[imageList->count++] = header.image;
```

`src/gfx_d3d/r_image.h` sizes the list with `IMAGELIST_MAX_IMAGES 8192` (= 
`POOLSIZE_IMAGE_MOD`, comment rewritten) and the stale `7168` comment is gone.
`sizeof(ImageList)` is now 0x8004 (4 + 8192 * 4). The three live users are stack
locals (`R_SumOfUsedImages`, `R_ImageList_Output` and `RB_TouchAllImages`); the
largest frame grows by 16 KB, well inside the default 1 MB thread stacks, and the
`bo1_mod_zones` run below exercised it on the render thread without a fault.
The retail ABI choice (`XAssetHeader header` by value, `void *inData`) is unchanged.

## 5. Corrected image capacity

`4268 / 4608` = **92.6%**, yellow by the overlay rule white < 88%, yellow 88-95%,
red >= 95%; 340 entries are free. It is not red and not over 100%. The row is an
entry count, not pool occupancy:

- `DB_GetAllXAssetOfType_FastFile` (the overlay,
  `src/database/db_registry.cpp:2244`) walks the hash table and stops at each entry,
  so it **excludes** the override chain.
- `listassetpool` and `R_GetImageList` (`DB_EnumXAssets_FastFile`,
  `src/database/db_registry.cpp:1223`) walk the hash table **and** each entry's
  `nextOverride` chain.
- That is why `listassetpool 8` reads 195-198 more than the overlay row on the same
  frame (Kino 3563 vs 3368, Five 3917 vs 3718): the difference is override entries.
- The real pool occupancy is the `BO1_IMAGEPOOL` line from `listassetpool 8`:
  Kino 3595/4608 (78.0%), Five 3949/4608 (85.7%).

## 6. Budget snapshots (3 mods unless noted)

Overlay = `cg_drawBudgets 2` row (`numUsed / g_poolSize`); "list" = the `Total of N
assets in <type> pool` line from `listassetpool 8` / `36` / `37`. Every snapshot was
taken with `cg_drawFPS 2` held for 70 s (the host + guest run used `cg_drawFPS 1`).
The `mp_array` team screen loses the `listassetpool` key bind (same as Task 36
`t36p`), so only the overlay is available there.

| Scenario | image overlay | image list (`in_use`/pool) | stringtable overlay / list | fx | rawfile overlay / list |
|---|---|---|---|---|---|
| Kino (`zombie_theater`) | 3368 / 4608 (73.1%) | 3563 (3595 / 4608, 78.0%) | 382 / 576 (66.3%) / 392 | 387 / 500 (77.4%) | 674 / 2048 / **778** |
| Five (`zombie_pentagon`) | 3718 / 4608 (80.7%) | 3917 (3949 / 4608, 85.7%) | 382 / 576 (66.3%) / 392 | 368 / 500 (73.6%) | 672 / 2048 / **771** |
| Kino -> `mp_array` | **4268 / 4608 (92.6%, yellow)** | not captured (bind lost) | **536 / 576 (93.1%, yellow)** | 415 / 500 (83.0%) | 872 / 2048 / not captured |
| private host + guest, Kino | host 3368 / 4608 | host 3563, guest 3563 (both 3595 / 4608) | host 392, guest 391 | 387 / 500 | **778 / 778** |
| `bo1_mod_zones`, Kino (image pool 8192) | 5889 / 8192 (71.9%) | 5884 (5916 / 8192, 72.2%) | 382 / 768 (49.7%) | 846 / 1600 (52.9%) | 958 / 2048 / **1062** |

Rawfile regression check (spec 7.3, Task 36 numbers in brackets): front end not
re-run; Kino 778 [778], Five 771 [771], `mp_array` overlay 872 [872], host+guest
778/778 [778/778]. Nothing moved; `POOLSIZE_RAWFILE` is untouched.

Other rows seen in the same captures (unchanged, recorded for completeness):
`xanim 2797-3427 / 6000`, `xmodel 534-815 / 1000`, `material 2633-3040 / 4096`,
`techset 286-339 / 2048`, `localize 9390-9524 / 16384`. Two pre-existing saturated
rows are identical to the Task 36 capture (`docs/shots/task36-kino-budgets.jpg`):
`menu 1024 / 1024` (red by ratio) and `menufile 311 / 164` (190%). They count entries
that do not allocate from the pool (overrides/duplicates), no
`Exceeded limit of ... 'menu'/'menufile' assets` was ever logged, and they are
outside Task 37's four observations; they are recorded for the owner, not raised.

## 7. Validation

Build: forced recompile of `r_image.cpp` (`cmake --build build --config Release --
/p:UseEnv=true` after touching both files), no warning on the changed lines; the
file's three pre-existing C4302/C4244 warnings (lines 1339, 1439, 1563) are in
untouched code. `%TEMP%\opencode\t37-build-3.log`.

### 7.1 `r_image` (spec 7.1)

- Before (same harness, same flags, binary still carrying the decompiled expression):
  the first rebuild after the A/B did not recompile `r_image.cpp` because the
  restored file kept an older timestamp, so the exe still had the bug. `t37v`
  (`cg_drawFPS 2`, 3563 image entries) printed
  `gfx_d3d\r_image.cpp(225): imageList->count < ARRAY_COUNT( imageList->image )`
  within seconds -> report `20261128-031105`. This is the live "before" proof; the
  forced rebuild produced `0AA6F15...` and the assert never returned.
- After, headed 800x600, 3 mods, `cg_drawFPS 2` held 70 s each, capture at 5/35/70 s:
  - Kino `t37k3`: clean, exit 0, no assert (`docs/shots/task37-kino-fps2.jpg`);
  - Five `t37f`: clean, exit 0 (`docs/shots/task37-five-fps2.jpg`);
  - Kino -> `mp_array` `t37t`: 70 s on the team screen, no `r_image` assert; exit 3
    is the known `cscr_stringlist.cpp(142)` teardown assert (report
    `20261128-032432`), (`docs/shots/task37-mparray-fps2.jpg`);
  - private host + guest `t37p`: both exit 0, no assert, overlay with
    `cg_drawFPS 1` + `cg_drawBudgets 2` (`docs/shots/task37-hostguest-budgets.jpg`);
  - `bo1_mod_zones` (image pool 8192) `t37z6`: 5916/8192 image entries, 70 s of
    `cg_drawFPS 2`, exit 0 (`docs/shots/task37-modzones-fps2.jpg`).
- List count vs `listassetpool 8`: the shipped `imagelist` command is
  `BLOPS_NULLSUB` (`src/gfx_d3d/r_cmds.cpp:31`) and
  `streamFrontendGlob.outputImageList` is never set, so `R_ImageList_Output` cannot
  be invoked in a normal build; there is no console print of the list count. The
  list content is instead proven by `R_SumOfUsedImages` itself: after the fix its
  `usage->total == imageGlobals.totalMemory.platform[0]` assert
  (`r_image.cpp:281`) runs on every `cg_drawFPS 2` frame and never fired in any 70 s
  run. A truncated, duplicated or 12x-indexed list would make that sum differ from
  the tracked texture total and assert immediately. The list is fed by the same
  `DB_EnumXAssets(..., includeOverride=1)` walk that `listassetpool` uses.

### 7.2 Budgets (spec 7.2)

`listassetpool 8` (image), `36` (rawfile) and `37` (stringtable,
`ASSET_TYPE_STRINGTABLE = 0x25`) were read on every run; the counts are in section 6.
The whole log of every `build\run\t37*` folder was grepped for any
`Exceeded limit of` line: **none** for any asset type.

### 7.3 New crash signatures

- `com_constantconfigstrings.cpp(99): gametype[0]` (`20261128-023630`, `024146`,
  `030619`, `025248`): the idle solo player is downed, the game-over `map_rotate`
  loads `mp_array`, and the client's `CL_ParseGamestate` calls
  `CCS_LoadConstantConfigStrings` with an empty gametype string (symbolized stack:
  `CCS_LoadConstantConfigStrings+0xA2 <- CL_ParseGamestate+0x2CD <-
  CL_ParseServerMessage`). **Not caused by this task**: the same path asserts with an
  exe built from `fd14841` with the `r_image` edits absent (`t37xb`, report
  `20261128-025248`), and the same drive ends cleanly when the player survives. It is
  the zombie game-over -> `mp_array` rotation, i.e. the path Task 48 removes; recorded
  here as evidence for Task 48.
- Other reports from today's runs: `20261128-025414` (`fatal_com_error`,
  `r_image.cpp (679) CreateTexture ... Invalid call`) happened at `WM_CLOSE` on the
  reverted-code exe during `R_ReloadLostImages` (device recovery in the shutdown
  path, after the game had already stopped logging), not while the image list was
  active (the debug overlay was never enabled in that run - console input had gone
  to chat); not reproduced in any later run. `20261128-033327/033341`
  (`client.h(200): clientConnections`) came from force-closing the mod-zone probe
  processes. `20261128-034227/035332` (`free does not match allocation`, map
  `mp_array`) came from aborted `bo1_mod_zones`/nightmare probes whose script compile
  failed (`maps/_zombiemode_ai_director` missing). `20261128-032921/033547/034912`
  have no zip (crash handler re-entered on a killed process).
- The known `cscr_stringlist.cpp(142)` teardown assert still fires only when the
  process leaves a map (`t37t`, report `20261128-032432`); classified pre-existing and
  not part of this task.

## 8. Capacity decision

No pool capacity was changed. `POOLSIZE_RAWFILE` is still 2048 (Task 36's result).

Measured worst cases (3 mods): image overlay 4268/4608 (92.6%, yellow) at
`mp_array`; stringtable 536/576 (93.1%, yellow) at `mp_array`; fx 415/500 (83.0%) at
`mp_array`. With `bo1_mod_zones` the image pool is 8192 and the measured use is 5916
(72.2%).

Recommendation for the owner (unchanged by Task 37, needs the owner's decision):

- image `POOLSIZE_IMAGE` 4608 -> 8192, stringtable `POOLSIZE_STRINGTABLE` 576 -> 768.
  Both stay inside the already-allocated `*_MOD` arrays (`g_GfxImagePool` 8192,
  `g_StringTablePool` 768), so they add no memory; they only change `g_poolSize`.
  With the numbers above that removes the two yellow rows at `mp_array`
  (8192 -> 68% image, 768 -> 70% stringtable) without touching rawfile.
- No `Exceeded limit` and no red (>= 95%) *pool occupancy* justifies a raise on
  evidence grounds; this is headroom insurance, not a fix. The `menu 1024/1024` row
  is an entry-count artifact (see section 6) and needs no capacity change.

## 9. Files / evidence

- Code: `src/gfx_d3d/r_image.cpp` (`R_AddImageToList`), `src/gfx_d3d/r_image.h`
  (`IMAGELIST_MAX_IMAGES 8192`).
- Docs corrected: `docs/task36-rawfile-pool-2048.md`,
  `dev/tasks/task36-rawfile-pool-2048/task36-rawfile-pool-2048.md`, `PROGRESS.md`,
  `handoff.md`.
- JPGs: `docs/shots/task37-kino-fps2.jpg`, `task37-five-fps2.jpg`,
  `task37-mparray-fps2.jpg`, `task37-hostguest-budgets.jpg`,
  `task37-modzones-fps2.jpg`.
- Logs: `build\run\t37{k3,f,t,p,z6}-*/main\console_mp.log`,
  `%TEMP%\opencode\t37v-run.txt`, `t37xb-run.txt` (A/B), `t37-build-3.log`;
  harness `%TEMP%\opencode\t37-headed.ps1`, `t37-modzones.ps1`.
- Crash reports: the ids in section 7.3 under
  `C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps`.

## 10. Limitations

- `imagelist`/`R_ImageList_Output` is a null stub in this port, so the list count is
  validated through `R_SumOfUsedImages`' memory-total assert and the absence of the
  cap assert, not through a printed list.
- `listassetpool` is lost on the `mp_array` team screen (same as Task 36 `t36p`), so
  that scenario has overlay numbers only.
- The nightmare mod could not be used for the 8192 test: its scripts need
  `maps/_zombiemode_ai_director` from the extra zones and the load fails with a
  server script compile error in this install. The 8192 pool was exercised with
  `bo1_mod_zones "zombie_temple zombie_coast zombie_moon"` and the normal 3 mods
  (5916/8192); the L62 worst case (7066 images with five zones) is still below the
  new 8192 list and was not re-measured.
- The idle game-over path leaves `mp_array` with the `gametype[0]` assert
  (section 7.3); it is independent of this change and belongs to Task 48. The
  measurement runs avoid it by keeping the player alive (`god` via the F5 bind) and
  by using the `map mp_array` bind instead of the game over.
- The A/B for the `r_image` fix is the live `t37v` binary (same tree, stale object)
  plus the archived Task 36 base-binary evidence; the archived Task 35 A/B
  (`20261127-200127`) was not repeated.
