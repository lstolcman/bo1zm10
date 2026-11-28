# Task 37 - other-pool budgets and the `r_image` list fix

Status: **DONE** (2026-11-28).
Repo: `C:\dev\projects\github\bo1zm10`
Base build: Task 36, `BO1 91722e2-dirty 2026-11-27T18:26:55Z Release Win32`,
`build\Release\BO1Zombies.exe` 11,609,600 B, SHA-256
`2C06E5751680848E0D37EEA52339F4A9D9DDCBB48C51E6E15DB482AF57722574`.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md`,
`dev/tasks/README.md` and the "Current state" block of `handoff.md` before
editing. **Do not touch `POOLSIZE_RAWFILE`.** Task 36 changed only that one
line (1024 -> 2048) and closed the rawfile issue at a measured max of 1031/2048.
Everything below is a separate observation from the Task 36 overlay, not a rawfile
regression and not a repair that Task 36 made.

## 1. Goal

Close the four residual observations left after Task 36:

1. the `image` row that the Task 36 write-up reports as `4268 / 4096` red (the
   screenshot reads `4268 / 4608` yellow, section 3);
2. the `stringtable` row at `536 / 576` yellow;
3. the `fx` row at `387 / 500` (Kino) and `415 / 500` (`mp_array`);
4. the `r_image.cpp(225)` image-list assert, a real decompilation bug that blocks
   `cg_drawFPS 2`.

Items 1-3 are budget/headroom decisions, not confirmed overflows: no
`Exceeded limit` line was logged for any asset type in Task 36. Item 4 is a code
bug and is independent of the pools.

## 2. What Task 36 did and did not do

Task 36 was deliberately a one-line change: `POOLSIZE_RAWFILE` 1024 -> 2048
(`src/database/db_registry.cpp:99`); `POOLSIZE_RAWFILE_MOD` stayed 2048. No other
pool capacity was changed, and no other issue was fixed. The readings below are
observations from the `cg_drawBudgets 2` overlay.

| Reading | Task 36 status | Why |
|---|---|---|
| `image 4268 / 4096` "red" | not fixed | Reported as a counter artifact; the real capacity is 4608, see section 3 |
| `stringtable 536 / 576` yellow | not fixed | Measured, close to the limit, outside Task 36's scope |
| `fx 387 / 500` Kino, `368 / 500` Five, `415 / 500` `mp_array` | not fixed | Heaviest real pool after rawfiles, but 77-83% and comfortable |
| `r_image.cpp(225)` assert | not fixed | Separate pre-existing decompilation bug at `r_image.cpp:101` (pointer used as an index), only through `cg_drawFPS 2`, proven on the base build |

## 3. Corrected evidence: image capacity is 4608, not 4096

`docs/shots/task36-mparray-budgets.jpg` reads:

```
4268 / 4608 image
 536 / 576  stringtable
 415 / 500  fx
 872 / 2048 rawfile
