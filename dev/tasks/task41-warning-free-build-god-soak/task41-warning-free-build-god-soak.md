# Task 41 - warning-free Release build + /god late-join 3-minute soak

Status: **DONE** (2026-11-30, refreshed on current `main` `db02b7a`; implemented on branch
`task41-warning-free-build-and-god-soak`, not merged into `main`; the old 2026-11-28 result was
superseded). Result and evidence in `docs/task41-warning-free-build-and-god-soak.md` and the Result
section at the end.
Repo: `C:\dev\projects\github\bo1zm10`

Source: extracted from the `PLAN.md` entry 41 during the doc-only task
registry migration (2026-11-28). This file is now the authoritative spec;
`PLAN.md` no longer carries task specs or status.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md` and the
"Current state" block of `handoff.md` before editing. Do only this task; the
queue and dependency order are in `dev/tasks/README.md`.

**Task 41 - warning-free Release build + `/god` late-join 3-minute soak**
(historical description, 2026-11-28; refreshed and done 2026-11-30). One branch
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
(upstream/third-party/header noise). Linker: `/ignore:4099` for prebuilt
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

## Result / detailed summary

Status: **DONE** (2026-11-30). Refreshed on current `main` = `db02b7a` (Task 65); branch
`task41-warning-free-build-and-god-soak`, exactly one commit on top of `main`, **not merged** and
`main` not pushed. Build `build-t41-final\Release\BO1Zombies.exe` 11,397,632 B, SHA-256
`5336A374C246A0376A7A98F5ACEC253CE9657B68E1FE199B49095DD9437861B9`, banner
`BO1 faf8ab8-dirty 2026-11-30T13:43:56Z Release Win32`. Full write-up:
`docs/task41-warning-free-build-and-god-soak.md`.

Part A (warnings):

- The old commit `a8261ca` was based on `e3a96be`, not the `806c6ac` named in this spec; it was
  rebased onto `db02b7a`. Conflicts in `handoff.md`, `PROGRESS.md` and `dev/tasks/README.md`
  were resolved by keeping current `main` and rewriting the Task 41 content; one commit kept.
- `MSVC_WARNING_DISABLES` now has 28 `/wd` codes: the old 26 plus C4717 (`q_shared.cpp`
  `LittleLong64` self-recursion, upstream source lost `Long64NoSwap`; unused Steam-auth path) and
  C4715 (`cscr_animtree.cpp` `ParseBottomRankExpr` `//return 0;`). Both files are byte-identical
  to `bo1-zombies-decompiled`; the new codes are diagnostics-only and no source was edited.
- Linker: `/ignore:4099` for prebuilt `libvpx.lib`; `/INCREMENTAL:NO` for Release/Profile so
  LNK4075 disappears at the cause.
- Fresh `build-t41-final` full build with `UseEnv=true`, `-DDXSDK_DIR=` and
  `-DBO1_GIT_EXECUTABLE=`: `%TEMP%\opencode\t41-build.log` has **0** `warning` lines, **1254**
  compiled TUs, exit 0. Exe size is the same as the current `main` Task 65 build
  (`build-dist\Release` 11,397,632 B, SHA-256 `207CC790...A1D7F9`); only warning flags changed.
  `dist\game\version.txt` records `2026-11-30T13:43:56.0+00:00` /
  `faf8ab87d751398044e676360a3ffecdb6241aad-dirty` / `release`.
- `git diff main -- src/` is empty. The final exe/pdb were staged into `dist\game`; the HTA
  launchers reached the dedicated host map and a joining client (`CL_InitCGame: 8.46 s`) but the
  known one-client `CS_ACTIVE` stall remains (Task 64/65), no crash.

Part B (`/god` soak):

- Run A (spec sequence, final exe): 800x600 headed listen host, `zombie_pentagon`, 3 mods, port
  3074, `sv_maxclients 10`, `bo1_expectedplayers 1`, `sv_cheats 1`; `/god` typed literally after
  `bo1_waitnames: hidden` (host line 16645, `]/god` echo host line 16838), headless/log-only
  joiner 20 s later. `CL_InitCGame 13.93 s`, joiner `CA_ACTIVE`, host `task8_probe n=2` at
  14:48:25 -> 3-minute clock. Host e=0 **24/24** probe segments `h=100 al=1 ss=playing`; joiner
  e=1 19/19 `h=100 al=1 ss=spectator`; 0 health drops/downs, 0 `bo1_playerdamage`, 0
  `Com_ERROR`/assert, no new crash folder (5 before/after), both processes alive at 180 s and
  exit 0. JPGs `docs/shots/task41-god-soak-20261130-final-{30,90,180}s.jpg` (800x600).
- With `bo1_expectedplayers 1` the spec's `start_of_round n=2` cannot occur: the round starts
  before the joiner (`start_of_round t=12100 rn=1 n=1`) and Task 56 mode 0 spectates a mid-round
  joiner. Join completion is the joiner `CL_InitCGame` + `CA_ACTIVE` (state 10) and the host
  `task8_probe n=2`.
- Run B (marker coverage, supplementary): `bo1_expectedplayers 2`, joiner first, `/god` after
  `start_of_round t=32100 rn=1 n=2 unfrozen=2`; host 21/23 `h=100` (2 pre-round `h=0`), joiner
  20/20 `h=100 ss=playing`, no damage/errors, both exit 0. The joiner's probe origin falls below
  the map after spawn (`z -2456 -> -2853`) although it stays alive; the god host is the
  acceptance target. JPGs `task41-god-soak-20261130-b-{30,90,180}s.jpg`.
- Adopted spec assumption: the 3-minute survival check is for the god host; the joiner is not
  given `/god`. The 2026-11-28 `task41-god-soak-{a,b,c}-*.jpg` files remain as history only.
