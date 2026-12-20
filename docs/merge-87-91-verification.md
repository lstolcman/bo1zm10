# Merge Task 87-91 into `main` and verification on merged `main`

Date: 2026-12-21 (session started 2026-12-20 evening, tests finished 2026-12-21).
Base: `main` `c3071f7` (`docs: mark six completed task specs DONE to match the registry`).
Result: **DONE** — all five branches merged with `--no-ff` into `main`, built from
merged `main`, every Task 87-91 acceptance area re-validated on the merged native
Windows `BO1Zombies.exe`, no integration regression found, no source fix commit
needed. Not pushed. `task92-loading-window-responsive` remains a separate
unmerged branch and was not touched.

## Merge sequence

| Order | Merge commit | Subject | Branch commits merged |
|---|---|---|---|
| 1 | `b0ee1a0` | `task87: merge single-exe target branch into main` | `fdbceaa` task87 spec/queue, `05a6866` keep one BO1Zombies.exe and remove ELF/dedicated builds |
| 2 | `2b0771d` | `task88: merge missing explosion FX branch into main` | `428fcda` task88 spec/queue, `a789d89` fix missing Ray Gun impact and barrel explosion FX |
| 3 | `c00dcaf` | `task89: merge reconnect loadout restore branch into main` | `e7d2e1d` task89 spec/queue, `061a1fc` restore reconnect loadout profile |
| 4 | `bdc6c7a` | `task90: merge restart points leak branch into main` | `5b9cd10` task90 spec/queue, `01f8a9f` reset score-bar HUD caches on map restart and CG init |
| 5 | `70cf425` | `task91: merge spawn key clear branch into main` | `ec4dc25` task91 spec/queue, `58c749c` stop spawn callback clearing held keyboard keys |

`git log --oneline --graph -16` shows one explicit `--no-ff` merge commit per task
with its two branch commits.

## Conflict resolutions

No source or mod files conflicted; every source edit merged cleanly. Conflicts
were only in `dev/tasks/README.md` and `handoff.md`.

- **Task 87 merge**: no conflicts.
- **Task 88 merge**:
  - `dev/tasks/README.md`: kept Task 87 row (DONE), took Task 88's DONE row, kept
    Tasks 89-91 queued. Removed the `Task 92 ... TO BE STARTED` row that Task 87's
    spec/queue commit `fdbceaa` had carried into `main` as part of the owner's
    queue snapshot, so Task 92 remains only on its own unmerged branch.
  - `handoff.md`: kept the Task 87 and Task 88 Current state entries above Task 86.
- **Task 89 merge**:
  - `dev/tasks/README.md`: the automatic merge left the Task 89 DONE row detached
    after a blank line while the Task 89 TO BE STARTED row stayed in the table;
    resolved to contiguous rows 86-91 with Task 89 DONE and Tasks 90-91 queued.
  - `handoff.md`: kept Task 87, 88 and 89 entries above Task 86.
- **Task 90 merge**:
  - `dev/tasks/README.md`: conflict between the queued Task 90 row and Task 90's
    DONE row; resolved to rows 86-91 with Task 90 DONE and Task 91 queued.
  - `handoff.md`: kept Task 87-90 entries above Task 86.
- **Task 91 merge**:
  - `dev/tasks/README.md`: resolved to contiguous rows 86-91 with Task 91 DONE;
    no Task 92 row on `main`.
  - `handoff.md`: kept Task 87-91 entries above Task 86.

Final `dev/tasks/README.md` section A has rows 87, 88, 89, 90, 91 all `DONE
2026-12-20` in order, and no row 92; `dev/tasks/task92-*` and `docs/task92-*` are
not tracked on `main` (`ea75718` is contained only by
`task92-loading-window-responsive`).

## Build on merged `main`

Command (`%TEMP%\opencode\merge87-91\configure-build.bat`, x86 VS 2022 developer
prompt, `UseEnv=true`):

```
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x86
set UseEnv=true
cmake -S "C:\dev\projects\github\bo1zm10" -B "C:\dev\projects\github\bo1zm10\build-dist" -G "Visual Studio 17 2022" -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"
cmake --build "C:\dev\projects\github\bo1zm10\build-dist" --config Release --target BO1Zombies
```

- Log: `%TEMP%\opencode\merge87-91\configure-build.log`, exit 0, 722 lines,
  configure "Configuring done / Generating done" against the existing `build-dist`
  (no build dir deleted), 0 compiler/linker warnings and 0 errors.