```

`POOLSIZE_IMAGE` is **4608** (`src/database/db_registry.cpp:61`), and
`POOLSIZE_IMAGE_MOD` is 8192 (`:62`). So:

- `4268 / 4608` = **92.6%**, yellow (the overlay is yellow at >= 88% and red at
  >= 95%); 340 entries are free.
- The real pool dump is lower than the overlay count: the mod's `BO1_IMAGEPOOL`
  line on Five (`%TEMP%\opencode\t36-imgcount-five.log:22162`) reads
  `{"pool":4608,"in_use":3949,"highest_in_use":3948,"first_never_used":3949}`,
  i.e. **3949/4608 (85.7%)** of the pool is actually in use. The overlay's 4268
  is the number of hash entries (including overrides), not pool occupancy.
- The `4096` in `docs/task36-rawfile-pool-2048.md` (table row `t36p`, section 7
  and limitations), the Task 36 entries in `PROGRESS.md` and `handoff.md`, and
  the Task 36 stub `dev/tasks/task36-rawfile-pool-2048/` is a transcription
  error; 4096 is `POOLSIZE_MATERIAL`, not the image pool. `PLAN.md` no longer
  holds task details.
- "Red / over 100%" is therefore wrong for this capture. It is close (92.6%),
  not above the pool.

`DB_GetAssetTypeUsageInfo` (`src/database/db_registry.cpp:1068-1078`) calls
`DB_GetAllXAssetOfType`, whose fast-file path
(`src/universal/com_memory.cpp:447-453` ->
`src/database/db_registry.cpp:2244-2280`) walks the hash table and counts every
entry of that type, **including overrides**, not the number of entries currently
allocated from the pool. So the row is an upper bound on entries and can read
above 100% while `DB_AllocXAssetHeader` logs no error. At this capture it does not
read above 100%. Do not use the row alone to size a pool.

Full `mp_array` snapshot for reference (same JPG):

| Row | Used / pool | % | Colour |
|---|---|---|---|
| image | 4268 / 4608 | 92.6% | yellow |
| stringtable | 536 / 576 | 93.1% | yellow |
| weapon | 1718 / 2048 | 83.9% | white |
| fx | 415 / 500 | 83.0% | white |
| xmodel | 815 / 1000 | 81.5% | white |
| material | 3040 / 4096 | 74.2% | white |
| xanim | 3427 / 6000 | 57.1% | white |
| rawfile | 872 / 2048 | 42.6% | white |

Kino snapshot: image 3368/4608 (73.1%), stringtable 382/576 (66.3%),
fx 387/500 (77.4%), rawfile 674/2048. Five: fx 368/500 (73.6%), rawfile
672/2048 (image/stringtable values were not recorded; capture them here).

## 4. Items

### 4.1 Correct the record (documentation only)

Change `4268 / 4096` to `4268 / 4608` and "red" to "yellow (92.6%)" in:

- `docs/task36-rawfile-pool-2048.md` (table row `t36p`, section 7, limitations);
- `dev/tasks/task36-rawfile-pool-2048/task36-rawfile-pool-2048.md` (stub);
- `dev/tasks/README.md` (Task 36 row, if it quotes the figure);
- `PROGRESS.md` Task 36 entry;
- `handoff.md` Task 36 entry. `PLAN.md` no longer holds task details.

Keep the correct caveat: the count includes hash/override entries, so it is an
upper bound, not pool occupancy. Do not rewrite the rest of the Task 36 history.

### 4.2 `image` headroom

Current: `POOLSIZE_IMAGE` 4608, `POOLSIZE_IMAGE_MOD` 8192,
`g_GfxImagePool` is `XAssetPool<GfxImage, POOLSIZE_IMAGE_MOD>` (8192 entries), and
`STREAM_MAX_IMAGE_PARTS_MOD` is 8192 (`src/gfx_d3d/r_stream.h:106`).

- Measure the worst case: Kino, Five, the `mp_array` transition, 3 mods, and the
  private host+guest path that used to crash. Record `listassetpool 8` and the
  overlay value. The `mp_array` capture is 4268/4608; a 10-player or mod run may
  be higher.
- Do **not** raise the pool just because the row is yellow. Raise it only if a
  run shows a real near-limit (>= 95%, red) or an actual
  `Exceeded limit of 4608 'image' assets`. Raising 4608 -> 8192 is free memory-wise
  because the pool array is already 8192, but it changes `g_poolSize`, so it is
  still a decision, not a silent cleanup.
- Keep `POOLSIZE_IMAGE_MOD` and `STREAM_MAX_IMAGE_PARTS_MOD` equal if the runtime
  size changes.

### 4.3 `stringtable` headroom

Current: `POOLSIZE_STRINGTABLE` 576, `POOLSIZE_STRINGTABLE_MOD` 768;
`g_StringTablePool` is `XAssetPool<StringTable, POOLSIZE_STRINGTABLE_MOD>` (768
entries), so 576 -> 768 is free.

- `mp_array` reads 536/576 (93.1%, yellow), i.e. 40 free; Kino reads 382/576
  (66.3%). Measure the worst case (the `mp_array` transition and the 3-mod
  host+guest run).
- If the max stays at 536, a free raise to 768 gives 232 free and removes the
  yellow row. Recommend it, but report the number and get the user's decision
  first; do not change the capacity silently.
- Re-run the same map matrix after any change and confirm the row is white and
  no `Exceeded limit` appears.

### 4.4 `fx` headroom (record, no change expected)

Current: `POOLSIZE_FX` 500, `POOLSIZE_FX_MOD` 1600. Readings: 387/500 Kino
(77.4%), 368/500 Five (73.6%), 415/500 `mp_array` (83.0%). All white, ~17%
headroom in the worst capture.

- Record the numbers in the Task 37 write-up and close the item unless a real
  `Exceeded limit of 500 'fx' assets` appears.
- The 500 value is deliberate: `db_registry.cpp:90` notes that 800 previously
  ran out on Five with temple+coast+moon, so do not lower it and do not raise it
  without a measured reason.

### 4.5 `r_image.cpp(225)` image-list assert

This is the only code fix in the task. Evidence: report `20261127-195647`,
`gfx_d3d\r_image.cpp(225): imageList->count < ARRAY_COUNT( imageList->image )`,
role listen-server client, map `zombie_pentagon`, 1 player, 3 mods, reached only
when the debug key path sets `cg_drawFPS 2`. A/B reproduced on the base `1ed1e7f`
binary (`20261127-200127`).

Path: `CG_DrawFPS` -> `R_TrackStatistics` (`src/cgame/cg_draw_debug.cpp:1157`) ->
`R_SumOfUsedImages` (`src/gfx_d3d/rb_backend.cpp:361`) -> `R_GetImageList` ->
`R_AddImageToList`.

Current code (`src/gfx_d3d/r_image.cpp:89-102`):

```cpp
void __cdecl R_AddImageToList(XAssetHeader header, XAssetHeader *data)
{
    if ( (unsigned int)data->xmodelPieces >= sizeof(((ImageList *)0)->image) / sizeof(GfxImage *)
        && !Assert_MyHandler(... "imageList->count < ARRAY_COUNT( imageList->image )") )
    {
        __debugbreak();
    }
    data[(int)data->xmodelPieces++ + 1] = header;
}
```

`data` is really an `ImageList *`. The decompiled expression treats the first
4 bytes (the `count` field) as a pointer/index and post-increments
`data->xmodelPieces`, so the count advances by `sizeof(XModelPieces)` = 12
instead of 1 (the compiled code is `ADD dword ptr [ESI], 0xc`). The assert
compares that inflated count with `ARRAY_COUNT(imageList->image)`, so it trips
after about 598 images, not 7168; the real image entry count is around 4000
(4268 entries at `mp_array`; 3949 pool in_use on Five).

Fix shape (verify against the surrounding code, keep the assert):

```cpp
ImageList *imageList = (ImageList *)data;
if ( imageList->count >= ARRAY_COUNT(imageList->image) && !Assert_MyHandler(...) )
    __debugbreak();
