# Task 16c - generated build info (git SHA + build date in every binary)

Status: **DONE (2026-11-26)**, commit `14c389a`. The retail 2010/2011 identity is
still returned by the compatibility functions, but every build now also carries a
generated line with the port's git SHA, dirty flag, branch, build date, config,
arch and compiler. Task 16 (client-load crash) remains **IN PROGRESS / WIP** for
the separate headless asset-wait artifact; Task 16b (crash report bundle) is not
implemented here and must read these values instead of running git at crash time.

Evidence JPG: `docs/shots/task16c-build-info.jpg` (**800x600, 106,312 B**), the
real `Press Any Key` frame of a headed run; its bottom `version` line reads
`... win-x86 | port build BO1 14c389a 2026-11-26T13:42:58Z Release Win32`.

## 1. The problem

The port identified itself only with fixed retail data:

- `src/universal/com_buildinfo.h`: `CHANGELIST_NUMBER = 794515`,
  `BUILD_NUMBER = 61`, `BUILD_MACHINE = "CODPCAB-V64"`,
  `BUILD_TIME = "Fri Nov 05 11:33:52 2010"`.
- `src/universal/com_buildinfo.cpp`: `Com_GetBuildVersion()` prints
  `7.0.61 CL(794515) CODPCAB-V64 Fri Nov 05 11:33:52 2010`;
  `Com_GetBuildName()` returns `COD_T5_R MP`.
- `src/qcommon/common.cpp` printed the same `Nov 5 2010` startup line and put the
  zombie SP string `7.0.152 CL(966072) CODPCAB-V64 CEG Thu Sep 01 16:06:17 2011`
  into the `version` dvar.
- `src/win32/win_mini_dumper.cpp` duplicated the retail constants for the
  would-be dump name (the dumper body is still stubbed `#if 0`; Task 16b owns it).

A binary, log or crash report therefore could not say which port commit, branch or
dirty state produced it. The date it showed was the 2010/2011 retail date, not the
port build date.

## 2. What is generated

`cmake/build_info.cmake` + `cmake/bo1_build_info.h.in` write
`<build>/generated/bo1_build_info.h` (never the source tree). Fields:

> Note (2026-12-04): the three `BO1_BUILD_DATE_*` fields below moved to a second
> generated header, `<build>/generated/bo1_build_time.h`
> (`cmake/bo1_build_time.h.in`). They change on every build, so keeping them out
> of `bo1_build_info.h` stops the eight other files that include
> `com_buildinfo.h` from recompiling on an unchanged rebuild.

| field | value |
|---|---|
| `BO1_BUILD_GIT_SHA` | full `git rev-parse HEAD` (40 hex chars) |
| `BO1_BUILD_GIT_SHORT` | `git rev-parse --short=7 HEAD` (7+; falls back to the SHA prefix) |
| `BO1_BUILD_GIT_DIRTY` | `0`/`1` from `git status --porcelain --untracked-files=no` |
| `BO1_BUILD_GIT_BRANCH` | `git rev-parse --abbrev-ref HEAD` (`HEAD` on a detached checkout) |
| `BO1_BUILD_DATE_UTC` | `string(TIMESTAMP ... "%Y-%m-%dT%H:%M:%SZ" UTC)` |
| `BO1_BUILD_DATE_LOCAL` | `string(TIMESTAMP ... "%Y-%m-%dT%H:%M:%S%z")`, e.g. `+0100` |
| `BO1_BUILD_CONFIG` | `Release` / `Debug` / `Profile` from `target_compile_definitions(BO1Zombies PRIVATE BO1_BUILD_CONFIG="$<CONFIG>")` (the header has an `"unknown"` fallback, because `configure_file()` cannot expand `$<CONFIG>`) |
| `BO1_BUILD_ARCH` | platform-aware (Task 16): `Win32` / `x64` on Windows; `Linux i386` / `Linux x86_64` on Linux (pointer size plus `CMAKE_SYSTEM_NAME`) |
| `BO1_BUILD_COMPILER` | e.g. `MSVC 19.44.35230.0 (CMake 4.5.1)` |
| `BO1_BUILD_GIT_AVAILABLE` | `1`/`0` (extra, for reports) |
| `BO1_BUILD_GIT_STATUS` | `ok` or the exact failure, e.g. `git unavailable: BO1_GIT_EXECUTABLE is empty` |

