# PDB has public symbols only — how to get locals (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records a build-config finding for a future owner decision. It is
> **not** a task and is not scheduled by the project task list (`PLAN.md`,
> `PROGRESS.md`, `handoff.md`, `dev/tasks/README.md`). Skip `todos/` during a
> task set. Do not change the build files because of this file.
>
> Promote it into a real task only after an explicit user decision.

Date: 2026-11-29

## Why this exists

Crash triage needs local variables. The Release PDB exists and symbolizes
function names and addresses, but WinDbg cannot print `ci`, `clientState`, `snap`
or `clientIndex` inside `CG_SetNextSnap`; it says:

```
Unable to enumerate locals, Win32 error 0n87
Private symbols (symbols.pri) are required for locals.
```

That is why the 2026-11-29 `attachedVehEntNum` crash
(`listen-host-attachedvehentnum-assert.md`) had to be decoded from the
disassembly and the raw stack (`[esp+0Ch]`, `[esp+14h]`, `[esp+24h]`,
`[esp+28h]`) instead of reading the struct fields directly.

## Current state (2026-11-29)

- `build-koledzy\Release\BO1Zombies.pdb` — 13,504,512 bytes, function names and
  line/address mapping work, **no locals**
- `build-koledzy\CMakeCache.txt`:
  - `CMAKE_CXX_FLAGS_RELEASE` has no `/Zi` (the project appends
    `/MT /O2 /MP /W3 ... /permissive` in `CMakeLists.txt:112`)
  - `CMAKE_EXE_LINKER_FLAGS_RELEASE:STRING=/INCREMENTAL:NO`, link options include
    `/DEBUG` (`CMakeLists.txt:178`)
  - the VS project sets `<GenerateDebugInformation>true</GenerateDebugInformation>`
    for Release
