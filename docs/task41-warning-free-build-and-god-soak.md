# Task 41 - warning-free Release build + `/god` late-join 3-minute soak

Status: **DONE** (2026-11-30), refreshed on current `main` (`db02b7a`, Task 65).
Branch `task41-warning-free-build-and-god-soak`, one commit on top of `main`; **not merged** into
`main` and `main` was not pushed. Build `build-t41-final\Release\BO1Zombies.exe` 11,397,632 B,
SHA-256 `5336A374C246A0376A7A98F5ACEC253CE9657B68E1FE199B49095DD9437861B9`, banner
`BO1 faf8ab8-dirty 2026-11-30T13:43:56Z Release Win32`. Zero source edits:
`git diff main -- src/` is empty; only warning/link diagnostics in `CMakeLists.txt` changed.

## 1. Branch refresh

The old Task 41 commit `a8261ca` was based on `e3a96be` (Task 40, 2026-11-28), not on the
`806c6ac` named in the spec, so the spec's base was already stale. It was rebased onto
`db02b7a`; the only conflicts were `handoff.md`, `PROGRESS.md` and `dev/tasks/README.md`
(chronicle/queue rows). Current `main` was kept as the base for those files and the Task 41
content was rewritten on top, leaving exactly **one** Task 41 commit. `CMakeLists.txt` merged
cleanly (current `main` only adds the Debug `/DEBUG:FULL` line). No merge into `main`.

## 2. Part A - warning-free Release build

### 2.1 New codes on the refreshed source

The old branch list had 26 `/wd` codes. A full rebuild of the refreshed source produced two
additional codes that the 2026-11-28 log did not contain:

| code | site | reason (upstream verbatim) |
|---|---|---|
| C4717 | `src/universal/q_shared.cpp:110-113` | `LittleLong64` self-calls. The decompiler turned the commented 2010 swap-table assignment (`LittleLong64 = Long64NoSwap`, a no-op on x86) into a function. The file is byte-identical to `bo1-zombies-decompiled` (SHA-256 `62F1BAF3...F1C2`). It is reachable only from `MSG_ReadInt64`/`MSG_WriteInt64`, used by the Steam-auth path; no Steam client runs in these tests. |
| C4715 | `src/clientscript/cscr_animtree.cpp:1999` | `ParseBottomRankExpr` reaches the end after the fatal `AnimTreeCompileError`; the decompiler left `//return 0;` commented out. The file is byte-identical to upstream (SHA-256 `6A1A6C62...1B2E`). |

Both are decompiler artifacts in upstream files, not new port code and not fixable without a
source edit, which this task forbids. They are suppressed **as diagnostics only** with
`/wd4717 /wd4715` and the reason in the `CMakeLists.txt` comment; no literal, declaration or
control flow was changed. The latent C4717 recursion stays a known limitation (Steam-auth path
only, not exercised here).

### 2.2 Change - diagnostics only

- `MSVC_WARNING_DISABLES` now holds 28 `/wd` codes (the old 26 plus C4717/C4715), one per code,
  with the upstream/decompiler reason in the comment.
- The same string is appended to `CMAKE_C_FLAGS_RELEASE/_DEBUG` for the jpeg/zlib/libtomcrypt C
  sources.
- `target_link_options(BO1Zombies PRIVATE "/ignore:4099")` for the prebuilt `libvpx.lib`, which
  ships no `libvpx.pdb`.
- `CMAKE_EXE_LINKER_FLAGS_RELEASE` gets `/INCREMENTAL:NO` (Profile copies it), so LNK4075 is
  removed at the cause rather than ignored.
- `git diff main -- src/` is empty; `git status --short` shows only `CMakeLists.txt` (plus the
  already-uncommitted owner notes in `todos/` and `dev/bugs/`).

### 2.3 Validation

Fresh x86 VS 2022 build directory, `UseEnv=true`, `-DDXSDK_DIR=` and
`-DBO1_GIT_EXECUTABLE=C:/dev/software/git/cmd/git.exe` (the latter so the banner is real and the
configure step has no "git unavailable" warning):

```
cmake -S . -B build-t41-final -G "Visual Studio 17 2022" \
      -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)" \
      -DBO1_GIT_EXECUTABLE="C:/dev/software/git/cmd/git.exe"
cmake --build build-t41-final --config Release
```

- `%TEMP%\opencode\t41-build.log`: **0** lines containing `warning`, **1254** compiled
  translation units, exit **0**, clean link.
- Exe 11,397,632 B - the **same size** as the current `main` Task 65 build
  `build-dist\Release\BO1Zombies.exe` (SHA-256 `207CC790...A1D7F9`). Only the warning/link flags
  differ; the hash and banner differ because the banner embeds the build time.
