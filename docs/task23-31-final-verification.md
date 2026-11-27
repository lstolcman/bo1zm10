# Tasks 23-31 - final joint verification (2026-11-27)

Status: **PASS** (headless 4-player session, headed 2-player session, forced-crash folder).
This is a regression run of the finished tree, not new feature work. Each task keeps its own
write-up and evidence; this page records that the nine fixes work together in one build.

The run also found and fixed one real defect outside the nine task patches: an incremental
rebuild kept the previous commit's short in the crash reporter, so crash folders/reports named
the wrong build. It was a missing build dependency in `CMakeLists.txt` (only two translation
units expand the generated macros), fixed in commit `bbcb86f` and re-verified in C.1/C.2.

## Build verified

| item | value |
|---|---|
| source | `89f5d3a` = `origin/main` (nine tasks 23-31, commit range `3fa354b..89f5d3a`) plus the one Task 26 build-dependency fix found by this run (`CMakeLists.txt`; commit `bbcb86f`) |
| working tree | `COMPILING.md` + `README.md` modified (pre-existing environment paths, not touched); `todos/`, `task8*` untracked and unstaged |
| build | Release Win32, exit 0 (see command below) |
| exe | `build\Release\BO1Zombies.exe` **11,595,776 B**, 2026-11-27 13:43:05 |
| SHA-256 | `0F59D6883ECB2E45181F8CA2663077F0253A2CC4FDAF6D931C5715AD4C0E7CC7` |
| banner | `BO1 89f5d3a-dirty 2026-11-27T12:41:27Z Release Win32` |
| window title | `BO1Zombies Build 2026-11-27 13:41:27 (89f5d3a-dirty)` |

Build commands (x86 VS 2022 BuildTools prompt; `UseEnv=true` before configure and on the
build line, per `COMPILING.md`):

```powershell
cmd.exe /c 'call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x86 -host_arch=x64 >nul && set UseEnv=true && "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -S . -B build -G "Visual Studio 17 2022" -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"'
cmd.exe /c 'call "...\VsDevCmd.bat" -arch=x86 -host_arch=x64 >nul && set UseEnv=true && "...\CMake\bin\cmake.exe" --build build --config Release -- /p:UseEnv=true'
```

The first incremental build (before the Task 26 fix) used the `cmake` on PATH (4.5.1) and
worked only because no re-configure was needed. Editing `CMakeLists.txt` forced a
re-configure, and the cache is a CMake **3.31** cache (`CMAKE_CACHE_MAJOR_VERSION 3`), so
3.31 is the CMake that generated the final build; 4.5.1 over that cache failed with
`Unknown CMake command "cmake_cxx_find_modules_json"`. This is an existing toolchain
mismatch on the machine, not a project change. The build is `-dirty` because of the two
pre-existing documentation edits and the uncommitted fix; untracked files do not set the
dirty flag. The banner necessarily names `89f5d3a` (the commit at build time); the fix
commit below contains the same `CMakeLists.txt` delta.

Operational note: a leftover game instance from the previous session (build `39ecbe7`, PID
20200, started 13:16:33 with `+map` and no autoquit) was still running and blocked the build.
It was closed with `WM_CLOSE` (the same path the harnesses use), not force-killed; it exited
immediately and wrote its config normally.

## A. Headless combined run (log-only)

Harness: `%TEMP%\opencode\fv-A.ps1` (temp-only). One listen host with its local client on the
private desktop plus three pure clients, each role in its own `build\run\fv-A-*` folder
(own `fs_h`, logs and players config) and its own UDP port. All four are renderers on
`WinSta0\bo1_headless`; no window is ever on the user's desktop.

