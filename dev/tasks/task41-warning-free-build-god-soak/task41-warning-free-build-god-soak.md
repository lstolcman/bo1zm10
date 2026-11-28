# Task 41 - warning-free Release build + /god late-join 3-minute soak

Status: **TO BE STARTED** (2026-11-28).
Repo: `C:\dev\projects\github\bo1zm10`

Source: extracted from the `PLAN.md` entry 41 during the doc-only task
registry migration (2026-11-28). This file is now the authoritative spec;
`PLAN.md` no longer carries task specs or status.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md` and the
"Current state" block of `handoff.md` before editing. Do only this task; the
queue and dependency order are in `dev/tasks/README.md`.

**Task 41 - warning-free Release build + `/god` late-join 3-minute soak**
(**TO BE STARTED**, 2026-11-28). One branch
`task41-warning-free-build-and-god-soak` off `main` (`806c6ac`); do not stage
the owner's uncommitted Task 40 WIP (`PLAN.md`, `dev/tasks/README.md`,
`dev/tasks/task40-create-match-rename/`).

**A. Build warnings.** The last full Release log
(`%TEMP%\opencode\t36-build-1.log`) has **1360** warnings: C4244×600,
C4359×207, C4002×108, LNK4099×100, C4305×82, C4369×56, C4273×54, C4099×43,
C4018×40, C4101×30, C4005×24, C4056×12, C4302×2, C4477×1, LNK4075×1.
`CMakeLists.txt:112-113` already expands `${MSVC_WARNING_DISABLES}` but the
variable is never set. Compare each warning site with the read-only upstream
`bo1-zombies-decompiled`: the heavy ones (`cm_trace.h` 396, `phys_local.h`
216, `rigid_body.h`, `r_material.h`, `tomcrypt_cfg.h`, `sv_client_mp.cpp`)
are byte-identical, as are the C4477 `%08x`/`PVOID` line
(`win_main.cpp:2183` upstream) and the C4302 pointer-to-byte cast
(`snd_driver_xaudio2.h:82`). Define `MSVC_WARNING_DISABLES` in
`CMakeLists.txt` with one `/wdXXXX` per code and a comment naming the
upstream reason: C4244/C4305/C4056 (float-double rounding — NEVER rewrite
literals), C4359/C4369/C4099 (alignment/enum/struct-class ABI — NEVER
change struct declarations), C4002/C4101/C4273/C4005/C4018/C4302/C4477
(decompiler/third-party/header noise). Linker: `/ignore:4099` for prebuilt
`libvpx.lib` without PDB; for LNK4075 remove the already-ignored
`/INCREMENTAL` on Release/Profile instead of a blanket ignore. **Zero source
edits** (`git diff -- src/` must be empty) — suppression changes only
diagnostics, so no rounding, layout or game behavior can change. Changing
compiler flags forces a full recompile; require **0 warnings** in
`%TEMP%\opencode\t41-build.log`, exe and build banner unchanged.

**B. Stability soak (headless smoke first, then headed).** Adapt
`%TEMP%\opencode\t39-join.ps1` into `%TEMP%\opencode\t41-god-soak.ps1`
(`GodWaitSec 20`, `PostConnectSec 180`; no `bo1_testclient_*` on the headed
host). Headed host, 800x600, `+devmap zombie_pentagon`,
`fs_mods "kbcoop task8shots task10lobby"`, `net_port 3074`,
`sv_maxclients 10`, `bo1_expectedplayers 1`, `sv_cheats 1`. Wait for
`bo1_waitnames: hidden` (the "waiting for players" panel is gone), wait
**2 s**, then type literally **`/god` with the leading slash** in the
console via SendInput (`cl_keys.cpp:519` strips the `/`); check the `]/god`
echo. **20 s** later start a new player and send `/connect
127.0.0.1:3074` in its console (host headed, joiner headless/log-only per
the one-headed-client rule). After the join completes (`Server:
zombie_pentagon`, `start_of_round n=2`, connection state 10), wait **3
minutes**. Acceptance: god host still alive with HUD health 100, no
`bo1_playerdamage`/`task8_hurt` health loss, no down/death, no `Com_ERROR`
or assert, no new crash-dump folder, both processes alive, exit 0. JPGs at
~30/90/180 s after join. Assumption: the 3-minute survival check is for the
god host (the joiner is not given `/god`); confirm before implementation.

Evidence: `docs/task41-warning-free-build-and-god-soak.md`,
`docs/shots/task41-god-soak-*.jpg` (800x600), logs under `build\run\task41-*`,
`handoff.md` updated; one detailed commit message then push to origin.

---

## Result / detailed summary (fill after implementation)

Status: **TO BE STARTED**.