Exact git commands (run in the source directory):

```
git rev-parse HEAD
git rev-parse --short=7 HEAD
git rev-parse --abbrev-ref HEAD
git status --porcelain --untracked-files=no
```

Only the last command decides `-dirty`. `--untracked-files=no` means untracked
`todos/`, the four 0-byte `task8*` files, build output and the generated header do
**not** set dirty; a tracked modification or a staged change does.

Git is resolved by `find_package(Git QUIET)` then `find_program(git)`. On this
machine git is not on `PATH`; the normal build was configured with
`-DBO1_GIT_EXECUTABLE=C:/dev/software/git/cmd/git.exe`. The cache value defaults to
`AUTO`; a passed **empty** value (`-DBO1_GIT_EXECUTABLE=`) is the documented way
to simulate a machine without git.

## 3. Regeneration

- **Configure time:** `include(cmake/build_info.cmake)` queries git and writes the
  header with `configure_file()` into `${CMAKE_BINARY_DIR}/generated/`.
- **Build time:** the `bo1_build_info` custom target runs
  `cmake -P cmake/build_info.cmake` on every build with the source dir, git path,
  output path, arch and compiler. The script compares the expanded template with
  the existing header and calls `file(WRITE)` only when the content changed.
- `set_source_files_properties(src/universal/com_buildinfo.cpp PROPERTIES
  OBJECT_DEPENDS <header>)` plus `add_dependencies(BO1Zombies bo1_build_info)`
  makes `com_buildinfo.cpp` recompile when the header changes. A commit or a
  tracked edit is therefore picked up without a manual CMake re-run (verified
  below; the build log shows `com_buildinfo.cpp` and the relink, not a full build).
- Because the timestamp is part of the content, a build started in a different
  second rewrites the header and recompiles that one file. The file is small and
  the LTCG link is incremental.
- Configure command used:

```
cmake -S . -B build -DBO1_GIT_EXECUTABLE=C:/dev/software/git/cmd/git.exe
```

## 4. How to read it

- Start of `Com_Init_Try_Block_Function` (`src/qcommon/common.cpp`), immediately
  after the retail line, emits a second line:
  `BO1 <short>[-dirty] <UTC> <config> <arch>`.
  The retail line stays as-is and is explicitly the fixed 2010 identity. The
  second line is printed before the engine log is initialised, so in a headless
  log it is not captured (the retail line is not either); the headed console shows
  it and `bo1_emergency.log` gets it at WinMain.
- `main\bo1_emergency.log` begins with `BO1 build: <line>` (written by
  `Sys_HeadlessEmergencyLog` in `src/win32/win_main.cpp` before the engine starts).
- Console command `bo1_buildinfo` prints every generated field without running
  git. It is registered in `Com_Init_Try_Block_Function` and can be run from a cfg
  after startup.
- Dvars:
  - `bo1_version` = the generated line alone, e.g.
    `BO1 14c389a 2026-11-26T13:42:58Z Release Win32`.
  - `version` is display-only and was shortened by Task 45; it no longer carries
    the retail prefix. It is
    `COD_T5_S SP build 7.0.152 CL(966072) | port build <generated line>`, e.g.
    `COD_T5_S SP build 7.0.152 CL(966072) | port build BO1 14c389a ...`.
    The full identity stays in `Com_GetBuildVersion()`, `bo1_version`,
    `bo1_buildinfo`, the window title and the crash report. Nothing parses this
    dvar for protocol/version checks (only registered/printed).
- Main menu: `UI_DrawBuildNumber` (`src/ui/ui_main.cpp`) appends
  `Com_GetBO1BuildLabel()` (`<short>[-dirty] <YYYY-MM-DD>`), so the label becomes
  `COD_T5_R MP.61 [CL:794515] 14c389a 2026-11-26` (still under the 64-char
  `UI_TextWidth` limit). The `Press Any Key` screen showed the full `version`
  line; since Task 45 that line is the shortened one above, drawn centred at the
  bottom of the screen (Task 45 JPGs are the current reference).
- `Com_GetBuildVersion()` / `Com_GetBuildName()` / `COD_T5_R MP` and the 128-byte
  `buf` are unchanged.

## 5. Evidence

Build machine: Windows 10 19044, VS 17 2022, CMake 4.5.1, MSVC 19.44.35230.0,
Win32, Release. No parallel game runs.