Live logs (after the run):
`%TEMP%\opencode\fv-A-host.log`, `fv-A-c1.log`, `fv-A-c2.log`, `fv-A-c3.log`;
per-role harness output `fv-A-<role>.out.txt`; frames in the run folders'
`main\screenshots\`.

Exact launch lines (the harness builds these; `net_port` overrides the slot port):

```text
# host
tools\headless.ps1 -Zombies -Client -MaxSlots 12 -WaitSec 120 -ClientMode 800x600 -ClientMaxFps 30 `
  -RunDir build\run\fv-A-host -ShotsAtMs 55000 -AutoQuitMs 80000 -TimeoutSec 240 `
  -Commands "+set net_ip 127.0.0.1 +set fs_mods kbcoop,task8shots,task10lobby +set sv_maxclients 10 `
  +set bo1_expectedplayers 4 +set bo1_assert_nonfatal 1 +set bo1_measure 1 +set developer 1 `
  +set bo1_animtree_check 1 +set net_port 3094 +set name Player1 +devmap zombie_cod5_prototype"

# clients c1..c3 (c1 has the Task 31 console rename and its own Tab shot scheduled)
... -RunDir build\run\fv-A-c1 -Commands "+set net_ip 127.0.0.1 +set fs_mods kbcoop,task8shots,task10lobby `
  +set sv_maxclients 10 +set bo1_expectedplayers 4 +set bo1_assert_nonfatal 1 +set bo1_measure 1 `
  +set developer 1 +set bo1_animtree_check 1 +set net_port 3105 +set name Player2 +set bo1_pureclient 1 `
  +set com_maxfps 30 +wait 300 +connect 127.0.0.1:3094"
```

`bo1_clientCommands` schedules (milliseconds after each role's `CA_ACTIVE`):

```text
host: 45000 +scores; 46500 screenshotJpeg fv-A-host-tab; 48000 -scores
c1:   12000 set name VerifyName; 50000 +scores; 51500 screenshotJpeg fv-A-c1-tab; 53000 -scores
```

Result: **PASS, 0 failures** (`%TEMP%\opencode\fv-A-console.txt`, final run on the final build;
three earlier runs were used to correct the harness's own log regexes, not the game).

| check | expected | measured | result |
|---|---|---|---|
| waiting list | 4 names, then hidden on every role | `bo1_waitnames: 4 names (4 loading): 'Player1\|Player2\|Player4\|Player3'`; `hidden` on host, c1, c2, c3 | PASS |
| no panel after the first clear frame | hide at the fade leaving black, not later | host `hidden ... host ... fade=0.99` (spawn/HUD latch); clients `fade=0.92`, `0.99`, `0.99` at their hide lines | PASS |
| Task 29 layout | `layout ... rows=4` | `panel=320.0x99.0 top=-49.5 headerY=-25.5 headerH=19.0 rowsTop=-20.5 rowStep=16.0 rows=4` | PASS |
| spawn | `task8_spawn ... n=4` | `task8_spawn t=17150 n=4 structs=4 ...` | PASS |
| round 1 | `start_of_round rn=1 n=4` | `task8_round start_of_round t=27350 rn=1 n=4 unfrozen=4` | PASS |
| connection | all clients state 10 | every role: `bo1_shots: 550xx ms after init; connection state 10` | PASS |
| exit codes | 0 | host 0, c1 0, c2 0, c3 0 | PASS |
| Task 19/30 Tab shot | 4 rows, Ping column, footer address | `final-verify-headless-host-tab.jpg`: Player1, VerifyName, Player4, Player3; Points/Kills/Headshots/**Ping**; footer `BlackOpsZombie` + `127.0.0.1:3094` | PASS |
| Task 30 host line | `bo1_serverinfo: role=host` | `role=host address='127.0.0.1:3094' source=net_ip` (headless pins `net_ip`) | PASS |
| Task 30 footer line | `bo1_serverinfo: footer ... worstFits=1` | `ip='127.0.0.1:3094' ... worst='255.255.255.255:65535' worstFits=1` | PASS |
| Task 23 tree size | client `bo1_actoranims`/`bo1_animtree_check` = 860 | 860 on host and all three clients | PASS |
| Task 23 resolution | `resolved=37/37` | 37/37 on host and all three clients | PASS |
| Task 23 skips | no 36-name skip | zero `not in this tree` lines in all four logs | PASS |
| Task 31 console name | host list updates | host `bo1_waitnames: 4 names (0 loading): 'Player1\|VerifyName\|Player4\|Player3'`; `task8_headshots ... \| VerifyName ...`; client list also `...VerifyName...`; Tab JPG row `VerifyName` | PASS |
| errors | none | zero `Com_ERROR:`, `BO1_HEADLESS ASSERT`, `Timing out client`, `0xC0000005`, `Unknown cmd` in all four logs | PASS |

The Task 23 check is stronger than the old node count: the client's `bo1_animtree_check` both
counts 860 nodes and requires an `XAnimParts` for each of the 34 AI-only leaves and three
controls (`resolved=37/37`), so the client tree is not a name-only stub.

The Tab shots are back-buffer captures (`screenshotJpeg`) from the private desktop, one per
role where scheduled; the host one is the committed evidence. The client Tab frame
(`final-verify-headless-client-tab.jpg`) is identical apart from its own viewpoint and also
shows `VerifyName`.

## B. Headed combined run (800x600, two visible players)

Harness: `%TEMP%\opencode\fv-B.ps1` (temp-only), visible host at `vid_xpos 0` and a visible
pure client at `vid_xpos 960`, separate run folders (`build\run\fv-B-host/-client`) and UDP
ports 3094/3095. Every keystroke is `SendInput` after `AttachThreadInput` focus; every capture
is `PrintWindow(PW_RENDERFULLCONTENT)`; the windows are closed with `WM_CLOSE`.

```text
host:   BO1Zombies.exe +set fs_b build\Release +set fs_h build\run\fv-B-host ...
        +set r_fullscreen 0 +set r_customMode 800x600 +set com_maxfps 60 +set vid_xpos 0 `
        +set fs_mods kbcoop,task8shots,task10lobby +set bo1_expectedplayers 2 +bo1_buildinfo `
        +set net_port 3094 +set name HostPlayer +devmap zombie_cod5_prototype
