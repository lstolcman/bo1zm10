# Task 26 - crash report folder holds only `crash-report.zip`

Status: **DONE (2026-11-27)**. Extends Task 16b (`docs/task16b-crash-report.md`).
User instruction: "same only zipped, no extra files in crash". Code commits
`4ee753a` and `ba91fd2` (the second only names the over-cap dump in the dialog).

**Task 67 (2026-12-04) renamed the zip and added upload:** the file is now named
after the report folder (`<folder-name>.zip`) and a finished report can be
uploaded to Cloudflare R2 (`docs/task67-crash-upload-cloudflare.md`). The old
`crash-report.zip` is still accepted for retention and `bo1_crashreport_open` on
folders written by older builds. The text below keeps the old name.

After a successful crash the report folder now contains **exactly one file**,
`crash-report.zip`. The staging files are removed only after the zip has been
closed and structurally verified. A disabled zip, a failed zip, a failed
verification and a dump over `bo1_crash_zip_max_mb` are explicit, documented
fallbacks that never lose the report silently.

All of the change is in `src/win32/win_crashdump.cpp` (the single crash module);
no dvar default, no build-system file and no other subsystem changed.

## 1. What changed

| function / area | line (this commit) | change |
|---|---|---|
| `CrashZipVerify` | `:1857` | new: reopen the closed zip, find the end-of-central-directory record, compare the entry count with what was written, check the central-directory bounds against the file size, then walk every central-directory record and require a local file header at its offset. No file data is re-read (the CRC is computed while the writer copies). |
| `CrashZipReportFolder` | `:1985` | new `entryCount` out parameter; after `CloseHandle` the zip is verified. A zip that does not verify is deleted (that exact file, inside the report folder) and the caller keeps the folder. |
| `CrashRemoveStagedFile` | `:2406` | deletes one exact staging file name inside `r->folder`; refuses separators, `..`, the zip itself, a reparse point and any path outside the folder; logs each removal or refusal. |
| `CrashRemoveStaging` | `:2433` | after a verified zip: removes `crash.txt`, `report.md`, `system.txt`, `dvars.txt`, `mods.txt`, `log-tail.txt`, `README.txt`, `console_mp.log`, `games_mp.log`, `bo1_emergency.log`, `bo1_threads.log`, the dump **only when it is inside the zip**, and the `.bo1-crash-report` marker. |
| `CrashNoteFolderLayout` | `:2462` | re-scans the folder after the removals and records what is actually left (`zip-only`, `zip + crash.dmp`, `zip + leftovers`, `folder, no zip`); the log prints it. |
| `CrashPruneReports` | `:2315` | a report folder is now recognised by `.bo1-crash-report` **or** `crash-report.zip`, so a zip-only folder (no marker) still counts for the count/size retention and is pruned oldest first. |
| `CrashFindLatestReport` | `:3224` | the same marker-or-zip rule, so `bo1_crashreport_open` finds zip-only folders. |
| `Sys_CrashDump_ZipLatest_f` | `:3321` | a zip-only folder has no staging files to rebuild; the command logs `is zip-only (crash-report.zip present, no staging files); nothing to rebuild` instead of failing. |
| `CrashBuildHeader` / `CrashBuildBody` | `:1398` / `:1516` | header gains `dump_in_zip` and `zip_layout`; the body and `report.md` say that the dump inside the zip must be extracted before `cdb`. |
| `CrashBuildReadme` | `:1606` | "inside crash-report.zip" list plus the three fallbacks; "START HERE" is unchanged. |
| `CrashDialogThread` / `CrashShowDialogBounded` | `:2701` / `:2779` | when the zip exists the dialog names the **zip path** and says the report files are inside it; with `dumpKeptBeside` it says the dump was too large for the zip and stays in the folder; Copy path copies the zip. Without a zip it names the folder and asks for `crash.txt` + `report.md`. |
| cvar help | `:3166` | `bo1_crash_zip` and `bo1_crash_zip_max_mb` describe the removal/fallback behaviour. |

The one-report guard (`InterlockedCompareExchange`), the no-git-at-crash-time
rule, the dump writer, the stack symbolizer and the retention algorithm are
unchanged.

## 2. Folder listing before / after

Before (Task 16b `a951fd5`, real `Documents` report, from
`docs/task16b-crash-report-sample.txt`) - 13 files:

```
.bo1-crash-report               140 B
bo1_emergency.log               214 B
console_mp.log              955 840 B
crash.dmp                    90 423 B
crash.txt                    26 932 B
crash-report.zip          1 407 868 B
dvars.txt                     4 334 B
games_mp.log                288 809 B
log-tail.txt                  9 764 B
mods.txt                         74 B
README.txt                    2 060 B
report.md                    28 009 B
system.txt                      406 B
```