- Active solution targets (`build-dist\BO1Zombies.sln`): `ALL_BUILD`, `BO1Zombies`,
  `INSTALL`, `PACKAGE`, `ZERO_CHECK`, `bo1_build_info`, `copy_base_data`,
  `copy_mods`, `libcurl_object`, `libcurl_static`. No `bo1zombies_dedicated`
  project/target is present.
- `copy_mods` target rebuilt/copied the merged mods
  (`%TEMP%\opencode\merge87-91\copy-mods.log`, exit 0);
  `build-dist\Release\mods\kbcoop\maps\kbcoop\_kbcoop.gsc` SHA-256
  `AC44501330A2086A1667F098267EB8B927B11DF266E216B52ACA65C85484C47E` equals the
  repo `mods\kbcoop\maps\kbcoop\_kbcoop.gsc` and contains the Task 89 reconnect
  restore code (`kbcoop_loadout_snapshot`, lines 607/734).
- `setup.ps1 -GameDir ... -OutDir build-dist\Release` run (`setup.log`, exit 0,
  runtime DLLs/loose files present).
- Final artifact: `build-dist\Release\BO1Zombies.exe`, **11,859,456 bytes**,
  SHA-256 **`AEDC7C25CD1163BE20FFD78262F972AD27EAB80C9A4D9F1DA1183F5FF1707CE7`**,
  banner **`BO1 70cf425 2026-12-20T23:07:38Z Release Win32`** (generated
  `bo1_build_info.h`: SHA `70cf425bcc94543902df1905bd51fd48f248f7dd`, branch
  `main`, dirty 0; build time `2026-12-20T23:07:38Z`). Dedicated smoke window
  title reported `BO1Zombies Build 2026-12-21 00:07:38 (70cf425) Dedicated Server
  - 127.0.0.1:29487`.
- Stale untracked artifact note: `build-dist\Release\bo1zombies_dedicated.exe`
  (5,188,096 B, timestamp 2026-12-20 10:48, from before this merge) and the old
  `build-dist\bo1zombies_dedicated.vcxproj` file remain on disk because deleting
  untracked build artifacts is prohibited without owner confirmation. The merged
  configure/solution/build did not create, rebuild or reference them.

All tests used the full native Windows `BO1Zombies.exe` (client and
`+set dedicated 1` server), zombie maps only, slash-prefixed console/RCON
commands, own temp run dirs/ports, no Wine/LXC, and no production server/PID 88/
UDP 29000 touched. No `bo1_testclient_*` or `bo1_clientCommands` was used.

## Per-task verification on merged `main`

