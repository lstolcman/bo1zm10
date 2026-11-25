# PROGRESS.md — running log of work

Complements `handoff.md` (state for the next session) and `PLAN.md` (goals/tasks).
This file is a chronological log of what was done, when, and what was learned.

## 2026-11-25 — session 2 (unattended, overnight)

- **Task 1 (compile)** started.
  - `cmake -S . -B build -G "Visual Studio 17 2022"` — configure OK in 3.4 s
    (MSVC 19.44.35229, Windows SDK 10.0.19041.0).
  - `cmake --build build --config Release` — **FAILED** (~10 min): hundreds of
    errors, all pointing at one root cause — the build was targeting **x64**
    instead of **Win32**: `__asm` not supported on this architecture
    (`msg.cpp`, `win_shared.cpp`), `'Eip'/'Ebp'/'Esp' is not a member of
    '_CONTEXT'` (`win_main.cpp`, `g_main_mp.cpp`), `__readfsdword` not found
    (`profile.h`), SSE `_si64`/`_m_empty` intrinsics not found
    (`r_model_skin*.cpp`), `GetProcessAffinityMask` DWORD vs PDWORD_PTR
    (`threads.cpp`), plus the resulting `static_assert` size failures.
  - **Root cause**: `CMakeLists.txt` set `CMAKE_GENERATOR_PLATFORM "WIN32"` as a
    plain variable **after** `project(BO1Zombies)` — the VS generator picks its
    platform at `project()`, so it silently defaulted to x64. Upstream
    (`bo1-zombies-decompiled`) has the identical layout and is evidently always
    configured with `-A Win32` on the command line.
  - **Fix** (committed? see git log): moved the platform to a cache variable
    **before** `project()`:
    `set(CMAKE_GENERATOR_PLATFORM "Win32" CACHE STRING "VS generator platform (32-bit engine)" FORCE)`.
    Reconfigured: compiler is now `Hostx64/x86/cl.exe`, cache shows
    `CMAKE_GENERATOR_PLATFORM:STRING=Win32`.
  - Removed the x64 `build/` dir (git-ignored build output created this session;
    verified literal path under the project root) and reconfigured fresh.
  - `setup.ps1 -GameDir C:\Users\Dell\Downloads\pluto_t5_full_game` — done:
    `gamedir.txt` written, DLLs + runtime in `build\Release`.
- **Config**: added project-local `opencode.json` (V2 `permissions`: `edit`
  allowed for this repo) — committed.
- Next: `cmake --build build --config Release` (Win32, running) →
  `tools\headless.ps1 -Zombies -Commands "+devmap zombie_pentagon" -AutoQuitMs 20000`
  to verify the game actually runs → commit.

## 2026-11-25 — session 3 (unattended, Task 1 verification)

- **Task 1 (compile) — Release build SUCCEEDED.**
  - `cmake --build build --config Release` (Win32) finished at 03:03:
    `build\Release\BO1Zombies.exe` (11,239,936 bytes) + `BO1Zombies.pdb`
    (13,512,704 bytes) + `main\` + `mods\`. LNK4099 PDB warnings expected/harmless.
- **Runtime files restored**: the build dir had been recreated, so
  `setup.ps1 -GameDir C:\Users\Dell\Downloads\pluto_t5_full_game` was re-run —
  `build\Release` again has `binkw32.dll`, the Steam DLLs (`Steam.dll`,
  `steam_api.dll`, `steamclient.dll`, `tier0_s.dll`, `vstdlib_s.dll`),
  `d3dx9_43.dll`, `xinput1_3.dll`, `msvcp140.dll`, `vcruntime140.dll`,
  `localization.txt`. Note: `codlogo.bmp` is NOT in the pluto_t5 install, so it
  is absent from `build\Release` too — harmless (only the console-window icon,
  `win_syscon.cpp:104`, and the load is optional).
- **Headless verification PASSED** (first try, 2026-11-25 ~03:17):
  `tools\headless.ps1 -Zombies -Commands "+set QuitOnError 1 +devmap zombie_pentagon" -AutoQuitMs 20000 -SaveLog C:\Users\Dell\AppData\Local\Temp\opencode\task1-headless.log`
  - **exit code 0x0 (quit normally)** after 23 s, 14,424 log lines, no WerFault,
    no visible windows, no Application Error events, Steam install untouched.
  - Server booted: `Server: zombie_pentagon` (log line 9073), `sv_running 1`
    (line 9076), fastfiles `zombie_pentagon`/`common_zombie` loaded.
  - **Decisive line (log line 14334):**
    `bo1_autoquit: 20002 ms after init; sv_running 1, mapname 'zombie_pentagon', level.time 22600. Quitting.`
  - The many `bo1_headless: main thread waits for <rawfile> (entry missing ...)`
    lines are benign: dev-only files (e.g. `autoexec_dev_mp.cfg`,
    `scriptdebugger/help.txt`, TDM xanim set) absent from the pluto_t5 install;
    none of them are fatal.
- **Committed** `opencode.json` (unattended-run permissions: `*`/`allow`,
  `question`/`deny`), this file, and the updated `handoff.md`.
  `status1.md` kept as the pre-verification snapshot.
- Task 1 = **done**. Next: Task 2 — 4-player LAN co-op.