After (Task 26, headed 800x600 client, `%TEMP%\opencode\task26\headed\
20261127-070707-a8613da-dirty-client`) - **1 file**:

```
crash-report.zip          1 552 084 B
```

Real Explorer screenshot of that folder (one item, selected):
`docs/shots/task26-explorer-folder-only-zip.jpg`.

## 3. Zip entry list (same headed run)

`crash-report.zip`, 11 entries, store-only, written in-process and verified:

```
crash.txt                    27 473 B
report.md                    29 118 B
system.txt                      406 B
dvars.txt                     4 577 B
mods.txt                         74 B
log-tail.txt                  9 502 B
README.txt                    2 264 B
crash.dmp                    93 519 B   (first bytes MDMP)
console_mp.log              978 019 B
games_mp.log                405 816 B
bo1_emergency.log               220 B
```

Explorer view of the zip: `docs/shots/task26-zip-contents.jpg`. Composite with
the `crash.txt` header and the folder/zip manifest:
`docs/shots/task26-crash-zip-only.jpg`. The zip extracts with
`Expand-Archive`, `[IO.Compression.ZipFile]::OpenRead` and Explorer; the
extracted `crash.dmp` starts with `MDMP` and `crash.txt` starts with
`report_format: 1`.

## 4. Fallback behaviour (decided and implemented)

| case | folder after the crash | what the user is told |
|---|---|---|
| zip written and verified, dump at or under `bo1_crash_zip_max_mb` (default 200) | **only** `crash-report.zip` (marker removed; retention recognises the zip) | dialog names the zip and says the report files are inside it; README inside the zip says the same. |
| `bo1_crash_zip 0` | the full staging folder, no zip (12 files, marker kept) | README: send `crash.txt` and `report.md`; nothing is removed. |
| zip failed (real error or `bo1_crash_test_zip_fail 1`) | the full staging folder, no zip; `crash.txt` has `zip_status: failed`, `zip_entries: 0`, `zip_error: ...` | same as above. |
| zip written but verification failed | the zip is deleted, the full staging folder stays, `zip_status: failed` and the verify message are recorded | same as above. |
| dump **over** the cap (`bo1_crash_zip_max_mb`, or cap `0`) | `crash-report.zip` **+** `crash.dmp` beside it; all text staging files removed | `crash.txt`/`report.md`/README say `dump_in_zip: no (over bo1_crash_zip_max_mb; the dump stays beside the zip)`; the dialog says the dump was too large for the zip and is in the folder too; the dump is never silently dropped. |
| a staging file cannot be deleted | `crash-report.zip` + the leftover file(s); the log lists the exact path and error | the log line `report layout: zip + N staged files (a removal failed; see the log)`; retention still sees the folder. |

Decision on an oversized dump: it is **left beside the zip**, not split and the
cap is not raised silently. Splitting would add a custom multi-part format and a
reassembly step for the developer; raising the cap would let retention store
multi-GB zips it cannot prune predictably. The zip still carries the complete
text report, the README explains the dump in one paragraph, and the header states
`dump_in_zip: no`.

## 5. Retention

- Keep the last `bo1_crash_keep_reports` (20) or `bo1_crash_keep_mb` (2048 MB),
  oldest first, as before.
- A report folder is identified by `.bo1-crash-report` **or** `crash-report.zip`
  (`CrashPruneReports`, `:2315`). Zip-only folders therefore prune correctly even
  though their marker was removed.
- Only directories inside the crashdumps root are touched; the folder being
  written is always skipped; reparse points are never followed or removed
  (`CrashDeleteTree`, unchanged).
- The first pass (before the zip) and the second pass (after the zip, for the
  real on-disk size) both work on zip-only folders.
- Every prune is logged to `main\bo1_crashdump.log` and appended to the new
  report's retention section before the zip is built.

Measured: with two zip-only reports and `bo1_crash_keep_reports 1`, the older
zip-only folder was pruned and the new one stayed zip-only. With
`bo1_crash_keep_mb 1` and two ~1.29 MB zip-only folders, both older folders were
pruned by the size pass and the current folder stayed zip-only (1,291,696 B).

## 6. Dialog and `bo1_crashreport_open`

- The crash dialog selects `crash-report.zip` when it exists (unchanged
  `CrashOpenFolder`), and the text now names the zip path and says the report
  files are inside it; when the dump is over the cap the text says the dump was
  too large for the zip and stays in the folder (attach only if asked). Headless
  and dedicated still never show a dialog.
  Screenshot: `docs/shots/task26-crash-dialog.jpg` (427x231, real headed crash,
  IDNO by the test harness, process exit 3 after 17 s) and
  `docs/shots/task26-crash-dialog-overcap.jpg` (same dialog with
  `bo1_crash_zip_max_mb 0`, zip + `crash.dmp` folder, exit 3 after 17 s).