Evidence root: `%TEMP%\opencode\merge87-91\` (all runs copied there; original
task harness dirs under `task87`..`task91` were left intact where not reused).

### Task 87 — single Windows `BO1Zombies.exe`: PASS

- Configure/build evidence above shows only the single Windows `BO1Zombies`
  target; solution has no dedicated target.
- Active-file grep audit (`t87-grep-audit.txt`, 2,378 files checked excluding
  historical `docs/task*`, `docs/shots`, `dev/tasks`, `handoff.md`,
  `PROGRESS.md`, `todos/`, `bugs/`, `build*`, `dist`, `libs`, `DemonWare`):
  only `.gitignore:441: /dist/linux` (generic `/dist/*` ignore block entry, not
  the removed explicit ELF rule). Source grep for `BO1_DEDICATED` has only the
  runtime log string `src/win32/win_main.cpp:331`. Deleted paths (`src/dedicated`,
  `src/linux`, the four cmake dedicated/Linux files, four WSL/Docker scripts,
  `examples/linux`) do not exist.
- Normal client smoke `t87-client-smoke` (`%TEMP%\opencode\merge87-91\t87-client-smoke\`):
  `BO1Zombies.exe +set bo1_zombies 1 ... +devmap zombie_cod5_prototype
  +set bo1_autoquit 45000`, PID 21592, exited **0**; 9,793 console lines;
  loaded `common_zombie` and `zombie_cod5_prototype`, `CL_InitCGame: 6.54
  seconds`; `bo1_autoquit: 45011 ms after init; ... Quitting.`; fastfiles
  unloaded; 0 `Com_ERROR`, 0 asserts (`harness.log`, `console_mp.log`).
- Windows dedicated smoke `t87-dedicated-smoke`
  (`%TEMP%\opencode\merge87-91\t87-dedicated-smoke\`): `BO1Zombies.exe
  +set dedicated 1 +set bo1_headless 1 ... +set net_port 29487 ... +devmap
  zombie_cod5_prototype`, wrapper PID 4804. Map ready, UDP endpoint
  `127.0.0.1:29487`, `status` returned the `map: zombie_cod5_prototype` /
  `num score ping ...` table, `quit` produced `quitting...` /
  `==== ShutdownGame (1) ====`, exit **0**, 106,467 stdout bytes, 0
  `Com_ERROR`/crash lines and 0 asserts (`harness.log`, `server.out`,
  `console_mp.log`).
- Wine: not installed on the Windows host (`wine`/`wine64` unavailable), so a
  Wine run was not performed; documentation and the single exe path were
  unchanged from Task 87. Production Wine server was not contacted.

### Task 88 — Ray Gun impact and barrel explosion FX: PASS

Harness: adapted `run88-merged.ps1` (zombie map `zombie_cod5_prototype`, solo
headed Windows full exe, 800x600, `/god`, `/give ray_gun_zm`).

- Ray Gun impact, default 4x AA (`t88-raygun-aa4\`): log
  `bo1_intz: disabled because 4x MSAA is enabled; using the R32F float-Z fallback`;
  four `BO1_VISUAL explode_fx ... weapon=ray_gun_zm fx=misc/fx_exp_raygun_impact`
  events with valid handles (7536642, 7602178, 7667714, 7471112); screenshots
  `bo1_fx0_12658.jpg` .. `bo1_fx3_15001.jpg` show green impact flash/debris and
  a large green smoke cloud (`bo1_fx1_13450.jpg`); 0 `Com_ERROR`.
- Ray Gun impact, single-sample INTZ path `+set r_aaSamples 1`
  (`t88-raygun-aa1\`): log
  `bo1_intz: INTZ surface installed as scene depth-stencil (replaced 3 targets)`;
  `BO1_VISUAL explode_fx ... handle=8060930` etc; screenshot
  `bo1_fx0_13029.jpg` shows the green explosion cloud; 0 `Com_ERROR`.
- Explosive barrel, default 4x AA (`t88-barrel-aa4b\`, temporary test mod
  `t88probe` with shipped `mods\_stack` copied to run `client1\mods`, not in
  repo): probe logged `T88STAND bi=0 r=80 a=0 frac=0.8139 barrel=-459.6,8.1,-7.9`;
  client logged `BO1_VISUAL event_fx ... ent=339 fxid=106
  fx=destructibles/fx_barrelexp origin=-459.0,8.0,-3.0 handle=7602178`, plus
  `fx_barrel_ignite`/`fx_barrel_fire_top`; Gaussian cloud draw args
  `gaussian=1 offset=1361 count=280 baseIndex=8166 vertexCount=6564 triCount=560`
  (`vertexCount = 4*(offset+count)`, covering max referenced index 6563);
  screenshots `bo1_fx0_12520.jpg` (large fireball/smoke), `bo1_fx1_12718.jpg`
  (burning barrel + smoke), `bo1_fx2_12718.jpg` visibly render the explosion;
  0 `Com_ERROR`.
- Harness note: first barrel attempt `t88-barrel-aa4\` omitted the shipped
  `mods\_stack` in the run mods dir, so the temporary probe hook did not load
  and no barrel was shot (still 0 `Com_ERROR`); the corrected run
  `t88-barrel-aa4b\` includes `_stack` and passed as above. The raygun and
  normal ambient clouds rendered throughout; stock non-Gaussian cloud regression
  was not re-run with `fx_cull_elem_spawn 0` (Task 88's original `final-clouds-ab`
  evidence stands, code unchanged by merges).
- All three runs: 0 `Com_ERROR`, only dvar-name matches for "assert" (no
  assertion failures/crash files).

### Task 89 — reconnect loadout restore: PASS

Runs on merged build with `kbcoop` from `main` and existing temporary probe mod
`build-dist\Release\mods\task89probe` (untouched, untracked). Evidence copied
under `%TEMP%\opencode\merge87-91\`:

| Run / dir | Result | Key evidence |
|---|---|---|
| `merge89-reconnect1` | 21 PASS / 0 FAIL | Mode 1 `/disconnect` then `/connect`; restore log restores PaP M1911 2/9, frag 1/1, Ray Gun 7/13 options 5, Thompson 11/77, Monkey 1/1, 4 perks, score 4321; after 4 s intact no duplicates; 0 Com_ERROR/script errors |
| `merge89-kick-m1` | 20 PASS / 0 FAIL | Server `/rcon kick Player1` + fresh same-name client restores exact same full profile/points; 0 errors |
| `merge89-dvar0b` | 16 PASS / 0 FAIL | `bo1_reconnect_restore_profile 0`: `kbcoop_loadout ... disabled player=Player1 ... dvar=0`, no capture/restore after reconnect, fresh body h=100/maxh=100 score=500, no perks, starter list, `kbcoop_points apply ... source=initial points=500`, after 4 s still 500 |
| `merge89-death` | 18 PASS / 0 FAIL | Normal down/bleedout clears loadout (`reason=death_notify`/state), respawn fresh keeps points (stock 5% downed penalty 3456->3276), no saved perks/guns/equipment, no restore log; after 4 s still fresh |
| `merge89-mode0` | 27 PASS / 0 FAIL | `bo1_late_join_mode 0`: reconnect enters spectator with starter-only body and points 4321, no restore before respawn; after `endround` restore log and full saved state/perks/guns restored, stock frag award 1/1->2/2, intact after 4 s |
| `merge89-differentname` | 22 PASS / 0 FAIL | New joiner Player3 fresh score 500/starter/no restore; Player1 reconnect restores own full profile 4321 with no cross-restore; Player3 remains fresh |

Total 124 PASS / 0 FAIL, 0 server/client unexpected `Com_ERROR`, 0 script
runtime/compile errors, 0 crash/assert files. Harness note: the adapted
`t89lib-merged.ps1`/`neg-merged.ps1` writes evidence to the merge root, shortens
the capture wait only for the dvar0 case (captures are intentionally disabled
there), marks the post-disconnect frontend line from the current log position,
and retries `/connect` once if console input did not register; all assertions
are the same as Task 89's harness.

### Task 90 — restart HUD points reset: PASS

Run `merge90-paths` (`%TEMP%\opencode\merge87-91\merge90-paths\`, two headed
clients + stock `BO1Zombies.exe +set dedicated 1`, probe `task90probe`):
**52 PASS / 0 FAIL**. Fresh start server `kbcoop_points initial captured ...
points=500 players=2` and `task8_headshots ... 500 | ... 500`. All four
same-process restart paths reset and animated only 0->500 (never >500):

- R game-over fast restart: c1 397..481, c2 371..492; server 500/500; settled
  cache/screenshot 500/500.
- RCON `map_restart`: c1 101..435, c2 181..418; `CL_InitCGame`; settled 500/500.
- RCON `map zombie_cod5_sumpf`: both fresh <=500; new map initial captured 500;
  settled 500/500.
- `/disconnect` -> frontend -> new server -> `/connect`: same client PIDs kept,
  fresh animation only, settled 500/500.
- Positive/negative HUD update: `addscore +123` -> 623/500, `addscore -200` ->
  423/500 on server and both HUD caches; 0 unexpected `Com_ERROR` (only the
  intentional `/disconnect` `PLATFORM_DISCONNECTED_FROM_SERVER`), 0 script
  errors, 0 crash/assert files.

### Task 91 — held movement keys survive joins/spawns: PASS

Runs on merged build, native Windows full `BO1Zombies.exe`, dedicated
`+set dedicated 1`, `zombie_coast`, existing temporary probe
`build-dist\Release\mods\task91probe` (untouched, untracked), real `SendInput`
held `W` on the headed client:

| Run / dir | Result | Key evidence |
|---|---|---|
| `fixed-join` | 5 PASS / 0 FAIL | A held W across hidden full clients Player2 and Player3 joining mid-round (both reached `kbcoop_join_begin` within 50 ms); 15 moving probes `minFm=1 maxFm=1 dist=599.93 zeroProbes=0` no re-press; release `fm=0` |
| `fixed-spectator` | 8 PASS / 0 FAIL | `bo1_late_join_mode 0`: B held W as spectator through round-end respawn, 8 probes `minFm=1 maxFm=1 dist=146.50`; C not holding W `minFm=0 maxFm=0 dist=2.18`; release B `fm=0 dist=0` |
| `gpad-join` | 5 PASS / 0 FAIL | Client A `+set gpad_enabled 1`; repeated same-mode spawn on Player2 join kept 16 moving probes `minFm=1 maxFm=1 dist=623.16 zeroProbes=0`; release `fm=0` |
| `fixed-paths3` | 6 PASS / 0 FAIL | round 1 start, mode 1 immediate join, scripted down (`bo1_death ... enter last stand client 2`, `player2downs 1`) -> respawn/heal h=100, round 2 `n=2 rn=2`, same-process `/disconnect` -> frontend -> `/connect 127.0.0.1:29740` -> `CL_InitCGame map='zombie_coast'` playing |

Source/build check of `gpad_enabled 1` mapping-mode-change behavior in merged
`src/cgame/cg_scr_sp_client.cpp` (lines 226-254):
`static int s_forceGameModeMappingApplied[MAX_LOCAL_CLIENTS]`,
`if (!Dvar_GetBool("gpad_enabled"))` early return, and
`if (s_forceGameModeMappingApplied[localClientNum] == mappingMode)` early return;
first application / actual mode change still updates the mode and runs the
unchanged mapping + `CL_ClearKeys()`. No physical gamepad/menu switch was
available, so the mode-change branch is covered by source/build review only (as
in Task 91).

Pre-existing stock script runtime error counts on `zombie_coast` are unchanged
from Task 91 baseline for the matching scenarios: `fixed-join` 2 vs
`baseline-join4` 2, `fixed-spectator` 23 vs `baseline-spectator3` 23; 0
unexpected `Com_ERROR` and 0 crash/assert files in all merged runs. The only
`Com_ERROR` in `fixed-paths3` is the intentional `/disconnect`
`PLATFORM_DISCONNECTED_FROM_SERVER`.

## Cross-feature integration

- Task 88 FX verified on the merged single-exe build (Task 87 active), both
  default MSAA/float-Z and single-sample INTZ paths.
- Task 89 reconnect restore (points 4321, PaP/alt-mode/options, perks,
  equipment) verified on merged build with Task 90 HUD reset active: reconnect
  HUD screenshot `merge89-reconnect1\after-reconnect.png` shows restored 4321
  points as in the original Task 89 evidence, no wrong reset to 500.
- Task 90 restart paths were run with kbcoop default
  `bo1_reconnect_restore_profile 1` active and `task8shots`/`kbcoop` loaded; all
  restart paths reset HUD to fresh 500/500 (not leaked previous score).
- Task 91 movement tests ran after Task 89/90 merges with merged kbcoop active;
  held-key motion unaffected across joins, spectator respawn, round change and
  reconnect.
- Task 87 single target/exe used for all builds/tests; no `bo1zombies_dedicated`
  target was configured or run.
- No new `Com_ERROR`, script compile/runtime errors beyond stock counts, asserts
  or crash/assert files in any run; no leftover game/server processes or ports
  29459/29487/29540/29620/29640/29740/29920 after tests.

## Limitations

- Wine runtime was not available on the Windows host, so Wine dedicated was not
  re-run; native Windows client and native Windows dedicated (`+set dedicated 1
  +set bo1_headless 1`) were used everywhere. Production Wine server (Debian LXC
  root@192.168.100.113 UDP 29000 / PID 88 / wineserver) was not contacted or
  modified.
- No physical gamepad / menu mode switch for Task 91; mode-change path verified
  in source and merged build only.
- Task 89 different-name/dvar0/death/mode0/mode1/disconnect/kick covered; alt
  mode (`zombie_theater` M16 GL) and drop/persist0/pointsdisable/gameover/two-
  player runs from Task 89 were not all re-run here (code merged cleanly and the
  merged kbcoop hash matches repo); the original Task 89 validation remains
  reference evidence.
- Task 88 non-Gaussian ambient-cloud regression (`fx_cull_elem_spawn 0` A/B) was
  not re-run; default scene rendering and raygun/barrel runs had 0 errors.
- Stale untracked pre-merge build artifacts `build-dist\Release\bo1zombies_dedicated.exe`
  and `build-dist\bo1zombies_dedicated.vcxproj` remain on disk (deletion rule);
  the merged configure/solution/build does not include that target.
- `task92-loading-window-responsive` remains unmerged and untouched; `main` was
  not pushed. Untracked temporary probe mods under `build-dist\Release\mods\`
  were left untouched and not committed.