- Banner at run time: `BO1 faf8ab8-dirty 2026-11-30T13:43:56Z Release Win32`.
- `dist\game\version.txt`: build date `2026-11-30T13:43:56.0+00:00`, build hash
  `faf8ab87d751398044e676360a3ffecdb6241aad-dirty`, build type `release`.
- The first full build of the same source, before C4717/C4715 were added, reported exactly those
  two warnings; the final build above is the one with the complete list.

The banner SHA `faf8ab8` is the rebased Task 41 commit; the build was `-dirty` because the
`CMakeLists.txt` suppression edit was still uncommitted at build time. The final commit contains
that same tree content; the evidence amend only adds docs, so the exe still corresponds to the
same source and flags.

## 3. HTA path smoke

The final Release exe and PDB were staged into `dist\game` (the mods were already there and match
the repo), and `dist\game\version.txt` was updated. The adapted launcher harness
`%TEMP%\opencode\t41-hta.ps1` (from Task 65) started `dist\Server Host.hta` with a dedicated host
and then `dist\Server Join.hta`:

- host HTA: dedicated server reached `Server: zombie_pentagon`, banner
  `BO1 faf8ab8-dirty 2026-11-30T13:43:56Z Release Win32`;
- join HTA: client connected, `CL_InitCGame: 8.46 seconds`;
- the host still did **not** log `CS_CLIENTLOADING -> CS_ACTIVE` within 120 s; this is the known
  one-client load stall documented in Task 64/Task 65, not a launcher failure and not a new
  crash. No new crash-dump folder and no `Com_ERROR`.
- logs `%TEMP%\opencode\t41-hta.log`, `t41-hta-run.log`; launcher screenshots under
  `build\run\t41-hta\`.

## 4. Part B - `/god` late-join 3-minute soak

### 4.1 Setup

Headed listen host, windowed 800x600, `+devmap zombie_pentagon`,
`fs_mods "kbcoop task8shots task10lobby"`, `net_port 3074`, `sv_maxclients 10` /
`com_maxclients 10`, `bo1_expectedplayers 1`, `sv_cheats 1`, `bo1_measure 1`, own `fs_h` run
folder, `build-t41-final\Release`. The joiner is headless/log-only:
`tools\headless.ps1 -Client` (a temp copy pinned to `build-t41-final\Release`) with
`+connect 127.0.0.1:3074` and a clean self-quit through
`bo1_clientCommands "240000:quit"`. No `bo1_testclient_*` or `bo1_clientCommands` on the playable
host. `/god` is typed literally with the leading slash through SendInput
(`t38-input.ps1`); `src/client/cl_keys.cpp` strips the `/`.

### 4.2 Run A - spec sequence, god host

Timeline (host log `build\run\t41-god-soak-20261130-final-host\main\console_mp.log`):

```
14:47:10  host starts; +devmap zombie_pentagon
14:47:13  Server: zombie_pentagon (3.1 s after launch)
14:47:25  bo1_waitnames: hidden (14.9 s; host line 16645, t=17506, host conn=10)
14:47:34  `]/god` echo (host line 16838)
14:47:55  headless joiner starts (20 s after /god)
14:48:22  joiner CL_InitCGame 13.93 s, `[00025413] 0: CA_ACTIVE` (joiner line 19033)
14:48:25  host `task8_probe n=2` (30.8 s after the joiner start) -> 3-minute join clock
14:48:56  JPG 30 s
14:49:57  JPG 90 s
14:51:28  JPG 180 s
          end of soak: host alive=True, joiner alive=True
          joiner self-quit 240002 ms after CA_ACTIVE -> exit 0; host /quit -> exit 0
