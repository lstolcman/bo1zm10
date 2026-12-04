# Task 16b - readable crash dump, one-step send, agent handoff

Status: **DONE (2026-11-26)**. Code commit `a951fd5` (`task16b: readable crash
bundle (dump, crash.txt, zip, handoff)`); this document, the sanitized sample and
the JPG are the follow-up docs commit. Task 16 (client-load crash) remains
**IN PROGRESS / WIP** for the separate headless asset-wait artifact and was not
changed; Task 16c stays DONE. Task 17 is next.

The 800x600 evidence JPG is `docs/shots/task16b-crash-report.jpg` (**150,831 B**,
real report header/folder/zip rendered from the clean client report). The
sanitized text evidence is `docs/task16b-crash-report-sample.txt` (real header,
folder and zip manifest, user name redacted).

**Task 67 (2026-12-04) changed the zip name and added upload:** the zip is now
named after the report folder, and a finished report can be uploaded to
Cloudflare R2 (`docs/task67-crash-upload-cloudflare.md`). The rest of this
document says `crash-report.zip` because that was the name when Task 16b was
written.

**Task 26 (2026-11-27) changed the default layout:** after a verified
`crash-report.zip` the report folder now contains **only** the zip (the staging
files and the marker are removed; retention accepts the zip as the marker). The
bundle contents, the zip payload and the zip-disabled/failed fallback folder are
unchanged. Details: `docs/task26-crash-zip-only.md`. The 13-file listing in this
document is the pre-Task 26 layout and still describes the fallback folder.

## 1. What was wrong

The old path could not produce anything a player or the next agent could use:

- `miniDumper::miniDumper` installed `miniDumper::unhandledExceptionHandler`, but
  `miniDumper::writeMiniDump` was a stub (`return 0;`, the body behind `#if 0`), so
  no `.dmp` was ever written.
- `PrivateUnhandledExceptionFilter` only built the old `g_ExceptionStr` text and
  called `Com_Error(ERR_FATAL)`; there was no report folder, no OS/GPU/build
  header, no log copy and no zip.
- The headless/logging filters wrote `BO1_HEADLESS CRASH/STACK/FRAMES` to
  `main\bo1_emergency.log`, but no self-contained bundle.
- A fatal `Com_Error` and a fatal assert had no readable artifact at all.
- The CodeView PDB name was wrong: `/PDBALTPATH:%_PDB%` reached link.exe as
  `/PDBALTPATH:%%_PDB%%` through MSBuild and embedded
  `%%%BO1Zombies.pdb%%%`, so a symbolizer looked for a PDB that does not exist.
  `dumpbin /headers` showed the literal name; the file next to the exe is
  `BO1Zombies.pdb`.

## 2. One path

All fatal ends call the same module, `src/win32/win_crashdump.cpp`:

```
unhandled exception
  SetUnhandledExceptionFilter
    -> Sys_LoggingExceptionFilter (normal launch; logs the old CRASH/STACK lines)
    -> Sys_HeadlessExceptionFilter (headless/dedicated and the logging wrapper)
    -> miniDumper::unhandledExceptionHandler (the old minidumper filter)
    -> PrivateUnhandledExceptionFilter (the 'nodump' path)
       -> Sys_CrashDump_HandleException(info, "unhandled_exception")

fatal Com_Error(ERR_FATAL)
  Com_Error -> Sys_CrashDump_HandleFatal("fatal_com_error", com_errorMessage)
  then the old longjmp/Com_ErrorCleanup/Sys_Error path runs; Sys_Error also calls
  HandleFatal("sys_error", ...), which is a one-line no-op because of the guard.

fatal assert
  Assert_MyHandler -> Sys_HeadlessLogAssert + Sys_CrashDump_NoteAssert
  -> __debugbreak -> the exception filter -> reason "assert"

std::terminate / purecall / invalid CRT parameter
  the CRThandlers installed by Sys_CrashDump_Register -> HandleFatal(...)
```