- `bo1_crashreport_open` finds a zip-only folder (marker-or-zip) and selects the
  zip in Explorer. Measured: the Explorer window titled with the report folder
  opened and showed the single `crash-report.zip`; the test closed it with
  WM_CLOSE and the game exited 0.
- `bo1_crashreport_zip` on a zip-only folder logs
  `is zip-only (crash-report.zip present, no staging files); nothing to rebuild`
  instead of failing on missing sources. It still rebuilds and verifies a
  fallback folder that has the staging files.

## 7. Deletion safety

`CrashRemoveStagedFile` only ever receives the fixed staging names and joins them
to `r->folder`. It refuses a name with `\`, `/` or `..`, refuses the zip itself,
checks `CrashPathStartsWith(path, r->folder)`, refuses directories and
`FILE_ATTRIBUTE_REPARSE_POINT` entries, and logs every removal and every refusal
to `main\bo1_crashdump.log` and (for refusals) the log line. The only other
deletions are the pre-existing retention prune (marker/zip folders inside the
root) and a partial `crash.dmp` after a failed `MiniDumpWriteDump`. No path outside
the report folder is ever passed to `DeleteFileA`/`RemoveDirectoryA`.

## 8. Tests

Build: incremental Win32 Release from `VsDevCmd -arch=x86`,
`cmake --build build --config Release -- /p:UseEnv=true`, exit 0;
`BO1Zombies.exe` **11,581,440 B** (2026-11-27 07:18:27 local), build info
`0064861-dirty` (branch `main`), Release/Win32. That binary was built from the
working tree that became code commit `ba91fd2` (a rebuild there embeds
`ba91fd2`); the runs before 07:18 used the same source at `a8613da-dirty` (the
only later change is the dialog's over-cap wording), so their `build_short` says
`a8613da-dirty`. Logs `%TEMP%\opencode\task26-build2.log` ..
`task26-build4.log`.

Every automated crash wrote to `%TEMP%\opencode\task26\...`; nothing under
`Documents` was created or removed by these tests.

| test | result |
|---|---|
| **Headless dedicated** `bo1_crash_test_after_ms 6000` (`tools\headless.ps1 -Zombies`) | `hl1\20261127-070445-a8613da-dirty-server`: **1 file**, `crash-report.zip` 1,288,146 B, 11 entries, dump 56,566 B `MDMP`; log `zip-only: 12 staged files removed ... (zip 11 entries, dump in zip: yes)`, `report layout: zip-only (1 file)`. |
| **`bo1_crash_test` command** (headless `+bo1_crash_test`) | `cmd\20261127-070634-a8613da-dirty-server`: **1 file**, zip 963,968 B, 11 entries, dump 60,622 B. |
| **Retention count** (`bo1_crash_keep_reports 1`, second crash in the same root) | old zip-only folder pruned (`retention: pruning ... (1288146 bytes)`), new folder zip-only; exactly one folder left. |
| **Retention size** (`bo1_crash_keep_mb 1`, third crash) | both older zip-only folders pruned; current folder zip-only, zip 1,291,696 B. |
| **Zip disabled** (`bo1_crash_zip 0`) | `nozip\20261127-070527-a8613da-dirty-server`: 12 files, no zip, marker kept, `crash.txt` 28,157 B; `zip_file: (disabled by bo1_crash_zip 0)`; nothing removed. |
| **Zip failure** (`bo1_crash_test_zip_fail 1`) | `zipfail\20261127-070539-a8613da-dirty-server`: 12 files, no zip; `zip_status: failed`, `zip_entries: 0`, `zip_error: simulated failure ...`. |
| **Over-cap dump** (`bo1_crash_zip_max_mb 0`) | `overcap\20261127-070554-a8613da-dirty-server`: `crash-report.zip` 1,231,539 B (10 entries, no dump) **+** `crash.dmp` 56,566 B; log `report layout: zip + crash.dmp beside it (dump over bo1_crash_zip_max_mb)`; the zip's `crash.txt` says `dump_in_zip: no (over ...)`. |
| **Headed client** 800x600, `bo1_crash_dialog 0`, `bo1_crash_test_after_ms 15000` | `headed\20261127-070707-a8613da-dirty-client`: **1 file**, zip 1,552,084 B, 11 entries (dump 93,519 B `MDMP`); Explorer screenshots as above. |
| **Headed dialog** (default dialog on, same crash) | dialog `BO1Zombies crash` 427x231 appeared at 16,002 ms naming `...\crash-report.zip` and "the report files are inside this crash-report.zip" (rebuild `0064861-dirty` at 07:19:31); harness screenshot + IDNO; folder `headed2\20261127-071931-0064861-dirty-client` has **1 file**; exit code 3 after 17 s, no WerFault/Application Error. |
| **Over-cap dialog** (`bo1_crash_zip_max_mb 0`, headed) | dialog names the zip and says "The dump was too large for the zip and is in this folder too (crash.dmp); attach it only if the developer asks for it."; `headed3\20261127-071901-0064861-dirty-client` has the zip + `crash.dmp`; screenshot `task26-crash-dialog-overcap.jpg`; exit 3 after 17 s. |
| **`bo1_crashreport_zip` / `_open`** on the zip-only folder (headed, `bo1_autoquit 9000`) | `... is zip-only (crash-report.zip present, no staging files); nothing to rebuild`; `bo1_crashreport_open: <folder>`; an Explorer `CabinetWClass` window titled with the folder showed the single zip; WM_CLOSE, game exit 0. |
| **Zip opens** (`Expand-Archive` + `[IO.Compression.ZipFile]`, headed zip) | 11 entries listed; extracted `crash.dmp` first bytes `MDMP`, `crash.txt` starts `report_format: 1`. |
| **Final build re-check** (`bo1_crash_test`, after the last `dumpAddedToZip` fix) | `final\20261127-071534-a8613da-dirty-server`: 1 file, zip 967,223 B, 11 entries, dump 60,622 B inside. `finalcap\20261127-071546-...`: zip 1,233,972 B (10 entries) + `crash.dmp` 56,566 B beside it, log `dump in zip: no (kept beside the zip)`. |
| **Final dialog build re-check** (`0064861-dirty`, `+bo1_crash_test`) | `final2\20261127-071942-0064861-dirty-server`: 1 file, zip 966,698 B, 11 entries; log `report layout: zip-only (1 file)`. |

No `Application Error 1000`, WerFault or crash loop was seen. The
`bo1_crash_test*` runs exit non-zero by design (the process is crashing).

### Commands used

```powershell
# headless, one report, zip-only
tools\headless.ps1 -Zombies -Commands "+set bo1_crash_dump_dir %TEMP%\opencode\task26\hl1 +set bo1_crash_test_after_ms 6000 +devmap zombie_pentagon"