```

Acceptance:

| check | result |
|---|---|
| host health / alive | `task8_probe` host entity e=0: **24/24** segments `h=100 al=1 ss=playing`, health values only `100` |
| joiner state | e=1: 19/19 segments `h=100 al=1 ss=spectator` (mid-round late join, Task 56 default mode 0) |
| `task8_hurt` | 2 non-arm lines, both spawns (`0 -> 1 h=100`); **0** health drops, **0** `1 -> 0` |
| `bo1_playerdamage` | **0** lines (headed host cannot print it; `G_SP_MeasureEnabled` needs `Sys_IsHeadless`) |
| down / death | none |
| `Com_ERROR` / assert | **0** on host and joiner |
| new crash-dump folder | none: `Documents\BO1Zombies\crashdumps` stayed at 5 folders (last `20261130-111832-a062766-dirty-client`) at launch, 90 s, and 15 s after exit |
| both processes alive at 180 s | yes |
| exit codes | host 0, joiner 0, harness 0 |

The spec's `start_of_round n=2` does **not** occur in this shape. With
`bo1_expectedplayers 1` the round starts before the joiner exists
(`start_of_round t=12100 rn=1 n=1`), and Task 56's default `bo1_late_join_mode 0` puts the
mid-round joiner in spectator until the next round end. Join completion is therefore proven by
the joiner's `CL_InitCGame` + `CA_ACTIVE` (state 10) and the host's `task8_probe n=2`, not by
`start_of_round n=2`. Run B below covers that marker separately.

JPGs (real 800x600 client-area captures, console prompt line at the top because the `/god`
console stays open): `docs/shots/task41-god-soak-20261130-final-{30,90,180}s.jpg`
(53,794 / 50,110 / 55,317 bytes). The zombies reach the host and the HUD shows no damage overlay;
the numeric evidence is the probe above.

### 4.3 Run B - marker coverage with two expected players

Supplementary run on the same source/flags (the earlier `build-t41` timestamp, banner
13:26:48): `bo1_expectedplayers 2`, joiner started first, `/god` sent after both players are in.
Host log: `start_of_round t=32100 rn=1 n=2 unfrozen=2` (host line 17136); host e=0 23
segments (21 `h=100 al=1`, the first two pre-round `h=0 al=0 ss=spectator`), joiner e=1 20
segments all `h=100 al=1 ss=playing`; 0 `task8_hurt` drops, 0 `bo1_playerdamage`, 0 errors, no
new crash folder, both exit 0. JPGs
`docs/shots/task41-god-soak-20261130-b-{30,90,180}s.jpg`.

Limitation of B: the joiner's probe origin falls below the map after spawn
(`z -2456 -> -2853`), although it stays `h=100 al=1 ss=playing`; the god host is unaffected and
is the acceptance target. B exists only to exercise the spec's `start_of_round n=2` marker.

## 5. Files / evidence

- `CMakeLists.txt` - 28 warning codes, C flags, `/ignore:4099`, `/INCREMENTAL:NO`; no `src/`
  change.
- `docs/task41-warning-free-build-and-god-soak.md` (this file);
  `dev/tasks/task41-warning-free-build-god-soak/task41-warning-free-build-god-soak.md` Result;
  `dev/tasks/README.md` row; `handoff.md` current state; `PROGRESS.md` entry.
- JPGs: `docs/shots/task41-god-soak-20261130-final-{30,90,180}s.jpg` (spec sequence, final exe)
  and `docs/shots/task41-god-soak-20261130-b-{30,90,180}s.jpg` (marker run). The nine
  `docs/shots/task41-god-soak-{a,b,c}-{30,90,180}s.jpg` files are the superseded 2026-11-28 run
  and are kept only as history.
- Build log `%TEMP%\opencode\t41-build.log` (0 warnings, 1254 TUs); soak logs
  `%TEMP%\opencode\t41-god-soak.log` (A) and `t41-god-soak-b.log` (B); console copies
  `t41-god-soak-host-console.log`, `t41-god-soak-joiner-console.log`; HTA `t41-hta.log`,
  `t41-hta-run.log`.
- Run folders: `build\run\t41-god-soak-20261130-final-host`, `...-b-host`,
  `build\run\t41-joiner-20261130-final`, `...-b`, `build\run\t41-hta`.
- `dist\game\BO1Zombies.exe` / `.pdb` / `version.txt` staged from `build-t41-final\Release`.

## 6. Limitations

- Only Release was built; Debug and Profile get the same warning flags but were not rebuilt.
- The banner carries `-dirty` because the CMakeLists change was uncommitted at build time; the
  final commit contains the same tree content. The banner SHA is the rebased branch commit, not
  the evidence-only amend.
- The HTA join still hits the known one-client `CS_ACTIVE` stall (Task 64/65); the launcher
  itself starts the host, launches the client and reaches `CL_InitCGame`.
- Run A's joiner is a spectator by design (Task 56 mode 0); `start_of_round n=2` is covered only
  by supplementary run B.
- `bo1_playerdamage` is headless-only, so the headed damage evidence is `task8_probe` /
  `task8_hurt`.
- The JPGs show the console prompt line at the top; the game HUD and world are fully visible.
- The host is a `+devmap` listen server, not the owner's menu-created private match.
- C4717 (`LittleLong64` self-recursion) is a real but latent decompiler artifact on the unused
  Steam-auth path. It was suppressed as a diagnostic only because fixing it would be a source
  edit; it is not exercised without Steam.
- The old spec base `806c6ac` does not exist in the branch's history; the old Task 41 commit was
  based on `e3a96be`, and the refresh used current `main` `db02b7a`.
