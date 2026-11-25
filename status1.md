# status1.md — snapshot for handoff (2026-11-25, ~03:1x)

LLM engine restart requested. Everything below is the exact state of the
bo1zm10 session; `handoff.md` and `PROGRESS.md` are also current.

## Task in flight: Task 1 — compile + verify the game runs

### Background job (may have been killed by the restart)
- `cmake --build build --config Release --parallel` was running in background
  shell `sh_2106f8cba001iqD0M0xhVaSoGI` (PID 6104), 2 h timeout, started ~03:0x.
- Log: `build\build-release.log` (Tee-Object; check tail + `Select-String error C`).
- Last seen: compiling `src/cgame/cg_draw_*.cpp`, warnings only — no errors so far.
  The x64 failure class (`__asm`, `_CONTEXT.Eip`, `__readfsdword`, SSE `_si64`) is gone.
- **If it died**: just re-run
  `cmake --build build --config Release --parallel` from `C:\dev\projects\github\bo1zm10`
  (incremental; object files are kept in `build\`).
- **If it succeeded**: `build\Release\BO1Zombies.exe` exists (+ mods/ and main/
  copied by the copy targets, DLLs from setup.ps1).

### Done this session
1. Configure OK: `cmake -S . -B build -G "Visual Studio 17 2022"` (3.4 s).
2. First Release build **failed** — root cause: `CMAKE_GENERATOR_PLATFORM "WIN32"`
   was set after `project()`, so the VS generator built **x64** (hundreds of
   x86-only-code errors).
3. **Fix applied to `CMakeLists.txt`** (uncommitted): platform is now a cache
   variable **before** `project()`:
   `set(CMAKE_GENERATOR_PLATFORM "Win32" CACHE STRING "VS generator platform (32-bit engine)" FORCE)`.
   Reconfigure verified: `Hostx64/x86/cl.exe`, cache `CMAKE_GENERATOR_PLATFORM:STRING=Win32`.
4. Deleted the x64 `build/` dir (git-ignored output created this session, verified
   literal path), reconfigured fresh.
5. `setup.ps1 -GameDir "C:\Users\Dell\Downloads\pluto_t5_full_game"` — done:
   `gamedir.txt` written, engine/runtime DLLs in `build\Release`.
6. Created `opencode.json` (project-local, V2 `permissions`: `edit` allow for this
   repo) — **committed** ("opencode.json: allow edits inside this repo ...").
7. Updated `handoff.md` (Win32 fix, setup done, verification recipe) and created
   `PROGRESS.md` (chronological log) — both modified/uncommitted.

### Uncommitted changes (commit after the build succeeds)
- `CMakeLists.txt` — Win32 platform fix
- `handoff.md`, `PROGRESS.md` — state updates
(then, once Task 1 is verified, the build itself is git-ignored — nothing else to commit)

## Next steps (exact commands)
1. Wait for / restart the Release build (above).
2. Verify the game runs:
   ```
   powershell -NoProfile -ExecutionPolicy Bypass -File tools\headless.ps1 -Zombies -Commands "+set QuitOnError 1 +devmap zombie_pentagon" -AutoQuitMs 20000
   ```
   Success = exit 0 + log line `bo1_autoquit: ... sv_running 1, mapname 'zombie_pentagon', level.time ...`.
   Optional fuller check: same with `-Client` (rendered client on private desktop).
3. Commit CMakeLists fix + docs. Update handoff.md / PROGRESS.md.
4. Then Task 2 (4-player LAN) per PLAN.md.

## Notes
- Steam client not running → ticketless mode (fine for now).
- `build-configure-test/` (old x64 configure test) still present, git-ignored — can be deleted.
- Rules: edit only `bo1zm10`; do-NOT-edit list in PLAN.md; commit each bigger change.