A `static volatile LONG` and `InterlockedCompareExchange` guard covers report
writing, system info, the dump, the zip, the dialog, `Com_Error` and filter
re-entry. A second exception entry writes one line and ends the process; a
second fatal entry logs and returns to the engine's normal exit. Only one report
per process is possible, and there is no loop. `crash.txt` is written in
sections, so even a fault in a later section leaves the earlier header on disk.

## 3. Location and naming

Primary root (no admin rights, OneDrive-safe):

```
SHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_DEFAULT, NULL, &w)
  -> C:\Users\<username>\Documents\BO1Zombies\crashdumps
```

The result is freed with `CoTaskMemFree` and created with
`SHCreateDirectoryExA` (`CreateDirectoryA` fallback). The folder is
`<root>\<YYYYMMDD-HHMMSS>-<shortsha>[-dirty]-<client|server>\`; a collision gets
`-2`, `-3`, ... and never overwrites. Examples from the tests:

```
20261126-152557-a951fd5-client
20261126-152641-a951fd5-server
20261126-151404-4c3513c-dirty-server
```

Fallbacks, in order:

1. `bo1_crash_dump_dir` if set (absolute, or relative to `fs_homepath`); if it
   cannot be created, fall through (tested with a file used as a parent
   directory: `not writable (3); using a fallback`).
2. the Documents known folder above;
3. `%USERPROFILE%\Documents\BO1Zombies\crashdumps`;
4. `%LOCALAPPDATA%\BO1Zombies\crashdumps`;
5. last resort `<exe>\crashdumps`. This is never the primary path.

The `build\Release\crashdumps` and old `%LOCALAPPDATA%\bo1zm10` paths are not
used.

## 4. What a bundle contains

| file | content |
|---|---|
| `crash.dmp` | **binary** Windows minidump (`MiniDumpWriteDump` from dynamically loaded `dbghelp.dll`; first bytes `MDMP`). Exception record, thread stacks, module list, selected memory. `MiniDumpNormal` by default; `bo1_crash_dump_full 1` uses full memory + memory info + thread info. `MiniDumpWriteDump` failure records `GetLastError` and deletes the partial file; the text report is still written. |
| `crash.txt` | plain text, starts with the machine-readable `report_format: 1` block, then exception/registers/stack, modules, dvars, logs, handoff and fill-in template. |
| `report.md` | Markdown copy (start-here, folder/build/zip summary, symbolization command, the full report in a fenced block). |
| `system.txt` | OS/product/version/build/arch, CPU model/cores, RAM, GPU name/vendor/device/driver/VRAM, sound device/GUID, process arch. |
| `dvars.txt` | key fixed dvars plus every `bo1_*`, task8/9/11/12/13/19 dvar. |
| `mods.txt` | `fs_mods`, `fs_game`, `fs_homepath`, `fs_basepath` and each mod folder's presence. |
| `log-tail.txt` | last ~200 lines of `main\console_mp.log`. |
| `console_mp.log`, `games_mp.log`, `bo1_emergency.log`, `bo1_threads.log` | shared-read copies when present (the engine may still hold them open). |
| `README.txt` | plain-language start-here, what to send and privacy warning. |
| `crash-report.zip` | store-only in-process ZIP: crash.txt, report.md, system.txt, dvars.txt, mods.txt, log-tail.txt, README.txt, the log copies and `crash.dmp` when it is at most `bo1_crash_zip_max_mb` (default 200). If the dump is larger it stays beside the text-only zip. Task 26: after the zip verifies, the staging files are removed and the folder is the zip alone (plus an over-cap dump); a disabled/failed zip keeps the whole folder. |
| `.bo1-crash-report` | marker file; retention only removes folders inside the crashdumps root that carry it. Task 26: a zip-only folder has no marker; `crash-report.zip` is accepted as the marker. |

The pre-Task 26 clean client report had 13 files (marker, 11 sendable files + the
zip) and the zip had 11 entries; the clean dedicated report had the same layout.
Task 26 leaves **1 file** (`crash-report.zip`, 11 entries) after a verified zip.

### `crash.txt` header (first block)

The exact clean client sample is in `docs/task16b-crash-report-sample.txt`. The
fields, in order:

```
report_format: 1
report_kind: crash
reason: <test_crash (deliberate access violation) | fatal_com_error | sys_error | assert | std::terminate | purecall | invalid_parameter | unhandled_exception>
[fatal_message or assert: ...]
created_local / created_utc
build_short: <short>[-dirty]
build_sha / build_dirty / build_branch
build_date_utc / build_date_local
build_config / build_arch / build_compiler / build_git_status / build_line
product / product_version
exe_path / exe_size / pdb_path
command_line
role: <client | listen-server client | dedicated-server | headless-server | headless-client>
game_mode / map / zone / gametype / players / max_players
server_time_ms / level_time_ms / fs_mods
exception_code / exception_name / exception_address / exception_module
exception_thread / exception_access
dump_file / dump_path / dump_size / dump_magic / dump_flags / dump_error
dump_sha256 (not computed in-process; the certutil command is printed)
report_dir / zip_file / zip_max_mb / keep_reports / keep_mb
privacy / how_to_send
```

`build_*` comes from the Task 16c generated `BO1_BUILD_*` macros and
`Com_GetBO1BuildInfo()`; **git is never run at crash time**. A `-dirty` binary
says so and is not reproducible from the SHA alone. If the generated value is
`unknown`, the report quotes `build_git_status` instead of inventing a SHA.

The stack section has the faulting frame, the EBP chain and a raw stack
return-address scan. The exe frames are symbolized from the local PDB
(`SymLoadModuleEx`/`SymFromAddr`/`SymGetLineFromAddr64`, dynamically loaded
dbghelp); every frame always has `module+offset` as the fallback. The clean
client report's first frame is
`BO1Zombies.exe!Sys_CrashDump_TestCrash_f+0x181`, which is the deliberate fault.

## 5. Handoff and easy send

`README.txt` starts with **START HERE** and says:

- send **only** `crash-report.zip` to the developer (Discord, email or a GitHub
  issue), plus a short note about what the player was doing;
- do **not** send the whole game folder;
- if the zip is missing, send `crash.txt` and `report.md`;
- the dump can contain parts of process memory, user names and paths; the text
  report contains paths with the user name.

`report.md` and `crash.txt` repeat the start-here and contain:

- what happened (reason, exception, role, map, players, time);
- exact reproduction: the command line from the report; the test crash is
  labelled as deliberate;
- where the dump, exe, PDB and logs are (the log copies in the folder);
- symbolization commands:

```
cdb -z "<folder>\crash.dmp" -y "<exe dir>;srv*C:\symbols*https://msdl.microsoft.com/download/symbols" -c "!analyze -v; kb; lm; .ecxr; q"
```

- how to map the faulting address to source: image base is `0x00400000`
  (`/DYNAMICBASE:NO`), RVA = address - image base; use
  `llvm-symbolizer --obj="<exe>" 0x<faulting address>` or `cdb ... ".ecxr; u; kb; .lines"`;
- a fix/verification checklist and the fill-in template:
  symptom, conditions, root cause, fix, validation, limitations.

The clean sample's header alone identifies the exact build (short/full SHA,
dirty 0, branch main, build date, config/arch/compiler).

## 6. Dialog and commands

On a normal-launch unhandled exception the crash writer shows a bounded dialog:
`Crash report saved to <folder>` with **Open folder**, **Copy path** and
**Close** when `TaskDialogIndirect` (comctl32 v6) is available, otherwise a
`MessageBox` (`Yes` opens the folder, `No` closes). A helper thread shows it and
the crash thread waits at most 60 s, so an unattended headed crash still exits.
Dedicated and headless runs never create the dialog. Task 26: when the zip was
written the text names the **zip path** and says the report files are inside it
(and, for an over-cap dump, that `crash.dmp` stays in the folder); Copy path
copies the zip; a missing zip names the folder and asks for
`crash.txt`/`report.md`.

Fatal `Com_Error`/`Sys_Error` keep the engine's own error UI (the bundle is
written before it), so the crash module does not add a second box there.

Commands (registered in `Com_Init`, all log a line):

| command | behaviour |
|---|---|
| `bo1_crash_test` | deliberate write to address 0 in `Sys_CrashDump_TestCrash_f`; whole path, then exit. |
| `bo1_crash_test_error` | deliberate `Com_Error(ERR_FATAL, ...)`. |
| `bo1_crash_test_assert` | deliberate `Assert_MyHandler` -> assert/breakpoint report. |
| `bo1_crash_test_terminate` | deliberate `std::terminate`. |
| `bo1_crashreport_open` | open the latest report folder and select `crash-report.zip` in Explorer; logs `no crash report found` when there is none. Task 26: a zip-only folder is found through its zip. |
| `bo1_crashreport_zip` | rebuild the latest `crash-report.zip` in-process; logs the rebuilt path or `no crash report found`. Task 26: on a zip-only folder it logs `nothing to rebuild` (the staging sources are gone by design). |

## 7. Cvars

| cvar | default | meaning |
|---|---|---|
| `bo1_crash_dump` | `1` | write the binary `crash.dmp`; `0` leaves the full text/zip report. |
| `bo1_crash_dump_dir` | `""` | report root; empty = Documents. Absolute or relative to `fs_homepath`. |
| `bo1_crash_dump_full` | `0` | full-memory minidump instead of `MiniDumpNormal`. |
| `bo1_crash_zip` | `1` | build `crash-report.zip`; `0` keeps the folder and README. Task 26: on success the staged files are removed after the zip verifies; failure keeps them. |
| `bo1_crash_zip_max_mb` | `200` | put the dump in the zip only at or below this size; an over-cap dump stays beside the zip. |
| `bo1_crash_keep_reports` | `20` | keep at most this many marked report folders. |
| `bo1_crash_keep_mb` | `2048` | keep at most this many MB in marked report folders. |
| `bo1_crash_dialog` | `1` | show the bounded dialog on a normal launch; never headless/dedicated. |
| `bo1_crash_test_after_ms` | `0` | test-only: deliberate crash this many ms after startup variables (command line; used by the headed tests). |
| `bo1_crash_test_dump_fail` | `0` | test-only: simulate `MiniDumpWriteDump` failure and keep the text report. |
| `bo1_crash_test_zip_fail` | `0` | test-only: simulate a zip failure and keep the folder/README. |

A disabled dump never disables the text report; a disabled or failed zip never
removes the folder or README.

## 8. Retention and privacy

- Keep the last 20 reports or ~2 GB, whichever is reached first
  (`bo1_crash_keep_reports`/`bo1_crash_keep_mb`), oldest first.
- Prune only inside the crashdumps root, only directories carrying
  `.bo1-crash-report` or (Task 26) `crash-report.zip`, never a reparse
  point/junction, never the report being written; a second pass after the zip
  accounts for the zip's real size.
- Every prune is logged to `main\bo1_crashdump.log` and inside the crashed
  process's report (retention section) where possible.
- No raw HWID, `MachineGuid`, volume serial, Steam ID or full hardware hash is
  written. The report has the build identity, GPU model/driver, CPU model and
  OS build; the sound device GUID is the audio endpoint, not an identity.

## 9. Tests (clean build `a951fd5`)

Build: incremental Win32 Release exit 0, `BO1Zombies.exe` **11,549,696 B**
(15:25:32), build info `a951fd5` / `a951fd54027c65fba959146a942cae700c319987`,
branch `main`, dirty **0**, UTC `2026-11-26T14:25:21Z`, Release/Win32,
MSVC 19.44.35230.0 (CMake 4.5.1). Log `%TEMP%\opencode\t16b-build-clean.log`.

| test | bundle / result |
|---|---|
| **Default Documents, headed client** (`tools\headed.ps1`, `+set bo1_zombies 1 +set bo1_crash_test_after_ms 15000`; 800x600, 15 fps) | `C:\Users\<user>\Documents\BO1Zombies\crashdumps\20261126-152557-a951fd5-client`; 13 files; `crash.dmp` **90,423 B**, first bytes `MDMP`; `crash-report.zip` **1,407,868 B / 11 entries** (zip opens and extracts); role `listen-server client`, map `frontend`, players 1; exception `0xC0000005` write at `0x00000000`; `build_short a951fd5`, `build_dirty 0`. The visible `BO1Zombies crash` dialog (#32770; MessageBox fallback) was observed and closed; exit code 3 after 43 s; no WerFault/Application Error. |
| **`bo1_crash_test` command** (`+exec t16b-cmd`, no timer) | `%TEMP%\opencode\t16b-clean-cmd\20261126-153339-a951fd5-server`; `reason: test_crash`, dump MDMP, zip ok; the command crashed during startup commands and the process exited (no loop). |
| **Dedicated / headless server** (`tools\headless.ps1 -Zombies ... +set bo1_crash_test_after_ms 4000 +devmap`) | `%TEMP%\opencode\t16b-clean-server\20261126-152641-a951fd5-server`; `crash.dmp` **56,974 B MDMP**, zip **865,803 B**, role `headless-server (dedicated, windowless)`; no window/dialog; exit code 12 (headless fatal), no WerFault. |
| **Fatal Com_Error** (`bo1_crash_test_error`) | `%TEMP%\opencode\t16b-clean-err\20261126-152647-a951fd5-server`; `reason: fatal_com_error`, `fatal_message: Task 16b deliberate fatal Com_Error`, dump MDMP, `zip_status: ok`; process exited 2 (Sys_Error) as before. |
| **Fatal assert** (`bo1_crash_test_assert`) | `%TEMP%\opencode\t16b-clean-assert\20261126-152654-a951fd5-server`; `reason: assert`, `assert: task16b/win_crashdump.cpp(0): ...`, exception `0x80000003`, dump MDMP, zip ok. |
| **std::terminate** (`bo1_crash_test_terminate`) | `%TEMP%\opencode\t16b-clean-term\20261126-152700-a951fd5-server`; `reason: std::terminate`, dump MDMP, zip ok. |
| **Dump failure** (`bo1_crash_test_dump_fail 1`) | `%TEMP%\opencode\t16b-clean-dumpfail\20261126-152712-a951fd5-server`; no `crash.dmp`, `dump_error: simulated failure ...`, crash.txt/report.md/zip still present. |
| **Zip failure** (`bo1_crash_test_zip_fail 1`) | `%TEMP%\opencode\t16b-clean-zipfail\20261126-152722-a951fd5-server`; dump MDMP, `zip_status: failed`, no zip, README/folder intact. |
| **Unwritable override** | `bo1_crash_dump_dir ...\t16b-block.txt\sub` (parent is a file) -> `not writable (3); using a fallback`; report at `C:\Users\<user>\Documents\BO1Zombies\crashdumps\20261126-152734-a951fd5-server`, dump+zip written. |
| **Retention count** | `%TEMP%\opencode\t16b-clean-retention` with 25 marked fake folders + 1 unmarked + a root file, `bo1_crash_keep_reports 20`: 26 -> 21 total, 20 marked, oldest six pruned (`00000`..`00005`), unmarked folder and file untouched; six `retention: pruning` lines. |
| **Retention size** | on the `4c3513c-dirty` build with the same retention code: five 2 MB marked folders + new report, `bo1_crash_keep_mb 3`: all five old folders pruned, final total **1.65 MB** (the second pass after the zip). |
| **`bo1_crashreport_zip`** | clean run `%TEMP%\opencode\t16b-clean-rezip.log`: `bo1_crashreport_zip: rebuilt ...\20261126-152734-a951fd5-server\crash-report.zip`; zip mtime changed to 15:27:55. |
| **`bo1_crashreport_open`** | clean headed run: an Explorer `CabinetWClass` window titled `20261126-152734-a951fd5-server` was observed and closed; command exit 0 after 16 s. Empty root logs `no crash report found` for both commands. |
| **Dialog timeout** | `%TEMP%\opencode\t16b-dialog-timeout\20261126-153038-a951fd5-client`: headed crash, dialog left untouched; the process exited code 3 after 73 s (startup + 60 s helper-thread bound), no WerFault/Application Error. |

No `Application Error 1000`, WerFault or crash loop was observed in any clean
run. The four plain `bo1_crash_test*` runs leave a non-zero exit code by design
(the process is crashing); the normal-launch dialog run exits 3 after the dialog.

### Failure injection notes

- The dump failure is a test dvar (no external tool); the text report and zip
  remain and `dump_error` records the simulated failure.
- The zip failure is a test dvar; the folder, dump, crash.txt, report.md and
  README remain and `zip_status: failed`/`zip_error` are appended to crash.txt.
- The unwritable override is a real path failure (a file used as a directory
  parent); the fallback order was exercised.
- Retention tests use only `%TEMP%\opencode`; no user report was deleted.

## 10. JPG and committed evidence

`docs/shots/task16b-crash-report.jpg` (**800x600, 150,831 B**) is rendered from
the real clean client report: the `crash.txt` header (SHA/dirty/branch, OS, GPU
driver, role/map/players, exception and `MDMP` dump), the real folder and zip
manifest, `exit code 3`, the dialog note and privacy facts. The user name in
the header/path is redacted to `<user>`; the rest is the real file content.
`docs/task16b-crash-report-sample.txt` is the same report's header and folder/
zip manifest, redacted the same way.

Task 26 evidence: `docs/shots/task26-crash-zip-only.jpg` (header + one-file
folder + zip manifest), `task26-explorer-folder-only-zip.jpg` (real Explorer,
folder with only the zip), `task26-zip-contents.jpg` (real Explorer, zip
entries), `task26-crash-dialog.jpg` (real dialog naming the zip) and
`task26-crash-dialog-overcap.jpg` (the dialog for a dump kept beside the zip).

## 11. Limitations

- `TaskDialogIndirect` needs a comctl32 v6 manifest. This exe has no manifest
  activation context, so the observed dialog is the `MessageBox` fallback
  (#32770, Yes = open folder, No = close). The TaskDialog code is present and
  used when v6 is available.
- A fatal `Com_Error`/`Sys_Error` keeps the engine's existing error UI after
  writing the bundle; the added crash dialog belongs to the unhandled-exception
  path. Headless/dedicated never block on any box.
- Source line numbers in the symbolized stack are best effort under `/LTCG`;
  function names and module+offset are always present. The PDB must be next to
  the exe and match the binary (the Task 16c build info identifies it).
- GPU VRAM is best effort: D3D9 has no VRAM query, so the code tries DXGI and
  then `GetAvailableTextureMem`; on a dedicated server (no renderer) vendor/
  device IDs can be 0. GPU name/driver fall back to `sys_info`/registry.
- The full-memory cvar (`bo1_crash_dump_full 1`) was not exercised (large dump);
  the default `MiniDumpNormal` path and the dump-failure path were.
- The report paths are ANSI `MAX_PATH`-limited; OneDrive-redirected Documents is
  resolved through the known folder (not tested on a redirected profile here).
  A path longer than `MAX_PATH` falls to the next fallback rather than a
  `\\?\` path.
- The report contains user paths by design; README/report warn. No raw HWID,
  MachineGuid, volume serial or Steam ID is written.
- Task 16's headless asset-wait flake and Task 20/21 remain untouched.