- Consequence: the Release objects carry no debug information, so the linker can
  only publish public symbols (and the crash handler's own assert text), even
  though `/DEBUG` is on. `/DEBUG:FASTLINK` and `/PDBSTRIPPED` are the other usual
  causes; neither is visible in this project's generated project files.

Debug is different and already looks correct:
`CMAKE_CXX_FLAGS_DEBUG:STRING=/Zi /Ob0 /Od /RTC1`,
`CMAKE_EXE_LINKER_FLAGS_DEBUG:STRING=/debug /INCREMENTAL`,
`CMakeLists.txt:132` adds `$<$<CONFIG:Debug>:/ZI>`, and the generated
`BO1Zombies.vcxproj` Debug block has
`<DebugInformationFormat>EditAndContinue</DebugInformationFormat>` and
`<GenerateDebugInformation>true</GenerateDebugInformation>`.

**Debug result (2026-11-29, owner request):** `cmake --build build-koledzy --config Debug`
now completes and produces

- `build-koledzy\Debug\BO1Zombies.exe` — 20,386,816 bytes
- `build-koledzy\Debug\BO1Zombies.pdb` — 58,118,144 bytes

Verified with `llvm-pdbutil.exe` from
`C:\dev\software\clang+llvm-23.1.6-x86_64-pc-windows-msvc\bin\`:

- `dump -summary` → `Has Debug Info: true`, `Has Types: true`, `Has IDs: true`,
  `Is stripped: false`
- type records exist for `clientInfo_t` and `snapshot_s`;
  `attachedVehEntNum` appears at **clientState_s offset 144** and
  **clientInfo_t offset 1372** (the two offsets the 2026-11-29 crash triage had
  to derive by hand)
- the `CG_SetNextSnap` symbol block contains `S_BPREL32` records for
  `localClientNum`, `snap`, `num`, `cent`, etc., plus the usual `S_LOCAL` records
  across the module

So `cdb` on a Debug build (or a Debug dump) can print `snap`, `num`,
`clientState` and `ci` with `dv`; no more `[esp+0Ch]` decoding.

Two build blockers had to be fixed to get the Debug build to link (compile-only,
no gameplay effect):

1. `CMakeLists.txt:179-182` — explicit
   `target_link_options(BO1Zombies PRIVATE $<$<CONFIG:Debug>:/DEBUG:FULL>)` after
   `/DEBUG`. The VS generator folds that into
   `<GenerateDebugInformation>true</GenerateDebugInformation>`, i.e. the full PDB
   mode, not `/DEBUG:FASTLINK`.
2. Tracy 0.13.3 does not compile with Windows SDK 10.0.19041 in Debug/Profile
   (`TRACY_ENABLE`):
   - `RelationProcessorDie` is a Windows 11 SDK enum used by
     `TracyProfiler.cpp` `ReportTopology()`
   - `SystemProcessProviderGuid`, `SystemProfileProviderGuid`,
     `SystemSchedulerProviderGuid` and the `SYSTEM_*_KW_*` keywords used by
     `windows/TracyETW.cpp` are not in the 19041 SDK

   Version-guarded fallbacks were added in
   `src/tracy/public/client/TracyProfiler.cpp` and
   `src/tracy/public/client/windows/TracyETW_compat.h` (the file already carried
   the same GUIDs for MinGW). Release does not enable Tracy and is unchanged.

Debug link warnings, non-fatal and pre-existing: `LNK4099` for `libvpx.lib`
(Release-built lib has no matching PDB) and `LNK4098` (default `MSVCRT` conflict).

This Debug work was done on the owner's direct request on 2026-11-29, not from
this reference note. Build log: `%TEMP%\opencode\t57-debug-build2.log`
(13,179 lines, 0 errors). The first attempt failed only in Tracy (see above); the
second attempt linked `BO1Zombies.exe` and the 58 MB PDB.

The Release part below is **not** applied; Release still ships a public-only PDB
until the owner promotes it.

## Fix (Release; not applied as of this note)

Force full PDB generation. A full PDB for this codebase will be tens to hundreds
of MB and the link will take longer; that is expected.

Top-level `CMakeLists.txt` (or the MSVC block in `cmake/`):

```cmake
if (MSVC)
  # full, self-contained PDB with locals/types for Release
  add_link_options($<$<CONFIG:Release>:/DEBUG:FULL>)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Release>:ProgramDatabase>") # /Zi
endif()
```

or per target:

```cmake
target_link_options(BO1Zombies PRIVATE /DEBUG:FULL)
```

If the Visual Studio generator injects its own flags, append it so it wins over
`/DEBUG:FASTLINK` (which must come last):

```cmake
set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /DEBUG:FULL")
```

The compile side must also emit debug info; `/DEBUG:FULL` alone only keeps what
the objects contain. Options:

- add `$<$<NOT:$<CONFIG:Debug>>:/Zi>` to the target's compile options, or
- set `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT` for Release (see snippet above), or
- build `RelWithDebInfo` if the project ever adds that config.

Keep `/GL` + `/LTCG` as they are; they work with `/Zi`, but verify the Release
build still links and the crash handler still symbolizes.

## Verification

1. Rebuild the Release target — the linker rewrites `BO1Zombies.pdb` (no deletion
   needed; expect it to grow a lot and the link to take longer).
2. Check the PDB. This machine has `llvm-pdbutil` 23.1.6 (not on `PATH`):
   `C:\dev\software\clang+llvm-23.1.6-x86_64-pc-windows-msvc\bin\llvm-pdbutil.exe`
   - `llvm-pdbutil dump -summary <pdb>` → expect `Has Debug Info: true`,
     `Has Types: true`, `Has IDs: true`, `Is stripped: false`
   - `llvm-pdbutil dump -types <pdb>` → search `clientInfo_t` /
     `attachedVehEntNum` (offsets 144 and 1372)
   - `llvm-pdbutil dump -symbols <pdb>` → `S_LOCAL` / `S_BPREL32` records; a
     Release PDB with publics only has none
   - or run cdb on a dump, `.reload /f`, break in `CG_SetNextSnap`, and `dv`.
     If `ci`, `clientState` and `snap` print, the PDB has private symbols.
3. Expect the debug/Release exe pairing to stay intact: the crash report already
   stores `build_sha` and `build_dirty`; a full PDB must be archived with the
   matching exe (the PDB is not reproducible from the SHA when dirty).
4. Release optimizations still drop some locals (inlining, `/O2`), but struct
   fields and pointers such as `ci->clientNum`, `clientState->attachedVehEntNum`
   and `snap->numClients` should then be readable directly instead of decoding
   `[esp+...]` by hand.

## Caveats

- Debug-info emission increases object/PDB sizes, link time and can change
  `/OPT:REF` folding behavior; `/OPT:ICF` is already off in this project
  (`CMakeLists.txt:119-128` comment: folding makes crash offsets symbolize to the
  wrong name).
- Do not ship the Release PDB next to the game if the build is distributed
  (source paths/types are embedded). Keep it for crash triage only. The
  `PDBALTPATH` name is already trimmed to `BO1Zombies.pdb`
  (`CMakeLists.txt:208-213`).
- This is a build-config change only; no gameplay effect.

## References

- `CMakeLists.txt:112-138, 174-178, 204-213` — compile/link flags and
  `PDBALTPATH`
- `build-koledzy\CMakeCache.txt` — `CMAKE_CXX_FLAGS_DEBUG`,
  `CMAKE_EXE_LINKER_FLAGS_DEBUG/RELEASE`, generator `Visual Studio 17 2022`
- `build-koledzy\BO1Zombies.vcxproj:75-135` — Debug item definition group
- `todos/bugs/listen-host-attachedvehentnum-assert.md` — the dump decoded by hand
  because of this limitation