client: ... +set net_port 3095 +set name ClientPlayer +set bo1_pureclient 1 +wait 300 `
        +connect <host's printed address>
```

Result: **PASS, 0 failures** (`%TEMP%\opencode\fv-B-console.txt`, final run on the final build).

Logs: `build\run\fv-B-host\main\console_mp.log`, `build\run\fv-B-client\main\console_mp.log`;
frames in `%TEMP%\opencode\fv-B-frames\`.

| check | expected | measured | result |
|---|---|---|---|
| Task 24 title | `BO1Zombies Build <local build time> (<short>-dirty)` | `BO1Zombies Build 2026-11-27 13:41:27 (89f5d3a-dirty)` on both windows | PASS |
| title vs `bo1_buildinfo` | local time equal | `built local: 2026-11-27T13:41:27+0100` -> title `2026-11-27 13:41:27` | PASS |
| title stability | one HWND, one title line | one `bo1_windowtitle:` line; title identical after maximize/resize/minimize | PASS |
| Task 28/29 waiting panel | panel over black at load | `final-verify-waiting-host/-client.jpg`: header with its own band, `HostPlayer` + `ClientPlayer` over pure black | PASS |
| panel hide | no panel on the first clear frame | host `hidden ... fade=0.00` (spawn/HUD latch); client `hidden ... fade=0.96`; `final-verify-first-clear-*.jpg` show the level + HUD with no panel | PASS |
| Tab layout | 4-row-style columns present with 2 players | `Points / Kills / Headshots / Ping`; `HostPlayer` and `final name`; footer `192.168.1.21:3094` | PASS |
| Task 30 address | host footer is connectable | `role=host address='192.168.1.21:3094' source=default-route`; footer `ip='192.168.1.21:3094' ... worstFits=1` | PASS |
| client dials printed address | client connects to that string | client `+connect 192.168.1.21:3094`, `bo1_serverinfo: role=client address='192.168.1.21:3094'` | PASS |
| Task 31 menu | `Player Name:` directly below `ENABLE CONSOLE` | `final-verify-game-menu.jpg`: `ENABLE CONSOLE YES`, next row `Player Name: ClientPlayer` in yellow | PASS |
| Task 31 edit | typed name reaches host and Tab | typed `final name` (End + 12 Backspace first); client `bo1_playername: 'final name' -> 'final name' (unchanged)`; host `bo1_waitnames: 2 names (0 loading): 'HostPlayer\|final name'`, `task8_headshots ... final name`; both Tab JPGs show `final name` | PASS |
| Task 27 maximize | client follows the maximized rect | `IsZoomed=true`, client `1920x996`; `bo1_windowresize: applying 1920x996 client rect`, `bo1_windowsize: vidConfig 1920x996` | PASS |
| Task 27 resize | 1024x768 applies | client `1024x768`; `applying 1024x768 client rect (user resize)`, `vidConfig 1024x768` | PASS |
| Task 27 restore | back to 800x600 | client `800x600`; `applying 800x600 client rect` | PASS |
| Task 27 minimize | minimize and restore | `IsIconic=true`; after restore client `800x600` | PASS |
| close | WM_CLOSE -> exit 0 both | host 0, client 0 | PASS |
| errors | none | zero `Com_ERROR`, `BO1_HEADLESS ASSERT`, `0xC0000005`, device lost, `Unknown cmd`, `Timing out client` | PASS |

Note on the maximize log tag: the maximized step logs `applying 1920x996 client rect (user resize)`,
not `(maximized)`, because the `ShowWindow(SW_MAXIMIZE)` WM_SIZE records the client rect before
`R_ResizeWindow` reaches its `IsZoomed` branch. The applied rect (1920x996 = work area minus the
23 px caption) and `vidConfig` are the Task 27 behaviour; the JPG `final-verify-maximized.jpg`
is the real maximized client (960x498 downscale). A physical mouse drag remains unattended-
unfriendly; the programmatic `SetWindowPos` path is the one Task 27 itself used.

The host and client `final-verify-waiting-*.jpg` are byte-identical: both are 800x600 renders of
the same panel over pure black, the same coincidence Task 29 recorded for its 2p host/client
frames. The harness captured and classified them independently (two `PrintWindow` bitmaps).

## C. Crash-report folder

Harness: `%TEMP%\opencode\fv-C.ps1` (temp-only). One dedicated headless server forced to crash:

```text
tools\headless.ps1 -Zombies -MaxSlots 12 -WaitSec 60 -TimeoutSec 240 `
  -Commands "+set bo1_crash_dump_dir %TEMP%\opencode\final-verify\crash +set bo1_crash_dialog 0 `
  +set bo1_crash_test_after_ms 15000 +devmap zombie_cod5_prototype"