### 5.1 Clean build (commit `14c389a`)

```
-- bo1_build_info: git C:/dev/software/git/cmd/git.exe
-- bo1_build_info: updated ...\build\generated\bo1_build_info.h (14c389a1d448033c3548341981cf44f72869127f)
  com_buildinfo.cpp
  BO1Zombies.vcxproj -> ...\build\Release\BO1Zombies.exe
```

- Build exit 0; `BO1Zombies.exe` **11,493,376 B**, 2026-11-26 14:41:46
  (final clean rebuild after the dirty check: same size, 14:43:09).
- Header: SHA `14c389a1d448033c3548341981cf44f72869127f` = `git rev-parse HEAD`,
  short `14c389a`, dirty `0`, branch `main`, UTC `2026-11-26T13:41:35Z`, local
  `2026-11-26T14:41:35+0100`, arch `Win32`, compiler
  `MSVC 19.44.35230.0 (CMake 4.5.1)`.
- Headless run `+set bo1_zombies 1 +exec t16c +devmap zombie_cod5_prototype`
  (`t16c.cfg` = `bo1_buildinfo`), AutoQuit 12000, exit 0 after 14 s, no
  WerFault/Application Error. Log `%TEMP%\opencode\task16c-clean-run.log` lines
  9239-9249:

```
execing t16c.cfg from disk
bo1_buildinfo: BO1 14c389a 2026-11-26T13:41:35Z Release Win32
  git sha:    14c389a1d448033c3548341981cf44f72869127f
  git short:  14c389a (clean: no tracked modifications)
  git branch: main
  git status: ok
  built utc:  2026-11-26T13:41:35Z
  built local: 2026-11-26T14:41:35+0100
  config:     Release
  arch:       Win32
  compiler:   MSVC 19.44.35230.0 (CMake 4.5.1)
  retail:     7.0.61 CL(794515) CODPCAB-V64 Fri Nov 05 11:33:52 2010 (fixed 2010 identity, not this port build)
```

- `main\bo1_emergency.log` first line:
  `BO1 build: BO1 14c389a 2026-11-26T13:41:35Z Release Win32`.
- The version dvar in the headed run's log:
  `bo1_version "BO1 14c389a 2026-11-26T13:42:58Z Release Win32"` and
  `version "Call of Duty Singleplayer - Ship COD_T5_S SP build 7.0.152
  CL(966072) CODPCAB-V64 CEG Thu Sep 01 16:06:17 2011 win-x86 | port build
  BO1 14c389a 2026-11-26T13:42:58Z Release Win32"`.

### 5.2 Dirty tracked file

Added a harmless HTML comment to the tracked `docs/task16-crash.md`, ran the same
`cmake --build build --config Release` (no CMake re-run), then removed the comment
with the edit tool and rebuilt.

- Build log: `-- bo1_build_info: updated ... (14c389a...-dirty)`,
  `com_buildinfo.cpp`, relink; exit 0, `BO1Zombies.exe` 11,493,376 B at 14:42:33.
- Header: `BO1_BUILD_GIT_DIRTY 1`, SHA unchanged, UTC `2026-11-26T13:42:23Z`.
- Headless run (AutoQuit 8000, exit 0 after 10 s), log
  `%TEMP%\opencode\task16c-dirty-run.log`:

```
bo1_buildinfo: BO1 14c389a-dirty 2026-11-26T13:42:23Z Release Win32
  git short:  14c389a (dirty: tracked files modified/staged)
  git status: ok
```

  `main\bo1_emergency.log`:
  `BO1 build: BO1 14c389a-dirty 2026-11-26T13:42:23Z Release Win32`.
- After the comment was removed, the rebuild wrote dirty `0` again
  (`14c389a...`, `2026-11-26T13:42:58Z`, exe 11,493,376 B at 14:43:09). The
  untracked `todos/` and four `task8*` files were present throughout and did not
  set dirty.

### 5.3 Missing git

The same script can be exercised directly (the exact code path used by the build
target):

```
cmake -DBO1_BI_OUTPUT=<temp>/bo1_build_info.h \
      -DBO1_BI_TEMPLATE=<repo>/cmake/bo1_build_info.h.in \
      -DBO1_BI_SOURCE_DIR=<repo> -DBO1_BI_GIT= \
      -DBO1_BI_ARCH=Win32 "-DBO1_BI_COMPILER=MSVC ..." \
      -P <repo>/cmake/build_info.cmake
```