imageList->image[imageList->count++] = header.image;
```

Also reconcile the list capacity with the pool:

- `ImageList::image[7168]` (`src/gfx_d3d/r_image.h:23`) still says
  `7168 = POOLSIZE_IMAGE_MOD`, but `POOLSIZE_IMAGE_MOD` is now **8192**
  (`src/database/db_registry.cpp:62`). Under `bo1_mod_zones` the pool has 8192
  entries but the list can hold 7168, so a full pool would assert at 7168. Decide
  and test whether to raise the array to `POOLSIZE_IMAGE_MOD` (adds ~4 KB to the
  `ImageList` stack object) or to keep the smaller guard. Do not leave the stale
  comment.
- The list uses `DB_EnumXAssets(..., includeOverride=1)`, so its count is entries,
  not unique pool allocations; size the bound against the actual entry count, not
  only `POOLSIZE_IMAGE`.

## 5. Change policy

- No blind pool raises. A row is a count of entries, not proof of a pool
  overflow. Only a real `Exceeded limit of N '<type>' assets` or a reproducible
  >= 95% (red) worst-case run justifies a capacity change.
- Raises that stay within the existing `*_MOD` array (image 4608 -> 8192,
  stringtable 576 -> 768) are free memory-wise, but still report the number and
  get the user's decision before changing them.
- A raise beyond the `*_MOD` array adds memory; do not do it without an explicit
  user decision.
- Do not change `POOLSIZE_RAWFILE`; 2048 is Task 36's result and 1031/2048 is
  comfortable.
- Keep `cg_drawFPS 1` + `cg_drawBudgets 2` as the acceptance overlay until the
  `r_image` fix lands; `cg_drawFPS 2` is the repro path for item 4.5, not a budget
  tool.

## 6. Build

Close the running `BO1Zombies.exe` processes (they lock the exe; the user
authorized closing the server for testing). From the repo in an **x86** VS 2022
developer prompt:

```powershell
set UseEnv=true
cmake --build build --config Release -- /p:UseEnv=true
```

Record exe size, banner, SHA-256 and new warnings
(`%TEMP%\opencode\t37-build-1.log`).

## 7. Test plan

### 7.1 `r_image` fix

1. Base build A/B is already recorded (`20261127-200127`); no need to redo it.
2. New build, headed 800x600, 3 mods:
   - `+devmap zombie_theater`, `cg_drawFPS 2`, wait > 60 s: no
     `r_image.cpp(225)` assert;
   - `+devmap zombie_pentagon`, same;
   - the `mp_array` transition, same;
   - `imagelist` / `R_ImageList_Output`: the reported count matches
     `listassetpool 8` (entries), no write past the array.
3. Repeat with `bo1_mod_zones` on the command line (image pool 8192): fill/warm
   the image list, confirm the cap and stack use are safe.
4. `cg_drawFPS 1` + `cg_drawBudgets 2`: the budget block still draws; no new
   assert.

### 7.2 Budget snapshots

For Kino, Five, `mp_array`, and the private host+guest path:

- `cg_drawBudgets 2`, screenshot, read the `image`, `stringtable`, `fx` and
  `rawfile` rows;
- `listassetpool 8` (image) and the stringtable equivalent;
- grep the whole log for **any** `Exceeded limit of` line, not only rawfile.

### 7.3 Rawfile regression

The Task 36 numbers must not move: front end 659, Kino 778, Five 771, `mp_array`
1031, host+guest 778/778. If any rawfile value changes, stop and report; this
task must not touch `POOLSIZE_RAWFILE`.

Stop and report to the user at any red (>= 95%) pool, any `Exceeded limit`, or
before changing an image/stringtable capacity.

## 8. Acceptance criteria

- `cg_drawFPS 2` no longer asserts on Kino, Five or the `mp_array` transition,
  with and without mods; the `imagelist` count matches `listassetpool 8`.
- `ImageList` capacity is >= the pool size used in the test and the stale
  `7168 = POOLSIZE_IMAGE_MOD` comment is fixed.
- The docs/plan/handoff no longer say `image 4268 / 4096` red; they say
  `4268 / 4608` yellow (92.6%), with the entry-count caveat.
- `stringtable` and `fx` numbers are recorded; any capacity change is
  evidence-based, free, re-tested, and has the user's decision recorded.
- No `Exceeded limit` for any asset type; rawfile max stays 1031/2048.
- No new compiler warnings and no new crash signature.

## 9. Docs and commit

- New write-up `docs/task37-pool-budget-followups.md`: symptom, conditions, root
  cause (`r_image.cpp:101` pointer/count bug and the `ImageList` 7168 vs 8192
  mismatch), the corrected image capacity, the budget table, validation and
  limitations.
- Correct the Task 36 lines listed in 4.1.
- Update this spec's Result section, `dev/tasks/README.md` (Task 37 row to
  DONE), `PROGRESS.md` and the current-state block of `handoff.md`. `PLAN.md`
  no longer holds task status or specs; do not add them there.
- Commit per `AGENTS.md` (what happened, conditions, root cause, fix, validation,
  files/evidence, limitations). Do not stage unrelated `COMPILING.md`,
  `README.md` or the untracked `task8*` files.

## 10. Risks / limitations

- The overlay counts hash/override entries, not allocated pool entries; it is an
  upper bound. A red row is a warning, not a proof of an overflow.
- Raising the image pool to 8192 changes `g_poolSize` and the `ImageList` stack
  footprint; re-test the stack and the mod path.
- `r_image` is reached only through `cg_drawFPS 2`; normal play and
  `cg_drawBudgets 2` do not exercise it, so a green normal run does not prove the
  fix. The A/B repro is the proof.
- The Task 36 `cscr_stringlist.cpp(142)` teardown assert is a separate
  pre-existing shutdown issue; it is not part of this task.
- No Steam/DW or server-browser path is involved.

---

## Result / detailed summary (fill after implementation)

Status: **DONE** (2026-11-28). Full write-up: `docs/task37-pool-budget-followups.md`.
Build `BO1 fd14841-dirty 2026-11-28T02:12:39Z Release Win32`, exe 11,609,088 B,
SHA-256 `0AA6F15226090FCD380A4A460B240191A3BDB22894C6AB582A6897A9C8B034EB`; no new
warning on the changed lines.

- **Code:** `R_AddImageToList` (`src/gfx_d3d/r_image.cpp:89`) now counts by one and
  stores `header.image` (`imageList->image[imageList->count++]`), keeps the
  `Assert_MyHandler`/`__debugbreak` message and returns instead of writing when the
  assert is non-fatal. `ImageList::image` is `IMAGELIST_MAX_IMAGES 8192` =
  `POOLSIZE_IMAGE_MOD` (stale `7168` comment removed); the stack object grows to
  `0x8004` and was exercised on the render thread.
- **Docs:** `4268 / 4096` red -> `4268 / 4608` yellow (92.6%) in
  `docs/task36-rawfile-pool-2048.md`, the Task 36 stub, `PROGRESS.md` and
  `handoff.md`; the entry-count caveat is kept and refined (the overlay excludes
  override entries, `listassetpool`/`R_GetImageList` include them).
- **Measured (3 mods):** Kino image 3368/4608, stringtable 382/576, fx 387/500,
  rawfile 674/2048 overlay / 778 list; Five image 3718/4608, stringtable 382/576,
  fx 368/500, rawfile 672/2048 / 771; Kino -> `mp_array` image 4268/4608 (92.6%),
  stringtable 536/576 (93.1%), rawfile 872/2048; private host + guest image 3563
  entries / 3595 in use, stringtable 392/391, rawfile 778/778; `bo1_mod_zones`
  (image pool 8192) image 5884 entries / 5916 in use, stringtable 382/768,
  rawfile 958/2048. No `Exceeded limit of` in any log; rawfile values unchanged.
- **Validation:** `cg_drawFPS 2` held 70 s on Kino, Five, the `mp_array` transition
  and the 8192-pool run - no `r_image.cpp(225)` assert; the live "before" binary
  (rebuild that skipped `r_image.cpp`) asserted at 225. `cg_drawFPS 1` +
  `cg_drawBudgets 2` still draws. `imagelist` is a null stub, so the list content is
  proven by the per-frame `R_SumOfUsedImages` memory-total assert (never fired).
- **New signatures:** `com_constantconfigstrings.cpp(99): gametype[0]` on the idle
  game-over -> `mp_array` rotation; reproduced on an exe built from `fd14841` without
  the `r_image` edits, so independent of this task and evidence for Task 48.
  `cscr_stringlist.cpp(142)` remains the known teardown assert.
- **Capacity:** no pool changed; `POOLSIZE_RAWFILE` stays 2048. Recommendation only:
  image 4608 -> 8192 and stringtable 576 -> 768 are memory-free (inside the `*_MOD`
  arrays) and would remove the two yellow `mp_array` rows; the owner decides.
- **Limitation:** the nightmare mod cannot load its cross-map scripts here, so the
  8192 test used `bo1_mod_zones` + the normal 3 mods (5916/8192); `listassetpool` is
  lost on the `mp_array` team screen (same as Task 36).