```

The process exits **3** (`Sys_CrashDump_TestCrash_f`), which is the forced crash, not a failure.
Nothing under `Documents` was created, read or removed; the dump root is `%TEMP%`.

### C.1 The first attempt exposed a stale build identity (fixed)

The first report was created correctly zip-only, but its folder was
`20261127-133751-c8a7d66-dirty-server` while the exe banner was
`BO1 89f5d3a-dirty 2026-11-27T12:19:16Z`. `win_crashdump.obj` had not been rebuilt since
11:43. `CMakeLists.txt` gave only `universal/com_buildinfo.cpp` an `OBJECT_DEPENDS` on the
generated `build/generated/bo1_build_info.h`; `src/win32/win_crashdump.cpp` also expands the
`BO1_BUILD_*` macros (through `universal/com_buildinfo.h`), but MSBuild does not track a header
rewritten by the `bo1_build_info` custom target for that translation unit. Two relinks
therefore kept the old commit in the crash folder, `crash.txt`, the dialog and the README.

Fix, commit `bbcb86f`: add `src/win32/win_crashdump.cpp` to the same `OBJECT_DEPENDS` list
(`CMakeLists.txt`; no runtime code, no dvar, no other behaviour). After the rebuild
`win_crashdump.obj` is 13:42:28 and the same forced crash writes
`20261127-134426-89f5d3a-dirty-server`.

### C.2 Post-fix result (PASS)

| check | expected | measured | result |
|---|---|---|---|
| folder layout | only `crash-report.zip` | `20261127-134426-89f5d3a-dirty-server` contains 1 file: `crash-report.zip` 868,955 B | PASS |
| zip entries | dump + text report | 11 entries: `crash.txt`, `report.md`, `system.txt`, `dvars.txt`, `mods.txt`, `log-tail.txt`, `README.txt`, `crash.dmp` 56,566 B, `console_mp.log`, `games_mp.log`, `bo1_emergency.log` | PASS |
| dump | real minidump | extracted `crash.dmp` starts `MDMP` | PASS |
| report header | `report_format: 1` | first line `report_format: 1` | PASS |
| build identity | matches the exe | folder and `crash.txt` say `89f5d3a-dirty` | PASS |
| log layout | zip-only, no staged leftovers | `zip-only: 12 staged files removed ... (zip 11 entries, dump in zip: yes)`, `report layout: zip-only (1 file)` | PASS |
| Documents | untouched | the harness never uses `Documents`; the dvar points at `%TEMP%` | PASS |

The pre-fix folder (`...-c8a7d66-dirty-server`) is kept beside it as the evidence for C.1; both
are zip-only.

## Task 25 (zombie melee damage)

Task 25 was a verification-only task ("60 per swipe, no revert"). The joint run did not force a
zombie swipe, so it is covered structurally: `git diff --stat a8613da..HEAD --
src/game_mp/g_combat_mp.cpp src/game_sp/g_sp_levelstart.cpp` is empty (the two files that own the
melee multiplier and the retail override are unchanged since the Task 25 commit), and the A-run
log contains only `task8_hurt ... alive ...` events, no `bo1_playerdamage` line to contradict it.
The original measured table stays in `docs/task25-zombie-damage.md`.

## Evidence files

JPGs in `docs/shots/` (copies in `%TEMP%\opencode\`):

| file | what |
|---|---|
| `final-verify-headless-host-tab.jpg` | A: host Tab, 4 rows, Ping, footer `127.0.0.1:3094`, renamed `VerifyName` |
| `final-verify-headless-client-tab.jpg` | A: client Tab, the same 4 rows from the client |
| `final-verify-waiting-host.jpg` | B: waiting panel over black, host (`HostPlayer`, `ClientPlayer`) |
| `final-verify-waiting-client.jpg` | B: the same panel on the client (byte-identical 800x600 render) |
| `final-verify-first-clear-host.jpg` | B: host first clear frame, level + HUD, no panel |
| `final-verify-first-clear-client.jpg` | B: client first clear frame, level + HUD, no panel |
| `final-verify-title.jpg` | B: 816x639 full window, title `BO1Zombies Build 2026-11-27 13:41:27 (89f5d3a-dirty)` |
| `final-verify-game-menu.jpg` | B: Esc > Settings > Game; `ENABLE CONSOLE YES` then `Player Name: ClientPlayer` |
| `final-verify-host-tab.jpg` | B: host Tab with `HostPlayer` + `final name`, Ping, footer `192.168.1.21:3094` |
| `final-verify-client-tab.jpg` | B: client Tab with the same names and footer |
| `final-verify-maximized.jpg` | B: maximized client (960x498 downscale of 1920x996), HUD in the corner |
| `final-verify-1024x768.jpg` | B: 1024x768 client (800x600 downscale), HUD in the corner |

Logs and harnesses (temp-only, not committed):

- `%TEMP%\opencode\fv-A.ps1`, `fv-B.ps1`, `fv-C.ps1`; `fv-A-console.txt`, `fv-B-console.txt`,
  `fv-C-console.txt`, `fv-C-engine.log`, `fv-build.log`, `fv-build-fix.log`,
  `fv-build-fix2.log`, `fv-configure.log`.
- A engine logs `%TEMP%\opencode\fv-A-{host,c1,c2,c3}.log` (also
  `build\run\fv-A-*\main\console_mp.log`).
- B engine logs `build\run\fv-B-{host,client}\main\console_mp.log`.
- Crash: `%TEMP%\opencode\final-verify\crash\20261127-134426-89f5d3a-dirty-server\crash-report.zip`
  (post-fix) and `...\20261127-133751-c8a7d66-dirty-server\crash-report.zip` (pre-fix, C.1).

## Remaining issues

- The client's window-lean reach-through (`window_melee` / `ai_zombie_window_attack_arm_*_out`)
  is still open, as recorded in `docs/bug-client-zombie-anims.md`; it is not one of Tasks 23-31
  and was not changed here.
- Task 25 is verified by unchanged source plus its earlier measured runs, not by a new swipe in
  this session (see above).
- The B resize/maximize checks use programmatic window messages (`ShowWindow`/`SetWindowPos`),
  the same unattended path Task 27 used; a physical mouse drag is not reproducible unattended.
- The machine has a CMake 3.31 build cache but CMake 4.5.1 first on PATH; a re-configure must
  use the VS-bundled 3.31 executable (documented above). This predates this run.
- The Task 26 fix covers the two TUs that expand `BO1_BUILD_*` today. A future translation unit
  that includes `universal/com_buildinfo.h` must be added to the same `OBJECT_DEPENDS` list.