Output and header:

```
-- bo1_build_info: git unavailable: BO1_GIT_EXECUTABLE is empty
-- bo1_build_info: updated .../bo1_build_info.h (unknown)
#define BO1_BUILD_GIT_SHA "unknown"
#define BO1_BUILD_GIT_SHORT "unknown"
#define BO1_BUILD_GIT_DIRTY 0
#define BO1_BUILD_GIT_BRANCH "unknown"
#define BO1_BUILD_GIT_AVAILABLE 0
#define BO1_BUILD_GIT_STATUS "git unavailable: BO1_GIT_EXECUTABLE is empty"
```

The normal build still works (the script only warns). The same value is what
`bo1_buildinfo` prints for `git status`; a missing git never fails the build and
never guesses a SHA. Logs: `%TEMP%\opencode\task16c-missing-git-script.log`.

Note: a **fresh** configure with `-DBO1_GIT_EXECUTABLE=` in a new temp build dir
could not be completed from this shell because a new configure needs the VS
compiler environment (`No CMAKE_CXX_COMPILER could be found` at `project()`); the
script-mode run above exercises the same query/generation code. The existing
build was configured normally with an explicit git path.

## 6. JPG

`docs/shots/task16c-build-info.jpg` - **800x600, 106,312 B**, quality 92, from the
real 800x600 client area of the headed `Press Any Key` frame
`%TEMP%\opencode\t16c-menu-frames\t16c-menu_0048_f2.png` (917,770 B). The run:

```
tools\headed.ps1 -Commands "+set bo1_zombies 1 +set fs_mods task10lobby +set bo1_autoquit 35000" -TimeoutSec 100
```

exit 0 after 39 s; window `CoDBlackOps` 800x600; no WerFault/Application Error.
The bottom line is the real `version` dvar:
`... win-x86 | port build BO1 14c389a 2026-11-26T13:42:58Z Release Win32`
(the retail `7.0.152 CL(966072) ... Sep 01 2011` part is left of the
`| port build` label and is not presented as the port build). No `bo1_testclient_*`
or `bo1_clientCommands` was used on the headed host.

## 7. Task 16b cross-check

Task 16b's `crash.txt`/`report.md` must call `Com_GetBO1BuildInfo()` or the
`BO1_BUILD_*` macros at crash time, **not** run git. The values are compile-time
constants in the crashed binary; running git later would describe the current
working tree, not the crashed build. `BO1_BUILD_GIT_SHA`, `..._SHORT`,
`..._DIRTY`, `..._BRANCH`, `BO1_BUILD_DATE_UTC`, `BO1_BUILD_CONFIG`,
`BO1_BUILD_ARCH` and `BO1_BUILD_COMPILER` are all safe to read after a crash (no
allocation, no file I/O). If `BO1_BUILD_GIT_AVAILABLE` is 0, the report should say
git was unavailable and quote `BO1_BUILD_GIT_STATUS`; it must not invent a SHA.

## 8. Limitations

- Dirty is **tracked-only**. An untracked source file that is manually added to
  the build (not normal here) would not mark the build dirty; build artifacts and
  `todos/` are intentionally ignored.
- The header is refreshed at build start. A commit made while a build is running
  appears in the next build; the binary never claims a later commit than the one
  its header was generated from.
- Detached HEAD records branch `HEAD` (a valid answer); the SHA is still exact.
- `BO1_BUILD_CONFIG` is a compiler definition, not a byte in the generated header;
  a translation unit built outside the `BO1Zombies` target falls back to
  `"unknown"`. Debug/Profile builds label themselves correctly because the
  generator expands `$<CONFIG>`.
- The PDB path/name is unchanged (`BO1Zombies.pdb` next to the exe, with
  `/PDBALTPATH:%_PDB%`). The report bundle and symbolized stack are Task 16b.
- The generated header is in the build tree, so `git status` never sees it.
- The startup `Com_Printf` line is emitted before the engine log exists; use
  `bo1_buildinfo`, `bo1_version`, `version`, the emergency log or the menu label
  to read it at runtime. This is the same behaviour as the retail startup line.
- Task 16's headless asset-wait flake and Task 16b's crash bundle are separate and
  untouched; Task 20/21 remain ON HOLD.
