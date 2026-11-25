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