# the explicit forced-crash command
tools\headless.ps1 -Zombies -Commands "+set bo1_crash_dump_dir %TEMP%\opencode\task26\cmd +bo1_crash_test"

# headed 800x600 (dialog disabled for the automated run)
tools\headed.ps1 -Commands "+set bo1_crash_dump_dir %TEMP%\opencode\task26\headed +set bo1_crash_dialog 0 +set bo1_crash_test_after_ms 15000" -TimeoutSec 150

# fallbacks
... +set bo1_crash_zip 0
... +set bo1_crash_test_zip_fail 1
... +set bo1_crash_zip_max_mb 0

# commands on the latest report (must run as commands, not +set)
... +bo1_crashreport_zip +bo1_crashreport_open +set bo1_autoquit 9000
```

`%TEMP%` expands to `C:\Users\<user>\AppData\Local\Temp`; the real path used by
the tests was `C:\Users\RYZEN3~1\AppData\Local\Temp\opencode\task26`.

## 9. Limitations

- The structural zip verification does not re-read entry data or recompute the
  CRC; the CRC is computed while copying and is patched into both headers. A
  corruption after that write (disk error) is not detected by a second full
  read; the retention/`Expand-Archive` checks in the tests open the zip.
- The verify-failure path (zip written but structurally invalid) is implemented
  but was not exercised with an injected corrupt zip; the simulated zip failure
  covers the same fallback (folder kept, `zip_status: failed`).
- An over-cap dump leaves one extra file (`crash.dmp`) beside the zip by design.
- Old Task 16b reports (marker + staged files + zip) are not migrated; they keep
  their layout until retention prunes them, and both layouts are recognised.
- A pre-Task 26 binary does not know `crash-report.zip` as the folder marker, so
  if an older exe is run against a newer zip-only root it will not see those
  folders for retention/`bo1_crashreport_open`. This build is the supported one.
- `bo1_crashreport_zip` on a legacy folder writes through `CREATE_ALWAYS`, so a
  failed rebuild removes the previous zip; the staging files it was built from
  are still in the folder.
- The crash folder remains ANSI `MAX_PATH`-limited, as in Task 16b.
