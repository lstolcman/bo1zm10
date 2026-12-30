# handoff.md — state for the next session

## Current state (child bootstrap — read this block only)

- Updated: 2026-12-30, **Self-update closes the HTA while updater runs and reopens the updated launcher** - the five root HTAs used to run `updater.exe` synchronously and stay open, so after updating `*.hta` the old window/UI remained (for example no new slider) and locked files were still held. Now each HTA copies the helper to `Documents\BO1Zombies`, saves settings, starts it hidden/asynchronously with `--gui --relaunch-hta "<its own path>"`, and calls `window.close()`. New updater flag `--relaunch-hta <path>` validates an `.hta` path and after exit 0 or 1 starts it again via `mshta.exe`; exit 2 does not relaunch and leaves the updater error window open. Validation: updater x64 and x86 focused harness 10/10 each (help flag, invalid extension exit 2, equal-hash exit 0 relaunch, flat update exit 1 swap+relaunch with spaces in HTA path, failure exit 2 no relaunch), all five HTA scripts `node --check` and DOM/WScript stub harness 40/40 (async hidden Run, relaunch flag, save before close, `window.close()`). `dist\updater.exe` rebuilt x86; docs updated in `dist\README.md`, `updater\README.md`. Not runtime-tested in a live master update; no game rebuild.
- Updated: 2026-12-21, **README per-map gun name lists on `main` (not pushed)** - added `### Gun names by map` to `README.md` listing every loaded gun weapon per map (Nacht, Verrückt, Shi No Numa, Der Riese, Kino, Five, Ascension, Call of the Dead, Shangri-La, Moon, Zombietron) with `Model name` (`/give` asset name) and `Gun name` (in-game/Pack-a-Punch display name), sampled from each map's `/configstrings` weapon list and `bg_weaponVariantDefs` display tokens (a temporary `/bo1_wdump` diagnostic was built/run only in temp and reverted; no source change). Verification: 11 maps, 635 gun rows, README docs only; build/dist unchanged (`dist\game\BO1Zombies.exe` SHA-256 `11A4BBA10003209DAD9D7B3708AF20B58164A6E3CD660E3DC2432A3B52429D22`); not pushed.
- Updated: 2026-12-21, **Reject unloaded `/give` weapons on `main` (not pushed)** - `/give ray_gun_upgraded_zm` on `zombie_cod5_prototype` crashed in `CG_SelectWeaponIndex+0x6B` (`CG_DeployServerCommand` case `a 53`) because the client had `bg_lastParsedWeaponIndex==52` and `bg_weaponVariantDefs[53]==NULL` (the map's loaded weapon table is indices 0..52; the upgraded Ray Gun asset was dynamically registered by `G_FindItem` only because `Cmd_Give_f` set `level.initializing=1`). `Cmd_Give_f` now sets `level.initializing=0` around `G_FindItem` so only already-loaded weapons resolve, validates `itemIndex` against `bg_lastParsedWeaponIndex`/`bg_weaponVariantDefs[itemIndex]->weapDef`/`IT_WEAPON`, restores `level.initializing`, and logs `bo1_cheat: give <name> ignored (weapon not loaded)` instead of spawning/touching/selecting the weapon. README cheat docs updated. Build VS 2022 x86 Release clean commit `7ce06f9`, `dist\game\BO1Zombies.exe` refreshed (11,866,112 B SHA-256 `11A4BBA10003209DAD9D7B3708AF20B58164A6E3CD660E3DC2432A3B52429D22`); validation `%TEMP%\opencode\give-reject\run1\PASS-FAIL.txt` and `run2\PASS-FAIL.txt` 7/0 each on `zombie_cod5_prototype`: `/give ray_gun_upgraded_zm` rejected, `/give ray_gun_updated_zm` rejected, `/give points 1234` works, `/give ray_gun_zm` accepted, 0 Com_ERROR/asserts/crashes, clean WM_CLOSE exit 0; not pushed.
- Updated: 2026-12-21, **Server HTA rcon and zinfo on `main` (not pushed)** - both dedicated host launchers (`dist\Server Host DEDICATED INTERNET.hta` and `dist\Server Host DEDICATED LAN.hta`) now load `zinfo` in `fs_mods` (`kbcoop,task8shots,zinfo`, Tab zombie counter) and pass `+set rcon_password "test"` (configurable through the fixed `RCON_PASSWORD` value near the top of each HTA, shown in the command preview). No engine rebuild needed; not pushed.
- Updated: 2026-12-21, **Debug cheats follow-up on `main` (not pushed)** - added zombie `/give points <amount>` (aliases `money`/`cash`/`score`, default 1000; calls the stock `maps/_zombiemode_score::add_to_player_score` function handle resolved during `GScr_LoadScripts` before `Scr_EndLoadScripts` frees `scriptsPos`, with direct score fallback) and `/killallzombies` (aliases `/killzombies`, `/give killallzombies`; lethal `G_Damage` on all live `TEAM_AXIS` AI actors credited to the caller) in `src/game_mp/g_cmds_mp.cpp` / `.h` and `src/game_mp/g_scr_main_mp.cpp`; `README.md` gained a "Cheats and debug commands" section listing stock cheats, notes `/give ray_gun_zm` works, new money/points and kill-all commands, and other debug commands. Build `build-dist\Release\BO1Zombies.exe` 11,866,112 B SHA-256 `3B78A688AF223332A0F26A6A663DF291C1BA4C875AE413AE01C54387AE93921A` (VS 2022 x86, exit 0); validation `%TEMP%\opencode\cheats-followup\run3\PASS-FAIL.txt` 8/0 (`/give points 1234` 500->1734 script, `/give money 250` 1734->1984 script, `/give points` default 1000 1984->2984, `/killallzombies` killed 1 live zombie, 0 Com_ERROR/asserts, exit 0) and `run4\PASS-FAIL.txt` 6/0 (`/give points 5000` 500->5500 script, `/give ray_gun_zm` accepted, `/give killallzombies` handled, 0 errors, exit 0); not pushed; working tree updated.
- Updated: 2026-12-21, **Borderless full-screen focus-loss minimize follow-up on `main` (not pushed)** - owner reported that in borderless full-screen pressing Win or Alt+Tab showed Start/taskbar/other windows with the game still behind them. Checked ET:Legacy `src/sdl/sdl_input.c` `IN_WindowFocusLost` (SDL fullscreen minimizes on focus loss) and updated `src/win32/win_wndproc.cpp` so the desktop borderless window (`R_IsBorderlessWindow()` + `WS_POPUP`, covering both HTA `r_fullscreen 0 r_borderless 1` and mapped `r_fullscreen 1`) minimizes via `ShowWindow(SW_MINIMIZE)` on `WM_ACTIVATE WA_INACTIVE` / `WM_KILLFOCUS`, in both normal and loading-pump paths (reentrancy guarded); normal windowed focus loss is unchanged (does not minimize). Build `build-dist\Release\BO1Zombies.exe` 11,863,552 B SHA-256 `9611EE5FCD426E3973405200778AACF32C9C76638D292F03305E60747272172B` (VS 2022 x86, exit 0), validation `%TEMP%\opencode\borderless-focus\run3\PASS-FAIL.txt` 35 PASS / 0 FAIL: borderless load focus loss minimizes in 1 ms + restore/CA_ACTIVE, real Win key minimizes 141-299 ms, real Alt+Tab 0 ms, mapped r_fullscreen 1 45-63 ms, windowed does not minimize, all exit 0 with 0 Com_ERROR/asserts; `docs/task92-loading-window-responsive.md` updated; not pushed; working tree clean; `bugs/` untouched; `task92-loading-window-responsive` untouched at `ea75718`.
- Updated: 2026-12-21, **Task 92 loading console overlay reverted on `main` (not pushed)** - per owner request (no console is needed during the loading screen), commit `ea75718` `task92: usable loading console overlay without D3D Present` was reverted on `main` with `git revert ea75718` (merged into `main` earlier via `23121c0`). Removed `src/win32/win_loading_console.cpp/.h` and their `cmake_files.cmake` entries, the loading-console routing/hooks in `src/win32/win_wndproc.cpp`, `src/gfx_d3d/rb_backend.cpp`, `src/client/cl_console.cpp/.h`, and the loading-console-only docs; Task 92 commits 1-2 (responsive loading window/borderless/safe close, free visible cursor) and Tasks 87-91 remain intact. `docs/task92-loading-window-responsive.md`, the Task 92 spec Result, README Task 92 DONE row and this handoff were updated to note the revert. Not built/tested per owner instruction; working tree clean; `bugs/` untouched/absent; `task92-loading-window-responsive` untouched at `ea75718`; not pushed.
- Updated: 2026-12-21, **Tasks 87-92 MERGED into `main` (not pushed) and verified on merged `main`** - Task 92 merged with `--no-ff` as `23121c0` `task92: merge loading window responsive branch into main` on top of `44d5885` (earlier `b0ee1a0` task87, `2b0771d` task88, `c00dcaf` task89, `bdc6c7a` task90, `70cf425` task91). Conflicts resolved in the merge commit: `dev/tasks/README.md` rows 86-92 contiguous with Task 92 DONE after 91; `handoff.md`; modify/delete `src/dedicated/dedicated_null.cpp` deleted (Task 87 removed that target, Task 92's stubs unnecessary); removed 10 stale active `#ifndef BO1_DEDICATED` guards in `src/win32/win_wndproc.cpp` so the loading console compiles in the single full `BO1Zombies` target; active grep audit leaves only runtime `src/win32/win_main.cpp:342` `BO1_DEDICATED` log string. Task 87 single-target/guard cleanup and Task 92 loading pump/close/borderless/cursor/GDI console coexist; Task 88 `rb_backend.cpp` `R_ResolveIntZ_PC` early return and `rb_tess.cpp` Gaussian fix coexist with Task 92 `Sys_LoadingConsoleRenderThreadFrame`/loading pump; `bo1_remote_render` default 0 and no D3D Present/`SCR_UpdateScreen` added to the loading path. Merged `build-dist` reconfigured in place (x86 VS 2022 `UseEnv=true` `-DDXSDK_DIR`, `%TEMP%\opencode\merge-all-92\configure-build.log`, exit 0, 0 warnings/errors, only `BO1Zombies` app target; no `bo1zombies_dedicated`), `copy_mods` refreshed (kbcoop `AC445013...84C47E` matches repo) and `setup.ps1` run; final `build-dist\Release\BO1Zombies.exe` 11,871,232 B, SHA-256 `52CFB6A2D668B4E02E75545B11BC6F5F792B57DB90D95E5E17363B83524B2BD4`, banner `BO1 23121c0 2026-12-21T09:41:27Z Release Win32`. Validation on merged `main` (native Windows full exe, zombie maps only, slash-prefixed commands, own ports/dirs, no Wine/LXC/production PID 88 touched; evidence `%TEMP%\opencode\merge-all-92\`, write-up `docs/merge-92-verification.md`): Task 92 PASS (c1 adapted `c1-validate-env-merged` 202/0 after host 3840x2160@150% DPI screenshot scaling; raw `c1-validate-merged` 196/6 all 6 only the restored-vs-pre mean comparison, restored non-black 1200/1200; c2 adapted `c2-validate-env3-merged` 81/0 after host hidden-cursor default; raw `c2-validate-merged` 70/11 all flags=0 host foreground cursor checks; c3 `c3-validate-merged` 98/0; `c1-regress-105347` 16/0; t87 client/dedicated smokes exit 0); Task 87 PASS (single target configure, grep audit only runtime string, client 9,811 lines exit 0, dedicated port 29487 status/quit exit 0, Wine unavailable); Task 88 PASS (Ray Gun aa4 visible green cloud `02-raygun-fire-1-late.png` + valid explode_fx handles, aa1 INTZ live-depth log/handles, barrel `fxid=106` visible smoke/fireball `02-raygun-fire-1/2-late.png` and Gaussian `offset=1115 count=257 vertexCount=5488`, 0 Com_ERROR; host front-buffer JPG capture failed D3DERR_INVALIDCALL so PrintWindow late shots used); Task 89 PASS (`merge89-reconnect1` 21/0, `kick-m1` 20/0, `dvar0b` 16/0, `death` 18/0, `mode0` 27/0, `differentname` 22/0 = 124 PASS/0 FAIL); Task 90 PASS (`merge90-paths` 52/0); Task 91 PASS (`fixed-join` 5/0, `fixed-spectator` 8/0, `gpad-join` 5/0, `fixed-paths3` 6/0; gpad mode-change source/build only). Only intentional disconnect/kick `Com_ERROR`; 0 crash/assert files; no leftover processes/ports. Limitations: no Wine, no physical gamepad mode switch, host 150% DPI scaling and default hidden cursor required harness adaptations, no `bo1_fx` JPGs, Task 89 extra cases and Task 88 cull A/B not re-run. Working tree clean after docs commit; `bugs/` untouched/absent; `task92-loading-window-responsive` untouched at `ea75718`; not pushed.
- Updated: 2026-12-21, **Tasks 87-91 MERGED into `main` (not pushed) and verified on merged `main`** - five `--no-ff` merge commits on top of `c3071f7`: `b0ee1a0` task87 (fdbceaa, 05a6866), `2b0771d` task88 (428fcda, a789d89), `c00dcaf` task89 (e7d2e1d, 061a1fc), `bdc6c7a` task90 (5b9cd10, 01f8a9f), `70cf425` task91 (ec4dc25, 58c749c). Conflicts were only in `dev/tasks/README.md` and `handoff.md`; resolved with rows 86-91 contiguous, Tasks 87-91 DONE in order, Task 92 row absent from `main` (the Task 87 queue snapshot's `Task 92 TO BE STARTED` row was dropped), and all feature code preserved; no source/mod conflict and no integration fix commit was needed. `dev/tasks/README.md` section A has no Task 92 row and no `dev/tasks/task92-*`/`docs/task92-*` tracked files on `main`. `task92-loading-window-responsive` (`ea75718`) remains an unmerged separate branch, untouched; nothing was pushed. Merged `build-dist` reconfigured in place from `main` with x86 VS 2022 `UseEnv=true`/`-DDXSDK_DIR`, Release `BO1Zombies` built (0 warnings/errors; `%TEMP%\opencode\merge87-91\configure-build.log`), `copy_mods` refreshed (kbcoop hash matches repo `AC445013...84C47E`) and `setup.ps1` run; final `build-dist\Release\BO1Zombies.exe` 11,859,456 B, SHA-256 `AEDC7C25CD1163BE20FFD78262F972AD27EAB80C9A4D9F1DA1183F5FF1707CE7`, banner `BO1 70cf425 2026-12-20T23:07:38Z Release Win32`; solution has only `BO1Zombies` app target (no `bo1zombies_dedicated`). Validation on merged `main` (native Windows full exe, zombie maps only, slash-prefixed commands, own ports/dirs, no Wine/LXC/production PID 88 touched; evidence `%TEMP%\opencode\merge87-91\`, write-up `docs/merge-87-91-verification.md`): Task 87 PASS (single-target configure, active grep audit clean except generic `.gitignore /dist/linux` entry and runtime `win_main.cpp:331 BO1_DEDICATED` log string, client smoke `zombie_cod5_prototype` exit 0/9,793 lines/0 Com_ERROR/0 asserts, dedicated `+set dedicated 1 +set bo1_headless 1` port 29487 UDP bound/status/quit exit 0/0 errors; Wine not available locally); Task 88 PASS (`t88-raygun-aa4` and `t88-barrel-aa4b` show visible Ray Gun impact and actual barrel `fxid=106 destructibles/fx_barrelexp` explosion with Gaussian `offset=1361 count=280 vertexCount=6564`, `t88-raygun-aa1` INTZ live-depth path visible, 0 Com_ERROR); Task 89 PASS (`merge89-reconnect1` 21/0, `merge89-kick-m1` 20/0, `merge89-dvar0b` 16/0, `merge89-death` 18/0, `merge89-mode0` 27/0, `merge89-differentname` 22/0 = 124 PASS/0 FAIL, 0 errors/crash files); Task 90 PASS (`merge90-paths` 52/0, all four same-process restart paths R/MR/MAP/CONN animate only 0->500 and settle 500/500, gain 623/spend 423 HUD updates, 0 unexpected Com_ERROR); Task 91 PASS (`fixed-join` 5/0 held W across two mid-round joins `minFm=1 maxFm=1 dist=599.93`, `fixed-spectator` 8/0 held W through spectator respawn `dist=146.50` and non-holder still, `gpad-join` 5/0 `gpad_enabled 1` repeated spawn `dist=623.16`, `fixed-paths3` 6/0 down/respawn/round2/same-process reconnect; gpad mode-change branch verified in source/build only; stock `zombie_coast` script-error counts match baseline 2/2 and 23/23). Cross-feature checks passed: Task 88 ran on merged single-exe, Task 89 restore HUD 4321 shown with Task 90 active, Task 90 restarts with kbcoop restore active reset to 500, Task 91 movement after 89/90 merges unaffected. Limitations: no Wine runtime, no physical gamepad mode switch, not every Task 89 extra case (alt/drop/gameover/twoplayer) or Task 88 cull A/B re-run; stale pre-merge untracked `build-dist\Release\bo1zombies_dedicated.exe`/`bo1zombies_dedicated.vcxproj` left on disk per deletion rule and not part of merged target. Working tree clean after docs commit; `bugs/` untouched/absent; task92 branch untouched; not pushed.
- Updated: 2026-12-20, **Task 87 DONE on branch `task87-single-exe-target` (from `main` `c3071f7`, not pushed)** - start commit `fdbceaa` (`task87: add task spec and queue entry`), implementation commit `task87: keep one BO1Zombies.exe target and drop ELF/dedicated builds`. Removed the separate `bo1zombies_dedicated.exe` target and native Linux ELF target/build/scripts (`cmake/{dedicated_files,linux-i386,linux_dedicated,linux_files}.cmake`, `src/dedicated/*`, `src/linux/**`, `tools/{wsl-build-dedicated,wsl-run-dedicated,wsl-soak-server}.sh`, `tools/debian13-docker-test.sh`, `examples/linux/server/*` with logrotate moved to `examples/wine/server/`). `CMakeLists.txt` is the single-target Windows setup again with an early non-Windows `FATAL_ERROR` pointing at `docs/server/wine/README.md`; `cmake_files.cmake` target creation is unconditional; removed only inactive `BO1_DEDICATED`/`BO1_LINUX` branches from the 38 shared source files, preserving the full-exe compiled path, runtime dedicated/Wine behavior and later shared fixes; runtime log string `BO1_DEDICATED` in `win_main.cpp` kept. Active docs/tools updated: `COMPILING.md`, `docs/server/wine/README.md`, `docs/server/linux/README.md` (pointer), `docs/anim-stall-debugging.md`, `examples/README.md`, `tools/soak10-headed.ps1` (default `BO1Zombies.exe +set dedicated 1` stock mode, no WSL/ELF), `tools/soak10.ps1` (`BO1Zombies.exe +set dedicated 1 +set bo1_headless 1`, no Linux paths), `tools/soak10-matrix.ps1` (Windows-only, `BO1Zombies.exe` server cleanup). Validation: fresh configure at `%TEMP%\opencode\task87\configure-check` exit 0, only `BO1Zombies` app target, Profile maps to `BO1Zombies_profile`; Release build in existing `build-dist` exit 0, 0 warnings/errors, `BO1Zombies.exe` 11,853,312 B SHA-256 `419C815DB5C5D303AB8080F7CD38A405CE622D5DF21C595859D96526DBAD3B25` (`BO1Zombies.pdb` produced, `%TEMP%\opencode\task87\build-release.log`); WSL Ubuntu 24.04 configure exits 1 with the Windows-only/Wine message (`wsl-configure-check.log`); grep audit only `win_main.cpp:331` runtime string (`grep-audit.txt`); normal client smoke on `zombie_cod5_prototype` exit 0 with 0 `Com_ERROR`/asserts; Windows dedicated pipe-console smoke on port 29487 (`+set dedicated 1 +set bo1_headless 1`) bound UDP 127.0.0.1:29487, `status` answered, `quit` exit 0 `ShutdownGame (1)`, 0 `Com_ERROR`/asserts; Wine runtime not available locally (no `wine`/`wine64` on Windows or WSL), not run; no production LXC/UDP 29000/PID 88 touched. Write-up `docs/task87-single-exe-target.md`; evidence `%TEMP%\opencode\task87\`. Old untracked/ignored build artifacts (`build-dist\Release\bo1zombies_dedicated.exe`, `build-dist\bo1zombies_dedicated.vcxproj`, ignored `dist\linux\`) left in place per deletion rule; other task spec dirs 88-92 and `bugs/` untouched.
- Updated: 2026-12-20, **Task 88 DONE on branch `task88-missing-explosion-fx` (from `main` `c3071f7`, not pushed)** - start commit `428fcda` (`task88: add task spec and queue entry`), implementation commit `task88: fix missing Ray Gun impact and barrel explosion FX`. Root causes: (1) explosion smoke/fire/debris sprites use `effect_zfeather*` techniques and sampled `FLOATZ` from an unfilled single-sample INTZ texture (generic `R_ResolveIntZ_PC` point draws did not populate depth on the RTX 3090 and 4x MSAA scene depth is a separate D24S8 surface), giving zero feather alpha; fixed in `src/gfx_d3d/r_rendertarget.cpp` (`R_InitIntZRenderTarget_PC`: disable INTZ when `dx.multiSampleType != NONE` so the R32F float-Z fallback path runs; for single-sample runs install the INTZ surface via `Image_GetSurface` as the live scene depth-stencil on `R_RENDERTARGET_FLOAT_Z`/frame buffer/scene/shared targets and cached single-sample pointer) and `src/gfx_d3d/rb_backend.cpp` (`R_ResolveIntZ_PC` early return when INTZ is live depth). (2) Latent Gaussian particle-cloud range bug in `src/gfx_d3d/rb_tess.cpp` `R_TessParticleCloudList`: Gaussian `vertexCount = 4*(offset+count)` (offset already +1024), non-Gaussian stays `4096`. Opt-in `bo1_visuals` diagnostics added in `cg_event.cpp`, `fx_update.cpp`, `fx_draw.cpp`, `r_drawsurf.cpp`, `rb_tess.cpp`. Headed Windows solo `zombie_cod5_prototype` before/after (800x600, RTX 3090 driver 32.0.16.1088): Ray Gun `EV_CUSTOM_EXPLODE` logs `misc/fx_exp_raygun_impact` valid handle, impact FX and actual barrel shot (`explodable_barrel`, `playfx fxid=106 destructibles/fx_barrelexp`, `CG_PlayFx`/`FX_PlayOrientedEffect` handle) visibly show flash/fireball/smoke with default 4x AA (float-Z fallback) and `r_aaSamples 1` (INTZ live-depth); Gaussian cloud `offset=1025 count=250 baseIndex=6150 vertexCount=5100` covers max index 5099; non-Gaussian clouds `vertexCount=4096`; 0 `Com_ERROR`/new asserts; full-exe `+set dedicated 1 +set bo1_headless 1` quick smoke on own port 29288 exited 0 with `sv_running 1` and 0 `Com_ERROR`. Release build `build-dist\Release\BO1Zombies.exe` 11,856,384 B SHA-256 `F4049DC3AE800663C23B7C5D7938F36D653905CC37A461DBF14DFD9ECA76EA64`, banner `BO1 428fcda-dirty 2026-12-20T03:40:07Z Release Win32`, 0 warnings (`%TEMP%\opencode\task88\build-final.log`). Evidence `%TEMP%\opencode\task88\` (`run88.ps1`, before/after logs and JPGs, temp probe mod only under run `client1\mods\t88probe`, not in repo); screenshots `docs/shots/task88-*.jpg`; write-up `docs/task88-missing-explosion-fx.md`. Limitation: INTZ only used for single-sample output (`r_aaSamples 1`, as HTA presets); MSAA runs use R32F float-Z fallback and lose Task 51 INTZ FPS gain; no Wine/LXC or MP run (no server/shared change). Working tree only had untracked task89-92 spec dirs and `bugs/` (never touched); `build-dist\Release\main\console_mp.log` was written by the dedicated smoke.
- Updated: 2026-12-20, **Task 89 DONE on branch `task89-reconnect-loadout`** - start commit `e7d2e1d` (`task89: add task spec and queue entry`), commit subject `task89: restore reconnect loadout profile` (not pushed). Working tree at handoff time had only this task's files (`src/game_mp/g_client_script_cmd_mp.cpp/.h`, `mods/kbcoop/maps/kbcoop/_kbcoop.gsc`, `mods/README.md`, `dev/tasks/task89-reconnect-loadout/task89-reconnect-loadout.md`, `dev/tasks/README.md`, `docs/task89-reconnect-loadout.md`, `handoff.md`) plus untracked `bugs/` (never edit/stage/delete), untracked Task 90-92 spec dirs left untouched, and the untracked temporary probe mod `build-dist\Release\mods\task89probe\` (never staged).
  Task 89 adds read-only engine builtin `kbcoop_loadout_snapshot` (registered in `g_client_script_cmd_mp.cpp`, 12-field held-weapon rows including `altOwner` for alt modes + offhand/class/current trailer) and session-only, `kbcoop_player_key()`-keyed loadout capture/clear/restore in `mods/kbcoop/maps/kbcoop/_kbcoop.gsc`. Capture runs every 0.25 s while `sessionstate=="playing"`/alive/not downed and refreshes the existing points record; `player_downed`/`death` notify and state fallback clear guns/perks/equipment (not points) on down/death/spectator/intermission. Restore runs on the connecting client's first real playing spawn (`spawned_player`) after stock spawn assignment, ignores spectator/intermission spawns, restores perks via stock `give_perk` first (Mule Kick before third primary, Jugg health/HUD, Quick Revive), removes extra fresh primaries, gives saved primaries/PaP/alt rows, reconciles equipment/offhand with stock helpers, sets exact clip/stock, switches to saved current (base primary first via `altOwner` when current is an alt mode, since the client rejects direct alt selection) and restores offhand/classes. Server dvar `bo1_reconnect_restore_profile` default 1; 0 logs `disabled`, skips capture/restore and uses fresh initial points; `kbcoop_join_points_persist 0` / `kbcoop_join_points_disable 1` still apply. `mods/README.md` documents the dvar/log.
  Build: `build-dist\Release\BO1Zombies.exe` rebuilt (`%TEMP%\opencode\task89\build2.log`, exit 0, no warnings), 11,856,384 B, SHA-256 `24F118E57FF0B1D220E01FAF64364BB0603C2625368450A357B0C4AB629EDA5E`, banner `BO1 e7d2e1d-dirty 2026-12-20T05:07:21Z Release Win32`.
  Validation (Windows native headed clients + dedicated `BO1Zombies.exe +set dedicated 1`, slash-prefixed client console commands, screenshots/logs under `%TEMP%\opencode\task89\`): 14 clean runs, 272 PASS / 0 FAIL, 0 server/client Com_ERROR, 0 script runtime/compile errors, 0 asserts - `baseline3` 16 PASS (HEAD starts fresh, existing points 4321 only), `reconnect1-m1c` 21 PASS (mode 1 `/disconnect` full PaP M1911/Ray Gun options 5/Thompson/Monkey/perks/score 4321/3 primaries intact after 4 s), `reconnect1-kick-m1c` 20 PASS (`/rcon kick`), `reconnect1-drop-m1b` 20 PASS (abrupt client process kill + `EXE_TIMEDOUT`), `reconnect0-m0d` 27 PASS (`bo1_late_join_mode 0`: spectator starter only, restore after `endround` respawn, stock round-start frag award 1/1->2/2), `alttest4` 19 PASS (`zombie_theater` PaP M16 17/88 + alt `gl_m16_upgraded_zm` 1/5 with current alt restored; engine clamped alt clip 2->1), `neg-dvar0` 16 PASS (fresh starter/no perks/500 initial), `neg-persist0` 15 PASS (loadout restored, initial 500), `neg-pointsdisable` 14 PASS (loadout restored, score 0, no apply), `neg-differentname` 22 PASS (Player3 fresh/starter/no restore; Player1 own full restore unaffected), `neg-death2` 18 PASS (down clears loadout; fresh respawn, stock 5% downed penalty 3456->3276 kept), `neg-diedisconnect` 19 PASS (fresh body, points 3276 from record, no loadout restore), `neg-gameover2` 15 PASS (`ss=intermission` held, no restore/capture, no playing spawn), `neg-twoplayer2` 30 PASS (distinct two-player profiles, each restored once, no cross-restore/dupes). `docs/task89-reconnect-loadout.md`; README row DONE; spec Result filled.
  Limitations: solo `/disconnect` latches Task 82/85 game over before reconnect (`ss=intermission`, no loadout restore); the solo Quick Revive counter-preservation branch is guarded but not directly reachable in normal solo flow, while co-op Quick Revive restore is validated. Normal stock rules unchanged (downed 5% points penalty, mode 0 round-start grenade award). Temporary probe mod `task89probe` is build-output-only and untracked; no Wine/LXC or production server touched; no push.
- Updated: 2026-12-20, **Task 90 DONE on branch `task90-restart-points-leak`** - start commit `5b9cd10` (`task90: add task spec and queue entry`), implementation commit subject `task90: reset score-bar HUD caches on map restart and CG init` (not pushed). Working tree at handoff time had only this task's files (`src/cgame/cg_sp_hud.cpp`, `src/cgame/cg_sp_hud.h`, `src/cgame_mp/cg_main_mp.cpp`, `src/cgame_mp/cg_servercmds_mp.cpp`, `dev/tasks/task90-restart-points-leak/task90-restart-points-leak.md`, `dev/tasks/README.md`, `docs/task90-restart-points-leak.md`, `handoff.md`) plus untracked ignored `build-dist\` (build output including new untracked temporary probe mod `build-dist\Release\mods\task90probe\`; existing `task89probe` left untouched), untracked Task 91-92 spec dirs untouched, and no `bugs/` folder present in this checkout.
  Root cause confirmed client HUD-only: process statics `s_scoreBarShown[32]` / `s_scoreBarRows[32]` in `src/cgame/cg_sp_hud.cpp` were never reset in `CG_Init()` (`src/cgame_mp/cg_main_mp.cpp`) or `CG_MapRestart()` (`src/cgame_mp/cg_servercmds_mp.cpp`), so every same-process restart path animated HUD points from the previous session's values; `CG_MapRestart()` also missed `CG_SP_ResetZombietronHud(localClientNum)`. Server stayed correct in every run (`kbcoop_points initial captured ... points=500 players=2`, `task8_headshots ... s=500 | ... s=500`, Tab 500/500). Fix: new `CG_SP_ResetScoreBarHud()` clears both arrays for all 32 slots; called from both `CG_Init()` and `CG_MapRestart()`, plus `CG_SP_ResetZombietronHud(localClientNum)` in `CG_MapRestart()`. Normal 0->500 animation preserved; no server/kbcoop/MP code path behavior changed.
  Build: `build-dist\Release\BO1Zombies.exe` rebuilt with VS 2022 x86 prompt (`build-fix.log`, exit 0), 11,853,824 B, SHA-256 `43FBDC65DCE476F9012B224BB69EE9541A0AA4D6DA910D4A6AFEF7AF8081875D`, banner `BO1 5b9cd10-dirty 2026-12-20T07:20:01Z Release Win32`; baseline main exe 11,853,312 B, SHA-256 `ABE3A608210DA5C98399C630543B8E404E942FAC1B0CA9E4DA51E84C6BF894F3`, banner `BO1 5b9cd10 2026-12-20T06:21:36Z Release Win32`. `copy_mods` refreshed build-dist mods from this branch before testing; clients used copies of the rebuilt exe (same hash).
  Validation (zombie maps only, two headed Windows clients + stock `BO1Zombies.exe +set dedicated 1` server, slash-prefixed console/RCON, screenshots and read-only score-cache memory samples under `%TEMP%\opencode\task90\`): baseline `baseline-paths2` (51 PASS/1 FAIL, the FAIL being the old check counting the expected intentional `/disconnect` `Com_ERROR: PLATFORM_DISCONNECTED_FROM_SERVER`) proved stale HUD caches on all 4 paths while server/Tab were 500/500: R fast restart max 665/705, RCON `map_restart` max 793/793, RCON `map zombie_cod5_sumpf` max 736/893, `/disconnect` -> new server `/connect` max 510/690 (visible screenshots `633/476`, `653/410`, `633/476`, `531/488`; earlier `baseline-r-slow1\after-R-c2-045/049/053.png` = `633/476`, `588/485`, `572/486`). Clients were CPU-throttled to ~1-2 fps right after first new-level `Fade in` because at normal fps the loading/fade hides the 0->500 animation. Fixed `fixed-paths` = 52 PASS / 0 FAIL: all 4 paths reset and only animated 0->500 (R c1 297..338/c2 338..435, MR 181..245/181..460, MAP 181..338/101..460, CONN 0..469/101..485, never >500; in-game frames e.g. `R-after-c2-035.png` 397/397), settled cache/screenshots/Tab/server all 500/500, fresh start 500/500, MR/MAP/CONN used `CL_InitCGame` (`CG_Init`) with CONN same client PIDs, gain +123 -> 623 and spend -200 -> 423 updated HUD/server (`gain-623-c1.png`, `spend-423-c1.png`), 0 unexpected `Com_ERROR` (raw 2 intentional disconnect only), 0 script errors, 0 crash/assert files. `docs/task90-restart-points-leak.md`; README row DONE; spec Result filled.
  Limitations: no server leak found so no kbcoop/engine server change; game over entered via built-in `/rcon bo1_gameover_force` (natural death not re-run); no multiplayer map, Wine/LXC or production server touched; visual stale evidence required CPU throttling (cache reads and settled normal-fps checks supplement it). Temporary probe mod `task90probe` is untracked build-output only.
- Updated: 2026-12-20, **Task 91 DONE on branch `task91-spawn-key-clear`** - started from `main` `c3071f7`; start commit `ec4dc25` (`task91: add task spec and queue entry`), implementation commit subject `task91: stop spawn callback clearing held keyboard keys` (not pushed). Working tree at handoff time contains only this task's files (`src/cgame/cg_scr_sp_client.cpp`, `dev/tasks/task91-spawn-key-clear/task91-spawn-key-clear.md`, `dev/tasks/README.md`, `docs/task91-spawn-key-clear.md`, `handoff.md`) plus untracked Task 92 spec dir untouched; ignored untracked `build-dist\` build output updated (fixed exe plus new temporary `build-dist\Release\mods\task91probe`; existing `task89probe`/`task90probe` left untouched); `bugs/` owner logs untouched/absent.
  Root cause confirmed with baseline repro: stock zombie `on_player_spawn` -> `ForceGameModeMappings(localClientNum, "default")` -> `CScr_ForceGameModeMappings()` (`src/cgame/cg_scr_sp_client.cpp`) called `CL_ClearKeys(localClientNum)` on every player entity spawn even with `gpad_enabled 0`, wiping `playersKb` (`+forward`/`kb[2]`), so `CL_KeyMove()` gave `forwardmove=0` until re-press. Fix in engine builtin only: after the existing parameter validation return immediately when `gpad_enabled` is false (no mapping, no `CL_ClearKeys`); with `gpad_enabled` true track per-local-client `s_forceGameModeMappingApplied[MAX_LOCAL_CLIENTS]` (`0 none`, `1 default`, `2 zombietron`) and apply the unchanged mapping code + `CL_ClearKeys()` only on first application or an actual mode change; repeated same-mode spawns return with no mapping/key-clear. Unknown modes/out-of-range clients return. No stock scripts/fastfiles/menus/callbacks/network/pmove/late-join/round/points/reconnect or unrelated key-clear paths changed; no synthetic movement.
  Build: baseline `build-dist\Release\BO1Zombies.exe` 11,853,312 B, SHA-256 `04A75C6AE18680F03044E399F758824CF2C12616F870245CDED1B8450A8B143D`, banner `BO1 ec4dc25 2026-12-20T07:31:59Z Release Win32` (`%TEMP%\opencode\task91\build-baseline.log`, exit 0); fixed exe 11,853,312 B, SHA-256 `49BCFEACC9A4B382A272BAE6DC6BC92B5B6E606955D73AB2C6106016A86627F1`, banner `BO1 ec4dc25-dirty 2026-12-20T08:07:46Z Release Win32` (`build-fix.log`, exit 0, no warnings). `copy_mods` refreshed `build-dist\Release\mods` from repo.
  Validation (native Windows full `BO1Zombies.exe` dedicated `+set dedicated 1` + headed 800x600 clients with real `SendInput` keys, zombie map `zombie_coast` only; slash-prefixed commands; no Wine/LXC/production server touched; no `bo1_testclient_*`/`bo1_clientCommands`; evidence `%TEMP%\opencode\task91\`): baseline `baseline-join4` 8/8 PASS (A held W moved 360.45 units; B joined mid-round; with W still held A `minFm=0 maxFm=0 dist=0` over 1.8 s; re-press W moved 89.30 units; release fm=0; screenshots `P1-holding-W-moving-before-join.png`, `P1-after-join-still-holding-W.png`, `P1-after-repress-W.png`), `baseline-spectator3` 9/9 PASS (mode 0 B held W as spectator -> round-end respawn playing stayed `fm=0 dist=6.61` until re-press 103.74; C not holding W stayed still `dist=2.09`); fixed `fixed-join` 5/5 PASS (A held W across B and C mid-round joins, 15 moving probes `minFm=1 maxFm=1 dist=599.87 zeroProbes=0`, release fm=0), `fixed-spectator` 8/8 PASS (B held W through mode-0 round-end respawn playing `fm=1`, 1.8 s `minFm=1 maxFm=1 dist=141.00` no re-press; C not held `minFm=0 maxFm=0 dist=1.21`; release fm=0 dist=0), `fixed-paths3` 6/6 PASS (round 1 start, mode 1 immediate join, scripted last-stand down `bo1_death ... enter last stand client 2 ...` + `player2downs 1` -> respawn/heal `h=100 ss=playing`, round 2 `n=2 rn=2`, same-process `/disconnect` -> frontend ready -> `/connect 127.0.0.1:29740` -> `CL_InitCGame map='zombie_coast'` and playing), `gpad-join` 5/5 PASS (client A `+set gpad_enabled 1`, log confirms `gpad_enabled "1"`; repeated same-mode spawn across B join kept 17 moving probes `minFm=1 maxFm=1 dist=647.78 zeroProbes=0`, release fm=0; mode-change defs verified by source/build only, no physical gamepad/menu switch runtime). Negative checks: matching baseline vs fixed stock script-runtime counts equal (`baseline-join4` 2 vs `fixed-join` 2; `baseline-spectator3` 23 vs `fixed-spectator` 23; stock `_zombiemode.gsc`/`zombie_coast_amb.gsc`/`animscripts/utility.gsc`); 0 asserts, 0 compile errors, no crash dumps/folders; `fixed-paths3` one expected `Com_ERROR: PLATFORM_DISCONNECTED_FROM_SERVER` on intentional `/disconnect` and its 104 runtime-error mentions all stock `zombie_coast_amb.gsc`/`_gameskill.gsc`/`_utility.gsc`/`animscripts/utility.gsc`; `bo1_emergency.log` only 64-byte build header; release W gave fm=0 in every run (coast velocity decay 8.57 units/0.9 s fixed-join, 6.19 gpad; fixed-spectator dist=0); MP untouched. Write-up `docs/task91-spawn-key-clear.md`; README row DONE; spec Result filled. Limitations: no physical gamepad mode-switch runtime; death/respawn used scripted last-stand damage + normal respawn/heal/round transition not natural bleedout; joiners/no-input control were full normal `BO1Zombies.exe` pure clients on private desktops (`bo1_headless 1 + bo1_headless_client 1 + bo1_pureclient 1`) so new join windows could not steal headed-client focus; `zombie_coast` has pre-existing stock script runtime errors equal baseline vs fixed.
- Updated: 2026-12-20, **Task 92 DONE on branch `task92-loading-window-responsive` before merge (from `main` `c3071f7`; merged into `main` as `23121c0`)** - 4 commits: `e2501fd` `task92: add task spec and queue entry`; `39d6340` `task92: responsive loading window, safe close and borderless fullscreen`; `149c691` `task92: show normal free Windows cursor during map load`; final commit `task92: usable loading console overlay without D3D Present` (GDI overlay + `docs/task92-loading-window-responsive.md`, filled spec Result, README Task 92 DONE, this handoff block). Working tree clean; `bugs/` untouched/absent; no pushed branch. Build `build-dist\Release\BO1Zombies.exe` 11,866,112 B, SHA-256 `61A27F8A9F4C44AD72028C29C67AD4943F3FEF8AE041845936B29014522E71FD`, banner `BO1 149c691-dirty 2026-12-20T09:47:44Z Release Win32` (built from the commit 3 working tree before commit, `%TEMP%\opencode\task92\build-commit3f.log`, exit 0, no warnings); `bo1zombies_dedicated.exe` 5,188,096 B SHA-256 `1AFC3C75B0F01660836832833692FF893646F26D39203FDA13A16E8AA47F8935`. Earlier builds: commit 1 `120E2707...C90A` (11,856,896 B), commit 2 `4ADBB5AF...DFED` (11,857,408 B). Fix summary: commit 1 extracts the `RB_SwapBuffers` Win32 pump into a shared helper and runs it at ~60 Hz from the render-thread loading remote-update loop with `bo1_remote_render 0` (no `SCR_UpdateScreen`/`Present`/D3D), adds `MainWndProcLoading` (responsive minimize/restore/focus/close, deferred resize/`vid_restart`, GDI loading-art snapshot repaint, emergency `Sys_LoadingPumpCloseNow`), removes ghosting suppression, and maps `r_fullscreen 1` + both HTA fullscreen choices to the existing desktop borderless windowed path (`bo1_exclusive_fullscreen` unsupported dev/test gate); commit 2 holds the cursor released/visible/un-recentered across all pump segments (`IN_LoadingPumpBegan/Tick/Finished`) and restores normal capture only after the load ends active+focused; commit 3 adds GDI `BO1LoadingConsoleOverlay` child (`src/win32/win_loading_console.cpp/.h`, no D3D/Present, console state under `CRITSECT_CONSOLE`, typing/cursor/backspace/delete/history/paging/wheel/paste/Esc/`~`, immediate `]command` echo, FIFO flush via `Con_Restricted_AddBuf` after load, immediate `quit`/`/quit`, open-overlay handoff to normal console with preserved draft and no stuck key catchers). Validation (native Windows full `BO1Zombies.exe`, `zombie_coast` only, `%TEMP%\opencode\task92\`): baseline `baseline-repro\` (unresponsive window, queued minimize, exclusive `WS_EX_TOPMOST` style `0x14000000` exstyle `0x8`, black restored full-screen join; exact black-topmost incident not deterministically reproduced); commit 1 `c1-validate3\` 202 PASS/0 FAIL + `c1-regress-101429\` 16/0 (minimize 18-45 ms, restore 9-28 ms, non-black restored art, borderless style `0x94000000` exstyle 0, close 23-234 ms); commit 2 `c2-validate\` 81/0 (cursor `CURSOR_SHOWING 0x1` handle `0x10003`, free desktop-speed movement no snap-back, stays visible minimized/inactive, recapture after active load, consistent after repeated cycles); commit 3 `c3-validate\` 98/0 (overlay opens 16-42 ms, live echo updates output, full editing/history/paging/wheel/Esc/`~`, queued `/clientinfo` + `/cmdlist` execute in order after load, `quit`/`/quit` exit 43-45 ms, handoff to normal console with draft and no duplicate output/stuck keys; logs/16 PNGs) + `c1-regress-105146\` 16/0 (lost-device close exit 0, dedicated console close after map ready exit 0 in 304 ms, two-client loaded/closed) + `headless-c3-client\`/`headless-c3-server\` exit 0. Honest notes: early dedicated `+devmap` startup-load `WM_CLOSE` stays queued in this harness (pre-existing `win_syscon`/`Sys_LoadingKeepAlive` path, untouched); exact black-topmost incident not deterministically reproduced. Write-up `docs/task92-loading-window-responsive.md`; README Task 92 DONE; spec Result filled. Limitations: native Windows full exe / single zombie map only (no Wine/LXC, native Linux, separate dedicated exe, bots/rounds); overlay GDI-only (no video/animation, no Tab autocomplete during load, max 64 pending commands); loading-art restore snapshot only if client visible/foreground at pump start; `bo1_exclusive_fullscreen 1` unsupported; dedicated/headless behavior unchanged.
- Updated: 2026-12-17, **Task 86 DONE on branch `fix/ammo-hud` (PR #48, rebased onto `main` `23fe782`)** - commit subject `task86: keep zombie ammo HUD visible while idle` (dvar included). Working tree clean except untracked `bugs/` (owner play logs; never edit, stage or delete). Release build `build-dist\Release\BO1Zombies.exe`, 11,840,512 B, SHA-256 `11DEC5C84B74A35D19212D579D075F8614BC74520B0977B224F0A95F4916EEE8`, banner `BO1 0aaf479 2026-12-17T21:04:17Z Release Win32` (`%TEMP%\opencode\task86-toggle\build.log`, exit 0, no warnings; copied to `dist\game\BO1Zombies.exe`, same hash, untracked). Earlier pre-dvar exe 11,836,928 B, SHA-256 `EFCADE49...E85D84` (`%TEMP%\opencode\task86\build-fix.log`); baseline `build\Release` 11,837,440 B, SHA-256 `6008EA2E...3080AF`. No Wine/LXC run or copy was needed; LXC and production Wine server PID 88 / UDP 29000 were not touched.
  Root cause: stock zombie HUD menu `weaponinfo_zombie`/`dpad_zombie` draws magazine/reserve/backdrop through `AmmoCounterFadeAlpha`/`CG_FadeHudMenu(hud_fade_ammodisplay, ammoFadeTime, 8 s)`. `hud_fade_ammodisplay` defaults 8.0 in zombie mode; `ammoFadeTime` is only refreshed by fire/reload/weapon select/GSC `refreshhudammocounter`, so ~8 s idle made `CG_FadeColor` null, alpha 0, and the bottom-right weapon/ammo cluster vanished while points stayed. Fix: new `CG_AmmoHudFadeAlpha(localClientNum, displayStartTime)` in `src/cgame/cg_ammocounter.{h,cpp}`; in zombie mode returns 1.0 while `hud_enable`/`CG_ShouldDrawHud` gate the HUD, otherwise calls stock `CG_FadeHudMenu`; `AmmoCounterFadeAlpha` keeps `weapFlags & 0x80` zero; direct fade calls in action-slot arrow/bind, weapon background, ammo backdrop/value use helper; weapon-name fade, menu visibility and MP path unchanged. Owner toggle: new client boolean dvar `bo1_ammo_hud_always_visible` registered in `CG_AmmoCounterRegisterDvars` (`src/cgame/cg_ammocounter.cpp`), default `1`, flags `0`: `1`/unset keeps always-visible zombie HUD (Task 86), `0` falls through to the exact original `CG_FadeHudMenu(hud_fade_ammodisplay, displayStartTime, ...)` stock finite fade; MP unchanged either way; read live each frame so `+set bo1_ammo_hud_always_visible 0`, `players\config.cfg`, console, or mod GSC `setclientdvar("bo1_ammo_hud_always_visible", "0")` take effect without restart. Existing `weaponinfozombies`/`weaponinfo_lowdef` name strings left unchanged.
  Validation (zombie maps only, headed Windows clients, slash-prefixed console commands, harness `%TEMP%\opencode\task86\86.ps1` + toggle harness `%TEMP%\opencode\task86-toggle\86-toggle.ps1`): pre-dvar before=`probe1-baseline`/`before-sumpf-720` gone after idle, `before-states-prototype` 9 PASS/9 FAIL with all 8 idle checkpoints bright=0; pre-dvar after=`final-solo-prototype` 18/18, `final-hta-sumpf-720` 18/18, `final-dedicated-sumpf` 24/24 (dedicated stock `+set dedicated 1`, 3 clients, `/rcon bo1_gameover_force`, R fast_restart). Dvar toggle runs (`%TEMP%\opencode\task86-toggle\`): `toggle-default3` 11/11 PASS (no dvar set, echo `"bo1_ammo_hud_always_visible" is: "1^7" default: "1^7"`, spawn 228, idle >8 s 222, fire 183, fire-idle 183, reload 229, reload-idle 229, low ammo 209/119); `toggle-disabled2` (`+set bo1_ammo_hud_always_visible 0`, echo current 0) 11/11 PASS (spawn 228, idle >8 s 0, fire 183, fire-idle 0, reload 233, reload-idle 0, low ammo 115, low-idle 205 stock exception); `toggle-runtime` 8/8 PASS (console set 0 -> idle 0, fire 185, fire-idle 0, set 1 -> 184 and idle >8 s 185). 0 `Com_ERROR`. Write-up `docs/task86-ammo-hud-disappear.md`; README Task 86 DONE with toggle note; spec Result filled; `dist/README.md` documents dvar default/config/mod use. Limitations: Windows stock solo prototype for toggle runs (`sv_cheats 1` `/god`, `hud_fade_ammodisplay 8`); disabled path was not re-run dedicated/Wine; forced `/rcon bo1_gameover_force` not natural death; pre-existing ADS blur is Task 84; MP maps not run per rule; Task 84/85 changes from main preserved and out of scope. Other branches untouched.
- Updated: 2026-12-17, **Task 84 follow-up on branch `fix/ads-focus-blur`
  (pushed to PR #46)** - `r_dof_enable` default changed from `1` to `0`
  (disabled): DOF gives an ultra-minor visual change for about 20-30% FPS cost,
  so default launches now keep the faster INTZ depth path with DOF off; explicit
  `r_dof_enable 1` + `vid_restart` still uses the localized float-Z DOF path.
  All `r_dof_enable` entries removed from HTA launchers (`Run game.hta`
  Low/Medium, `Join server DEBUG.hta` ultralow, `Server Join via IP.hta`
  Low/Medium; no `r_dof` remains in `dist/*.hta`, all 5 parsed OK with Node).
  `dist/README.md`, `docs/task84-ads-focus-blur.md`, Task 84 spec/registry and
  code comments updated. Full Release `build-dist\Release\BO1Zombies.exe`
  rebuilt (`BO1Zombies` target only, exit 0, no warnings; 11,837,440 B, SHA-256
  `DCB12592...622E671C`) and copied to `dist\game\BO1Zombies.exe` (same hash).
  Limitations: no headed/Wine run in this follow-up; default checked from
  source + rebuild, explicit `r_dof_enable 1` path unchanged from Task 84.
- Updated: 2026-12-17, **Task 84 DONE on branch `fix/ads-focus-blur`
  (commit `c2d609f`, pushed)** - right-click ADS full-screen blur fixed. Normal launch with fresh
  `fs_h` on `zombie_cod5_prototype` had `r_dof_enable 1` (default, archived)
  and Task 51's INTZ depth path; `postFxDofNvIntzMaterial` + viewmodel DOF
  blurred every pixel, while HTA Low/Medium hid it via `+set r_dof_enable 0`
  and the R32F float-Z DOF path blurs only the intended near/foreground
  region. Fix: `R_InitIntZRenderTarget_PC` skips INTZ when `r_dof_enable 1`
  (logs `bo1_intz: disabled because r_dof_enable 1 ...`, float-Z DOF path),
  `R_SetDepthOfField` clears DOF on the INTZ renderer (runtime 0->1 guard
  until `vid_restart`); HTA presets unchanged (Low/Medium `r_dof_enable 0` +
  INTZ, High config-driven). Full Release `build\Release\BO1Zombies.exe`
  rebuilt (11,837,440 B, SHA-256 `6008EA2E...3080AF`, exit 0). Headed
  before/after runs in `%TEMP%\opencode\task84\` (before normal full blur,
  after normal/High localized float-Z DOF; Medium/Low sharp); screenshots
  `docs/shots/task84-*.jpg`; write-up `docs/task84-ads-focus-blur.md`.
  Limitations: runtime `r_dof_enable 0->1` needs `vid_restart`; DOF-on loses
  Task 51 INTZ FPS gain, DOF-off keeps INTZ. Next queued Task 85 (branch from
  `fix/gameover-map-state`). Working tree had only untracked `bugs/` plus
  this task's files before commit.

- Updated: 2026-12-17, **Task 83 follow-up #2 DONE on branch
  `fix/dedicated-port-bind` (PR #44)** - code/docs commit `4605b43` (`task83:
  close interactive bind error window only via X and keep title steady`) plus
  this handoff record, on top of follow-up #1 `5bcb29c`/`d255502` and original
  Task 83 `fb68f37`/`9ec37f6`; branch pushed to origin for PR #44. Working tree
  clean except untracked `bugs/` (owner logs; never edit, stage or delete).
  Owner change request: on the interactive Windows dedicated bind-error window
  do not close on any key or click inside the console, require explicit window
  close via the close button (X / `WM_CLOSE`; Alt+F4 also sends `WM_CLOSE`), do
  not blink the title/caption, replace the prompt with a close-button (X)
  instruction, keep the fatal error line visible, and keep exit code 2 after
  close; all other Task 83 behavior unchanged. Fix in
  `src/win32/win_syscon.cpp` `Sys_DedicatedErrorWait`: removed the 500 ms
  caption blink/title alternation (`origTitle`/`oneLine`/`fatalTitle`, timer,
  `SetWindowTextA`), so the original title stays steady; removed
  `WM_KEYDOWN`/`WM_SYSKEYDOWN`/`WM_CHAR`/mouse-button dismissal checks, leaving
  only `WM_QUIT`, console `WM_CLOSE` (X/Alt+F4 via `WM_SYSCOMMAND SC_CLOSE` ->
  `WM_CLOSE`), or hidden/destroyed window as exit conditions (messages still
  pumped so the window stays responsive and the X works); prompt now
  `Close this window with the close button (X) to exit.` (no "Press any key").
  Interactive detection rule unchanged (main thread, not headless, visible Task
  68 console HWND, not Wine, visible window station `WSF_VISIBLE`, none of
  stdin/stdout/stderr `FILE_TYPE_PIPE`/`FILE_TYPE_DISK`); non-interactive
  immediate exit 2, no `MessageBoxA`, no `net_port + 1`, log/crash bundle/stderr
  unchanged. `win_main.cpp` comment, `COMPILING.md`, `docs/task83-dedicated-port-bind.md`
  follow-up section, spec Result addendum and README Task 83 note updated.
  Final build: only full Release `build-dist\Release\BO1Zombies.exe`,
  11,838,464 B, SHA-256
  `CFE84DC580817EBE25BBC7FFD517999CC0655709CD7ECE0E69F16D92CA3FAA97`,
  timestamp `2026-12-17T19:56:30.1587210+01:00`, banner
  `BO1 d255502-dirty 2026-12-17T19:56:18Z Release Win32` (build log
  `%TEMP%\opencode\task83-followup2\build-win.log`, no compiler warnings);
  native Linux/WSL ELF, WSL and `bo1zombies_dedicated.exe` not built/tested
  per owner rule. Validation (`%TEMP%\opencode\task83-followup2\`,
  `run-tests.out`): Windows stock redirected noninteractive port 29440 first
  pid 15568 alive, second pid 10092 exited code 2 with exact `Com_ERROR` 29440
  line/stderr `Sys_SetErrorText` no 29441 (`PASS win redirected fatal line=True
  bind_line=True no_fallback=True stderr=True exit2=True server1_alive=True`);
  open-stdin pipe port 29441 exited code 2 (`PASS win pipe(open stdin)
  fatal=True no_fallback=True stderr=True exit3=2 exited=True`); interactive
  held port 29442 pid 20724 Task 68 console hwnd `0x2B03F0` alive past 2500 ms,
  no MessageBox, title steady (20 samples over 1.8 s = 1 distinct
  `BO1Zombies Build 2026-12-17 19:56:18 (d255502-dirty) Dedicated Server -
  0.0.0.0:29442`, no FATAL ERROR), console block had close-button X text and
  no "Press any key" (`interactive-console-text.txt`), screenshot
  `interactive-error-window.png` (637x490), SendInput A/Enter/Space and 2 real
  client-area clicks ignored (alive/visible/title unchanged), posted `WM_CLOSE`
  exited code 2 in 35 ms (`PASS win interactive ignore+wmclose kept_open=True
  console_block=True close_instr=True no_key_prompt=True title_steady=True
  no_dialog=True ignored_input_alive=True exit4=2 fatal=True
  no_fallback=True`); posted `WM_SYSCOMMAND SC_CLOSE` on port 29443
  `PASS win interactive SC_CLOSE(X path) ... exit5=2`; real X close-button
  mouse click on port 29444 `PASS win interactive X close button click
  exited=True exit6=2 fatal=True`. Wine 10 LXC own dirs
  `/opt/bo1zm-wine-server/runs/t83f2-wine-srv1` and `t83f2-wine-srv2`, own port
  29187, own exe copy `/opt/bo1zm-wine-server/task83-followup2/run/`
  hash-verified: first pid 16229 bound and `sv_running "1"`, second pid 16474
  exit 2 (`srv2-exitcode.txt` = 2) with `Com_ERROR` 29187, stderr
  `Sys_SetErrorText`, no usable console window line, no 29188 bind; production
  PID 88/UDP 29000 and wineserver 116 untouched, own test stopped with
  `task83-stop.sh`, ports free, `free -m` 507 MB used / 2992 MB available.
  Non-dedicated free-port scan unchanged (win_net.cpp untouched; earlier Task 83
  `win-client-scan` 29300 -> WSAEADDRINUSE -> 29301 stayed running).

- Updated: 2026-12-17, **Task 83 follow-up #1 (superseded by follow-up #2
  entry above) on branch `fix/dedicated-port-bind` (PR #44)** - code/docs
  commit `5bcb29c` (`task83:
  keep dedicated bind error console open on interactive launch`) plus this
  handoff record, on top of `9ec37f6`/`fb68f37`; branch pushed to origin for
  PR #44. Working tree clean except untracked `bugs/` (owner logs; never edit,
  stage or delete). Owner report: on an interactive Windows dedicated launch
  the busy-port fatal error made the Task 68 console window disappear at once
  (previous `Sys_Error` dedicated branch printed stderr then
  `TerminateProcess(..., 2)`). Fix: new `Sys_DedicatedErrorWait` in
  `src/win32/win_syscon.cpp`/`win_syscon.h`, called from `Sys_Error`'s
  dedicated branch after `Sys_SetErrorText` and before `TerminateProcess(...,
  2)`. It waits only on the main thread, not headless, with a visible Task 68
  console HWND, not Wine (`ntdll!wine_get_version`), visible window station
  (`WSF_VISIBLE`), and none of stdin/stdout/stderr a `FILE_TYPE_PIPE` or
  `FILE_TYPE_DISK`; invalid/NULL or `FILE_TYPE_CHAR` stdio (Explorer/HTA/cmd
  launches of this GUI exe) is interactive. Historic follow-up #1 interactive
  behavior (replaced): restored/foregrounded console, appended `FATAL ERROR -
  DEDICATED SERVER STOPPED` block with the error and `Press any key or close
  this window to exit.`, blinked the caption every 500 ms between real title
  and `FATAL ERROR: ... - Press any key or close this window`, waited for
  key/char/click, console `WM_CLOSE`, `WM_QUIT` or hidden/destroyed window,
  then still exited 2; no `MessageBoxA`, no `net_port + 1`, log/crash
  bundle/stderr unchanged. Redirected/pipe/FIFO, headless, Wine and
  service/session-0 runs return and exit 2 immediately.
  Final build: only full Release `build-dist\Release\BO1Zombies.exe`,
  11,838,976 B, SHA-256
  `93C4DC984180E132647450825A391E4824DA2A1F9716F74F0401B0E6174856A7`,
  timestamp `2026-12-17T19:42:54.6123990+01:00`, banner
  `BO1 9ec37f6-dirty 2026-12-17T18:42:41Z Release Win32` (build log
  `%TEMP%\opencode\task83-followup\build-win.log`, no compiler warnings);
  native Linux/WSL ELF, WSL and `bo1zombies_dedicated.exe` not built/tested
  per owner rule. Validation (`%TEMP%\opencode\task83-followup\`): Windows
  stock noninteractive redirected port 29430 (`win-after2`, `run-tests2.out`)
  second exited 0.65 s with code 2, exact fatal line/stderr, no 29431, first
  alive; open-stdin pipe run port 29431 exited 2; interactive plain launch on
  held port 29432 kept Task 68 console (`hwnd=0x2B01F8`) visible/alive past
  2500 ms, showed full fatal block (`interactive-console-text.txt`) and
  blinking caption (`titles_seen` both titles), screenshot
  `interactive-error-window.png` (637x490), SendInput `A` dismissed with exit
  2 in 29 ms, posted `WM_CLOSE` run port 29433 also exited 2; Wine 10 LXC
  own dirs `/opt/bo1zm-wine-server/runs/t83f-wine-srv1` and `t83f-wine-srv2`,
  own port 29185, own exe copy `/opt/bo1zm-wine-server/task83-followup/run/`
  hash-verified: first pid 15581 bound and `sv_running "1"` alive, second pid
  15829 exit 2 (`srv2-exitcode.txt` = 2) with fatal 29185 line and no 29186,
  no usable console window line + stderr; production PID 88/UDP 29000 and
  wineserver 116/master 87 untouched, own test stopped with `task83-stop.sh`,
  port 29185 free, `free -m` 508 MB used / 2991 MB available. Non-dedicated
  free-port scan unchanged (win_net.cpp untouched; Task 83 `win-client-scan`
  29300 -> WSAEADDRINUSE -> 29301 stayed running). Write-up
  `docs/task83-dedicated-port-bind.md` follow-up section; spec Result
  addendum; README Task 83 note; COMPILING.md troubleshooting updated.

- Updated: 2026-12-17, **Task 83 DONE on branch `fix/dedicated-port-bind`
  (not pushed) — next is Task 84 on `main`** - commit `fb68f37` (`task83:
  dedicated server fails hard on busy net_port`) plus this handoff record;
  based on `main` `82ba252` (main includes the docs-only Task 84 spec/row;
  Task 81/82 branch `fix/gameover-map-state` stays unmerged and untouched).
  Working tree clean except untracked `bugs/` (owner play logs; never edit,
  stage or delete). Release build `build-dist\Release\BO1Zombies.exe`,
  11,837,440 B, SHA-256
  `A2C4A9681924C78FDB93FE397C9A0356CE3180769D0C6B8082E09E576BEE700D`, banner
  `BO1 82ba252-dirty 2026-12-17T12:11:21Z Release Win32` (build log
  `%TEMP%\opencode\task83\build-win.log`); same exe hash-verified on LXC
  `/opt/bo1zm-wine-server/task83/run/BO1Zombies.exe`.
  Fix: `NET_OpenIP` (`src/win32/win_net.cpp`) when `IsDedicatedServer()` binds
  exact `net_port` once and on failure calls `Com_Error(ERR_FATAL, "NET_OpenIP:
  Couldn't allocate dedicated server IP port %i.", port)`; non-dedicated
  clients/listen hosts keep the 16-port scan. `Sys_Error` dedicated branch now
  does `Sys_SetErrorText` then `TerminateProcess(..., 2)` (was modal
  MessageBox/exit 0); `Sys_SetErrorText` always prints to stderr for dedicated
  runtime and never opens a modal box (the Task 68 console exists before
  `NET_Init`). `com_buildinfo.cpp` comment and `COMPILING.md` troubleshooting
  updated. Only full `BO1Zombies.exe +set dedicated 1` was built/validated per
  owner rule; native Linux/WSL ELF and separate dedicated exe not built/tested.
  Validation (zombie_theater; no server console/RCON commands needed so the
  slash-prefix rule was not triggered): Windows stock port 29000
  (`win-after4`) second exited code 2 in 0.59 s with exact fatal line and no
  29001, first alive; pre-fix old build (`before-win`) fell back 29000->29001.
  Wine 10 LXC port 29183 (`wine-after`, own
  `/opt/bo1zm-wine-server/runs/t83-wine-srv{1,2}`) second exited 2 with fatal
  line for 29183 and no 29184, first alive; pre-fix old Task 82 exe
  (`wine-before`) fell back 29183->29184. Production PID 88 on UDP 29000
  untouched; own test stopped; port 29183 free; `free -m` ~506 MB used /
  ~2993 MB available. Non-dedicated client with port 29300 occupied
  (`win-client-scan`) scanned 29300 -> WSAEADDRINUSE -> 29301 and stayed
  running. Evidence `%TEMP%\opencode\task83\`; write-up
  `docs/task83-dedicated-port-bind.md`; Task 83 spec Result filled and README
  row DONE. **Next Task 84** (ADS focus blur) is queued on `main` per README
  `82ba252`; do not merge/push `fix/dedicated-port-bind` unless asked.

- Updated: 2026-12-17, **Task 85 DONE on branch `fix/gameover-camera` (not pushed) - Task 86 is queued next; Tasks 83/84 are done on their own branches** - branch created from `fix/gameover-map-state` (Task 81 `16caa2f`/`913cafd`, Task 82 `96a2d68`/`706480b`) and merged with docs-only `main` `c664142` (merge `ab11fcd`); code commit subject `task85: fix zombie game-over intermission camera origin and reconnect view`. Working tree clean except untracked `bugs/` (owner play logs; never edit, stage or delete). Release build `build-dist\Release\BO1Zombies.exe`, 11,840,512 B, SHA-256 `FA41695B6B6597EC95AB8D2556B0AC3A54FF3935E8EFF855E8D36F04504AE06F`, banner `BO1 ab11fcd-dirty 2026-12-17T14:32:50Z Release Win32`; same hash verified on LXC `/opt/bo1zm-wine-server/task85/run/BO1Zombies.exe` (build logs `%TEMP%\opencode\task85\build-baseline.log`, `build-fix.log`, `build-fix2.log`).
  Camera fix: natural zombie game over GSC end screen moves connected players to authored camera origins/angles and `CG_CalcViewValues` (`pm_type == 5`) uses `ps->origin` directly as that camera; `bo1_gameover_force` and Task 82 spawn-script reconnects left foot/spawn origins (sumpf z=-528.875, prototype 1.125, pre-spawn 0) so the camera sat on the floor and the lower half showed the under-map/water plane. `src/game_sp/g_sp_level_exit.{h,cpp}` now tracks forced eye-height camera mode and per-joiner scripted camera pose, sends reliable `V 1` (eye mode) / `V 0` (scripted pose); `ClientBegin` + `IntermissionClientEndFrame` sync reconnects onto a connected intermission client scripted pose (or eye fallback); `cg_servercmds_mp.{h,cpp}` handles `V` and resets it in Task 81 `CG_BO1ResetGameOverState`; `cg_view_mp.cpp` adds `ps->viewHeightCurrent` (fallback 60) only in zombie `V 1` mode and leaves scripted natural end-screen cameras unchanged. `client_mp/g_client_mp.cpp` + `game_mp/g_active_mp.cpp` call the new helpers. Task 82 latch/M0/M1/intermission reconnect/no-live-body/empty-reset/wait-for-R and Task 81 reset unchanged.
  Validation: zombie maps only, 3 headed Windows 640x480 clients, full `BO1Zombies.exe +set dedicated 1` native Windows stock and under Wine 10 on Debian 13 LXC (production UDP 29000 untouched; task85 Wine servers stopped; all task85 run dirs inert). Before baseline exe SHA-256 `35E3A1D916C5960BD193EBD9A8DE3AFD7C93FD9838299E18C629CE19F0AA9F09` reproduced under-floor force view connected/reconnected on Windows and Wine (`t85-before-win-force`, `t85-before-wine-force2`) and natural reconnected under-floor spawn view (`t85-before-win-natural2`, `t85-before-wine-natural`); natural connected clients already used the scripted GSC pose. After final exe all PASS: Windows `t85-final2-win-force` 11/11, `t85-final2-win-natural` 12/12, `t85-final-win-caseA` 15/15, `caseB` 8/8, `caseC` 14/14, `rrestart` 9/9, `rconmap` 7/7; Wine `t85-final-wine-force` 11/11, `natural` 12/12, `caseA` 15/15, `caseB` 8/8, `caseC` 14/14, `rrestart` 9/9, `rconmap` 7/7. Camera lines: force connected/reconnected `mode=eye eyeHeight=60` vieworg eye-height (sumpf z=-468.875); natural connected and reconnected `mode=scripted eyeHeight=0` with reconnected synced to a connected scripted pose. Screenshots under `%TEMP%\opencode\task85\<run-tag>\` (force-gameover/reconnected-c1..3, natural-gameover/reconnected-c1..3); 0 server `bo1_quickrestart: the game is not over`, 0 server `Com_ERROR`, 0 `Bad rcon`, 0 asserts, client `Com_ERROR` only intentional `PLATFORM_DISCONNECTED_FROM_SERVER` on `/disconnect`. Harness `%TEMP%\opencode\task85\85.ps1`. Write-up `docs/task85-gameover-camera-background.md`; README Task 85 DONE; spec Result filled.
  Limitations: natural game over tested on `zombie_cod5_prototype` (idle zombies kill), force on `zombie_cod5_sumpf`; listen-host CREATE MATCH not re-run because owner rule restricts servers to full dedicated mode (Task 81 dedicated RCON map regression ran on both servers); forced mode shows each player own spawn at eye height, not a map-authored end-screen camera point. **Next: Task 86** (bottom-right HUD ammo counter) queued on main specs; do not merge/push `fix/gameover-camera` unless asked.


- Updated: 2026-12-17, **Task 82 DONE on branch `fix/gameover-map-state` (not
  pushed) — Task 83 is next on its own branch from `main`** - commits
  `96a2d68` (`task82: canonical game-over latch, reconnect state and empty
  reset`) plus this handoff record; Task 81 commits `16caa2f` + `913cafd`
  remain below. Branch `fix/gameover-map-state` is based on `main` `743bda48`;
  `main` has since moved to `82ba252` (docs-only Task 84 spec/row, not merged
  into this branch; do not merge/switch unless needed). Working tree clean
  except untracked `bugs/` (owner play logs; never edit, stage or delete).
  Release build `build-dist\Release\BO1Zombies.exe`, 11,837,440 B, SHA-256
  `A99F092F141ECC2FDD48401E73D59A1E84C9AC0986B16B21AF532D317B973D18`, banner
  `BO1 913cafd-dirty 2026-12-17T10:47:54Z Release Win32`; same exe copied and
  hash-verified on LXC `/opt/bo1zm-wine-server/task82/run/BO1Zombies.exe`
  (build `%TEMP%\opencode\task82\build-win.log`).
  Fix: one canonical server game-over latch in `src/game_sp/g_sp_level_exit.{h,cpp}`
  set by `missionfailed` (`g_scr_sp_players.cpp`), `ExitLevel` (already) and
  the GSC `sessionstate = "intermission"` transition (`g_client_fields.cpp`),
  plus `bo1_gameover_force` (exact spelling; no `bo11_gameover_force`).
  `G_SP_IsGameOver()` returns the latch; `SP_QuickRestart` keeps `pm_type == 5`
  only as fallback; `G_SP_SetGameOver(false)` always broadcasts reliable `M 0`;
  `G_SP_ResetLevelExit` broadcasts/logs `M 0` when it clears a set latch.
  `ClientBegin` puts a client entering while latched into
  `SESS_STATE_INTERMISSION` and sends `M 1`, and GSC playing/dead/spectator
  sessionstate changes are held at intermission while latched, so a reconnected
  client is not a live pistol body under the scoreboard (Task 81 shared
  `CG_BO1ResetGameOverState` unchanged). `SV_EmptyResetCheck` removed the
  Task 48 game-over early return: last client leaving -> normal 2 s empty reset
  -> fresh map/round 1; wait-for-R forever while any player stays connected.
  Task 48 docs/spec/README updated to mark the zero-player dedicated rule
  superseded.
  Validation (headed Windows clients only, zombie maps only, all commands slash
  prefixed via game client console `/rcon ...`/`/disconnect`/`/connect`; raw
  server console/RCON `/status` probe showed `/` rejected there, so every
  server command went through client console `/rcon`): 13 final runs all PASS
  with 0 server `bo1_quickrestart: the game is not over`, 0 server `Com_ERROR`,
  0 `Bad rcon`, 0 asserts (client `Com_ERROR` only intentional
  `PLATFORM_DISCONNECTED_FROM_SERVER` on `/disconnect`). Windows stock
  `BO1Zombies.exe +set dedicated 1`: `t82-win-caseA-final3` 15/15,
  `t82-win-caseB-final` 8/8, `t82-win-caseC-final4` 14/14,
  `t82-win-rconmap-final` 7/7, `t82-win-rrestart-final` 9/9,
  `t82-win-listen-final` CREATE MATCH 16/16, `t82-win-extra-final2` 18/18
  (`map_restart`, explicit map factory, zombie-only `map_rotate` -> asylum).
  Wine 10 LXC `/opt/bo1zm-wine-server/task82-run.sh` (full exe, `+set dedicated 1`,
  one at a time; dirs `/opt/bo1zm-wine-server/runs/t82-wine-*` inert, all test
  Wine servers stopped, production UDP 29000 untouched, `free -m` ~3.5 GB
  unchanged): `t82-wine-caseA-final3` 15/15, `t82-wine-caseB-final` 8/8,
  `t82-wine-caseC-final` 14/14, `t82-wine-rconmap-final` 7/7,
  `t82-wine-rrestart-final` 9/9, `t82-wine-extra-final` 18/18. Case C rejoin
  inside 2 s grace: 217 ms Win / 733 ms Wine from empty-log observation,
  `emptyResetRan=False`, game over kept, R fast_restart fresh round n=1.
  Pre-fix repro `repro-win-caseB`/`repro-win-caseC` (empty reset blocked) and
  `repro2-win-caseA2` (reconnected live pistol body) remain under
  `%TEMP%\opencode\task82\`; harness `%TEMP%\opencode\task82\82.ps1`.
  Owner observations: forced `bo1_gameover_force` and non-reconnected
  underground/broken view under scoreboard is pre-existing `pm_type == 5`
  camera using `ps->origin` without view height (identical Task 48 and
  unmodified Task 81 screenshots), not Task 82 latch; no camera change.
  Reconnected client live-player view fixed (post-fix `ss=intermission`, no
  `kbcoop_join playing`, screenshots `caseA-reconnected-state-c1..3.png`).
  Crash `20261217-114851-913cafd-dirty-client`: assert
  `win_localize.cpp(140) localization.language` in `Win_GetLanguage` from
  `DB_LoadXAssets` during startup (0x80000003 at 0x00B274E8); report has
  command_line only exe path + default dvars, our harness client1 kept running
  and passed; separate no-args/wrong-cwd launch failed to resolve
  `localization.txt` (`Sys_ResolveLooseFile`), pre-existing startup issue, not
  Task 82 and not earlier `20261217-102023` `DB_LinkXAssetEntry` material-null
  crash at 0x006D694F. One-off/not reproduced in harness; extract
  `%TEMP%\opencode\task82\crash-20261217-114851\`; documented in
  `docs/task82-gameover-reconnect-empty.md`. Write-up
  `docs/task82-gameover-reconnect-empty.md`; README Task 82 DONE and Task 48
  superseded note; Task 82 spec Result filled. **Next Task 83** (dedicated
  `net_port` bind failure) is a separate branch `fix/dedicated-port-bind` from
  `main`; do not merge/push `fix/gameover-map-state` unless asked.


- Updated: 2026-12-17, **Task 81 DONE on branch `fix/gameover-map-state` (not
  pushed) — Task 82 starts next on this same branch** - commit
  `16caa2f67bebcbadc711197f21f5ac29f9e567d4` (`task81: reset client game-over
  UI on map changes`). Branch from `main` `743bda48`. Working tree is clean
  except untracked `bugs/` (owner play logs; never edit, stage or delete).
  Fresh Release build `build-dist\Release\BO1Zombies.exe`
  (`743bda4-dirty 2026-12-16T22:42:46Z Release Win32`, SHA-256
  `88328A584FC205715D18163BB0AC356AD66C46F76B3386FEDFF27BDE0B5A2954`); same
  exe copied to LXC `/opt/bo1zm-wine-server/task81/run/BO1Zombies.exe`.
  Fix: shared `CG_BO1ResetGameOverState` resets `s_bo1GameOver` + hint latch +
  cached captions on `CG_Init`, `CG_MapRestart`/`CG_BO1SetGameOver(false)`,
  `CL_RestartCGame`, `CL_Disconnect`, `CL_SetupForNewServerMap`; `ClientBegin`
  sends reliable `M 0` on fresh SP/zombie level entry and keeps `M 1` for
  joiners during real game over. No wait-for-R/map_rotate/missionfailed or
  Task 48/82 zero-player policy changes.
  Validation (headed Windows clients, zombie maps only): all PASS on Windows
  stock `BO1Zombies.exe +set dedicated 1` and full Windows exe under Wine 10
  on Debian 13 LXC (`192.168.100.113`, 3.5 GB RAM; no native ELF or
  `bo1zombies_dedicated.exe` used). Final evidence runs under
  `%TEMP%\opencode\task81\`: `win-case1-final` 15/15 + `wine-case1-final`
  15/15 (game-over sumpf -> RCON map factory, clean fresh round, R regression
  via real key), `win-case2-final` 10/10 + `wine-case2-final` 10/10 (normal
  play map asylum + same-map RCON map), `win-case3-final` 7/7 +
  `wine-case3-final` 7/7 (maps while client 3 loading, 3 rapid maps 800 ms
  apart, final theater), `win-listen-final` 11/11 (CREATE MATCH
  zombie_theater -> game over -> map factory, clean new joiner),
  `win-extra-final2` 18/18 + `wine-extra-final` 18/18 (`map_restart` from
  game over, explicit RCON map factory, `map_rotate` with zombie-only queue
  `map zombie_cod5_asylum map zombie_cod5_sumpf` -> asylum). Every final
  server log: 0 `bo1_quickrestart: the game is not over`, 0 `Com_ERROR`.
  Harness `%TEMP%\opencode\task81\t81.ps1`; per-run `harness.log`,
  `PASS-FAIL.txt`, RCON text, client logs, PNGs. Crash
  `crashdumps\20261217-102023-743bda4-dirty-client` (first Win extra run,
  client 2) asserted `db_assetnames.cpp(691)` material name null then
  `0xC0000005` at `0x006D694F` in `DB_LinkXAssetEntry` on `DB_Thread`
  loading asylum fastfile before cgame init; repeat Win/Wine extra runs clean
  for all 3 clients; classified pre-existing unrelated DB fastfile worker
  crash, recorded in `docs/task81-rcon-map-stale-gameover.md` and crash
  extract `%TEMP%\opencode\task81\crash-20261217-102023\`. Write-up
  `docs/task81-rcon-map-stale-gameover.md`; README Task 81 DONE; spec Result
  filled. LXC test run dirs `/opt/bo1zm-wine-server/runs/*` remain inert; only
  production Wine server on 29000 is running. **Next: Task 82 on
  `fix/gameover-map-state`**, headed reconnect cases A/B/C and canonical latch/
  empty-reset.

- Updated: 2026-12-16, **Coordinator handoff: Tasks 81-83 queued from GitHub
  issues #41, #42, #43; no code changed yet** - branch `main`, code base
  `3c52c92` (`fix: minimize-fullscreen crash in R_AllocModelLighting`) plus
  this handoff/spec commit. Working tree is
  clean except untracked `bugs/` (owner play logs; never edit, stage or delete).
  Existing binaries in `dist/game`, `build*` and WSL are not proven against this
  HEAD; rebuild per `COMPILING.md` when a task changes engine code.
  **Coordinator start:** use
  `@queued-tasks-coordination headless do task81 task82 task83` when the owner
  is away, or `headed` when present. Spawn one fresh `general` subagent per
  task, strictly sequential: Task 81 -> Task 82 -> Task 83. Do not include
  Task 77 or held Task 79 in this queue. The coordinator must not implement or
  edit files.
  Specs: `dev/tasks/task81-rcon-map-stale-gameover/task81-rcon-map-stale-gameover.md`,
  `dev/tasks/task82-gameover-reconnect-empty/task82-gameover-reconnect-empty.md`,
  `dev/tasks/task83-dedicated-port-bind/task83-dedicated-port-bind.md`.
  GitHub issues: #41 `map: clients keep game-over scoreboard after RCON map
  change` (Task 81, confirmed; branch `fix/gameover-map-state` created from
  `main`), #42 `game over: reconnect/R restart state and empty-server reset`
  (Task 82, same branch after Task 81; headed repro first; supersedes Task 48's
  zero-player dedicated game-over rule), #43 `dedicated: fail hard when
  net_port is already in use` (Task 83, separate branch
  `fix/dedicated-port-bind` from `main`).
  Validation gate (owner decision 2026-12-16): headed Windows clients only; no
  LXC. Task 81 and Task 82: Windows stock `+set dedicated 1` and WSL Linux
  dedicated, plus listen-host CREATE MATCH smoke. Task 81 covers RCON `map`
  during game over, during normal play, while a client is loading, and repeated
  rapid `map` commands. Task 82 covers headed 3-client `zombie_cod5_sumpf`
  cases: A one reconnects while others stay; B all leave, wait over 2 s, next
  join gets a fresh round 1; C all leave and one rejoins inside the 2 s grace,
  game over stays and R works. Task 83 tests a second dedicated on the same
  port on Windows `+set dedicated 1` and WSL dedicated; expect a fatal error
  naming the port, non-zero exit, no `29001` fallback; keep the non-dedicated
  free-port scan. No push. Each worker fills its task result, writes
  `docs/task8N-*.md`, marks its README row DONE, and adds its result to the
  top of this block.

- Updated: 2026-12-08, **Task 79 stock-Windows scope GREEN; dedicated matrix and
  10p god dog cells HELD** - branch is now `main` (the old
  `69-70-dedicated-server` was renamed on 2026-12-08 22:14), HEAD `f9205cb`,
  engine source `f79fc52`, local only (not pushed). Stock build
  `BA4B957B...0467` (banner 2026-12-08 20:32:26), dedicated `F4AED8AC...6CA7`.
  Final four-cell sample on the final build, stock Windows, 10 headed `/god`,
  sequential: Kino 3 min PASS, Pentagon 3 min PASS, Coast 3 min PASS (0 client
  `bo1_animcmd_stall`, 0 unresolved, 0 server `animstalls`, 0 deaths/Com_ERROR/
  asserts/crashes); SNN 2 min PASS with `windowpass=PASS`,
  `windowfav03flips=0`, strict 0, 879/879. Phase 2 stock 6/6 PASS (Kino,
  Pentagon, Cosmodrome, Coast, Temple, Moon). Four-map 8-min window gate PASS
  on `DBDC0FCC` (Nacht/Verruckt/SNN/Der Riese); the final build carries an SNN
  window smoke, not a re-run of that gate.
  Fixes this cycle: narrow breach lock, dog livelock, Cosmodrome spawn settle
  (`ed481f1`), Moon move unstick (`d1a1814`), client pose/root hash (`f79fc52`),
  forced monkeys (`b10e67b`), and monkey-probe compile split (`f9205cb`:
  `_shots.gsc` no longer references Ascension's `_zombiemode_ai_monkey`; the probe
  is in `_monkeys.gsc`, cosmodrome-only). Coast has one intentional breach-lock
  timeout on e=653 George Romero (scripted boss emerge), not a normal-zombie
  window breach.
  Evidence `%TEMP%\opencode\t79\finalbuild4-20261208-205250\`; write-up
  `docs/task79-final-stock-validation.md`.
  HELD: Windows/Linux dedicated 11-map matrix; 10p god dog cells (owner manual
  spread). SKIPPED: Zombietron. OPEN: per-map distribution (Verruckt/SNN/Der
  Riese; Pentagon p5/p8/p9/p10; Cosmodrome p4/p8/p10; Coast p7/p10; Temple
  p6/p8/p9/p10). The unkillable-zombie report remains unconfirmed; no damage
  change.

- Updated: 2026-12-07, **Task 78 DONE on branch `69-70-dedicated-server` (not
  pushed)** - Linux dedicated CPU overload fixed. 3-minute in-world A/B/C with
  ten headed Coast clients: Windows stock 0.113/0.112 cores, Windows dedicated
  0.454 -> 0.178, **Linux 2.468 -> 0.297** (per-thread before
  `0.94|0.93|0.48|0.17`, after no thread > 0.31); Linux in-world ping 999 (100%)
  -> 26-42 ms, host 57.6 -> ~26%, log 7.46 -> 0.59 MB/min. Root causes: Linux
  `PulseEvent` was `SetEvent` (manual-reset `jqNewJobAdded` never reset, two
  `jqWorkerSleep` workers spun) + 1 ms fallback (now 15 ms, Windows timer tick);
  the dedicated target missed five renderer/client dvars so map init died and
  `_vehicle.gsc` threw 184,057 times/3 min (92 MB). Both server exes and the
  Linux ELF rebuilt (`3b87c72-dirty 2026-12-07T09:19:07Z`). Full 20-minute
  ten-headed Linux acceptance PASS (`linux20b`: lobby 126 s, 20.0 min, 0
  deaths/Com_ERROR/asserts, exit 0, ping 26-43 ms, 0 rows at 999, RSS
  432.5/434.2 MB, 13.1 MB log); first attempt `linux20` lost god to three
  external `/god` toggles and died once (CPU/ping clean). Evidence
  `%TEMP%\opencode\t78\{before,after,accept}\`, write-up
  `docs/task78-linux-cpu-overload.md`. Next: push/merge the branch; task 73 can
  run its remaining two 20-minute Linux runs on this build.

- Updated: 2026-12-07, **Task 74 DONE (3/3 PASS, HEADED) on branch
  `69-70-dedicated-server` (not pushed)** - resumed after tasks 76/77 and 75
  fixed the death path and rebuilt both exes (`41cd6f3-dirty
  2026-12-07T04:34:25Z`, title `Build 2026-12-07 05:34:25`). Three 20-minute
  PASSes: run 2 (2026-12-06), run 4 (kill path) and run 5 (plain) on the final
  build. Run 4: ten headed `/god` clients plus the server-side test client
  (`bo1_headless 1`, `bo1_testclient 1/fight/knife bowie_knife_zm/firerange 80/
  god 1`, `sv_maxclients 11`) joined at in-world t=489 s and killed **340
  zombies** (`bo1_deadactor`, `ch_dazed_*_death`, anim time advancing, gravity
  800); 0 player deaths/`Com_ERROR`/asserts, 0 client crashes/asserts, exit 0,
  300 `PrintWindow` shots in `%TEMP%\opencode\t74\run4\zombie_coast\shots\`.
  Run 5: plain 20 min, 0 deaths/`Com_ERROR`/asserts, exit 0. Server and client
  `generic_human` are both **957** nodes. The task-72 client `_zombiemode.csc`
  crash did not reproduce. Historical run 1 (dedicated `Vec2NormalizeTo` NaN
  flood, fixed `dc475f6`) and run 3 (death-path `0xC0000005`, fixed by task
  76/77) are kept as before/after evidence. New harness options
  `-KillAtSec/-ShotClient/-ShotEverySec/-ShotCount/-ShotDelaySec` and the
  `Split-Path` dedicated-mode regression fix. Evidence
  `%TEMP%\opencode\t74\run1..run5\`, write-up `docs/task74-coast-windows.md`;
  results `build\run\soak\results-coast-windows-headed.txt`. Next: push/merge
  the branch.

- Updated: 2026-12-07, **Task 75 DONE (3/3 PASS, HEADED) on branch
  `69-70-dedicated-server` (not pushed)** - `zombie_coast` against the **stock**
  `build-dist\Release\BO1Zombies.exe +set dedicated 1` server with ten headed visible
  `/god` clients. Three 20-minute runs: lobbies 130/130/130 s, 10/10 windows and
  `bo1_god: client N on` lines, 0 deaths/`Com_ERROR`/asserts, server exit 0, RSS
  507-607 MB; stock/server `generic_human` 957 = client 957 (task-76 seed active).
  New `-StockServer` mode in `tools\soak10-headed.ps1`: engine log
  `<home>\main\console_mp.log`, `status`/`dvardump`/`quit` via `WM_CHAR` to the Task 68
  console (the stock exe has no `BO1_DEDICATED` stdin pipe), hidden console,
  `+set g_inactivity 0`. The death check found a new server crash: `0xC0000005` at
  `0x004DFFDA` (`BG_Player_DoControllersSetup+0x5A`) after 50 `bo1_deadactor` lines,
  because `SV_UpdateBots` ran outside `ClientThink`'s `bgs` scope (`EDX=0`, read at
  `0x1C`) when a test-client trace hit a player. Fixed with a scoped
  `bgs = &level_bgs` in `SV_UpdateBots`; both exes rebuilt (`41cd6f3-dirty
  2026-12-07T04:34:25Z`). Post-fix death run exit 0/35 deaths/0 asserts; listen-host
  watchkill JPGs show the body flat on the floor; post-fix 5-min 10-player run PASS.
  Evidence `%TEMP%\opencode\t75\`; write-up `docs/task75-coast-stock.md`. Next: push
  and merge the branch; task 74 can be rerun on the rebuilt dedicated if desired.

- Updated: 2026-12-06, **Task 74 HELD (1/3 PASS) on branch
  `69-70-dedicated-server` (not pushed)** - `zombie_coast` on the **Windows**
  dedicated server with ten headed visible clients. Run 1 (pre-fix) FAILed on a
  dedicated NaN assert flood (39,988 -> 498,807 asserts) caused by an empty
  `Vec2NormalizeTo` stub in `src/dedicated/dedicated_stubs.cpp` used by the
  server AI player push (`actor_mp.cpp`); the real pure-math body is now in
  place and the dedicated was rebuilt (`67b0cb0-dirty 2026-12-06T22:10:16Z`).
  Run 2 PASSed: lobby 131 s, 20.0 in-world minutes, 10/10 windows, ten god-on
  lines, 0 deaths/`Com_ERROR`/asserts, 0 client crashes/asserts, RSS
  436.3/439.1 MB, exit 0 (`build\run\soak\results-coast-windows-headed.txt`).
  Run 3 FAILed when the owner took a client and knifed a zombie: on the first
  real zombie death the dedicated exited `0xC0000005` at `0x004485F9`
  (`bo1zombies_dedicated.exe+0x485F9`, exit 3), emergency log
  `run3\server-bo1_emergency.log`, no WER/dump. That death-path crash is task
  77; no task-74 code change for it and no further 20-minute run. Exact
  exe/PDB in `%TEMP%\opencode\t74\run3\exe\`; evidence
  `%TEMP%\opencode\t74\run1|run2|run3\`; write-up
  `docs/task74-coast-windows.md`. The task-72 client `_zombiemode.csc`/VM
  crash did not reproduce. Task 74 is not accepted until task 77 lands and the
  remaining runs are clean; task 75 is not started.

- Updated: 2026-12-06, **Task 73 DONE (3/3 PASS, HEADED) on branch
  `69-70-dedicated-server` (not pushed)** - `zombie_coast` on the Linux WSL
  dedicated server with ten **headed visible** `BO1Zombies` windows on the
  owner's desktop (640x480, `nosnd`, `com_maxfps 12`, `SendInput` `/god` typed
  in each real console). Three 20-in-world-minute runs: lobbies 195/198/198 s,
  10/10 window lines and `bo1_god: client N on` lines, 0 deaths, 0
  `Com_ERROR`, 0 server asserts, client crashes/asserts 0, RSS 432-434 MB,
  server exit 0 (`run1`, `run2d`, `run3`). The first run-2 attempt FAILed
  because the default task8 20 s join window started round 1 with the first
  five clients (two entered last stand); fixed with the task8shots strict gate
  (`+set bo1_strict_wait 1`, `bo1_roundminplayers` 11 after map load and 10
  after all ten god lines; `task8_strict_wait` waits at `n=10/11`). The task-72
  Coast client crash did not reproduce in any run. New
  `tools\soak10-headed.ps1` (reusable `-Platform windows|linux`, `-ServerExe`,
  `-ServerExtra`, `-Minutes`, `-Players`; tasks 74/75 must use the headed path).
  Evidence `%TEMP%\opencode\t73\headed\run1|run2d|run3\`, results
  `build\run\soak\results-coast-linux-headed.txt` (3 PASS + the kept first
  run-2 FAIL), write-up `docs/task73-coast-linux.md`. Ten headed clients fit:
  11,857 MB client RSS, 73% CPU, WSL server 444 MB (Ryzen 5 3600, 80 GB RAM,
  RTX 3090).

- Updated: 2026-12-06, **Task 72 DONE (21/22 PASS; `windows/zombie_coast` hard-blocked) on
  branch `69-70-dedicated-server` (not pushed)** - ten-player soak + NaN assert audit.
  The matrix finished: 21 of 22 map/platform rows are real 20-minute PASSes with 10 god-mode
  players, 0 deaths, 0 `Com_ERROR`, 0 asserts, clean server exit; both pentagon rows pass
  (`round=1`, zombies 9, zt 1). The one FAIL is a pre-existing client-side script/VM crash:
  at 733 s `clientscripts/_zombiemode.csc` lines 1244/1246/1249/1251/1297 pass script objects
  to `playfx`/`playsound` (`cannot cast object to bool/string`, `type object is not an int`),
  the exception cleanup trips `cscr_variable.cpp(1608)/(3032)` asserts and client 3 exits
  0xC0000005 at `0x006B1DF9`; the dedicated server stays healthy (10 players, 0 asserts,
  round=1, zombies 9). Evidence:
  `%TEMP%\opencode\t72\windows\zombie_coast\client03-a1-stdout.log`,
  `build\run\soak\zombie_coast\3\main\bo1_emergency.log`. Fixes: pentagon frees 175 live
  `noclass` entities at the 1022 limit (`G_FreeNoClassEntities`, retail 10-bit protocol);
  client pools grow to `begin=0x10000` / `0x17FFFE` with `bo1_mod_scriptvars 2` (moved the
  Coast client exit 610 s -> 733 s); `dvardump task8_zombies` + `task8_probe_ms 250` metrics;
  real `ConvertQuatToMat` (Linux 0 asserts). Results `build\run\soak\results-clean.txt`;
  report `docs/task72-10-player-soak.md`. Branch `69-70-dedicated-server`; base task 71
  `a1d8975`. Next: no task-72 work; the Coast client script bug is a separate follow-up.

- Updated: 2026-12-04, **Issue #23 DONE on branch `23-crash-upload-r2` (committed, not merged)** -
  Task 67 adds crash report upload through a Cloudflare Worker into R2. The local zip is named
  after its report folder. The headed client asks Yes/No and shows a painted progress window;
  dedicated and headless upload automatically; `test_crash` never uploads; the ceiling is 20 MB.
  The Worker stores `YYYY/MM/DD/<name>.zip`, keeps the bucket under 1 GB by deleting the oldest
  object, and returns 200 for a same-size duplicate. R2 lifecycle deletes every object after 30
  days. A failed upload leaves a retry marker outside the report folder and the next two launches
  retry. Build green; Worker checks 6/6; headless assert `http 201`; headed Yes `201`; headed No
  no upload; the retry uploaded two markers. Base `aa41a8e`. See
  `docs/task67-crash-upload-cloudflare.md` and `crashserver/README.md`.

- Updated: 2026-12-03, **Issue #11 DONE (headed load nvd3dum wedge, one commit on `main`, not pushed)** -
  the remaining headed join stall is the driver `Present` wait, not a game lock: Frida on a fixed-build
  stall with the old switches shows the render thread in `RB_SwapBuffers <- RB_EndFrame <-
  R_IssueRenderCommands <- SCR_UpdateScreen <- RB_RenderThread`, the main thread in `RB_Resource_Flush <-
  DB_EnumXAssets <- CG_Init <- CL_InitCGame`, and ten `nvd3dum` helper threads in `+0x14fb102/+0x14d0a59/
  +0x16123d4`. Fix: `bo1_remote_render` default 1->0 (no draw/present during a load; the last frame is the
  static loading art), `bo1_loading_video` 1->0, new `bo1_defer_stream2` 1 (stream2 create+zero on the
  render thread in `R_VertexStream2_ProcessPending` at the top of `RB_Resource_Update_Internal`), and
  `sys_cmdline` 1024->8192 (the 1155-character harness line cut `+connect`; that was the profile-loop
  no-connect failure, not the stall). Repro on `b2cba54`: 4 stalls in 5 headed two-client loads (`t11-q1`,
  `r2`, `r3`, `r4`; endings `vertex stream 2: needs 150620 bytes` / `headicon_american`). Fixed:
  `t11-f1..f10` 10/10 `both=loaded hold=60s ok`, both `Responding`, no real `EXE_TIMEDOUT` (`EXE_TIMEDOUT`
  only as a `localize` asset line), `CL_InitCGame` 12.8-13.2 s, every client log has both `bo1_stream2`
  lines; the same build with `bo1_remote_render 1` still stalls (`t11-fix2`). Headless `-Client` 3/3 fix +
  3/3 control exit 0, `CL_InitCGame` 6.57-6.58 s, shots 106.6-106.9 KB, 0 `nvd3dum` in the 20 s
  `-ThreadDumpMs`; dedicated 3/3 exit 0. Release `build-dist\Release\BO1Zombies.exe` 11,399,680 B SHA-256
  `A8AD33B9...F1B2C56`, banner `b2cba54-dirty 2026-12-03T12:28:00Z` (dirty is the owner's `.gitignore` plus
  untracked `todos/`/`dev/bugs/`); `dist\game` staged with the same exe. Write-up
  `docs/bug-headed-client-load-nvd3dum.md`; logs `%TEMP%\opencode\t11\*`, `%TEMP%\opencode\t6-run\t11-*`,
  `build\run\t11-*`. Limits: static loading screen (no video/animation); the root cause is still the NVIDIA
  UMD; driver still 610.88, so the driver report / threaded-optimization / DXVK checks remain.
- Previous: 2026-11-30, **Task 51 DONE (one commit on `main`, cherry-picked from `e873a4a`)** - INTZ depth buffer enabled on
  modern GPUs plus a headed FPS A/B. Diagnosis on the RTX 3090 / 32.0.16.1088: INTZ
  `CheckDeviceFormat` `0x00000000`, RESZ `CheckDeviceFormat` `0x8876086A` (D3DERR_NOTAVAILABLE),
  `CreateTexture(INTZ, D3DUSAGE_DEPTHSTENCIL)` `0x00000000` (and usable as a depth-stencil surface);
  only the RESZ gate failed. `R_InitIntZRenderTarget_PC()` now requires INTZ `CheckDeviceFormat` +
  `CreateTexture` and only logs RESZ; one permanent `bo1_intz:` line (vendor/device/driver, both
  HRESULTs, create, path, size) plus a `disabled by r_allow_intz 0` line for the control. Source diff
  is `src/gfx_d3d/r_rendertarget.cpp` only; no consumer edits, no NVAPI. Fresh `build-t51` Release,
  exe 11,398,144 B SHA-256 `BEDBE9D3...D8D9FD`, banner `db02b7a-dirty 2026-11-30T14:14:49Z`. Smoke
  (800x600 temple): `INTZ format supported`, 0 missing `TECHNIQUE_BUILD_FLOAT_Z`, `/god` echo + h=100,
  exit 0; `r_allow_intz 0` reproduces float Z (18 warnings). A/B (300 s idle, `r_vsync 0`,
  `g_knockback 0`, `sv_pausable 0`, same exe): +15.3% (temple 4K), +11.7% (temple 1080p), +16.3%
  (coast 4K), GPU p50 -15.6...-19.6%; coast 1080p INTZ cell noisy (scene drift), not evidence.
  Write-up `docs/task51-intz-modern-gpu.md`; logs
  `build\run\task51-*`, `build\run\t51ab4\*`, `build\run\t51ab5\*`, `%TEMP%\opencode\intz-ab\*`.
- Previous: 2026-11-30, **Task 41 DONE (refreshed on `db02b7a`, one commit on its branch)** -
  warning-free Release build plus `/god` late-join soak. Fresh `build-t41-final` (x86 VS 2022,
  `UseEnv=true`, DXSDK, real git): **0** warning lines, 1254 TUs, exit 0; exe 11,397,632 B,
  SHA-256 `5336A374...61B9`, banner `BO1 faf8ab8-dirty 2026-11-30T13:43:56Z Release Win32`,
  `dist\game\version.txt` `faf8ab8...-dirty`. Two new MSVC warning codes C4717/C4715 were added to
  `MSVC_WARNING_DISABLES`; no `src/` edit (`git diff main -- src/` empty). Soak A (spec
  sequence, 800x600, `bo1_expectedplayers 1`): `/god` echo, headless joiner `CL_InitCGame
  13.93 s` / `CA_ACTIVE`, host `task8_probe n=2` then 180 s at host e=0 **24/24 h=100 al=1**,
  0 damage / `Com_ERROR` / assert, no new crash folder, both exit 0; JPGs
  `docs/shots/task41-god-soak-20261130-final-*`. `start_of_round n=2` does not occur with
  expected players 1 (Task 56 mode 0 spectates); supplementary B with expected players 2
  produced it. HTA smoke on the staged exe reaches map + join `CL_InitCGame 8.46 s` but the
  known one-client `CS_ACTIVE` stall remains (Task 64/65). Branch
  `task41-warning-free-build-and-god-soak`, not merged; pushed to
  `origin/task41-warning-free-build-and-god-soak`. Write-up
  `docs/task41-warning-free-build-and-god-soak.md`; logs `%TEMP%\opencode\t41-*`.
- Previous: 2026-11-30, **Task 65 DONE (verification only, one commit)** - the
  reported listen-host `cg_snapshot_mp.cpp(1210) ci->attachedVehEntNum != 0`
  assert did **not** fire on `902c99f`. Four headed Mode B runs on
  `zombie_cod5_prototype` in round 2 (`t65-reproA1..A3`, `t65-reproB3`) plus
  `/map_restart` reconnects (`t65-reproB1/B2`) produced no assert text and no
  new crash folder; A1 and B3 reached **9/9** `CS_ACTIVE`, all active joiners
  spawned (`task8_probe n=10/9 rn=2 ss=playing`), host alive. `ClientConnect` was
  not changed; the cgame assert stays. A2/A3 were 8/9 because one client
  completed `CL_InitCGame` (equal Task 64 checksums, `refilled 0`) and stalled in
  `LOADING... clients` (`headicon_american` / `Unlock_Bink_textures2: LockRect
  failed`), then the host dropped it at state 4 after `sv_timeout 240` with
  `EXE_TIMEDOUT`; that is the known one-client load stall, not the assert. Why
  the 1500 ms hold is not a zero window: `G_RunFrame` -> `ClientEndFrame` ->
  `G_UpdateClientInfo` writes 1023 on the first frame after `ClientConnect`
  (`g_main_mp.cpp:3567-3609`, `g_active_mp.cpp:2535`, `:2404-2408`). Separate
  open issue: `/map_restart` with all nine loaded was unresponsive ~11 s and
  recovered (known map re-init); with one client still loading it stayed
  unresponsive >113 s (B1 `(brak odpowiedzi)` screenshot) and B2 was killed after
  ~22 min; no host stack yet. B3 j9 full dump
  `%TEMP%\opencode\t65-hung-b3-j9-20261130-135828.dmp` (cdb could not unwind
  WOW64 guest stacks). First build `AB01831E...F98A6DF` (banner 12:02:35),
  rebuild after the owner deleted `build/` `207CC790...A1D7F9` (banner 13:45:59).
  Write-up `docs/task65-attachedveh-assert.md`, spec
  `dev/tasks/task65-attachedveh-assert/task65-attachedveh-assert.md`, exact
  timeout lines `docs/task65-timeout-lines.txt`, B1/B2 evidence
  `docs/task65-reproB1-host-tail.txt`, `docs/task65-reproB2-run.txt`, JPGs
  `docs/shots/task65-*.jpg`; logs `%TEMP%\opencode\t65-*`. `main`, not pushed.
- Previous: 2026-11-30, **Task 64 DONE (constant config-string table loaded after the map
  fastfile, one commit)** - `CL_ParseGamestate` loaded/validated the server's constant
  table before `CL_InitCGame` reached `Com_LoadLevelFastFiles`, so the joining client
  installed the database's default stringtable; a non-empty table (the MP maps;
  `mp_array` `rows=1243`) then mismatched the server (control `t64-ctl4`, Task 63 exe:
  client 685916579 vs server -626359222, `Com_ERROR: EXE_CONFIGSTRINGMISMATCH`; the
  zombie maps' tables are empty `rows=0`, which is why their joins matched by name).
  The gamestate now stores mapname/gametype/server checksum and clears the table;
  `CL_InitCGame` calls `CL_ApplyDeferredGamestateConstantConfigStrings` after the map
  load, validates the checksum and refills every omitted constant from the real table
  before `CG_Init` (byte 0 kept 0, 0x10000 cap re-checked, `CL_ParseMapCenter` re-run;
  demos keep the immediate path). New `bo1_ccs:` lines record map/state/checksum,
  resolved table name/rows/checksum and refill counts. Fixed `t64-fix6` (headed
  `+devmap mp_array` + headed boot `+connect`): table `rows=1243 cols=2` -626359222,
  `deferred checksums client=-626359222 server=-626359222`,
  `refilled 775 ... kept 481 dataCount=28455`, host `CS_ACTIVE for Task64Guest`,
  `CL_InitCGame 22.76 s`; CREATE MATCH `zombie_theater` `t64-fix7`: rows=0 -615138843,
  `refilled 0 ... kept 884`, `CS_ACTIVE`, `CL_InitCGame 8.83 s`, world JPG
  `docs/shots/task64-fixed-join-theater.jpg`; HTA dedicated pentagon `t64-hta`:
  -1584606261 both sides, `CL_InitCGame 8.36 s`, no mismatch (known HTA `CS_ACTIVE`
  stall unchanged). Release `dist\game` SHA256
  `36632B24161F24F628AF877E356FA47497677458F8948E7608FA7D8EB342D2CF`, `version.txt`
  `a062766...-dirty`, build `2026-11-30T10:36:09.3+00:00`. No new crash folder from the
  final build; the two intermediate reports (`20261130-110346` `cm.mapEnts` preload
  reuse, `20261130-111832` `stringData[0]` first refill) are kept and explained in
  `docs/task64-configstring-mismatch.md`. Limits: zombie tables are empty so the visible
  fix is on non-empty (MP/rotation) tables; the mp_array client stops at CHOOSE A TEAM;
  a mismatch now reports after the map load; the HTA stall and the `techrope_global_black`
  material warning remain. Write-up `docs/task64-configstring-mismatch.md`; logs
  `%TEMP%\opencode\t64-*`, runs `build\run\t64-*`. `main`, not pushed.
- Previous: 2026-11-30, **Task 63 DONE (GSC player scans see slot 10, one commit)** -
  `getplayers()`, `getnumconnectedplayers()`, `getnumexpectedplayers()` and the
  last-stand count looped `i < sv_maxclients` (10), so a tenth client admitted by the
  dedicated demo path on slot 10 was accepted and `CS_ACTIVE` but invisible to scripts:
  control `t63-ctl1` (Task 62 exe `BA9A4E87...EA6EAA`, `demo_usefilesystem 1
  demo_enabled 1`) logged `SV_DirectConnect: 10`, `bo1_slots join slot=10 state=3
  name='Player 10'`, then `task8_spawn n=9`, `task8_join_window expired ... n=9/10
  flag=0` and `start_of_round n=9`; `Timing out client #10 ... state was 5` proves it
  was active while omitted. All six loops now use `level.maxclients`
  (`com_maxclients` 32) in `src/game_sp/g_scr_sp_players.cpp` and
  `src/game_sp/g_sp_player_state.cpp`; filters/branches unchanged, no
  `sv_maxclients 11`, no `bIsDemoClient` filter (slot 0 was already scanned). New
  change-only `bo1_getplayers n=... max=... sv_maxclients=...`,
  `bo1_getnumconnected n=... max=...` and per-decision `bo1_laststand active=...
  standing=... max=...`. Release `dist\game` SHA256
  `B21A0ABAFAC85A39DD11D479188CF89808C2F825937F9073E23EB925638D5749`, `version.txt`
  `f384dee...-dirty`, build `2026-11-30T08:49:43.3+00:00`. Fixed `t63-fix1`:
  `bo1_getplayers n=10 max=32 sv_maxclients=10`, `bo1_getnumconnected n=10`,
  `task8_join_window closed ... n=10/10 flag=1` at t=49450, `task8_spawn n=10 ...
  s9=Player 10 e=10`, `start_of_round t=59650 n=10`, probes at t=52050/54050/56050
  all ten `h=100 ss=playing`, `bo1_laststand active=10 ... max=32`, no timeouts.
  Mode B `t63-mb3` CREATE MATCH listen host + 9 joiners (`sv_maxclients 10`, slots
  0..9): `task8_strict_wait close reason=full n=10/10`, `start_of_round n=10`, probes
  all ten playing. HTA `t63-hta2`: dedicated `zombie_pentagon`, join
  `SV_DirectConnect: 1`, `CL_InitCGame 9.29 s`, host saw `CS_CONNECTED ->
  CS_CLIENTLOADING`, no `CS_ACTIVE` in 120 s (known stall), `launcher_server.json`
  restored. No new `Com_ERROR`/assert/crash folder. Write-up
  `docs/task63-getplayers-off-by-one.md`; JPGs `docs/shots/task63-fixed-10p-*.jpg`;
  logs `%TEMP%\opencode\t63-{ctl1,fix1,mb3,hta2}-*`, runs `build\run\t63-*`. Limits:
  control lost Player 1 (load timeout, relaunched) and Player 10 after round start;
  last-stand "tenth is last standing" not forced; Mode B used the extended Task 60
  harness (per-PID focus + front-end wait). `main`, not pushed.
- Previous: 2026-11-30, **Task 62 DONE (game-over R restart black screen, one commit)** -
  after R the `fast_restart` keeps every client, but the restarted level re-opened the
  join window: `task8_spawn` runs inside `G_InitGame` before `SV_ReconnectClients` (n=0 at
  arm on both a fresh server and the restart; the group appears at the first 50 ms poll)
  and retail `all_players_connected()` never matches 9 against the launcher's
  `bo1_expectedplayers 1`, so `bo1_join_freeze_ms 120000` parked every client in the
  pre-round spectator/black state. `G_InitGame` now publishes `bo1_level_restart` (1 only
  for `SV_RestartGameProgs`); `task8_spawn` waits for the reconnected batch, logs
  `task8_join_window restart t=... n=.../... expected_kept=... skipped=1`, raises
  `all_players_connected` once and skips the strict/join-window wait. Release `dist\game`
  SHA256 `BA9A4E8715488E5F27B6B924FA02E01FD83E875735592246F567590F16EA6EAA`, `version.txt`
  `d646acc...-dirty`. Control (Task 61 exe `DDEF4AB6...`, 120000, 6 clients) matched the
  owner: `task8_join_window open t=499200 n=6/1 freeze_ms=120000`, probes
  `ss=spectator h=0 o=(0,0,8.125)`, `expired t=619200`, `start_of_round t=629450 n=6`
  (121 s after R), black JPG `task62-control-black.jpg`. Fixed `t62-fix1`:
  `restart t=293950 n=7/1 ... skipped=1`, `start_of_round t=304200 rn=1 n=7 unfrozen=7`,
  probes `h=100 ss=playing`, world JPG `task62-fixed-post-restart.jpg`. A/B 20000 ms
  (`t62-fix20`) and non-dedicated CREATE MATCH host + 5 (`t62-mb`) both
  `restart ... skipped=1` + `start_of_round n=7`/`n=6`; fresh join unchanged
  (`open n=1/1` -> `closed flag=1`, `bo1_expectedplayers` stays 1); HTA host/join booted
  (`bo1_level_restart "0"`, `CL_InitCGame 6.37 s`, round 1 playing; the host still does
  not log the `CS_CLIENTLOADING to CS_ACTIVE` string); no `Com_ERROR`/assert/new crash.
  Write-up `docs/task62-black-screen-restart.md`; logs `%TEMP%\opencode\t62-*`, runs
  `build\run\t62-*`. Limits: the known client-load stall cost 1-2 clients per run (groups
  6-7, not the owner's 9); the restarted level takes ~10 s to `start_of_round` (map
  re-init hitch); `bo1_restart_full 1` still takes the normal window; the pre-existing
  `_gameskill.gsc(577)` `difficulty_func` client Error dialog (Task 54/55 class) also
  shows on the non-dedicated host, not a Task 62 regression. `main`, not pushed.
- Previous: 2026-11-30, **Task 61 DONE (connecting-player gate, one commit)** - a client
  below `CS_ACTIVE` was still on its `MENU_INTEL LOADING...` screen while the server had
  already spawned its body: the retail `Callback_PlayerConnect` defers `kbcoop`
  `spawn_client` to `begin` (`ClientBegin`), and `CL_FirstSnapshot` arms a 500 ms black
  hold + 750 ms fade, so the body was linked and damageable during that ~1.25 s reveal.
  `spawn_client` now logs `kbcoop_join_wait/begin/spawn`, waits for `begin` when the client
  is not yet `CON_CONNECTED`, then holds every path `bo1_join_reveal_ms` (default 1500 ms)
  before the normal/spectator/immediate branch, so no `ClientSpawn` exists during load or
  the fade. Snapshot rows below `CS_ACTIVE` carry the 10-bit `PING_BITS` sentinel 1023
  (`-1` would be truncated) and `attachedVehEntNum 1023`; cgame maps 1023 to -1 and the
  Tab board draws `CONN`. Release `dist\game` SHA256 `DDEF4AB6...B7E1F1`, `version.txt`
  `cd70545...-dirty`. Control Task-60 exe (`t61-probe2b`): joiner `ss=playing h=100` at
  CS_ACTIVE+100 ms while its own window was `MENU_INTEL LOADING...`, board 999
  (`task61-control-999.jpg`). Fixed (`t61-fix1`): `kbcoop_join_spawn` exactly 1500 ms after
  begin, `ss=spectator h=0` until then, board `CONN` then 21-26
  (`task61-fixed-conn.jpg`, `task61-fixed-ping.jpg`); mode 0 still
  `path=spectator`; 10-player dedicated `start_of_round n=10` + `task8_probe t=70050 n=10`
  all playing; Mode B CREATE MATCH + 1 joiner CONN -> 26 (`task61-modeb-*.jpg`); item 9
  repro (listen + 9 joiners together) no `cg_snapshot_mp`/`attachedVehEntNum` assert; HTA
  host/join booted and connected (`CL_InitCGame 6.51 s`, known never-`CS_ACTIVE` stall);
  no `Com_ERROR`/new crash. Write-up `docs/task61-connecting-player-gate.md`; logs
  `%TEMP%\opencode\t61-{probe2b,fix1,mode0,10p,mb-obs4,mb-repro}-*.log`, runs
  `build\run\t61-*`. Limits: the joining body is not in the observing client's view (the
  immediate spawn picks a struct 191-198 units away behind the start-room geometry), so
  the body evidence is the server `ss`/`h` timeline + the joining client's loading frame;
  the reveal is a 1500 ms constant tied to `CL_FirstSnapshot` (override
  `bo1_join_reveal_ms`); the general `ClientConnect`/`sess.cs` zeroing root cause is item
  65; the HTA join stall is unchanged. `main`, not pushed.
- Previous: 2026-11-30, **Task 60 DONE (listen slot policy, one commit)** -
  a 10-slot listen host with `demo_enabled 1` on an HTA-style `+devmap` host
  put the host on slot 1 and joiners on 2..10; the ninth joiner was admitted but
  slot 10 is outside `getplayers()`/`getnumconnectedplayers()` (`i <
  sv_maxclients`), so the round never started (`task8_probe2 n=9`, all
  spectators). `SV_DirectConnect` now gives listen servers player slots
  `0..sv_maxclients-1` (host slot 0, remote joiners 1..9) and no longer widens
  the range on `Demo_IsEnabled()`; the dedicated branch is unchanged. Release
  `dist\game` rebuilt with `dist\_COMPILE_RELEASE.bat`, exe SHA256
  `E4C46F6D...60A9BE`, `version.txt` `adf3293...-dirty`. Final runs: CREATE
  MATCH Mode B demo 1 and demo 0 (host 0, joiners 1..9, `task8_probe2 n=10`,
  `start_of_round n=10`; JPGs `docs/shots/task60-modeb-demo1.jpg`,
  `task60-modeb-demo0.jpg`), HTA-style `+devmap` demo 1 with
  `Demo_IsEnabled=1` (same slots, `n=10`, was host 1 / 2..10 / n=9 before),
  dedicated control 10 joiners on slots 0..9 with ten `status` rows. A tenth
  listen joiner was not admitted (`n=10/10`, no slot 10). New permanent
  `bo1_slots` diagnostic at map load and each join. HTA host/join smoke booted
  and connected (`CL_InitCGame 6.45 s`, known not-`CS_ACTIVE` client-load
  stall); no final-run crash. Write-up `docs/task60-listen-server-slots.md`;
  logs `%TEMP%\opencode\t60-final-*-host.log`, `t60-base-dev-d1-host.log`, runs
  `build\run\t60-*`. Limits: listen-host demo **recording** loses slot 0 to the
  host (`SV_AddDemoClient` stops recording; dedicated recording unchanged);
  two interim runs hit the separate `attachedVehEntNum` assert while loading.
  `main`, not pushed.
- Previous: 2026-11-30, **Task 59 DONE (spectator own ping, one commit)** - the
  spectator's own scoreboard row showed the observed player's ping: the
  spectator spawn's final `BG_PlayerStateToEntityState` copied the spectated
  `ps.clientNum` into `ent->s.clientNum` (`SpectatorClientEndFrame` had replaced
  `client->ps`) and `G_UpdateClientInfo` used it for `SV_GetClientPing`. Fixed
  by indexing `G_UpdateClientInfo` by `ent - g_entities` and restoring
  `ent->s.clientNum = index` after the spawn conversion; inert `bo1_pingdbg`
  logs the server slot/ps/spec/sess/svPing/cs.ping and the cgame board rows.
  Release `dist\game` rebuilt with `dist\_COMPILE_RELEASE.bat`, exe SHA256
  `B346B3E5...ACFD9`, `version.txt` `5890c01...-dirty`. Mode A `t59-b5` (final
  exe; dedicated, 2 players held alive with god + late spectator, 640x480):
  watching Player 1 own row 20 vs observed 24; watching Player 2 own 22 vs
  observed 24; JPGs `docs/shots/task59-mode-a-watch-p1.jpg`,
  `task59-mode-a-watch-p2.jpg`. Mode B
  `t59-mb4` (CREATE MATCH listen host `zombie_theater`, host spectator slot 0 +
  2 headed joiners): own 14-15 vs observed 21-25, switching changed only the
  observed row; JPGs `docs/shots/task59-mode-b-watch-p3.jpg`,
  `task59-mode-b-watch-p2.jpg`. HTA host booted and the join client reached
  `CL_InitCGame 6.44s` but not `CS_ACTIVE` within 120 s (known client-load
  stall). Write-up `docs/task59-spectator-ping.md`; logs
  `%TEMP%\opencode\t59-{b5,mb4}-*`, `t59-hta3.out.txt`. Limits: loopback pings
  +-3 ms; no pre-fix board JPG (the pre-fix runs left the spectator console
  open, the before evidence is the server `cs.ping`); Mode B joiners kept alive
  with god so the round did not end with the host. `main`, not pushed.
- Previous: 2026-11-30, **Task 58 DONE (option C, GSC-only, one commit)** -
  per-down `_gameskill.gsc:2201` red blocks removed by
  `level.enable_cover_warning = false;` in
  `mods/task8shots/maps/task8shots/_shots.gsc` `main_start()` (logged
  `task8_cover_warning off t=0`). Release `dist\game` exe SHA256
  `BE293533...E3924B`, `version.txt` `79e0fb8...-dirty`; HTA host/join booted
  and the client reached `h=100 ss=playing`. Control `t58-control` 3p: 3
  `_gameskill.gsc:2201` blocks for 3 downs (host lines 14288/14339/14381).
  Fixed `t58-fix-c`/`t58-fix-d`: 0 blocks, same 3 downs, `script runtime
  error` 120 -> 117 (exactly the 3 blocks), `_zombiemode.gsc` 552 refs and
  66+66 stats errors unchanged (out of scope), 0 `Com_ERROR`, no crash; red
  last-stand overlay and `GAME OVER / Downs 1` JPGs tracked. Write-up
  `docs/task58-red-script-errors.md`; logs
  `build\run\task58-{before,after}.log` and
  `%TEMP%\opencode\task58-*-host.log`; JPGs
  `docs/shots/task58-laststand-c1.jpg`,
  `docs/shots/task58-gameover-c3.jpg`. Limit: 3p Nacht only; the fix
  requires `task8shots` (default launchers); `_zombiemode.gsc` stats blocks
  remain by scope. `main`, not pushed.
- Previous: 2026-11-30, **Task 57 DONE (verification-only, headed 10p + round-2)** -
  the owner's 10-player spawn-stack report on `zombie_cod5_prototype` did **not**
  reproduce on HEAD `4fb5b68`; no code change. Release `dist\game` rebuilt
  (`dist\_COMPILE_RELEASE.bat`, exe SHA256 `5B8F9270...30770C`), HTA smoke passed
  (`dist\Server Host.hta` dedicated min 10 booted `Server: zombie_cod5_prototype`;
  `dist\Server Join.hta` client connected and reached `h=100 ss=playing`,
  score 500). Two clean 10p runs `t57-a6`/`t57-a7` (sv_maxclients 11 workaround):
  `task8_spawn ... counts=3/3/2/2 fallbacks=0` at ten distinct z=1.125 origins,
  `task8_spawnchk ... below_z=none`, all ten `h=100 ss=playing` at t=52050 and
  t=98050, `bo1_death 0`, `Com_ERROR 0`, all ten `d/m` 86.9-425.3 after a held W.
  Round-2 path `t57-b2` (2 initial + 8 `task11ded` late joiners, mode 0):
  `start_of_round t=97200 rn=2 n=10`, ten distinct grounded origins at t=98050,
  0 `mod 0 damage`; the nine `bo1_death` are `mod 7` zombie downs at 136-155 s.
  The owner's 8+ `500` rows match the round-2 respawn score feed; several ring
  yaws face nearby walls (cosmetic dark camera close-up) but no stacked/stuck
  body. Write-up `docs/task57-spawn-stack-prototype-10p.md`; logs
  `%TEMP%\opencode\t57-a6-host.log`, `t57-a7-host.log`, `t57-b2-host.log`;
  JPGs `t57-a6-c1/c5-bo1_60000.jpg`, `t57-b2-c2-bo1_120000.jpg`, tracked
  `docs/shots/task57-*.jpg`; HTA smoke `build\run\t57-hta`. Limits: the tenth
  client is `h=0 alive=0` on the placement line while still loading (h=100 at
  the next probe); `sv_maxclients 10` hides the tenth from `getplayers()` (the
  known off-by-one, HTA hardcodes 10); `t57-a5`/`t57-b` hit the pre-existing
  client-load stall and are not accepted runs. `main`, not pushed.
- Previous: 2026-11-29, **Task 56 DONE (headed 2p/10p, dedicated 640x480)** -
  new server dvar `bo1_late_join_mode` (default 0): 0 = the Task 11b spectator
  path, unchanged; 1 = a mid-round joiner is spawned playing at once through the
  same `level.spawnPlayer` call `respawn_between_rounds()` uses. Every connect
  logs `kbcoop_join_mode t= n= mode= path=normal|spectator|immediate`; the
  immediate path logs `kbcoop_join immediate|state|playing|invuln_off`. The
  spawn point is the `initial_spawn_points` struct farthest from the players,
  ring-offset on a grounded 40-unit point when every struct origin is occupied
  (carried by a temporary `script_model` in `spectator_respawn`, restored to the
  map struct after the spawn). >4 players are covered by
  `task8_no_intersection_kill`; 2-4 players get a 3 s engine-invulnerability
  window after `spawned_player`, then it is removed (not god mode). Runs:
  A `t56-a` mode 0 `mode=0 path=spectator`, Player 3 `ss=spectator h=100`, no
  mid-round spawn; B `t56-b4` mode 1 2p + late 3 `mode=1 path=immediate`
  `point=(72, 240, 1.125) gap=197.585`, `ss=playing h=100`, `d/m=263.859` after a
  held W, score 500, no tracker down; C `t56-c5` 9p round 1 + late 10
  `task8_probe2 n=10` all `h=100 ss=playing`, Player 10
  `o=(0, 464, 1.125) gap=36.6606`, no `mod 0 damage`, first `bo1_death` is zombie
  `mod 7` at t=112100; extra `t56-o2` 4p + late 5 (all struct origins occupied)
  `point=(-28.2843, 452.284, 1.125) gap=40` spawned there. 0 `Com_ERROR`; only
  the pre-existing retail `_zombiemode.gsc`/`_gameskill.gsc` script-runtime
  lines. Write-up `docs/task56-late-join-mode.md`; logs `%TEMP%\opencode\t56-*`,
  JPGs `t56-b4-c3-bo1_20000.jpg`, `t56-c5-c10-bo1_40000.jpg`; harness
  (temp) `t54-headed10p.ps1` gained `-LatePlayers/-LateAfterSec/-LateMove`.
  Limits: with `sv_maxclients 10` this port accepts the tenth client as
  `num 10` but `getplayers()` scans only `0..9`, so run C uses
  `sv_maxclients 11` (pre-existing off-by-one, needs its own task); the spec's
  `bo1_join_freeze_ms 5000` cannot give a 9-player round 1 on one machine, so C
  uses 120000 (closed early by the retail flag). `main`, not pushed.
- Previous: 2026-11-29, **Task 55 DONE (headed 2p/10p, dedicated 640x480)** -
  `bo1_expectedplayers` is now a real gate with `bo1_strict_wait 1`: `task8_spawn`
  waits with no window and no timeout for `getplayers().size >=
  bo1_expectedplayers` or the retail `all_players_connected` flag, polls every
  50 ms, never lowers the party and never raises the flag. Admin escapes from the
  dedicated console: `set bo1_expectedplayers <connected count>` (re-read every
  poll) or `set task8_strict_force 1`; `task8_strict_wait_ms > 0` bounds the gate
  and then uses the Task 11b timeout path. New `task8_strict_wait` logs
  arm/wait/close/force/timeout with `t=`, `n=`, `expected=`, `force=`. Default
  `bo1_strict_wait 0` keeps the old window/timeout lines byte for byte (control
  `t55-c0`) and the Task 54 placement is untouched. Runs: A `t55-a2` held at
  `n=2/10` for 90 s with no `start_of_round`; B `t55-b6`
  `close reason=full n=10/10` -> `task8_spawn n=10 counts=3/3/2/2` ->
  `start_of_round rn=1 n=10`, all ten `h=100 ss=playing`; C `t55-c2` console
  `set bo1_expectedplayers 2` -> `close reason=lowered n=2/10` -> round start;
  C2 `t55-c3` `set task8_strict_force 1` -> `force ... force=1` -> round start;
  D `t55-d` `task8_strict_wait_ms 30000` -> `timeout strict_ms=30000` -> round
  start. 0 `Com_ERROR`; only the known retail `_gameskill.gsc:573/578` errors.
  Write-up `docs/task55-strict-wait.md`; logs `%TEMP%\opencode\t55-*-host.log`;
  helpers `%TEMP%\opencode\t55-runb.ps1`, `t55-console.ps1`; `main`, not pushed.
- Previous: 2026-11-29, **Task 54 DONE (headed 10p, dedicated 640x480)** - spawn
  placement is now a balanced pure round-robin (`task8_pick_struct` =
  `task8_wrap(i, nstruct)`): 4p 1/1/1/1, 5p 2/1/1/1, 8p 2/2/2/2, 9p 3/2/2/2,
  10p 3/3/2/2 (was name-keyed 1/3/3/3 with struct 0 idle). Players sharing a
  struct are spread on a 32-unit ring and face outward; each offset point is
  grounded with a temp `script_model` + `placeSpawnpoint()` after a downward
  `BulletTrace` floor check, a blocked point falls back to the struct origin and
  logs `task8_spawnwarn`, and the written z never goes under the grounded struct
  z. New `task8_spawnchk` logs `below_z=`/`unmoved=` 6 s after placement. Two
  consecutive clean headed runs `t54-after7` / `t54-after8`:
  `counts=3/3/2/2 fallbacks=0`, `below_z=none`, all placed players `h=100
  ss=playing` with `d/m` 86.9-425.3, `bo1_death 0`, `Timing out client 0`,
  `Com_ERROR 0`. Write-up `docs/task54-balanced-spawn-placement.md`; logs
  `%TEMP%\opencode\t54-after{7,8}-host.log`, `t54-beforeshot-host.log`; `main`,
  not pushed.
- Previous: 2026-11-29, **10-player round-2 respawn fix (GSC)** - the retail anti-body-stack kill
  (`track_players_intersection_tracker`, 18 units, `dodamage(1000)`, `mod 0 damage 322/363`) is
  now neutralised for >4 players, and the placement `EnableInvulnerability` is removed at
  `start_of_round` in normal play (the soak keeps it; normal play was secretly immune in
  round 1). 10-client headless A/B on
  `zombie_cod5_prototype`: old `_shots.gsc` = 6 last stands at `t=46050`, `late_spawn h=2`;
  fixed = no `bo1_death`, no `task8_hurt`, `h=100`, `invuln_off=9`, 0 script errors. Write-up
  `docs/bug-10p-round2-wounded.md`; logs `%TEMP%\opencode\t52-respawn-{old,fixed}-host.log`;
  `main`, not pushed.
- Previous: 2026-11-29, **Task 47b DONE (headless A/B)** - the owner's "zombie anim is
  STILL" freeze (image `dev/bugs/zombieanim.png`) is the anim-command hash pairing on the
  wire. `SV_SP_WriteAnimCommands` sorted the command array but not the parallel
  `commandAnimHashes` array, so a record could carry another command's animation name
  hash; the client then drove the wrong leaf and the real walk/traverse chain stayed
  under a 0-weight parent group. Fixed by sorting `{command, hash}` pairs together; no
  wire/save change. Broken-build controls `build\run\t52-fight-diag2a/b` reproduced 28
  and 27 client stalls (first at t=224398 ent 857: server stored `walk_v2` at 222250,
  client ring received `traverse_v5`, client `body` weight 0, server chain all 1.0).
  Fixed `t52-fight-diag3a/b` (15 min each, exit 0) have 0 client stalls, 0 server
  stalls and 0 `root_equals_anim` drops; the store-vs-hit audit is 0 of 2768/3911
  unmatched (controls 177/208). The `d20474e` exe smoke `t52-fight-final3`
  (200 s) is clean (0 stalls, 0 root drops); `t52-fight-final2` (same source, 199 s)
  and the earlier 16:14 exe smoke are also clean, and a 5-min soak on the owner's map
  `zombie_cod5_prototype` (`t52-fight-nacht`, exit 0 after 315 s) is 0/0/0 with 0 of
  234 store-vs-hit mismatches. The final commit differs only in docs, so the exe is
  the same source. Write-up
  `docs/task47b-zombie-anim-hash-pairing.md`. This also explains Task 47's open ent 802
  limitation (`walk_attack_v1` finished + `walk_v9` at 0 with no new command). New
  diagnostics under `bo1_animcmd_debug 1`:
  `bo1_animcmd_store`, the `stallleaf`/`chain` dumps (client and listen-host server) and
  the server `bo1_animcmd_svstall` watchdog.
- Previous: 2026-11-28, **Task 48f DONE (headed)** - the online private-match QUIT no longer
  crashes while the main menu loads. `xblive_privatematch 1` survived `CL_Disconnect` and
  `Com_LoadFrontEnd_SP` set `onlinegame 0`; the front-end client then asserted
  `ValidateGameModes` (`com_gamemodes.cpp:52`) while parsing the front-end server's config
  strings. The SP front-end path now calls `Com_GameMode_ResetGameModes()` before
  `map frontend`, so the flag is 0 before the front-end server starts. Headless repro
  `t48f-repro` exit 3 with the assert; `t48f-fix-1` exit 0 with
  `reset stale game mode flags` + `dvar set xblive_privatematch 0`; headed 800x600
  `t48f-headed-quit` reaches the main menu (`docs/shots/task48f-main-menu.png`). Write-up
  `docs/task48f-private-match-quit-frontend-assert.md`.
- Previous: 2026-11-28, **Task 48e DONE (headed)** - host QUIT -> YES now leaves the zombie
  match for the main menu. The host QUIT popup (`popup_coop_host_quit`) YES ran only
  `scriptMenuResponse "endround"`, so Task 48's scoreboard latch kept the host on
  `Host ended game`; `Script_ScriptMenuResponse` now queues `wait 45; disconnect` for
  `endround` from `popup_coop_host_quit` / `_clone`. Normal play and the game-over
  scoreboard both load `maps/frontend.d3dbsp` (`build\run\t48e-final-quit`,
  `t48e-final-gameover`). Normal zombie death still shows `Press R to restart`; a client
  whose host ends the game sees `Host ended game` without the hint and reaches the main
  menu with its own QUIT -> YES (owner-confirmed). Write-up
  `docs/task48e-quit-host-leave-game.md`.
- Previous: 2026-11-28, **Task 48d DONE (headless)** - the ESC menu now stays usable on the
  zombie game-over scoreboard. `CG_SP_DrawIntermission` called `UI_CloseAll` every frame and
  closed the `UIMENU_INGAME` menu opened by `togglemenu`; it now early-returns while that menu
  is active, and the scoreboard/hint return when it closes. Headless forced game over
  `build\run\t48d-esc-hl`: first `togglemenu` opens the menu, `bo1_32000.jpg` shows RESUME
  CARNAGE / SETTINGS / RESTART LEVEL / QUIT, the second call logs `catchers 10 menu 2` (still
  open), then the scoreboard returns. Write-up `docs/task48d-esc-menu-on-gameover.md`.
- Previous: 2026-11-28, **Task 48c DONE** - the `Attempting to save while dead` error menu on a
  direct `devmap` start is gone. `G_f_savegame` now skips (developer-16 log) instead of
  `Scr_Error` when `g_entities[0].health < 1`; the level-start autosave runs at `level.time 1800`
  before the player spawns on that path. Headless `build\run\t48c-savefix`: skip line present,
  no `script runtime error`/`com_errorMessage`, JPGs 12/20/28 s clean. Write-up
  `docs/task48c-autosave-while-dead.md`. The yellow technique lines in the owner screenshots are
  the `developer 1` console tail, not a game error.
- Previous: 2026-11-28, **Task 48b DONE (headless + headed run)** - zombie game over no longer
  fades to black. Root cause: the level script's own fullscreen `black` HUD material (640x480,
  target alpha 255, ~2 s after the intermission starts) is sorted after the `GAME OVER` captions
  and before the scoreboard's second draw, so it hid the world, both captions and the hint; the
  script deletes the two caption elements at the same moment. Fix: skip that one element while
  `pm_type 5` / the Task 48 `M 1` flag, and capture + redraw the two captions every frame. The
  scoreboard and `Press R to restart` path are unchanged. Headless `build\run\t52-fade-fix2`:
  screen stable from 90 s to 180 s, `bo1_gameover: suppressed script fullscreen black HUD
  element`, exit 0, no crash, 0 crashdumps. Write-up `docs/task48b-gameover-blackout.md`;
  JPGs `docs/shots/task48b-*.jpg`. `todos/findings.md` stays an untracked owner file.
- Previous: 2026-11-28, **Task 48 DONE** (game-over scoreboard, delayed `Press R to restart`
  hint, R server-authoritative, same-map `fast_restart`, no `mp_array`; dedicated late joiner
  covered). One commit on `main`, **not pushed**. Full write-up
  `docs/task48-gameover-r-restart.md`; JPGs `docs/shots/task48-*.jpg`, logs
  `build\run\task48-*`. `todos/findings.md` is still an untracked owner file (not staged).
- Previous: 2026-11-28, **Task 49 DONE** (`MENU_INTEL` header pinned, loading background/gap fixed).
  Commit made on `main`, **not pushed** (owner-away policy; the QUIT -> main-menu item is
  still open on the known Task 48 `mp_array` path). Task 47 remains DONE for its two proven
  command-loss defects; the owner's exact "zombie anim is STILL" freeze is now Task 47b
  (wire hash pairing, fixed 2026-11-29).
- Repo: `C:\dev\projects\github\bo1zm10`. Task 47 touched
  `src/cgame_mp/cg_anim_commands.cpp`, `src/cgame_mp/cg_main_mp.cpp`,
  `src/game_sp/g_anim_commands_sp.cpp`, `src/game_mp/g_main_mp.cpp`,
  `docs/task47-zombie-anim-still.md`, `docs/shots/task47-*.jpg`,
  `todos/feature/zombie-live-cap-and-actor-pool.md` (caveat), `dev/tasks/*`,
  `PROGRESS.md`, this block. Check `git status --short` for later owner WIP.
- **Branch:** `main` (Task 55 strict gate on top of Task 54; now 6 commits
  ahead of `origin/main` `1d2a2db`). Task 41 exists only on
  `task41-warning-free-build-and-god-soak` (`a8261ca`, pushed); `main` does not contain
  it. Do not merge or rebase task41 from here.
- **Owner play build:** `task53-frontend-chair-cuffs` `67201db` (`build-koledzy`) is
  what produced `dev/bugs/zombieanim.png`; Task 47b is committed on `main`, so that
  branch needs a cherry-pick/merge to receive the freeze fix. The separate 2026-11-29
  15:37 crash on that build (`r_image.cpp(647): !image->texture.basemap`) is not this fix.
- **Task status and order live in `dev/tasks/README.md`.** Section A is the only queue:
  Task 41 (its work is on its own branch) and Tasks 48 and 51 on `main`. Sections B
  (DONE) and C (parked) are not work items. Tasks 47 and 49 moved to section B.
- **Task 47 result:** the anim-command pool is **not** the cause (peak `used` 47 of 1024
  records at 17 live actors, `protected` 0-2, `deferred` 0, zero `T-Pose potential`), so
  the 1024-record arrays were not raised. The two real defects are client-side:
  (1) the replay watermark in `Replay` (`cg_anim_commands.cpp`) was **global**, so a
  zombie's whole transition set (`%body`/`%combatrun` clear + knobs) was dropped whenever
  any command at that tick had already been applied (log: `bo1_animcmd_drop ... cmdtime=50550
  watermark=50551`); it is now per entity (`entityTime[MAX_CL_ENTNUM]`), joined-client
  `out_of_order` 20 -> 0 (only re-sent duplicates remain). (2) pentagon's client actor tree
  was 927 against the server's 928 because `ai_zombie_quad_jump_down_vent` was not seeded;
  it is now, so client 928 = server and `bo1_animtree_check: resolved=38/38`. Details
  `docs/task47-zombie-anim-still.md`.
- **Task 47 diagnostic (permanent, off by default): `+set bo1_animcmd_debug 1`.** Server:
  `bo1_animcmd_pool` every 5 s (used/protected/free/deferred/cursor), `bo1_animcmd_fail`,
  `bo1_animcmd_late`, `bo1_animcmd_lowrate`. Client: `bo1_animcmd_drop` per reason,
  `bo1_animcmd_drops` every 10 s, `bo1_animcmd_stall` (frozen weighted leaf times >= 1 s),
  `bo1_animcmd_lost` (candidate, not certainty), `bo1_animcmd_rate0`, `bo1_animcmd_watch`
  (30 s heartbeat). `deferred` on the pool line sums all 32 client slots, so it can read
  1024 after a client leaves; while a client is connected it read 0 in every run.
- **Task 47 evidence:** headless `build\run\task47-{ctl0,ctl1,base2,fix2,final1,ver}-*`
  (Task 23 control 912 -> 928 on pentagon; guest `out_of_order` 20 pre-fix -> 0 post-fix;
  no T-Pose/stall/rate0; tree 928, 38/38), host-only fight soaks
  `build\run\task47-{fight-only,fight-long,rateprobe}` (rounds 1-6, 17 live, pool peak
  47/1024, exit 0), headed 800x600 `/god` + late-join 200 s soaks
  `build\run\t47-headed-{a,b}-*` (`/god` echoed, `task8_probe n=2`, host health 100, exit 0
  both sides, no new crash folder); JPGs `docs/shots/task47-god-anim-{a,b}-{30,90,180}s.jpg`
  (real, sampled-colour checked). Helpers `%TEMP%\opencode\t47-*.ps1`.
- **Task 47 limitation / next lead:** one post-fix stall was recorded on the host-only
  480 s run: ent 802 slid ~250 units over 11.6 s with
  `ai_zombie_walk_attack_v1:1.00:1.000, ai_zombie_walk_v9:1.00:0.000` and **no new server
  command after t=229700** (`out_of_order=0`, `T-Pose=0`). That is the server no longer
  storing commands for an actor it keeps moving - an actor/anim-script question, worth a
  future task if the owner sees it again.
- **Task 49 result:** pre-fix headless Nacht had 699 `WARNING: Could not translate string "MENU_INTEL"`
  lines, a raw `UNLOCALIZED @MENU_INTEL` header and a fully black 8,227 B shot at 4 s. Diagnostics
  proved `loadscreen_<map>` was already a real material (`default=0 missing=0`) on Nacht and DLC
  `zombie_pentagon`; the black frame is the post-progress SP intro fade (`Fade in ... 1250`) after the
  connect menu stops painting at `CA_ACTIVE`. Fix: `bo1_loading_header` (default 1) returns the exact
  literal `MENU_INTEL` before the DB lookup, `UI_UpdateLoadingScreenMaterial` retries
  `loadscreen_<map>` each loading frame with the `Com_IsMissingMaterial` test, and
  `CG_SP_DrawScreenFade` draws the art + `MENU_INTEL` + `LOADING...` over the fade quad with the same
  alpha (cross-fade). Headless 1p/2p/10p, headed 800x600 Nacht + DLC and MP/front-end regressions all
  exit 0 with 0 `MENU_INTEL` warnings and no black-only gap frame. Details
  `docs/task49-loading-header-background.md`, JPGs `docs/shots/task49-*.jpg`.
- **Task 49 diagnostic (permanent, off by default): `+set bo1_loadscreen_debug 1`** logs the material
  state each loading frame; `bo1_loadingheader:` logs once when the literal is pinned. The two
  unrelated `WARNING: Could not translate` lines with `loc_warnings 1`
  (`@MENU_FILESHARE_MOSTRECENT`, `WEAPON_DEFAULTWEAPON`) are pre-existing and out of scope.
- **New test-harness crash (not shipped-path):** `bo1_testclient_fight` on a host with a
  joined player dies in `G_SP_HeadlessFightCommand`'s point trace ->
  `CM_PointTraceToEntities_r -> G_DObjCalcPose -> G_PlayerController ->
  BG_Player_DoControllersSetup` (`0xC0000005` at `0x004E0798`, report
  `20261128-095811`). Host-only fight runs are clean. This blocks "fight + joined client"
  soaks until someone maps the remote player's DObj in that trace.
- **New unrelated assert seen once (candidate task):** report `20261128-111333`, the
  listen host on `zombie_cod5_prototype`, asserted
  `cg_snapshot_mp.cpp(1210): ci->attachedVehEntNum != 0` in `CG_SetNextSnap` at
  26.5 s, right after a joining client's gamestate was dropped and resent. It is a
  clientinfo/vehicle field for the second player, unrelated to the anim-command path by
  inspection, and did not happen in the pentagon 2-player runs.
- Last build: Task 48, `BO1 47e5c41-dirty 2026-11-28T11:59:39Z Release Win32`, exe
  `11,623,936 B`, SHA-256
  `CAA7BB4073DE25CC0D964B94EF2D17A9CCE5178D8431B7FF95354056AE5F38DF`, no new warnings on
  added lines (`%TEMP%\opencode\t48-build-h.log`). Rebuild first, then record: any
  `cmake --build` rewrites `build/generated/bo1_build_info.h`.
- Task 48 details: `bo1_gameover_force` / `bo1_gameover_force_at` / `bo1_gameover_restart_at`
  are off-by-default test switches. The server latch broadcasts reliable `M 1`/`M 0` and is
  re-sent to joiners in `ClientBegin`; `ClientCommand` handles `bo1_quickrestart` before the
  pm_type 5 gate. `bo1_empty_reset` is suppressed while game over is latched. The hint latch
  is per local client; R via `+reload` queues a reliable server command. Headless solo,
  2p host+pure client, dedicated+joiner and headed 800x600 real-R runs all exit 0 with the
  log chain `latch -> intermission -> hint ~3003 ms -> restarting <map> -> fast_restart ->
  flag 0` and no `map_rotate`/`map mp_array` execution. QUIT -> main menu is still the known
  separate issue on the `mp_array` path (not fixed here). No new crash folders.
- Earlier build: Task 49, `BO1 5383fe4-dirty 2026-11-28T11:00:21Z Release Win32`,
  `build\Release\BO1Zombies.exe` 11,620,864 B, SHA-256
  `FE7BBF1BD214754955FE94D9543C740D23D842AA8330E5571C5306B93E18F236` (only the pre-existing
  header C4359 / C4369 / libvpx LNK4099 warnings; `main` lacks Task 41's suppression).
  Build log `%TEMP%\opencode\t49-build-b.log`.
- **Build gotcha for the next worker:** a `cmake --build` rewrites `build/generated/bo1_build_info.h`
  on every build, so the banner timestamp changes and `com_buildinfo.cpp`/`win_crashdump.cpp`
  recompile + relink. Do not "just rebuild" after recording an exe hash/banner; rebuild first, then
  record.
- **Known crash ledger reproduced, not caused:** the `cscr_stringlist.cpp(142)` teardown
  assert still fires when a headless `-Client` host quits with a client still attached
  (`20261128-102201`, `20261128-102818`); the Task 37 `r_image.cpp(225)` and Task 44
  `ui_shared.cpp(817)` fixes still hold. Task 49 added one **new, unrelated** headless-client
  GPU-driver crash on `zombie_cod5_factory`: `nvd3dum.dll 0xC0000005`, report
  `20261128-115600-5383fe4-dirty-client` (not one of the four ledger signatures; the headed
  playable host did not crash).
- Open issues carried forward: the QUIT -> main-menu `mp_array` path (game-over `mp_array`
  itself is fixed by Task 48; Task 37 added the `gametype[0]` assert evidence); `dx.supportsIntZ == 0` (Task 51); a second headed
  client cannot join a headed listen host (`EXE_CONFIGSTRINGMISMATCH`, MP
  `configStrings_pc_mp_array_tdm` vs the zombie table — Task 46 hit it; assign with the
  Task 48 config-string work). The `cscr_stringlist.cpp(142)` shutdown assert is
  pre-existing and unassigned.
- Pending owner decision (no code change): raise image `POOLSIZE_IMAGE` 4608 -> 8192
  and stringtable 576 -> 768? Both are memory-free (inside the `*_MOD` arrays) and
  would remove the two yellow `mp_array` rows. See
  `docs/task37-pool-budget-followups.md` section 8.
- `handoff.md` below this block and `PROGRESS.md` are chronological logs, not the
  queue. Read a specific dated section only when the task needs that history.

## LAST SESSION (2026-11-28, Task 40) - Online "PRIVATE MATCH" -> "CREATE MATCH" (DONE)

- **Renamed:** the Zombies -> Online private-match entry now reads `CREATE MATCH`.
  Full write-up `docs/task40-create-match-rename.md`. This is the menu path that
  Tasks 38/39 recorded as human-only; real SendInput drives it here.
- **Build:** `BO1 bb8052d-dirty 2026-11-28T03:23:50Z`, exe 11,610,112 B, SHA-256
  `0EC4A384FAE9430391348C00A31EE264E26824C1741A144A0B92E613C3C7C9E3`; no warning on
  the added lines (`%TEMP%\opencode\t40-build-5.log`).
- **Asset facts:** `menu_xboxlive` (52 items) gives the row a type 0 highlight bar, a
  type 3 button (the `action` that runs `xblive_privatematch 1 ... open
  menu_xboxlive_privatelobby`) and a type 1 label. The visible key is
  `@MPUI_CUSTOM_MATCH_CAPS` (renders "PRIVATE MATCH"), held in a **text expression**,
  on items 24/25 and 36/37 (two `loc_language` variants). `@MENU_PRIVATE_MATCH` is
  not used by this row.
- **Fix:** `src/ui/ui_shared.cpp` - `BO1_CreateMatchItemText()` (text or evaluated
  text expression, guarded by `Item_IsTextDefType`) and `BO1_CreateMatchRename()`,
  called from `Menus_Open()` next to `BO1_OfflinePrivateLobby_RepointList()`. Sets
  `textDef->text = "@MPUI_CREATE_MATCH_CAPS"`; the pointer is an exe literal
  (`menuDef` mark/clone safe) and the menuDef is not copied. The lobby menu and its
  title stay stock on purpose.
- **Validation:** headed 800x600 from `build\run\create-match\`, owner's launch line +
  `logfile 2`, keys `Enter`; `Down, Down, Enter`; `Enter`; `Down, Enter`, six runs,
  all exit 0. Log: `dvar set onlinegame 1`, four `bo1_create_match` lines,
  `dvar set xblive_privatematch 1`, `Menus_Open: offline private lobby lists
  feeder 7`; no `Com_ERROR`, no assert, no new crash report in the last three runs.
  Shots `docs/shots/task40-*.jpg`.
- **Trap for the next worker:** `itemDef_s::typeData` is a union keyed by `dataType`.
  A diagnostic dump that read `typeData.textDef->text` on a type 18 row crashed
  (`20261128-041641-bb8052d-dirty-client`, `0xC0000005` in `ucrtbase`); use
  `Item_IsTextDefType(item)` before touching `textDef`.
- **Environment:** the copied exe has no firewall rule, so launching from
  `build\run\<task>\` shows the Windows Defender Firewall prompt over the game. The
  driver clicks Cancel (`Anuluj`) before taking shots - no rule added.

## 2026-11-28 - Task 37 - other-pool budgets + `r_image` list fix (DONE)

- **Fixed:** `gfx_d3d\r_image.cpp(225)` on `cg_drawFPS 2` (reports `195647`,
  `200010`, `200750`, base A/B `200127`). `R_AddImageToList`
  (`src/gfx_d3d/r_image.cpp:89`) read `ImageList::count` through an `XModelPieces *`
  and post-incremented by 12 per image, so the cap tripped after ~598 images. It now
  writes `imageList->image[imageList->count++] = header.image`, keeps the assert and
  returns instead of writing when it is non-fatal. `ImageList::image` is 8192
  (`src/gfx_d3d/r_image.h`), equal to `POOLSIZE_IMAGE_MOD`; the stale `7168` comment
  is gone.
- **Build:** `BO1 fd14841-dirty 2026-11-28T02:12:39Z`, exe 11,609,088 B, SHA-256
  `0AA6F152...B034EB`; no new warning on the changed lines
  (`%TEMP%\opencode\t37-build-3.log`). The first rebuild after the A/B silently kept
  the old `r_image.obj` (Copy-Item restored an older file time) - touch the file
  before rebuilding after an A/B.
- **Validation:** headed 800x600, 3 mods, `cg_drawFPS 2` held 70 s: Kino `t37k3`,
  Five `t37f`, `mp_array` `t37t` and `bo1_mod_zones` `t37z6` (image pool 8192) never
  asserted; Kino/Five/host+guest/8192 exit 0; the `mp_array` run ends in the known
  `cscr_stringlist.cpp(142)` teardown assert (`20261128-032432`). Live "before": the
  exe with the stale object asserted at 225 (`t37v`, `20261128-031105`).
  `cg_drawFPS 1` + `cg_drawBudgets 2` still draws. `imagelist` is a null stub, so the
  list is validated through `R_SumOfUsedImages`' memory-total assert (never fired).
- **Budgets (overlay / `listassetpool 8|36|37`):** Kino image 3368/4608 (3563; 3595
  in use), stringtable 382/576 (392), fx 387/500, rawfile 674/2048 (778); Five image
  3718/4608 (3917; 3949), stringtable 382/576 (392), fx 368/500, rawfile 672/2048
  (771); `mp_array` image 4268/4608 yellow 92.6%, stringtable 536/576 yellow 93.1%,
  fx 415/500, rawfile 872/2048; host+guest image 3563, stringtable 392/391, rawfile
  778/778; `bo1_mod_zones` image 5884 entries / 5916 in use of 8192, stringtable
  382/768, rawfile 958/2048 (1062). **No `Exceeded limit of` in any log**; rawfile
  numbers identical to Task 36.
- **Record corrected:** `4268 / 4096` red -> `4268 / 4608` yellow (92.6%) with the
  entry-count caveat, in `docs/task36-rawfile-pool-2048.md`, the Task 36 stub,
  `PROGRESS.md` and the block above. The overlay excludes override entries
  (`DB_GetAllXAssetOfType_FastFile`), `listassetpool` and `R_GetImageList` include
  them; that is the 3368 vs 3563 gap.
- **New signature, not from this task:** `com_constantconfigstrings.cpp(99):
  gametype[0]` on the idle solo game over -> `map_rotate mp_array`
  (`20261128-023630/024146/030619`). Reproduced on an exe built from `fd14841`
  **without** the `r_image` edits (`20261128-025248`), symbolized to
  `CCS_LoadConstantConfigStrings <- CL_ParseGamestate`; it is Task 48 evidence, not a
  Task 37 regression. Keeping the player alive with the F5 `god` bind avoids it.
- **Recommendation to the owner (no pool changed):** image 4608 -> 8192 and
  stringtable 576 -> 768 are memory-free (inside `g_GfxImagePool` 8192 /
  `g_StringTablePool` 768) and would remove both yellow `mp_array` rows; no
  `Exceeded limit` or red pool *occupancy* justifies it on evidence alone.
  `menu 1024/1024` and `menufile 311/164` are entry-count artifacts (identical in the
  Task 36 capture) and need no change.
- **Not covered:** `listassetpool` is lost on the `mp_array` team screen (same as
  Task 36); the nightmare mod cannot load its cross-map scripts here, so the 8192
  test used `bo1_mod_zones` + the normal 3 mods (5916/8192) and the L62 7066-image
  case was not re-measured.

State before this session: Task 36 (below); before that Task 35; Task 34; the
Tasks 32+33 joint PASS on `921d4eb`; Task 33; Task 32; the Tasks 23-31 joint
verification; Task 31; Task 30; 2026-11-26.

## PREVIOUS SESSION (2026-11-27, Task 36) - rawfile pool 2048 (DONE)

- **Symptom fixed:** the listen-server client's `Exceeded limit of 1024 'rawfile'
  assets` on the move into `mp_array` (reports `20261127-165700`, `165916`, `181631`);
  the resident SP front end + MP code zones + mods filled 1024 before the map rawfiles.
- **Code:** `POOLSIZE_RAWFILE` 1024 -> 2048 (`src/database/db_registry.cpp:99`, comment
  only). `g_RawFilePool` was already `POOLSIZE_RAWFILE_MOD` (2048), so no memory was
  added; nothing was raised above 2048. No other source file changed.
- **Build:** `BO1 91722e2-dirty 2026-11-27T18:26:55Z Release Win32`, exe 11,609,600 B,
  SHA-256 `2C06E5751680848E0D37EEA52339F4A9D9DDCBB48C51E6E15DB482AF57722574`; no new
  warning (`%TEMP%\opencode\t36-build-1.log`).
- **Measured:** `listassetpool 36`: front end 659, Kino 778, Five 771,
  Kino -> `mp_array` 1031, private host+guest 778/778, dedicated 778, dedicated chain
  778/771/778/1031. Headed 800x600 `cg_drawBudgets 2` + `cg_drawFPS 1`: Kino
  674/2048, Five 672/2048, host+guest 674/2048, Host-10 shape 674/2048, `mp_array`
  872/2048. **Max 1031/2048**, comfortable; no `Exceeded limit` for any type.
- **Other pools:** heaviest `fx 387/500` on Kino (`fx 368/500` on Five). At the
  `mp_array` team screen the overlay shows `image 4268/4608` yellow (92.6%; 4096 is
  the material pool, not the image pool) and `stringtable 536/576` yellow (93.1%).
  `DB_GetAssetTypeUsageInfo`
  counts hash/override entries, so the rows are upper bounds and can read >100%
  without an allocation error; at this capture image is 92.6%, not over 100%, and
  no `Exceeded limit` was logged. Task 37 measures these and fixes the
  `r_image.cpp(225)` assert; it does not touch `POOLSIZE_RAWFILE`.
- **Pre-existing, not from this change:** the `cscr_stringlist.cpp(142)` teardown assert
  (reports `193152`-`203647`, same on `6d978c5`); a new `r_image.cpp(225)` image-list
  assert seen through `cg_drawFPS 2` (report `195647`) is an independent counter
  bug: `data->xmodelPieces++` advances by 12, so the 7168 cap trips after ~598 images.
  A/B reproduced on the base `1ed1e7f` binary (`200127`). Use `cg_drawFPS 1` +
  `cg_drawBudgets 2` for the overlay; the command is in `README.md` (left uncommitted,
  owner WIP) and `docs/task36-rawfile-pool-2048.md`.
- **Not covered:** the spec's headless 10-client stress (per-process rawfile count, no
  growth with clients; 10-player joins are Task 9); `mp_array` stops at team select; the
  `r_image.cpp(225)` and teardown asserts were not fixed.

## PREVIOUS SESSION (2026-11-27, Task 35) - onlinegame = network session (DONE)

- **Symptom:** private-match guest assert `com_gamemodes.cpp(52): onlinegame &&
  onlinegame->current.enabled` (`ValidateGameModes <- SCR_UpdateFrame`, map
  `zombie_theater`). Root cause: only the front end's ONLINE action raised
  `onlinegame`, and a `+connect` guest never runs it while
  `CG_ParseServerInfo` mirrors the host's `xblive_privatematch 1`.
- **Code:** new idempotent `Com_GameMode_SetOnlineSession` (`com_gamemodes.{h,cpp}`),
  logs `bo1_onlinegame: online|offline (reason)` only on transitions. 1 from
  `CL_Connect_f` (`connect command`), `CL_Connect` (`server browser connect`),
  `CG_ParseServerInfo` (remote info / local private flag guard) and an unmarked
  console `map`/`devmap` in `SV_Map_f`; 0 from `Com_LoadFrontEnd_SP` and
  `CL_Disconnect` with no local server (skipped while `cl_serverLoadingMap`, see
  below). New bool `bo1_scripted_map` (default 0) set by `G_SP_ExitLevel` and the
  empty-server reload, consumed at the top of `SV_Map_f`, so a scripted map keeps
  the current type. Files: `common.cpp`, `cl_main_pc_mp.cpp`, `cl_main_mp.cpp`,
  `cg_servercmds_mp.cpp`, `g_sp_level_exit.cpp`, `sv_ccmds_mp.cpp`,
  `sv_main_mp.cpp`.
- **Found while testing:** `CL_MapLoading` refreshes the local client for a
  listen-server map load (it calls `CL_Disconnect` before `sv_running` is set),
  which turned a fresh `devmap` 1 into 0 right before `Server: ...`. The
  `cl_serverLoadingMap` guard in `CL_Disconnect` fixes it.
- **Build:** `BO1 1ed1e7f-dirty 2026-11-27T17:10:15Z Release Win32`, exe
  11,609,600 B, SHA-256
  `7A95963430DE56A8B1155D82BA212B6EB4994623B5980ADAE9B39CEF3EF3B0DE`; no new
  warning. Logs `%TEMP%\opencode\t35-h*.log`, headed `build\run\t35{b,c,d}-*`.
- **Headless H1-H9:** front end 0; console `devmap` 1; console `map` 1; marked
  `devmap` 0; host+pure guest 1/1; private-flag host+guest 1/1 with
  `Setting state to CA_LOADING in CL_InitCGame` + `dvar set xblive_privatematch 1`
  and no assert; guest disconnect 0; scripted menu solo marker 1 -> 0, map loads,
  `onlinegame 0`; empty-server reload keeps 0 (marker) and the autoquit dump
  reads `onlinegame 0`.
- **Headed 800x600:** private host+guest both 1 and CA_ACTIVE; `Host 10 Players`
  + `Join Game` shape on 3074 (`start_of_round n=2`); scripted solo + ESC pause +
  Quit returns to the main menu with `onlinegame 0`. JPGs
  `docs/shots/task35-*.jpg`.
- **Not covered:** server-browser/quickmatch (`CL_Connect`) and the remote-info
  guard standalone (no backend to drive); the solo game over (not reached in
  220 s; the port's `exitlevel()` -> `map_rotate` -> `map mp_array` path is
  unmarked, so a 0 session would flip there); the 1024 rawfile limit on a long
  host run (Task 36); a pre-existing `cscr_stringlist.cpp(142)` shutdown assert
  after a scripted front-end -> level flow (reproduced on the pre-task build
  `6d978c5`, report 20261127-183507).

## PREVIOUS SESSION (2026-11-27, Task 34) - player-name cursor, rename messages, map-load/quit crash (DONE)

- **Cursor:** `CL_ScaledMilliseconds` (`src/client_mp/cl_main_mp.cpp`) now returns
  `cls.realtime + cl_pausedRealtime`; SP freezes `cls.realtime` while paused, which froze the
  stock `_` blink in `RB_DrawCursor`. The `|` change was tried and reverted at the user's
  request; every edit field keeps `_`.
- **Main-menu rename spam:** `CL_CheckUserinfo` and the `dvar_modifiedFlags & 2` clear in
  `Com_Frame` hold the USERINFO bit while `UI_BO1PlayerName_IsEditing()`; the commit
  (`CL_BO1ApplyPlayerName`) sends one sanitized name. The log shows only commit lines.
- **Map-load and Quit crashes:** the row used to replace the fastfile `options_game` asset's
  `items`/`itemCount` with a UI-hunk array. `Mark_menuDef_t` and `DB_DynamicCloneMenu` read the
  asset after the hunk was freed; `Menus_Close`/`UI_CloseAll` could too. `UI_BO1PlayerName_PatchMenu`
  now builds a `menuDef` copy in the hunk and installs it in `dc->Menus`; the asset stays stock.
  `UI_BO1PlayerName_ForgetCopies` puts the stock asset pointer back into `dc->Menus` before the UI
  zone is freed (`Com_UnloadFrontEnd` and the 0x4000000 branch of `DB_LoadXAssets`).
- **Front-end row:** the front end and the in-game Game tab load different `options_game`
  instances; `UI_LoadIngameMenus` now patches every freshly loaded menu list (`ui/ingame.txt`,
  `ui/menus.txt`, `ui/patch_menus.txt`, `ui/ingame_options.txt`).
- **Evidence:** user, 800x600 window: solo map loads, `_` blinks, name edits, main-menu row is
  back, Quit reaches the main menu. Harness `build\run\t34-quit5`: `Server: frontend`, no
  `BO1_HEADLESS CRASH`. Crash reports before: `20261127-161829-01257f7-dirty-client`,
  `20261127-162233-6d978c5-dirty-client`; no new report after the fix.
- **Not changed:** the user's "1 s between menus" is not submenu open (no openFade/openSlide)
  or the highlight (moves immediately); still to identify, likely a front-end 3D transition.

## PREVIOUS SESSION (2026-11-27, Task 33) - sound device names folded to ASCII (DONE)

Task 33 is **DONE**; no task is queued next in the 2026-11-27 set. Tasks 23-32 are
unchanged.

- **Code:** new `tools/gen_str_fold_table.py` (Python 3.15.2, Unicode 17.0.0) and
  committed `src/qcommon/str_fold_table.inc` (681 entries); pure helper
  `src/qcommon/str_fold.{h,cpp}` (`Str_FoldToAscii`, UTF-8 -> binary search ->
  ASCII, `?` fallback); `cmake_files.cmake:2399-2400`;
  `SD_XAudio2DeviceNameA` (`src/sound/snd_driver_xaudio2.cpp:636-650`) converts
  `WCHAR` with `CP_UTF8` into 1024 bytes and folds; enumeration stores it at
  `:827`. GUID/selection code untouched.
- **Build:** `build\Release\BO1Zombies.exe` **11,607,552 B** (2026-11-27
  14:39:36), banner `BO1 9c35d85-dirty ... Release Win32`; no new compiler
  warning (`%TEMP%\opencode\t33-build-1.log`).
- **Headless:** `t33-headless1.log` / `t33-headless3.log`: 0 `bo1_snd:` lines with
  a byte above `0x7F`; names `EA271U ...`, `Glosniki (Nahimic mirroring device)`,
  `Glosniki (Steam Streaming Speakers)`. Menu Apply selected Steam, the rescan
  kept GUID `{39e4408b-...}` at index 2 and the `saved device ... (list 2)
  overrides the Windows default` line; a second `snd_restart` reopened the same
  GUID. Exit 0, no real Com_ERROR/assert.
- **Headed 800x600:** run `build\run\t33-h4`, real SendInput; SOUND list shows
  `Glosniki (Steam Streaming Speakers)` with no dots.
  `docs/shots/task33-sound-device-ascii.jpg`; before
  `docs/shots/task15-audio-device.jpg` (`S.uchawki (2 . GO:PODCAST)`).
- **Limitation:** only three XAudio2 endpoints were present (GO:PODCAST and
  Realtek `Present=False`), so the `Sluchawki` row could not be photographed; a
  compiled 13-case test verifies all five Task 15 names byte-for-byte. Non-Latin
  scripts still render `?`.
- **Evidence:** `docs/task33-sound-device-names.md`; the Task 15 "only a log
  artifact" sentence is corrected in `docs/task15-audio.md`; harnesses
  `%TEMP%\opencode\t33-headless{1,2,3}.ps1`, `t33-foldtest\test.cpp`, reused
  `t31-headed.ps1`.

## PREVIOUS SESSION (2026-11-27, Task 32) - player name row visual parity (DONE)

Task 32 is **DONE**; Task 33 was the queued task and is now also DONE (see the section
above). The `name` data path is unchanged from Task 31.

- **Look only:** `UI_BO1PlayerName_PatchMenus` (`src/ui/ui_main.cpp`) now inserts three items after
  the in-game `monkeytoy` row (`y=-77`, `consoleRow->visibleExp`): `bo1_player_name_bar` (type 0,
  style 3, stock `white`, 170x17, foreColor `0 0 0 0.3`), `bo1_player_name_label` (type 1,
  `PLAYER NAME`, stock `textalignx -10` / mode 10, right edge 84.5336 vu = 505.7 px) and the
  type 5 `bo1_player_name` value. The bar and label carry `staticFlags 0x100000` (decoration), so
  Down/Up still reaches only the value; the insert bumps `cursorItem[0]` by 3 and keeps the
  duplicate guard. `bo1_playername_dump` logs the stock/new `textalignx` / `textAlignMode` /
  foreColor and the columns.
- **Value column:** stock value is type 10 `textalignx 190` mode 0 = 543.2 px. The field uses a
  one-space inline label + `textalignx 179` (179 + space width 3 + 8 = 190) because an empty or
  right-aligned text field places the value by its own width (`Item_SetTextExtents` subtracts a
  text field's dvar width twice) and `Item_SetScreenCoords` clears a cached `textRect` width each
  update.
- **Headless first:** patch log lists the three items; stock template `label alignx -10 mode 10
  right 84.5336 | value alignx 190 mode 8 left 190`; new `label right 84.5336`, `value column 190`;
  focus reaches `bo1_player_name`; `_test TestPilot` and `_pad PadTester` pass (separate sessions);
  `bo1_playername_menu 0` prints `no bo1_player_name item`; exit 0, no Application Error.
- **Headed 800x600:** run `build\run\t32-h2`, banner
  `BO1 7c7dd16-dirty 2026-11-27T13:27:31Z Release Win32`, exe 11,601,408 B. JPG ink: stock label
  395..504 / `YES` 543..565; new label 419..505 / `Player1` 544..586; bar 306..517; label white on
  focus, value yellow + `_` while editing; Enter committed (`bo1_playername: 'task32 name' ->
  'task32 name'`), server/waitnames/headshots saw `task32 name`, `players\config.cfg` has
  `seta name "task32 name"`; no `Com_ERROR`/assert, WM_CLOSE exit 0.
- **Evidence:** `docs/task32-player-name-row.md`; JPGs
  `docs/shots/task32-{player-name-row,editing,focused}.jpg` (+ copies `%TEMP%\opencode\t32-*.jpg`);
  harness `%TEMP%\opencode\t31-headed.ps1` (reused), `t32-headless{6,7,8}.ps1` (temp-only).
- **Limitations:** no focused bar/label duplicates (Option A); a long name still paints past the
  column (`maxPaintChars 31`, out of scope); test and pad were run in separate headless sessions
  (pad after test in one session typed nothing; both pass alone). `docs/task31-player-name.md` now
  records that its text-only-row limitation is gone.
- **Committed together:** this session also commits the owner-written `PLAN.md` entries 33/34 and
  the 2026-11-27 status block that were uncommitted in the tree. `COMPILING.md`/`README.md` are
  another session's work and were left unstaged.

## PREVIOUS SESSION (2026-11-27, Tasks 23-31 joint verification) - PASS

All nine finished tasks were re-run together on one build; no feature code changed, and no
task left DONE was reopened.

- **Build:** `89f5d3a` + fix `bbcb86f` (the `CMakeLists.txt` build-dependency found below),
  exe `build\Release\BO1Zombies.exe` **11,595,776 B**, SHA-256
  `0F59D6883ECB2E45181F8CA2663077F0253A2CC4FDAF6D931C5715AD4C0E7CC7`, banner
  `BO1 89f5d3a-dirty 2026-11-27T12:41:27Z Release Win32`, title
  `BO1Zombies Build 2026-11-27 13:41:27 (89f5d3a-dirty)`. 0 failed checks in A and B.
- **A (headless, 4 players):** waiting list 4 names + hidden on every role, `layout rows=4`,
  `task8_spawn n=4`, `round rn=1 n=4`, connection state 10 on all, 860-node tree +
  `resolved=37/37` on all, host Tab with Ping and `127.0.0.1:3094`, console `set name` reached
  the host list. Logs `%TEMP%\opencode\fv-A-*.log`.
- **B (headed 800x600, 2 players):** title/`bo1_buildinfo` local time match; panel over black
  then no panel on the first clear frame on both; Game tab `ENABLE CONSOLE YES` + `Player
  Name: ClientPlayer`; `final name` reached the host Tab; host footer `192.168.1.21:3094` and
  the client joined that address; maximize 1920x996, resize 1024x768, restore 800x600,
  minimize/restore; WM_CLOSE exit 0, no `Com_ERROR`/assert/device-lost. Logs
  `build\run\fv-B-{host,client}\main\console_mp.log`.
- **C (crash):** `...\final-verify\crash\20261127-134426-89f5d3a-dirty-server` holds only
  `crash-report.zip` (11 entries, `MDMP`). The first attempt exposed the stale build id:
  `win_crashdump.cpp` was missing from the generated header's `OBJECT_DEPENDS`, so the crash
  folder said `c8a7d66`. Fixed in `bbcb86f` and re-verified.
- **Evidence:** `docs/task23-31-final-verification.md`, JPGs
  `docs/shots/final-verify-*.jpg` (+ copies in `%TEMP%\opencode`), harnesses
  `%TEMP%\opencode\fv-{A,B,C}.ps1` (temp-only).
- **Next:** Task 32 (player-name row visual parity) was queued in `PLAN.md` at the time; it is
  DONE in the section above, and Task 33 is now queued. That PLAN edit appeared during this run
  from another session and was left unstaged then; it is committed with Task 32.
- **Limitations:** Task 25 not re-swiped (source unchanged since `a8613da`); physical mouse
  drag not used; host/client waiting-panel JPGs are byte-identical.

## PREVIOUS SESSION (2026-11-27, Task 31) - Options > Game player name edit box (DONE)

Task 31 is **DONE**; Task 32 was the next queued task and is now done in the section above. `Esc >
Settings > Game` has a `PLAYER NAME` row under `ENABLE CONSOLE`; it is an edit field on the `name`
dvar.

- **Why runtime, not a menu patch:** `options_game` is a compiled menu asset in `code_post_gfx.ff`
  and the T5 OpenAssetTools build cannot unlink menu assets, so there is no `.menu` source to patch.
  `UI_BO1PlayerName_PatchMenus` (`src/ui/ui_main.cpp`, called at the end of `UI_LoadIngameMenus`)
  builds one `ITEM_TYPE_EDITFIELD` (type 5) on the loaded menu. No stock item/order change, no
  fastfile rebuild, no new mod.
- **Anchor/row:** "Enable Console" is the `monkeytoy` item (gated by `ui_allowConsole`); in-game it
  is at `y=-96` (front-end copy `-77`). The new item 83 is at `y=-77`, `rect -75.4664 -77 290 17`,
  `text "Player Name:"`, `dvar "name"`, `maxChars 31`, with the `monkeytoy` row's `visibleExp`, the
  label's geometry/colors, `dynamicFlags[0]=0x10004`, and an empty `onFocus` event (the keyboard/pad
  next-cursor path only accepts rows with one). `bo1_playername_menu 0` disables it;
  `bo1_playername_dump 1|2` dumps the rows. Permanent line:
  `bo1_playername: menu 'options_game' row ... item 83 ... maxChars 31 text 'Player Name:'`.
- **Name path:** edit end (Return/Esc/click/pad Start) -> `CL_BO1ApplyPlayerName` ->
  `CL_BO1SanitizePlayerName` -> `Dvar_SetStringByName("name")`. The dvar is `ARCHIVE|USERINFO`, so
  `CL_CheckUserinfo` sends the userinfo like the console `name` command; the server updates
  `cl->name` / `bgs.clientinfo[].name` (Tab, overhead, lobby feeder). Sanitize = `SV_SanitizeName`:
  alnum + spaces, first alnum, 31 chars, >=4 alnum, trailing spaces trimmed, `^` colour codes stripped
  (the field also refuses `^`), invalid/empty -> `Player`. `src/qcommon/common.cpp:3711` now keeps the
  userinfo bit pending while `cl_paused`, because `CL_CheckUserinfo` sends nothing while the Esc
  menu pauses the game and the old unconditional clear dropped the change.
- **Measured (headless first, then headed 800x600):** headless row/focus/typing/sanitize
  (`abc`->`Player`, 40 chars->31, `A!B@C#D`->`ABCD`, empty->`Player`, spaces kept), pad Start through
  `UI_KeyEvent(K_BUTTON_START 0x0E)` (editing 1, committed), console `set name ConsoleName` still in
  `bo1_waitnames`/`task8_headshots`. Headed: the Game tab row under Enable Console, the field with
  the cursor and `task31 name`, Tab row `task31 name`, `Player1 renamed to task31 name`; a fresh
  start **without** `+set name` reads `players\config.cfg` (`seta name "task31 name"`, line 321) and
  shows it; 2p: client `ClientPlayer` -> `client two`, host Tab shows `HostPlayer` + `client two`.
  No `Com_ERROR`/`Unknown cmd`/focus assert, WM_CLOSE exit 0.
- **Evidence:** `docs/task31-player-name.md`; JPGs
  `docs/shots/task31-{game-menu,edited,tab,persisted,host-tab-client,client-renamed}.jpg`; copies
  `%TEMP%\opencode\task31-*.jpg`; harnesses `%TEMP%\opencode\t31-{headed,2p,headless,sanitize,pad,
  console}.ps1` (temp-only). Exe `build\Release\BO1Zombies.exe` **11,596,288 B**, banner
  `BO1 899fba0-dirty 2026-11-27T12:09:15Z Release Win32`.
- **Limitations:** no physical gamepad (pad Start tested at the UI boundary); the overhead name and
  the front-end lobby screen were not captured (both read the same server name); the row was
  text-only at the time — Task 32 (section above) gave it the stock bar/label/value look.

## PREVIOUS SESSION (2026-11-27, Task 30) - the host's Tab board had no server address (DONE)

Task 30 is **DONE**; Task 31 was the next queued task and is now done in the section above.

- **Cause:** `CL_GetServerIPAddress` (`src/client_mp/cl_main_mp.cpp`) formatted
  `clc->serverAddress`. A listen host's local client is the loopback channel (`cls.servername
  "localhost"` -> `NA_LOOPBACK`, zero IP/port), so it produced `"0.0.0.0:0"`, which
  `CG_DrawBackdropServerInfo` blanks — there is no self-connect to a real address.
- **Fix (4 files, 0 new dvars):** `NET_GetHostBindAddressString` (`src/win32/win_net.cpp`)
  returns the host footer string: `net_ip` when concrete, else the default-route adapter's IPv4
  (UDP `connect()` to 8.8.8.8:53 is a route lookup only), else the first non-loopback
  `gethostbyname` IPv4 (169.254 last), else `0.0.0.0`; port = bound `net_port`.
  `CL_GetServerIPAddress` uses it when `com_sv_running` is on, keeps `clc->serverAddress` for a
  remote client and now prints its port with `BigShort()` (it showed 5644 for a 3094 server; the
  Task 19 JPG's `127.0.0.1:524` is a 3074 server). Diagnostics: one permanent
  `bo1_serverinfo: role=host|client address='..' source=net_ip|default-route|host-list|server-address`
  line per change, and one `bo1_serverinfo: footer ... worst='255.255.255.255:65535'` layout line
  from the cgame.
- **Measured (headless first, then headed 800x600):** headless host
  `role=host address='127.0.0.1:3094' source=net_ip` (headless pins net_ip) and client
  `role=client address='127.0.0.1:3094' source=server-address`, both Tab JPGs, exit 0; 10-row
  board footer ink `y=500..507 px` vs the last Ping ink `y=462..481 px` (19 px clear; 13 vu by the
  `rowLimitY=395` clamp); worst-case address 138 vu of 486, `worstFits=1`. Headed wildcard host
  `address='192.168.1.21:3094' source=default-route` (Ethernet beat ZeroTier/WSL), a headed client
  `+connect 192.168.1.21:3094` connected and showed the same string, `start_of_round n=3`,
  WM_CLOSE exit 0; explicit `+set net_ip 192.168.1.21` logs `source=net_ip`; dedicated server has
  no line and exits 0.
- Exe `build\Release\BO1Zombies.exe` 11,587,584 B, title
  `BO1Zombies Build 2026-11-27 11:43:14 (c8a7d66-dirty)`. Write-up
  `docs/task30-server-address.md`; JPGs `docs/shots/task30-{host-tab,client-tab,host-tab-10p,host-waiting}.jpg`;
  harnesses `%TEMP%\opencode\task30-{headless,headed}.ps1` (temp-only).
- **Limitation:** the footer shows the machine address, not a router's port forward (NAT still
  needs one); a multi-homed box picks the default-route adapter deterministically and logs it;
  headless runs always print 127.0.0.1 (the exe pins `net_ip`), so the LAN branch needs a headed
  run. MP's footer uses the same function, so an MP listen host gains the address too (untested).

## PREVIOUS SESSION (2026-11-27, Task 29) - the waiting-panel header overlapped the top border (DONE)

Task 29 is **DONE**; the next queued task is **Task 30** (Tab board: the server IP is missing on the
host/server — `CG_DrawBackdropServerInfo` in `src/cgame/cg_sp_hud.cpp`, `CL_GetServerIPAddress` in
`src/client_mp/cl_main_mp.cpp`).

- **Cause:** `SCR_DrawWaitNames` (`src/client_mp/cl_scrn_mp.cpp`) drew the header at `top + 15` with
  `UI_DrawText`, which anchors the **bottom** of a text cell at `y` (glyphs are drawn upwards from
  it). The 0.40-scale cell is 19.2 virtual units; its ink landed at `[top - 0.8, top + 13.6]` — 2.3
  units inside the 1.5-unit top border (frame measurement: border row 259, yellow ink 258-276 at
  800x600). The row formula had the same sign error: `top + 34 + 16i + 8` is a cell bottom, so the
  header-to-row gap was 15.2 vu and the first row's ink started at `top + 28.8`.
- **Fix (1 file, 1 function, 0 new dvars):** the panel reserves a header band,
  `panelH = 5 + UI_TextHeight(header 0.40)=19 + 5 + 16*names + 6` = `35 + 16n`; header `y = top + 24`;
  rows start at `rowsTop = top + 29` and each row's text cell is centred in its 16-unit row
  (`y = rowsTop + 16i + (16 + 15)/2`). `panelW = 320`, `innerW = 292` and the shrink-to-fit width are
  unchanged; the name list content, the Task 28 show/hide condition and the `bo1_waitnames:` list
  diagnostics are untouched.
- **Diagnostics (permanent):** one new line per show / list change:
  `bo1_waitnames: layout panel=320.0x51.0 top=-25.5 headerY=-1.5 headerH=19.0 rowsTop=3.5
  rowStep=16.0 rows=1` (virtual units, `headerY` = bottom of the header cell).
- **Measured (headless first, then headed 800x600 + 1024x768):** header ink clear space under the
  border, before -> after: 1 name -2.3 -> +6.5 vu; 2 names -2.3 -> +6.5 vu (800x600) and -2.13 ->
  +7.25 vu (1024x768); 10 names -2.3 -> +6.5 (800x600) and -2.13 -> +6.63 (1024x768). Panels
  51/67/195 vu tall, every row inside the box, last row 9.4-10 vu above the bottom border. Same
  numbers headed (host and client) as headless.
- Exe `build\Release\BO1Zombies.exe` 11,584,512 B (`BO1 6b18cd6-dirty ... Release Win32`). Write-up
  `docs/task29-wait-panel-layout.md`; JPGs `docs/shots/task29-{before,after}-*`; harnesses
  `%TEMP%\opencode\task29-headless.ps1`, `task29-10p.ps1`, `task29-headed.ps1`,
  `task29-measure.ps1` (temp-only).
- **Limitation:** the row text is centred by the nominal text cell, so a name without descenders
  keeps ~3.5 vu below its ink; 10 concurrent clients can time out individual clients after the
  capture (10 renderers on one GPU, as in Task 28) — the layout frames are before that.

## PREVIOUS SESSION (2026-11-27, Task 28) - the waiting panel hid later on a client (DONE)

Task 28 is **DONE**; the next queued task is **Task 29** (the "waiting for players to load" text
overlaps the box corner — same function, `src/client_mp/cl_scrn_mp.cpp`, panel geometry only).

- **Cause:** the panel's hide waited for `CG_SP_GetScreenFadeAlpha() < 0.12f`, and the intro fade was
  armed with `delay = loopback ? 500 : 1000`, `duration = delay + 750`. A pure client's fade was
  therefore 500 ms longer *and* started 500 ms later, and alpha 0.11 is an almost clear game: the
  client hid 1544-1555 ms after its fade start vs the host's 1115 ms, i.e. ~1.5 s of panel over a
  visible level. `CG_BO1IsHudDrawn()` alone could also hold it to the round start (19.5 s) or forever
  for a downed `pm_type 6` player.
- **Fix (3 files, 0 new dvars):** `src/client_mp/cl_cgame_mp.cpp` arms the zombie intro fade as
  `500 + 750 ms` on every role (retail SP only uses the loopback branch); `src/client_mp/cl_scrn_mp.cpp`
  hides on the first frame the fade leaves full black (`fade >= 1.0f`) instead of near its end;
  `src/cgame_mp/cg_draw_mp.cpp` also latches the HUD flag on `pm_type != 4` (spawned / downed /
  following local player), so a late HUD never keeps the panel over a live view while the load gap,
  the group wait and the host's pre-spawn black gap still keep it up.
- **Diagnostics (permanent):** the `bo1_waitnames: shown/hidden` lines now carry `sv=` (the shared
  server clock — `t=` is per process), `host|client` and `fade=`; a new
  `bo1_introfade: sv=<n> delay=<n> fade=750 host|client` line records the snapshot that armed the fade.
- **Measured (headless first, then headed 800x600):** 1p host 13 ms / client 14 ms after its own fade
  start (1 frame); 2p client 42 ms; slow join (client started 10 s late, 15 fps) host kept the panel
  through the wait and hid at its spawn `sv=18800`, client 60 ms; 10p (9 clients at 10 fps) every
  client 85-529 ms (1-5 of its own 100 ms frames), host at its spawn `sv=21160`. Headed: host
  `hidden sv=12462`, client `hidden sv=12901 fade=0.98` 19 ms after its fade start; the panel's last
  frame is over pure black and the first clear frame has no panel. Before: `hidden t` 1551 ms after the
  fade start with the panel over a fully visible game.
- Exe `build\Release\BO1Zombies.exe` 11,584,000 B, title `... 2026-11-27 10:11:52 (b2e74a3-dirty)`.
  Write-up `docs/task28-waiting-panel-hide.md`; JPGs `docs/shots/task28-*`; harness
  `%TEMP%\opencode\task28-run.ps1` (+ `task28-scan.ps1`, `task28-summary.ps1`, temp-only).
- **Visual side effect:** a remote client's intro fade is 500 ms shorter (500 + 1250 ms, the host's
  values) — deliberate, so the client reveals exactly like the host.
- **Limitation:** host and a late-joiner client never reveal at the same server time (the host's local
  client spawns at the level start, a joiner after its own fastfile load), so "within one frame" is only
  measurable relative to each role's own first visible frame; on the raw server clock a 2p session
  measured 520 ms apart, which is the client's black intro-fade hold.

## PREVIOUS SESSION (2026-11-27, Task 27) - windowed maximize + mouse resize (DONE)

Task 27 is **DONE**; the next queued task is **Task 28** (the "waiting for players to
load" panel hides later on a client than on the server). Code: `src/client_mp/cl_scrn_mp.cpp`
(show condition) and `src/client_mp/cl_cgame_mp.cpp` (intro fade).

- The normal windowed frame is now `0x10CF0000` / re-applied as `0x00CF0000`:
  `WS_VISIBLE|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_THICKFRAME`.
  Borderless (`WS_POPUP`), fullscreen (`0x80000000`/exstyle 8) and the 800x600 startup
  are unchanged; the client is still exactly 800x600 (outer 816x639).
- `MainWndProc` handles `WM_SIZE`, `WM_GETMINMAXINFO`, `WM_ENTERSIZEMOVE`,
  `WM_EXITSIZEMOVE`: a maximize/restore or a finished drag records the client rect and
  appends `vid_restart`; `R_WindowCanClientResize`/`R_WindowOnSize`/
  `R_WindowOnSizeEnd`/`R_WindowRequestClientResize` live in `r_init.cpp`.
  `R_ResizeWindow` uses the pending rect instead of `r_mode` and keeps
  `WS_VISIBLE|WS_MAXIMIZE`; `R_ResetDevice` leaves the window rect alone for that reset
  (its own `SetWindowPos` would move it to (0,0) and un-maximize it). No dvar is changed
  (nothing new archived; `config.cfg` was restored to `r_fullscreen 0`,
  `r_borderless 0`, `r_customMode 800x600`, `r_mode 800x600`).
- Minimum client is **640x480**, not 320x240: a 320x240 client asserts in
  `rb_postfx.cpp(3928)` (`0.68313, 1.09545, 6, 240`, exit 3) because
  `RB_GetDepthOfFieldBlurFraction` divides by `sceneHeight`/480. `ptMinTrackSize` reports
  the outer 656x519 and Windows also clamps a programmatic `SetWindowPos` to it;
  `R_WindowRequestClientResize` has the same clamp as a fallback.
- Measured (exe 11,582,976 B, title `... 2026-11-27 08:38:04 (59e72a4-dirty)`,
  desktop 1920x1080 / work area 1920x1019): headless first (private desktop, harness
  restarts itself with `-Attach` there) then headed 800x600 - maximize `IsZoomed` 1,
  client 1920x996 (work area minus the 23 px caption row; a stock WinForms sizable
  window gives the same), 1024x768/1280x720/1120x630 exact, drag 1120x760 applied on
  release only, 640x480 minimum, minimize and WM_CLOSE exit 0; 8 applies, 8 device
  resets, one window creation, no `Com_ERROR`/assert/device-lost. Borderless
  `0x94000000`/exstyle 0/monitor and fullscreen `0x14000000`/exstyle 8 unchanged.
- Write-up `docs/task27-window-resize.md`; JPGs `docs/shots/task27-titlebar.jpg`,
  `task27-maximized.jpg`, `task27-1024x768.jpg`, `task27-1280x720.jpg`,
  `task27-640x480.jpg`, `task27-restore-800x600.jpg`; harnesses
  `%TEMP%\opencode\task27-window.ps1` (headed/headless, `-Attach` worker),
  `task27-modes.ps1` (borderless/fullscreen), `task27-control.ps1` (stock-window
  baseline). A 1280x720 request is clamped by Windows on a narrower desktop (measured
  `1156x720` at 1152x864); the renderer follows the real client.


- After a verified zip the report folder contains **one file**, `crash-report.zip`
  (11 entries, `crash.dmp` MDMP inside). `CrashZipVerify` checks the EOCD,
  entry count, central-directory bounds and every local header before
  `CrashRemoveStaging` removes the fixed staging names inside `r->folder` (and
  the marker). `CrashNoteFolderLayout` re-scans and logs what is left.
- Retention and `bo1_crashreport_open` accept `.bo1-crash-report` **or**
  `crash-report.zip` as the folder marker, so marker-less zip-only folders still
  prune (oldest first, count and MB) and open. `bo1_crashreport_zip` on a
  zip-only folder logs "nothing to rebuild".
- Fallbacks: `bo1_crash_zip 0` or a failed zip keeps the whole 12-file folder
  (`zip_status: failed` in crash.txt); a verification failure deletes its own
  zip and keeps the folder; a dump over `bo1_crash_zip_max_mb` stays beside the
  zip (text staging removed) and `dump_in_zip: no` says so. No split, cap not
  raised.
- Measured on `a8613da-dirty` (exe 11,581,440 B, 2026-11-27 07:06:28; dialog
  re-check on the `0064861-dirty` tree that became code commit `ba91fd2`):
  headless
  `+bo1_crash_test` and `bo1_crash_test_after_ms 6000` -> 1 file (zip 963,968 B /
  1,288,146 B); headed 800x600 -> 1 file (zip 1,552,084 B, dump 93,519 B); dialog
  427x231 names the zip (exit 3 after 17 s with IDNO); with `bo1_crash_zip_max_mb
  0` the dialog also says the dump stays in the folder and the folder is zip +
  `crash.dmp`; retention keep_reports 1
  and keep_mb 1 pruned the older zip-only folders; over-cap run -> zip +
  crash.dmp; zip-disabled/zip-fail runs keep 12 files. Nothing under `Documents`
  was created or removed.
- Write-up `docs/task26-crash-zip-only.md`; JPGs `docs/shots/task26-crash-zip-only.jpg`,
  `task26-explorer-folder-only-zip.jpg`, `task26-zip-contents.jpg`,
  `task26-crash-dialog.jpg`, `task26-crash-dialog-overcap.jpg`. Temp harnesses
  `%TEMP%\opencode\task26-*.ps1`.

## PREVIOUS SESSION (2026-11-27, Task 25) - zombie melee damage unchanged, no revert (DONE)

Task 25 is **DONE (VERIFIED-UNCHANGED)**; the next queued task is **Task 26**
(crash report: only the zip). One zombie swipe removes **60 health** on round 1,
`MOD_MELEE` (7), on host and pure client, in the current build (`f0c6730`) and in
the package build (`ff61107-dirty`, package `2026-11-26-16-43-48-0b329ed`):

- Current host t=76200 (default mods only): `bo1_damagescale input 101 scaled 40
  mod 7`; `bo1_playerdamage damage 60 mod 7 health 40`; `task8_hurt h 100 -> 40`.
- Current client t=88550: input 102 -> scaled 40, damage 60, health 100 -> 40;
  second t=90150 input 100 -> scaled 40 -> last stand.
- Package host t=98850: input 104 -> scaled 41, damage 60, health 100 -> 40.
- The engine uses `player_meleeDamageMultiplier 0.4` in both builds and the
  retail `player_damage_override` returns 60; `player_damageMultiplier` (general
  scale) differs between runs but is not used for MOD_MELEE.
- `src/game_mp/g_combat_mp.cpp` and `src/game_sp/g_sp_levelstart.cpp` are
  byte-identical to `0b329ed`; the damage-adjacent commits since are front-end /
  quit only. `mods/kbcoop`/`task8shots`/`_stack` match the package; `task8_invuln`
  was off. No revert was made.
- Verified headless first (default set, host + headless client) then headed: a
  headed pure client (800x600) took the swipe; host log
  `task25_health t=96650 before=100 after=40 delta=60`, WM_CLOSE exit 0, no
  Com_ERROR. The package client asserts in the pre-Task-23 animation path
  (`xanim.cpp(4395)`) and could not be measured; the package host was.
- Write-up `docs/task25-zombie-damage.md`; JPGs
  `docs/shots/task25-headed-client-hit.jpg` (800x600 HUD) and
  `docs/shots/task25-headed-client-window.jpg` (window + build title).
  Temp harnesses `%TEMP%\opencode\task25-headed.ps1`,
  `task25-headed-client.ps1`; probe `build\Release\mods\task25probe` (test-only,
  inert unless `task25_probe 1`).

## PREVIOUS SESSION (2026-11-27, Task 24) - window title is the BO1 build identity (DONE)

Task 24 is **DONE** (Task 25, the next task in the sequence, is in the section
above). The window and taskbar title is now exactly
`BO1Zombies Build YYYY-MM-DD HH:MM:SS (<short>[-dirty])`:

- Clean build at commit `8087fd2`: `BO1Zombies Build 2026-11-27 05:15:18 (8087fd2)`;
  dirty build on the same commit: `BO1Zombies Build 2026-11-27 05:25:20 (8087fd2-dirty)`.
  The time is `BO1_BUILD_DATE_TITLE` (local, `%Y-%m-%d %H:%M:%S`) and matches
  `bo1_buildinfo`'s `built local` (`2026-11-27T05:15:18+0100` -> `2026-11-27 05:15:18`).
- `Com_GetBO1WindowTitle()` (static buffer, `src/universal/com_buildinfo.cpp`) is
  passed to `CreateWindowExA` (`src/gfx_d3d/r_init.cpp`, `R_CreateWindow`) and logged
  once per created window as `bo1_windowtitle: "<title>"`. The retail
  `Com_GetBuildOfficialNameR()` still returns `"Call of Duty"` and is no longer used
  for the window; the dedicated console (`win_syscon.cpp`) and crash text are
  untouched.
- `vid_restart` / `r_borderless` / `r_fullscreen`: the engine re-styles and resizes
  the **same** HWND (`R_ResizeWindow`), it does not re-create it, so one
  `bo1_windowtitle:` line per run and the title is identical after every switch
  (0x14CA0000 windowed -> 0x94000000 borderless -> 0x14000000 fullscreen ->
  0x94CA0000 windowed). No `SetWindowText` was added.
- Verified headless first (hidden client on the private desktop: HWND title read back
  exactly, exit 0) then headed (visible 800x600, `+devmap zombie_cod5_prototype`,
  title-bar JPG, WM_CLOSE exit 0, no Com_ERROR). Also launched directly with
  `+set r_borderless 1` and `+set r_fullscreen 1`: 1152x864, title exact, WM_CLOSE
  exit 0. Write-up
  `docs/task24-window-title.md`, JPGs `docs/shots/task24-*`, temp harness
  `%TEMP%\opencode\task24-title.ps1` (posts WM_KEYDOWN/WM_CHAR, no focus needed).
- The short in the title is HEAD at build time: a rebuild after a commit embeds that
  commit's short. `build\Release\BO1Zombies.exe` in this tree was last rebuilt clean.


## LAST SESSION (2026-11-27, Task 23) - the pure client now builds the full 860-node actor tree (DONE)

Task 23 is **DONE**; the next queued task is **Task 24** (window title), in its own fresh
subagent. Both the `.atr` copies were confirmed byte-identical (`animtrees/generic_human.atr`,
282432 B, FNV-1a 32 `e4b8ec4c` in both realms). `ParseNode` prunes every `.atr` node whose name
the loaded scripts do not reference; a pure client's only actor tree is built by
`CGScr_LoadScripts` from cgame's SP server-script set, which does not name 34 AI-only leaves
(the other 2 of the 36 nodes are their parent groups). Fix: `CGScr_LoadScripts` seeds those 34
names into `generic_human`'s names object just before `Scr_PrecacheAnimTrees(SERVER, ..., user=0)`
on a pure SP client (`bo1_animtree_preload`, default 1). Measured: pure client **824 -> 860**
nodes, `resolved=3/37 -> 37/37` (node **and** `XAnimParts`), leaf-name list identical to the
host's (815 each), no `not in this tree` line for the 36, live hits for `ai_zombie_idle_v1`,
`ai_zombie_idle_base`, `ai_zombie_idle_v1_delta`, `ai_zombie_traverse_v1/v2` on both headless and
headed clients. A complete parse was rejected (7378 nodes, `Exceeded limit of 6000 'xanim'
assets`). Also added a receiver guard for the retail assert on a type-5 KnobAll command naming
its own root (`type=5 anim=3 root=3 name=body`; now `bo1_animcmd_root` under `bo1_measure`).
Write-up: `docs/bug-client-zombie-anims.md` (Task 23 follow-up); JPGs
`docs/shots/task23-client-zombie-window.jpg`, `docs/shots/task23-client-tree-860.jpg`.
Diagnostics: `bo1_animtree_check 1|2` (actor tree size/names + parts), `bo1_atr` at
`developer 1`. Remaining open (not Task 23): the client's window lean and the small shift
back/clipping; the FNV hash `553455173` skip that exists on both 860 trees.

## QUEUED TASK SET (2026-11-27) - nine user tasks, ALL NINE DONE

The user gave nine tasks and asked to **save them to `PLAN.md` and `handoff.md`
only** ("do not execute these tasks. just save them to a plan"). Each was then
run in its own fresh subagent, in the order below; all nine are DONE. Read the
PLAN entries (24-32 = **Task 23..Task 31**) for the full scope, files and
acceptance criteria. Task 31 is the last one; nothing is queued after it.

| user # | Task | Short description | Status |
|---|---|---|---|
| 1 | Task 23 | Fix the 36 host-only zombie anims missing on a pure client (824 vs 860 nodes) | **DONE 2026-11-27**: client 860, resolved 37/37, same leaf names as host |
| 2 | Task 24 | Window title: `BO1Zombies Build YYYY-MM-DD HH:MM:SS (<short>[-dirty])` | **DONE 2026-11-27**: title is the port build identity, verified headless+headed |
| 3 | Task 25 | Zombie damage was changed - check and revert it | **DONE 2026-11-27**: verified unchanged, 60/swipe current = package = retail |
| 4 | Task 26 | Crash report: only the zip, no extra files in the crash folder | **DONE 2026-11-27**: 1 file `crash-report.zip` after a verified zip; fallbacks keep the folder |
| 5 | Task 27 | Windowed resize + enable maximize | **DONE 2026-11-27**: maximize 1920x996, 1024x768/1280x720 exact, 640x480 minimum |
| 6 | Task 28 | "waiting for players to load" hides later on client than server | **DONE 2026-11-27**: client hides 1 frame after its own reveal, same 500+750 ms fade as the host |
| 7 | Task 29 | "waiting for players to load" text overlaps the box corner | **DONE 2026-11-27**: header band +6.5/+7.3 vu clear of the border, rows inside, 1/2/10 names at 800x600+1024x768 |
| 8 | Task 30 | Tab board: show the server IP on the host/server too | **DONE 2026-11-27**: host `192.168.1.21:3094` (default-route), client unchanged; port byte order fixed |
| 9 | Task 31 | Options > Game: player name edit box under "Enable Console" | **DONE 2026-11-27**: runtime edit field on the `name` dvar, sanitized, userinfo, archived; keyboard+pad, 1p/2p, host+client Tab |

**Order:** Task 23 -> 24 -> 25 -> 26 -> 27 -> 28 -> 29 -> 30 -> 31, strictly
sequential, each in its own fresh subagent.

**Task 23 - DONE 2026-11-27 (keep the measured numbers):**
- Both realms parse the same rawfile `animtrees/generic_human.atr`, **282432
  bytes**, FNV-1a 32 hash **e4b8ec4c** on both; the copies are byte-identical.
  Server tree **860** nodes / 815 leaves, pure client before the fix **824** /
  781 (34 leaves + 2 groups).
- The client's tree is the cgame-built server-instance tree (`CGScr_LoadScripts`,
  user=0) returned by `CScr_RetrieveAnimTree`; `ParseNode` pruned the AI-only
  leaves because cgame's script set does not name them.
- Fix: seed the 34 AI-only names into `generic_human`'s names object before
  `Scr_PrecacheAnimTrees(SERVER, ..., user=0)` on a pure SP client
  (`bo1_animtree_preload`, default 1). Result: client **860**, `resolved=37/37`
  (node + `XAnimParts`), leaf list identical to the host.
- Complete parse rejected: 7378 nodes, `Exceeded limit of 6000 'xanim' assets`.
- Diagnostics: `bo1_animtree_check 1|2`, `bo1_atr` at `developer 1`.

**Task 24 note (DONE):** the title is exactly
`BO1Zombies Build YYYY-MM-DD HH:MM:SS (<short>[-dirty])`, implemented through
`BO1_BUILD_DATE_TITLE` (`%Y-%m-%d %H:%M:%S`), `BO1_BUILD_GIT_SHORT` and
`BO1_BUILD_GIT_DIRTY` in `Com_GetBO1WindowTitle()`, passed to
`CreateWindowExA` in `R_CreateWindow`. See `docs/task24-window-title.md`.

**Task 25 note:** the animation commits (`95e7c48`, `ff61107`, `2ba4838`) do
not touch damage code; the likely sources are the retail/GSC actor damage
values, `level.overrideActorDamage` hooks, or the `player_*DamageMultiplier`
block in `src/game_sp/g_sp_levelstart.cpp:69-99`. Revert only the damage change.

**Task 27 note:** the reference file
`todos/feature/task14c-window-maximize-resize.md` has the full design (style
bits, `WM_SIZE`/`WM_GETMINMAXINFO` handling, `r_customMode` + `vid_restart`
path, test harness). It remains reference-only until this task is started.

No section below this one was changed; the 2026-11-27 animation/join work and
the earlier state remain as written.

## LAST SESSION (2026-11-27) - headed join fixed, two client issues open

The reported **headed join** bug ("Host 10 Players" + "Join Game" on one PC: the host shows
999 ping and drops the client; the client shows the main menu / later "Lost connection to
host") is **DONE**. Three client-side causes: the boot-time `+connect` was reset by the SP
front end's local `map frontend` listen server (`CL_MapLoading`), the front-end server ate
the remote `challengeResponse` off the shared `ip_socket` (`Com_ServerPacketEvent`), and
the Task 14b waiting panel never hid for a spectator. Fixes: `Com_IsBootJoinPending()`
skips `Com_LoadFrontEnd_SP()` for a pending remote `+connect` (`bo1_joinclient:` line),
`POF_FOLLOW` counts for the panel latch, and `CG_HandleSpecialStateInput` now runs from
`CL_CreateCmd` so **SPACE** toggles third person on a keyboard. Full write-up:
`docs/bug-headed-join.md`; exe `build\Release\BO1Zombies.exe` 11,568,128 B (01:41) copied
into package `2026-11-26-16-43-48-0b329ed` in place.

**Client zombie animations** (headed pure client against a headed listen host): fixed
2026-11-27. Two causes: a pure client had no actor animtree (fell back to the MP player
`bgs` tree) and the snapshot anim commands carried a tree *index* while the client tree has a
different layout (824 vs 860 entries). The client now loads its actor tree from
`Scr_FindAnimTree(CLIENT,"generic_human")` (SP 0x004BD6F0) and the wire carries
`AnimCommandNameHash(name)`; the client resolves it against its own tree. Verified: client
and host probes print the same anim names/weights/times. Write-up
`docs/bug-client-zombie-anims.md`. Follow-up fixed 2026-11-27: the board-tear pose had been
lost because `animscripted`'s type 2 `%body` clear is a non-leaf node and has no
`XAnimGetAnimName`; the plain index fallback then broke walking (`%combatrun` is 775 on the host,
739 on the client). The wire now hashes `XAnimGetAnimNodeName` (leaf xanim name or group `.atr`
name; `debugAnimNames` is now always built); the index encoding is only a fallback. Host logs
`anim=775 name=combatrun`, the client `anim=739 name=combatrun`, `bo1_animcmd_index` 0 on both;
planks and walking work on both. Remaining open issues:
- the client tree still lacks 36 host-only anims (`ai_zombie_spets_*`, `traverse_v1..v7`,
  crawl/shot-leg, `bog_melee_*`); those special animations are skipped on a remote client;
- the client's window *lean* (`window_melee` / `ai_zombie_window_attack_arm_*_out`) is wrong on
  the client while the host is right; the small "shift back"/clipping during the lean is on both
  builds (including the package) and predates the animation fixes.

**Round restart stalls with a late joiner** (seen once): host log
`task8_round arm t=414700` + `kbcoop_points init t=414700`, no following `start_of_round`,
server stuck in `pm=6`. Parked for later as a reference note:
`todos/feature/round-restart-late-joiner.md` (reference only, not part of the task set).

Test recipe: host `build\Release\BO1Zombies.exe` with the package's `fs_b`/mods,
`+set net_port 3094 +set bo1_expectedplayers 1 +devmap zombie_cod5_prototype`, client the
same exe with `+connect 127.0.0.1:3094`, separate `-HomePath` folders. Keep the client
window focused when judging animation (a background listen server throttles).

Updated: 2026-11-26 (Task 16 is **DONE**: its `0xC0000005` crash and the
remaining headless `Timing out client` flake are both fixed, with 10 consecutive
clean 10-player loads. Task 21 final packaging is **DONE**; package
`2026-11-26-16-43-48-0b329ed`, 91 files, 10/10 players from the package, JPG
committed. **That package predates the Task 16 headless fix, so a repackage is
needed to ship it.** Task 18 and Task 11b Part B are STOPPED and parked as a
future feature. Tasks 8-13, 14b, 19, 14c, 15, 16, 16b, 16c, 17 and 11b Part A
are DONE on `main`; **Task 22 (sound device GUID resolution + rescan) is DONE
(2026-11-26)**. Task 14's heavy C++ loading/waiting status screen is MOVED
off `main` to branch `task14-loading-screen` (`d5467d1`). The Task 18 WIP is on
branch `task18-points-persistence` (`e56df26`, handoff
`docs/task18-points-handoff.md`); the reference note is
`todos/feature/points-persistence-and-loadout.md` (reference-only, never
staged). Linux work is STOPPED: Task 11c is STOPPED / WIP on branch
`task11c-linux-dedicated`, Task 11d is deferred; nothing is merged to `main`.
No Windows task remains open. Two changes landed after this summary was written:
the QUIT-to-main-menu fix (`7630ce8`) and **`bo1_zombies` now defaulting to 1** (both
sections below); a third is **the headed front-end black-screen fix**
(`bo1_expectedplayers`, section below). The Task 21 package predates all three and
the Task 16 headless fix.
Read `PLAN.md` (goals, tasks, code locations) and `COMPILING.md` (requirements,
build/run steps) first.

## Offline ZOMBIES -> ONLINE menu (DONE, 2026-11-27)

The user reported that ZOMBIES -> ONLINE on the main menu only showed "No network
connection detected." That is the stock `error_netconnect_popmenu`: the SP front end's
`main_online/online_button1` tests `isSignedInToLive` (hardcoded 0 without BO1_LIVE)
and `isDemonwareFetchingDone` (false without BO1_DW), then opens the popup instead of
`menu_xboxlive`. The first headed attempt also hit the retail `Menus_Open` focus assert
(`ui_shared.cpp(7381)`, `0x80000003`) when `popup_gettingdata` kept
`WINDOWDYNAMIC_HASFOCUS`.

Fix (commit `94f822d`, pushed): `Item_RunEventScript` intercepts the offline
`main_online/online_button1` click and runs the stock transition to `menu_xboxlive`
(`onlinegame 1`, `systemlink 0`, `xblive_autojoin 0`, `ui_gametype zom`,
`ui_mapname zombie_theater`, `open blackout_3d_tv`); `PrivatePartyHost()` returns 1 for
`menu_xboxlive` when BO1_LIVE is not defined; `Menus_Open` clears the stale focus flag
instead of trapping.

Evidence: headed 800x600 shows FIND MATCH / PRIVATE MATCH / LEADERBOARDS /
ZOMBIES SOUNDTRACK (`%TEMP%\opencode\online-headed.png`); the next headed run exited 0
after 329 s; headless `online-items1` (exit 0) logged
`Menus_Open: clearing stale focus flag on menu 'popup_gettingdata'` with no assert/crash.
**Limitation (Private Match is fixed in the next section):** Find Match still opens
`findgame_category` with invalid-category warnings and Leaderboards is DemonWare-backed.
The stock Zombies online menu has no Server Browser entry (that is the MP/System Link path).

## Offline private match lobby + zombies-only main menu (DONE, 2026-11-27)

Commit `8be4a55`. ZOMBIES -> ONLINE -> PRIVATE MATCH opened the stock
`menu_xboxlive_privatelobby`, but only Lobby Chat and Cancel worked: Start Match,
Change Map and the party list were hidden, the Leave Lobby warning had only Cancel,
and the corner printed `Unknown cmd party_timerVisible / party_maxlocalplayers /
party_readyPercentRequired`.

Root cause: offline `GameHost()`, `InLobby()` and `PrivatePartyHostInLobby()` were
stubs returning 0 (and `PrivatePartyHost()` only true inside `menu_xboxlive`), so every
`gamehost inlobby` item and the warning's OK (`!inprivateparty || privatepartyhost`)
stayed hidden; the party dvars the stock items set were never registered, so
`Dvar_Command` failed and the UI printed `Unknown cmd`; `xpartygo` and the `xstart*`
commands were missing; and `partyList` is fed by the Xbox party feeder.

Fix: offline the local listen server is the party host (`xblive_privatematch` +
`com_sv_running`), `partyList` is repointed to feeder 7, `xpartygo` starts
`ui_mapname` through `SV_MapRestart` (bo1_lobbystart path), the missing party
commands are no-ops, and the party dvars are registered with stock defaults.

Evidence: `build\run\private-lobby5` (START MATCH / CHANGE MAP, no Unknown cmd,
`bo1_36000.jpg`), `private-lobby2` (Start Match -> Kino der Toten,
`bo1_70000.jpg`), `private-lobby3` (Leave Lobby? with Leave without Party and
Cancel, `bo1_41000.jpg`). Headed runs exit 0.

Commit `5e5fab1`. The zombies-only build still offered Campaign and Multiplayer in
`main_text`. `UI_ModLockMainMenu_PatchMenus` (ui_main.cpp, next to the FOV patch)
sets `dvarTest bo1_menu_locked`, `enableDvar "1"` and dvarFlags bit 1 on
`main_button1`/`main_button2` in both loc_language variants, so the rows are grey
and unfocusable; `main_text`'s transparent `disableColor` is set to a dim grey.
Evidence: `build\run\mainmenu-lock2\main\screenshots\bo1_30000.jpg`; the log has
`bo1_lockedmenu: main_text/1,2,4,5`. `bo1_menu_locked 1` re-enables both.

Limitations: Start Match always loads `zombie_theater` (Change Map is not a map
picker); the party list shows connected clients only (no Steam party/invite); the
custom-game `xupdatepartystate`/`xpartyupdatedemo` are no-ops.

## Bug fix — headed front end black screen after "Press Any Key" (DONE, 2026-11-26)

Reported: the user's hand-typed headed line (`fs_b`/`fs_h` = `build\Release`,
`fs_cdpath` = `pluto_t5_full_game`, `fs_mods "kbcoop task8shots task10lobby"`, no
`bo1_expectedplayers`) showed `Press Any Key`, then a black screen and no main
menu. Reproduced: splash at ~5-9 s, black from ~9.4 s, still black at 75 s; the
log stopped after `bo1_frontend: no menu on the SP front end for 2500 ms; opening
'main'` and never logged `dec20_Enabled 1` / `bo1_openmainmenu`. A temporary GSC
probe showed `getnumexpectedplayers=4` against `getnumconnectedplayers=1`, the
`all_players_connected` flag never set, `spawnPlayer` never spawned, and
`frontend_player_connect` waited in `wait_for_first_player` forever.

- Root cause: `bo1_expectedplayers` (default **4**) was honoured on the SP front
  end too. `_callbackglobal::spawnPlayer` waits in `synchronize_players` for
  `_load_common::all_players_connected` (`ncon == nexp`), a single local client
  never reaches 4, so `spawned_player`/`first_player_ready` never fired; no
  `Start3DCinematic`, no `dec20`, no menu. The same default also left a solo map
  unspawned (`bo1_waitnames` stayed shown, `hud=0`, `pm_type 4`). Launchers/tests
  passed `+set bo1_expectedplayers 1`/6/8/10, which hid it.
- Fix: `G_f_getnumexpectedplayers` (`src/game_sp/g_scr_sp_players.cpp`) handles
  `SP_IsFrontendMap()` first and returns the front end's own client count (min 1);
  `bo1_expectedplayers` still applies to real maps. `bo1_expectedplayers` default
  **4 -> 1** in `src/qcommon/common.cpp` (bare launch / `Play.bat` are solo; the
  launchers set the party size explicitly).
- Validation (build `build\Release\BO1Zombies.exe` 11,564,032 B, final clean
  banner `BO1 3179c0b 2026-11-26T22:21:38Z Release Win32`, commit `3179c0b`):
  headed user line **exactly** -> splash at 19 s, key at 20 s, main menu at
  24.8-27.9 s (`dec20_Enabled 1`, `bo1_openmainmenu`); headless front end with
  explicit 4 -> menu, exit 0; headless `+devmap zombie_cod5_prototype` with 1 ->
  `bo1_waitnames: hidden`, exit 0; headed devmap with the new default 1 -> in-game
  Nacht (chalk/500 HUD), `bo1_waitnames: hidden t=14443 conn=10 hud=1`. The final
  `3179c0b` build reruns the front end with the default (`bo1_expectedplayers 1`,
  `dec20_Enabled 1`, `bo1_openmainmenu`, exit 0). No
  `Com_ERROR`/assert/`0xC0000005`/Application Error.
- Evidence: `docs/bug-frontend-black-screen.md`, JPGs
  `docs/shots/bug-frontend-black-screen-{before,splash,after,solo}.jpg`; raw frames
  `%TEMP%\opencode\{black-repro,fix1,fix2,solo1}\`.
- Limitations: a 4/10-player host must still set `bo1_expectedplayers` (the
  distribution launcher does); the default 1 means a bare 4-player host starts a
  1-player round (late joiners spectator).

## bo1_zombies now defaults to 1 (DONE, 2026-11-26)

Reported: a hand-typed headed launch from `build\Release` with
`fs_mods "kbcoop task8shots task10lobby"` and **no** `+set bo1_zombies 1` hung as "app not
responding". Reproduced twice (user `fs_h` and a fresh one): the log froze at **20,846 bytes**
right after the loadout default-item block, one core at 100%, no `Server:` line, Windows logged
`Application Hang 1002` for the pid.

- Root cause: `bo1_zombies` defaulted to **0**, so the exe booted the MP half (MP code zones only,
  `config_mp.cfg`, MP menus, no SP `code_post_gfx`/`common_zombie`) while `fs_mods` loaded the SP
  zombie scripts. The MP zone set then lacks content the MP load asks for, and the boot blocks.
  Symbolized from a headless reproduction (`bo1_zombies` off, `fs_mods kbcoop`): the render thread
  (`Backend`, holding `CRITSECT_DBHASH` rec 1) sat in
  `RB_Resource_Update` <- `DB_FindXAssetHeader` <- `Material_Register_FastFile` <-
  `SCR_DrawScreenField` <- `RB_RenderThread` waiting for material `$levelbriefing` (log:
  `render thread waits for material '$levelbriefing'`, `main thread waits for localize
  '@MENU_FILESHARE_MOSTRECENT'`), while the main thread waited in `R_EndRemoteScreenUpdate` for
  that loading-screen update. The known guard for exactly this (`db_registry.cpp:1432`, treat a
  missing asset as missing on the render thread) is gated on `bo1_zombies`. The stop point varies
  with timing: the reported run froze during UI init (20,846 B, one core spinning), a control run
  with the same three mods and `+set bo1_zombies 0` stopped while loading `en_ui_mp`/`ui_mp`
  (130,051 B, waiting) - both are the MP-boot + SP-mod mix.
- Fix (`src/qcommon/common.cpp:2356`): `bo1_zombies` default **0 -> 1**, description "default 1,
  0 selects the MP exe". The comment records why it must not default to 0 (this deadlock) and that
  the value is still read from the command line before `Com_InitDvars`, so `+set bo1_zombies 0`
  still selects MP and is honoured at registration time (the `zombie*_discovered_override` dvars).
- `tools\headless.ps1`: without `-Zombies` the harness now pins `+set bo1_zombies 0`, so MP runs
  keep their old meaning; `-Zombies` still passes 1; a caller `-Commands` value still wins (it is
  appended last).
- Validation (relinked `build\Release\BO1Zombies.exe` **11,564,032 B**, SHA-256
  `99FD1B8C62C9540A1DF197E516BB90BBEBECE84F11A23E51BD7A0628B32C7517`, banner
  `BO1 48ec673 2026-11-26T21:53:20Z Release Win32`; the runs used the
  `f65721c-dirty` build of the same source):
  - `bare-no-flag` (headed, nothing on the command line): `Loading fastfile 'code_post_gfx'`
    (SP zone), `bo1_zombies "1"`, `ui_multiplayer "0"`, `Server: frontend`, splash
    (`ui_skipMainLockout 0`) - previously this command hung.
  - `userline-no-flag` (headed, the reported `fs_b`/`fs_h`/`fs_cdpath` plus
    `fs_mods "kbcoop task8shots task10lobby"`, quotes preserved): all three mods in the
    search path (`mods/task10lobby/task10lobby.iwd`, `mods/task10lobby`, `mods/task8shots`,
    `mods/kbcoop`), `bo1_zombies "1"`, `ui_multiplayer "0"`, `Server: frontend` - no hang.
  - `control-explicit0` (headed, the same line plus `+set bo1_zombies 0`): still hangs
    (log stops mid-line at 130,051 B while loading `en_ui_mp`/`ui_mp`, no `Server:`), so the
    default is what fixes the reported line, not a change in the load path.
  - `mpoptout` (headless, `+devmap mp_mountain`, harness without `-Zombies`): `bo1_zombies "0"`,
    `Server: mp_mountain`, only MP zones unloaded (`code_post_gfx_mp`, `common_mp`), autoquit
    30 s, exit 0 - the MP path is unchanged.
  - `zombie-devmap` (headed, `+set bo1_expectedplayers 1 +devmap zombie_cod5_prototype +
    bo1_autoquit 45000`): `bo1_zombies "1"`, `Server: zombie_cod5_prototype`,
    `mus_zombie_round_start`, autoquit at 45,003 ms, exit 0, no `Com_ERROR`/assert.
  - Evidence: `%TEMP%\opencode\userhang-2217\` (`repro-trace.txt`, the frozen 20,846-byte
    `console_mp.log` copy, `repro-222027.dmp`), `build\run\hangcheck2\main\bo1_threads.log`
    (the headless deadlock reproduction with the symbolized stacks), `build\run\mpoptout\`,
    `build\Release\main\console_mp.log` (the zombie devmap run).
- Build note (machine state changed): the only VS install is BuildTools, and the **64-bit**
  Windows SDK registry root (`HKLM\SOFTWARE\Microsoft\Windows Kits\Installed Roots\KitsRoot10`)
  points at the non-existent `C:\Program Files\Windows Kits\10\` (the SDK is under
  `Program Files (x86)`), so MSBuild's computed include path has no `stdio.h` (`C1083`). Build with
  `cmake --build build --config Release -- /p:UseEnv=true` from a BuildTools `VsDevCmd -arch=x86`
  prompt. `COMPILING.md` troubleshooting has the line.
- Limitations: MP (non-zombie) runs must now pass `+set bo1_zombies 0` (the launchers still pass
  `1` explicitly, which is harmless); the Task 21 package still predates the quit fix and this
  change, so a repackage is still needed. The renamed hung exe
  (`BO1Zombies.hung-11240.exe`) and `BO1Zombies_fix.exe` are **no longer in `build\Release`**
  (checked 22:45); neither this session's build nor its runs delete files there.

## Bug fix — QUIT returns to the main menu (DONE, 2026-11-26)

The user's report ("quit in a zombie game should go to the main menu; it is
stuck in the room with the chair in front") had two causes:

1. The SP front end's `main` menu opens `main_lockout` (the "Press Any Key" boot
   splash) while `ui_skipMainLockout` is 0 and `main_text` (the main menu) when
   it is 1. Nothing in the port set it on the way back from a level.
2. The main menu is a 3D UI on the interrogation-room TV, and the Task 10
   `task10lobby` script had stripped `Start3DCinematic` / `dec20_Enabled` /
   `frontend_amb` / the vision setup, so `main_text` was off-camera (dark room /
   chair) even though the menu stack said `top 'main_text'`. The distribution
   runs `fs_mods "kbcoop task8shots task10lobby"`.

Fix: `Com_SPFrontEndSkipSplash()` (`src/qcommon/common.cpp`, from `Com_Shutdown`,
the `Com_Error` cleanup and `Com_CheckFrontEndAfterError`) sets
`ui_skipMainLockout 1` for a level end (boot unchanged); `CL_BO1FrontEndMenuWatch`
(`src/client_mp/cl_main_mp.cpp`, from `CL_Frame`) opens `main` if the SP front
end has no menu for 2.5 s; `mods/task10lobby/maps/frontend.gsc` + `.iwd` are the
stock retail script plus only `task10_lobby_watch`. Runs `fixtest-1` (no mods)
and `fixtestmod2` (task10lobby) both land on the main menu; `lobbytest-1` keeps
the splash -> menu and the `bo1_lobbylist` LOBBY list. Evidence
`docs/shots/bug-quit-main-menu-{before,after,after-nomod}.jpg`; write-up
`docs/bug-quit-main-menu.md`. The fix commit is **`7630ce8`**; the relinked
`build\Release\BO1Zombies.exe` is **11,563,008 B**, banner `BO1 7630ce8 ...`,
and the shipped-binary rerun `finalcheck-1` is clean (menu at `top
'main_text'`). **The Task 21 package predates this fix and the new
`task10lobby.iwd`; repackage to ship it.** A hung no-args
`build\Release\BO1Zombies.exe` (pid 11240, launched from Explorer, idle) held
the exe during the first relink: it was renamed to
`BO1Zombies.hung-11240.exe` (not killed). That leftover and
`BO1Zombies_fix.exe` are no longer in `build\Release` (checked 2026-11-26
22:45); neither the build nor the runs in the section above delete files there.

## Task 22 — sound device GUID resolution + rescan (DONE, 2026-11-26)

Reported: "Głośniki Realtek is missing ... selected GO:PODCAST and sound goes
to Głośniki Realtek." Root cause: the Realtek endpoint was state 8
(unplugged/not present) when the 20:57 session built its list, so XAudio2 had
four devices; it became active at 20:57:20 and XAudio2 reordered (Realtek 0,
GO 4). The engine cached positional indices, so selecting GO (index 0) opened
Realtek while the log printed the cached GO name. The list was also never
rescanned, and the test-mastering-voice filter hid devices silently.

Fix in `src/sound/snd_driver_xaudio2.cpp`: resolve the selected endpoint by its
DeviceID GUID against the live XAudio2 list at every open
(`SD_XAudio2FindDeviceIndex`), log a moved index, record the actual GUID for the
cinematics, fall back to the live default if the GUID is gone, rescan the list
on every `SD_Init` (`snd_restart`) and remap the selection by GUID/name, log the
raw list/test-voice HRESULTs, and keep a device whose test voice failed instead
of hiding it. Full write-up: `docs/task22-sound-device-guid.md`.

Validated on the final build `build\Release\BO1Zombies.exe` 11,562,496 B
(21:41:18): 5-device enumeration + rescan in `t22-final`, and an index-shift
test that made GO the default mid-run; `snd_restart` logged `device list
rescanned: 'GO' is now index 0 (was 4)` and opened the live GO index, not the
old index 4 (Realtek). Default restored; no Com_ERROR/assert/Application Error.
The menu list refreshes on `snd_restart` (not on a timer); no listening test.

**Follow-up (option A, DONE):** the initial default now follows the Windows
**multimedia** role (`DefaultMultimediaDevice 0x2`), then console (`0x1`), global
(`0xF`), game (`0x8`), then the first device. It logs
`Windows default device (multimedia role 0xb): list 0 'Realtek'`; a saved
in-game selection still wins and logs
`using saved device 1 'Steam'; Windows default is 0 'Realtek'` (and the rescan
equivalent). Final build `build\Release\BO1Zombies.exe` **11,564,032 B**
(2026-11-26 22:34:45); clean-profile run picked Realtek; saved-Steam run picked
Steam and logged the override; `t22b-final` exit 0, no errors. A "System Default
(Windows)" menu entry (option B) is not implemented.

## Plan state (2026-11-26)

- **Order:** `Task 14b -> Task 19 (ping) -> Task 14c -> Task 15 -> Task 16 ->
  Task 16c -> Task 16b -> Task 17 -> Task 18 (STOPPED / parked feature) ->
  Task 20 (DONE) -> Task 21 (DONE, LAST)`. **Task 18 (points persistence) and
  Task 11b Part B are STOPPED / parked as a future feature (user instruction
  2026-11-26); do not start them without an explicit user request.** `main` has
  no Task 18 implementation; the WIP is branch `task18-points-persistence` at
  `e56df26` with the resumable handoff `docs/task18-points-handoff.md`, and the
  reference note is `todos/feature/points-persistence-and-loadout.md`.
  **Task 20 is DONE (2026-11-26) and Task 21 (packaging, LAST) is DONE
  (2026-11-26); it shipped Task 20's `runtime\` under the same build id.**
  **Task 16 is DONE (2026-11-26):** its `0xC0000005` crash was fixed in
  `78bef4b`, and the remaining headless `Timing out client` flake was a
  D3D9Ex `Present` device stall on the headless private desktop, fixed by
  skipping `Present` (and the invisible loading video) for headless clients;
  10 consecutive 10-player loads passed 10/10. **The Task 21 package predates
  this fix; repackage to ship it.** **Task 16b is DONE (2026-11-26, code commit
  `a951fd5`)**, **Task 16c is DONE**, and **Task 17 is DONE (2026-11-26)**. Task
  11b is a lettered track (Part A DONE, Part B parked with Task 18). Task 14
  (heavy C++ status screen) is not mainline: it is on branch
  `task14-loading-screen`.
- **Task 20 (full "build everything" verification) DONE (2026-11-26).** Build id
  **`2026-11-26-16-43-48-0b329ed`**, source `main` @ `0b329ed` clean, output
  `C:\dev\projects\github\bo1zmax_full_game\build_verification\2026-11-26-16-43-48-0b329ed\`
  (plain files, no git). Step-0 commit `0b329ed` reads `localization.txt` and
  the optional `codlogo.bmp` from the game install when they are not in the
  working directory; `cod.bmp` is not read. Fresh out-of-tree configure/build
  both exit 0 (MSVC 19.44.35230.0, CMake 4.5.1, DirectX SDK June 2010, Win32);
  `BO1Zombies.exe` **11,317,760 B** SHA-256
  `e2f1d8545044750c7e1c4143b4d1e895b23cc8857e0124569db6ba1482dd56e7`, PDB
  **13,725,696 B**. Runtime 80 files / 36,697,976 B: exe/PDB, runtime DLLs only,
  the 12 shipped mods + `mods\README.md`, `main\playlists_sp.info`, no game data
  and no `localization.txt`. **11/11 zones boot PASS** from
  `pluto_t5_full_game` through `fs_cdpath`; every log has `Server: <zone>`, the
  `bo1_loosefile: ... using the game install copy` line and no
  `Com_ERROR:`/`BO1_HEADLESS ASSERT`; 10 zones print both `fs_mods: hooks`
  lines, `zombietron` (Dead Ops) has no hook chain (Task 9 behaviour).
  `pluto_t5_full_game` before/after identical (427 files, 12,138,748,288 B,
  listing SHA-256 `b228b44f...fdc1c`, 0 diffs). JPG
  `docs/shots/task20-build-smoke.jpg` (800x600, 97,369 B, SHA-256
  `c0668c4f...c58c`, real headed runtime frame) + `smoke\` copy;
  `manifest.md`/`build-info.txt` have every runtime hash.
  `docs/task20-build-verification.md` is the full write-up. **Task 21 shipped
  this exact build id and is DONE (2026-11-26).**
- **Task 17 (overhead/Tab player colours) DONE (2026-11-26).** Shared
  `CG_ZombieClientColor(clientNum, color)` (`src/cgame/cg_drawtools.cpp/.h`)
  reads `cg_ScoresColor_Gamertag_0..9`; both `CG_RelativeTeamColor`'s zombie
  my-team branch (overhead names) and `CG_ScoreBarZombieColor`'s Gamertag path
  (Tab row text) use it, so a client has the same RGB in both places. `_0.._3`
  keep the retail SP white/pale blue/gold/pale green; new `_4.._9` defaults are
  cyan/orange/magenta/lime/pink/lavender (client 0..9 unique, no `% 4` repeat).
  `cg_zombieClientColors` default **1** = palette; **0** = literal match (both
  use `g_TeamColor_MyTeam` green). Spectator, alt-team-indicator, enemy,
  `cg_ScoresColor_Player` bar and scorebar materials/layout untouched. One-time
  tag-16 `bo1_clientcolors:` line logs the live table on the first Tab draw.
  Runs: `t17-10p-a` 10/10, `t17-8p-a` 8/8, `t17-6p-a` 6/6, `t17-6p-off-a` 6/6
  toggle 0; all exit 0, zero Com_ERROR/assert/timeout/0xC0000005, only the six
  known `_gameskill.gsc:573/578` errors. JPGs (800x600):
  `docs/shots/task17-player-colors.jpg` (10p Tab, 131,792 B),
  `task17-overhead-colors.jpg` (10p overhead, 102,868 B, Player 2 pale blue /
  Player 3 gold), `task17-tab-green.jpg` (114,971 B) and
  `task17-overhead-green.jpg` (98,574 B) for toggle 0. Full write-up
  `docs/task17-player-colors.md`; build `BO1Zombies.exe` 11,552,256 B. Test-only
  `mods/task17shots` (inert without `task17_overhead 1`); temp runner
  `%TEMP%\opencode\task17-run.ps1`. Commit `7e98695`.
- **Task 16 (DONE, 2026-11-26) — crash and headless `Present` stall fixed.** The
  crash was a **write to address 0** inside the local 32-bit `VCRUNTIME140.dll`
  `memcpy` (`+0xECE3`), called from `Unlock_Bink_textures2`
  (`src/gfx_d3d/r_cinematic.cpp`) on the render thread. `LockRect`'s HRESULT was
  ignored and the `_D3DLOCKED_RECT lr` uninitialised, so a failed lock
  (lost/reset device while the Bink unlock callback was queued during map load)
  copied through `lr.pBits=0/5/0xA`, `lr.Pitch=0`. Six WER dumps (2026-11-25
  23:53 through 2026-11-26 12:17) have the signature. Fix `78bef4b`:
  `R_Cinematic_UnlockBinkPlane` guards all four plane locks and
  `Sys_HeadlessExceptionFilter` scans the exe stack range for a DLL fault.
  The **remaining `Timing out client` flake was not an asset wait**: the render
  thread's `RB_SwapBuffers` -> `IDirect3DSwapChain9::Present` blocked inside the
  driver on the headless private desktop while it held `CRITSECT_DBHASH` in
  `SCR_UpdateScreen`; the main thread then waited on DBHASH/`CreateVertexBuffer`
  and never finished `CG_Init`. Measured thread dumps in
  `build\run\t13-t16-{diag-p-c6,fix-a-c2,fix-b-c10}\main\bo1_threads.log`.
  Fix: headless clients skip `Present` (`rb_backend.cpp`), skip the invisible
  loading video (`common.cpp`), and use a `D3DLOCK_DONOTWAIT` Bink plane lock
  (`r_cinematic.cpp`); headed clients keep the retail path. Headless-only
  diagnostics (DBHASH owner in the thread dump, 10 s asset-wait state, timed DB
  completes) are kept. Build `BO1Zombies.exe` **11,556,864 B** 19:55:12,
  SHA-256 `4BFD2F5B...894FC4`. **10 consecutive 10p loads all 10/10**, zero
  timeout/Com_ERROR/assert/0xC0000005; 6p 6/6 x2 and 8p 8/8 x2; a killed client
  frees its slot without a deadlock; a fresh 7th client late-joined: host
  `n=7 rn=3`, Player 7 spectator. Full write-up `docs/task16-crash.md` section
  8; JPG `docs/shots/task16-asset-wait-fix.jpg` (800x600, 132,088 B, ten rows)
  and the older `task16-10p-clean-load.jpg`. **The Task 21 package predates this
  fix; repackage to ship it.** Fix commit **`e559c71`**.
- **Task 16c (generated build info) DONE (2026-11-26, commit `14c389a`).**
  `cmake/build_info.cmake` + `cmake/bo1_build_info.h.in` generate
  `<build>/generated/bo1_build_info.h` from the git SHA/short/branch/dirty state
  and build date; the `bo1_build_info` build target refreshes it on every build
  (only on content change) and `com_buildinfo.cpp` recompiles via
  `OBJECT_DEPENDS`. Clean build at `14c389a`: SHA
  `14c389a1d448033c3548341981cf44f72869127f`, short `14c389a`, branch `main`,
  dirty 0, UTC `2026-11-26T13:41:35Z`, Release, Win32, MSVC 19.44.35230.0
  (CMake 4.5.1); `BO1Zombies.exe` 11,493,376 B. A tracked docs edit without a
  CMake re-run rebuilt as `14c389a-dirty` (`BO1_BUILD_GIT_DIRTY 1`); removing it
  returned dirty 0. `-DBO1_BI_GIT=` gives SHA/short/branch `unknown`, dirty 0 and
  `BO1_BUILD_GIT_STATUS "git unavailable: BO1_GIT_EXECUTABLE is empty"`.
  Runtime: second startup line `BO1 <short>[-dirty] <UTC> <config> <arch>`,
  `bo1_buildinfo` (all fields), `bo1_version`, the `version` suffix
  `| port build ...`, `BO1 build: ...` first in `main\bo1_emergency.log`, and the
  menu label `COD_T5_R MP.61 [CL:794515] 14c389a 2026-11-26`. The retail
  `7.0.61 ... Nov 2010` / SP `7.0.152 ... Sep 2011` strings stay for
  compatibility and are labelled apart. Doc `docs/task16c-build-info.md`; JPG
  `docs/shots/task16c-build-info.jpg` (800x600, 106,312 B, real `Press Any Key`
  frame with the version line). Task 16b must call
  `Com_GetBO1BuildInfo()`/the `BO1_BUILD_*` macros at crash time, never git.
- **Task 16b (crash report bundle) is DONE (2026-11-26, code commit `a951fd5`,
  `docs/task16b-crash-report.md`, JPG `docs/shots/task16b-crash-report.jpg`,
  sanitized sample `docs/task16b-crash-report-sample.txt`).** Every unhandled
  exception (headless/logging/miniDumper/PrivateUnhandledExceptionFilter), fatal
  `Com_Error`/`Sys_Error`, fatal assert, `std::terminate`, purecall and invalid
  CRT parameter goes through `src/win32/win_crashdump.cpp` and one
  `InterlockedCompareExchange` guard. It writes
  `Documents\BO1Zombies\crashdumps\<YYYYMMDD-HHMMSS>-<shortsha>[-dirty]-<client|server>\`
  (Documents known folder, OneDrive-safe; `%USERPROFILE%\Documents`,
  `%LOCALAPPDATA%`, exe last resort; `bo1_crash_dump_dir` override) with a
  **binary** `MiniDumpWriteDump` `crash.dmp` (`MDMP`, `MiniDumpNormal`), a
  **text** `crash.txt` header (Task 16c SHA/date/branch/dirty, OS, GPU/driver,
  CPU/RAM, role/map/players, exception, dump size/magic), `report.md`,
  `system.txt`/`dvars.txt`/`mods.txt`/`log-tail.txt`, log copies, `README.txt`
  and the in-process store-only `crash-report.zip`. A headed crash shows a
  bounded 60 s "Crash report saved" dialog (TaskDialog/MessageBox); headless and
  dedicated never block. `bo1_crashreport_open`/`_zip`, `bo1_crash_test` and the
  crash cvars are registered; retention is 20 reports/2048 MB, marker-only,
  oldest first. No git is run at crash time. Clean build `a951fd5`,
  `BO1Zombies.exe` 11,549,696 B; tests: Documents client report
  `20261126-152557-a951fd5-client` (dump 90,423 B MDMP, zip 1,407,868 B/11
  entries), clean server `%TEMP%\opencode\t16b-clean-server\20261126-152641-a951fd5-server`,
  Com_Error/assert/std::terminate, dump/zip/fallback/retention failure injection,
  `bo1_crashreport_zip`/`_open`, 60 s dialog timeout (exit 3 after 73 s). The
  PDB CodeView name fix (`$<TARGET_PDB_FILE_NAME:BO1Zombies>`) makes function
  symbolization work. Task 17 is DONE (2026-11-26, `docs/task17-player-colors.md`);
  Task 18 is STOPPED / parked as a future feature (2026-11-26), so Task 20 is
  next.
- **Task 19 DONE (2026-11-26)**: ping column on the zombie Tab board. Name
  `0.625` -> `0.525`, Ping `0.1f` `CGAME_SB_PING` alignment 2 as the rightmost
  column; solo table count 5; header right-aligned; 20-unit extra right inset
  clears the zombie score bars' own `3000`. Evidence JPG
  `docs/shots/task19-ping-scoreboard.jpg` (800x600, 132,017 B, 10 rows, pings
  24/39/33/48/38/27/50/32/49/43); 8p/6p clean too. Full write-up and data path:
  `docs/task19-ping.md`. Build `BO1Zombies.exe` 11,490,816 B. No online table or
  server/network change. Commit `275443c`.
- **Task 14b DONE (2026-11-26)**: minimal names-only
  `waiting for players to load:` list; `docs/task14b-waiting-list.md`, JPG
  `docs/shots/task14b-waiting-list.jpg`.
- **Task 15 DONE** at `2ed934e`.
- **Task 11c (Linux dedicated server): STOPPED / WIP.** The user stopped Linux
  work on 2026-11-26. Work is preserved on branch `task11c-linux-dedicated`
  (based on `2ed934e`) with a resumable handoff at
  `docs/task11c-linux-handoff.md` on that branch; `main` keeps only the plan
  entry. Do not merge/push it to main, do not restart it without an explicit
  user request, and do not claim the Linux build is green or that a client
  connected.
- **Task 11d (full Linux client): STOPPED / DEFERRED.** Only an explicit user
  request can start it; it is not a flag on Task 11c.
- **Task 14 C++ status-screen changes are MOVED to branch
  `task14-loading-screen`** (head `d5467d1`; feature commits `373495d`, `8db0d04`,
  `d5467d1`). They were reverted from `main` on 2026-11-26; the doc and JPGs live
  on the branch. The mainline waiting screen is **Task 14b, DONE (2026-11-26)**.
- **Task 14b** (names-only "waiting for players to load:" list) is **DONE
  (2026-11-26)**; **Task 14c** (minimize button on the CoD window, incl. the
  `R_ResizeWindow` follow-up) is **DONE (2026-11-26)**. Task 16 is **DONE
  (2026-11-26)**; Task 18 is stopped/parked, so no executable Windows task
  remains (Task 20 and Task 21 are DONE; the package needs a rebuild to include
  the Task 16 fix).
- **Stuck-helper rule:** poll every 60 s; if no game/helper progress, kill only
  agent-started stale helper/wait-probe processes, verify the committed outcome
  and continue. Never wait indefinitely on a session whose outcome is already
  `succeeded`.
- **Untracked `todos/` is user reference-only:** never stage it. The four
  0-byte `task8*` artifacts (`task8-dry.ps1`, `task8fast{6,8,10}d.cfg`) stay
  unstaged too.

## Task 20 — full build verification (DONE, 2026-11-26)

Full write-up: `docs/task20-build-verification.md`. Output
`C:\dev\projects\github\bo1zmax_full_game\build_verification\2026-11-26-16-43-48-0b329ed\`
(build id `2026-11-26-16-43-48-0b329ed`). Plain file tree, never a git repo.
All source commits in `bo1zm10`; `pluto_t5_full_game` read in place only.

- **Step 0 (commit `0b329ed`).** `Win_InitLocalization` used a relative
  `FS_FileOpenReadText("localization.txt")` and asserted when it was missing.
  New `Sys_CmdlineInstallDir`/`Sys_InstallDir`/`Sys_ResolveLooseFile`/
  `Sys_LooseFile_LogStartup` in `src/win32/win_common.cpp/.h`: working
  directory first, then `<install>\<name>`, with the install from `fs_cdpath`
  when registered, else the same command-line parse `DB_CmdlineInstallDir` used
  (now shared). `win_localize.cpp`, `win_syscon.cpp` (optional `codlogo.bmp`),
  `db_registry.cpp` and `common.cpp` (logs the note after `FS_InitFilesystem`)
  use it. `cod.bmp` is not read. `mods/README.md` already existed and is the
  per-mod detail; `COMPILING.md` notes the fallback.
- **Fresh build.** Configure
  `cmake -S ... -B <root>\build -G "Visual Studio 17 2022"
  -DBO1_GIT_EXECUTABLE=C:/dev/software/git/cmd/git.exe
  "-DDXSDK_DIR=C:/dev/software/Microsoft DirectX SDK (June 2010)"` exit 0
  (`logs\configure.log`); `cmake --build <root>\build --config Release` exit 0
  (`logs\build.log`), no compiler/linker errors (only 100 known `LNK4099`
  `libvpx.pdb` warnings). `BO1Zombies.exe` **11,317,760 B** (SHA-256
  `e2f1d854...d56e7`), `BO1Zombies.pdb` **13,725,696 B**. Task 16c header:
  `0b329ed`, dirty 0, `main`, `2026-11-26T15:44:09Z`, Release/Win32; every smoke
  log shows `bo1_version "BO1 0b329ed ... Release Win32"`.
- **Runtime (what Task 21 ships).** 80 files / 36,697,976 B: exe/PDB; runtime
  DLLs only (`binkw32`, the five Steam DLLs, `d3dx9_43`, `xinput1_3`,
  `msvcp140`, `vcruntime140`); `main\playlists_sp.info`; `mods\` from the repo
  with the 4 default + 8 optional mods and `mods\README.md`. Excluded: `mapkit`,
  `task4shots`..`task7shots`, `task11ded`, `task12audit`, `task13scale`,
  `task17shots`; nothing from `build\Release\mods`. No game data, no
  `localization.txt`/`codlogo.bmp`/`cod.bmp`; the only `.iwd` is
  `mods\task10lobby\task10lobby.iwd`. Two early `BO1 build:` run logs written
  next to the exe were moved to `%TEMP%\opencode\task20-runtime-strays\`.
- **Smoke (dedicated/headless, one zone at a time).** All 11 zones exit 0 after
  47-48 s with `Server: <zone>`, the
  `bo1_loosefile: 'localization.txt' ... using the game install copy '...pluto...'`
  line, no `Com_ERROR:`/`BO1_HEADLESS ASSERT`, and `bo1_autoquit ... Quitting.`:
  `zombie_cod5_prototype`, `zombie_cod5_asylum`, `zombie_cod5_factory`,
  `zombie_cod5_sumpf`, `zombie_theater`, `zombie_pentagon`,
  `zombie_cosmodrome`, `zombie_coast`, `zombie_temple`, `zombie_moon`,
  `zombietron`. Ten print both `fs_mods: hooks of mods/kbcoop` and
  `mods/task8shots`; `zombietron` is Dead Ops Arcade and never runs
  `_zombiemode_ffotd`, so it has no hook line (same as Task 9; boot/no-error
  pass). Logs `smoke\<zone>.log` (702,309-798,709 B), summary
  `logs\smoke-summary.txt`.
- **JPG.** Automated headed 800x600 run of the fresh runtime exe on
  `zombie_cod5_prototype` (`r_fullscreen 0`, `r_customMode 800x600`,
  `bo1_expectedplayers 1`), `PrintWindow` client capture:
  **`docs/shots/task20-build-smoke.jpg` 800x600, 97,369 B**, real in-game Nacht
  frame (Round chalk, 500 HUD); copy `smoke\task20-build-smoke.jpg`. Headed log
  `smoke\headed.log`: `Server: zombie_cod5_prototype`, install-copy line, both
  hook lines, no Com_ERROR/assert, exit 0.
- **`pluto_t5_full_game`.** Before/after listings
  `logs\pluto-files-{before,after}.txt` + summaries: 427 files,
  12,138,748,288 B, listing SHA-256
  `b228b44f0f10eec260bcabd3e51d7c55127498de8b016959a3fec92ec99fdc1c` both times,
  `Compare-Object` 0 diffs. Never copied, written or modified.
- **Manifest/info.** `manifest.md` (commands, toolchain, full 80-file hash
  table, mod list, zone table, pluto, git status) and `build-info.txt`
  (`build_id`, `date`, `sha`, `short_sha`, `dirty`, `exe_sha256`, `toolchain`,
  plus the `BO1_BUILD_*` values).
- **Limitations.** Boot/return-to-menu only, not the 10-player soak; no
  per-zone JPGs; `zombietron` hook exception; `GetFileAttributesA`/`MAX_PATH`
  lookup; Task 16 was still WIP when this tree was built (it is DONE now, but
  its headless fix is **not** in this tree) and Task 18 parked untouched. Task 21
  shipped it (DONE).

## Task 21 — final packaging + README (DONE, 2026-11-26)

Full write-up: `docs/task21-package.md`. Output
`C:\dev\projects\github\bo1zmax_full_game\distribution\2026-11-26-16-43-48-0b329ed\`
(plain files, no git repo; the same id as Task 20). **91 files / 37,149,507 B**;
90-file payload SHA-256
`3c31ea70834134f99c2154063c7e3e90cb9b0fbd26b9f2dd1684aabcf86ac5b5`.
The package is Task 20's `runtime\` plus `README.md`, `build-info.txt`,
`bo1zmax.cfg`, the four `.bat` wrappers, `tools\launch.ps1` and three evidence
JPGs under `screenshots\`. All **80/80** runtime files (exe, PDB, DLLs, mods,
`main\playlists_sp.info`) match Task 20 by SHA-256; no game data, no MapKit, no
test mods; the only `.iwd` is `mods\task10lobby\task10lobby.iwd`; 0 absolute
paths in every `.ps1`/`.bat`/`.cfg`/`.md`/`.txt`; no `.git`.

- **Launcher.** `tools\launch.ps1` uses `$PSScriptRoot`, resolves the data in
  the documented order (`-GameDir` -> cfg `GameDir=` -> `gamedir.txt` ->
  sibling -> inside package), validates `zone\Common` + `main\iw_00.iwd`, then
  sets `fs_b`/`fs_h` (the port's names for `fs_basepath`/`fs_homepath`),
  `fs_cdpath`, `fs_mods`, `bo1_zombies 1`, 800x600 windowed and the mode line.
  Modes: Host (`-Players 1` for `Play.bat`, 10 for `Host 10 Players.bat`), Join
  (`+connect`, prompt/bat), Dedicated (`bo1_headless 1 dedicated 1` + 10-player
  dvars). Test-only switches `-Headless`, `-HomePath`, `-LocalPort`, `-Name`,
  `-ClientCommands` (headless only), `-NoInactivity`, `-AutoQuitMs`,
  width/height/fps. No `bo1_testclient_*`/`bo1_clientCommands` on a headed host.
- **X: test.** `subst X: %TEMP%\opencode\task21-smoke`; distribution copied to
  `X:\bo1zmax`; `X:\pluto_t5_full_game` is a junction to the real assets; all
  runs came from the copy with per-slot `fs_h` under `%TEMP%`; `subst X: /d`
  removed at the end. The real assets and the distribution were not deleted.
- **Modes tested.** `Play.bat` and `Host 10 Players.bat` (server marker in 3 s,
  window closed with `WM_CLOSE`, launcher exit 0); a 30 s Dedicated smoke
  (exit 0, `Server:`, install-copy line, both hook lines, autoquit); the
  10-player run below. After the last launcher guards were added, a 20 s
  dedicated smoke of the shipped launcher also passed (exit 0, same lines).
- **10 players.** Clean run `t21-10p-e`: dedicated host from
  `launch.ps1 -Mode Dedicated -Players 10 -NoInactivity` plus 10 headless pure
  clients from `launch.ps1 -Mode Join -Headless` (`fs_h` per client, local
  ports 29160+100*N; Player 1 launched last at 800x600/30 fps). Host log:
  `bo1_waitnames: 10 names`, `task8_spawn t=45850 n=10`,
  `start_of_round t=56100 rn=1 n=10 unfrozen=10`, `bo1_autoquit: 220005 ms ...
  Quitting.`; all 10 clients `connection state 10` and exit 0; across all 11
  logs `Com_ERROR:` 0, `BO1_HEADLESS ASSERT` 0, `Timing out client` 0,
  `Exceeded limit` 0, `0xC0000005` 0. Player 1's headless-only
  `bo1_clientCommands` schedule took
  `bo1_backbuffer: back buffer 800x600 saved to main\screenshots\task21-10p.jpg`
  (10 rows, `Player 1`..`Player 10`). Retries, all recorded not counted:
  `t21-10p-b` 9/10 (shared local port -> `-LocalPort`), `t21-10p-c` 10/10 but
  passive clients kicked for inactivity (`Com_ERROR: Server Disconnected -
  Kicked from server due to inactivity` -> `-NoInactivity`), `t21-10p-d` 9/10
  with the known Task 16 asset-wait flake on Player 1 (`Timing out client #0`).
- **No `localization.txt` in the package.** Every run logs
  `bo1_loosefile: 'localization.txt' is not in the working directory; using the
  game install copy 'X:\pluto_t5_full_game\localization.txt'` (Task 20 step-0
  fallback).
- **`pluto_t5_full_game` unchanged.** 427 files / 12,138,748,288 B before and
  after; listing SHA-256
  `108d539a5510c0f23f3365e08e4691e37e147e4bb41a2d8b5c5ecbf156ed9c21` both
  times; `Compare-Object` 0 diffs; 0 files with a new LastWriteTime.
- **JPGs.** `docs/shots/task21-package.jpg` (800x600, 135,104 B, SHA-256
  `80ec6e55a96e153f1914d796f2c0eb93284500e68bbd705affd8cbcdb151cc23`) is a
  real two-panel composite: top = native crops of the real package folder in
  Explorer, bottom = the real 10-row Tab frame from the clean 10p-e run; both
  labelled. Also `docs/shots/task21-package-layout.jpg` (800x600, 116,512 B).
  Copies in the distribution `screenshots\` plus the raw
  `task21-game-10p.jpg` (173,965 B).
- **Limitations.** One map (Nacht) with 10 players in this package; optional
  mods not re-tested in combination; LAN/Internet on two machines not run; the
  dedicated server is loopback-only in this build (the README says so and points
  LAN play at the windowed host); `screenshotJpeg` writes to the package
  `main\screenshots`, not `fs_homepath`.
- **Next:** Task 16 is **DONE (2026-11-26)**, but this distribution was built
  from `0b329ed` before the headless `Present` fix. **A repackage (Task 21
  rerun) is needed** to ship the current `main`; Task 18/11b Part B stay parked.

## Task 14c — minimize button on the CoD window (DONE, 2026-11-26)

One-line style change in `R_CreateWindow`'s normal-window `else`
(`src/gfx_d3d/r_init.cpp:1795`): `style = WS_VISIBLE | WS_CAPTION | WS_SYSMENU |
WS_MINIMIZEBOX;` (code `0x10C80000` -> `0x10CA0000`). Runtime `GWL_STYLE` is
`0x14C80000` -> `0x14CA0000` because Windows adds `WS_CLIPSIBLINGS`
(`0x04000000`); the effective delta is `WS_MINIMIZEBOX` (`0x00020000`). The
borderless (`WS_POPUP|WS_VISIBLE`) and fullscreen (`0x80000000`, exStyle 8)
branches are untouched, and no handler was added: `MainWndProc` already forwards
`WM_SYSCOMMAND` except 61760 to `DefWindowProc` (`win_wndproc.cpp:323-329`);
`WM_ACTIVATE` -> `VID_AppActivate` (`:443`, `:499-511`) handles
`g_wv.isMinimized`, and `WM_CLOSE` (`:460-464`) still quits.

Automated run `t14c-c` (headed 800x600, `+set bo1_zombies 1 +set
bo1_expectedplayers 1 +devmap zombie_cod5_prototype`, Nacht): style
`0x14CA0000`/exstyle `0x00000100`, client `800x600`/window `816x639`;
`WM_SYSCOMMAND`/`SC_MINIMIZE` -> `IsIconic` true in 109 ms (minimized style
`0x34CA0000`, client `0x0`), still iconic after 3 s, process alive;
`SW_RESTORE` -> not iconic, client exactly `800x600`, style `0x14CA0000`, CPU
78 ms/s and two frames differ; repeated (104 ms, 125 ms/s); `WM_CLOSE` exited 0
after 1 s, `headed.ps1` `exit code 0 (quit normally) after 26 s`. Zero
`Com_ERROR`/assert/`0xC0000005`/device-lost/timeout. Build exit 0,
`BO1Zombies.exe` 11,490,816 B. Borderless `0x94000000`/exstyle 0 (no minimize
box) and fullscreen `0x14000000`/exStyle 8 unchanged; both exit 0.

Evidence: JPGs `docs/shots/task14c-window-minimize.jpg` (800x600, 93,472 B,
in-game Nacht frame after restore) and `docs/shots/task14c-titlebar.jpg`
(816x639, 102,434 B, full window: minimize dash + disabled maximize + close X).
Doc: `docs/task14c-window.md`. Transcripts/logs
`%TEMP%\opencode\task14c-window\t14c-{c,before,borderless2,fullscreen2}-*`.
Commit `edf53a2`.

**Resize-path follow-up (2026-11-26, commit `3847095`).**
`R_ResizeWindow`'s normal-window branch (`r_init.cpp:796-801`) re-applied
`13107200` (`0x00C80000`, no minimize box), so a `vid_restart`/resolution change
removed the button until restart. It now sets
`13107200 | WS_MINIMIZEBOX` (`0x00CA0000`). Unattended headed run
`t14c-resize-after2` (800x600, `+set r_borderless 0 +set r_customMode none +set
r_mode 800x600 +set bo1_testclient_realwindow 1 +exec t14c-resize`; cfg
`build\Release\main\t14c-resize.cfg` schedules `r_mode`/`vid_restart` at
30/32/40/42/50/52 s after CA_ACTIVE): `Resizing 1024 x 768 window`, then
`Resizing 800 x 600 window`; runtime style `0x14CA0000` after both; client
`1024x768` then `800x600`; exactly one `Game window successfully created.` (the
HWND was not re-created); two 3 s minimize/restore cycles held; exit 0 after
88 s; 17,431-line log, no `Com_ERROR`/assert/`0xC0000005`/device-lost/timeout.
Pre-fix control `t14c-resize-before2` (same test, `style = 13107200`) measured
`0x14C80000` after both resizes, so the test detects the regression. Build exit
0, `BO1Zombies.exe` 11,490,816 B (13:07:51; final rebuild 13:27:13, same .text
SHA256). JPG `docs/shots/task14c-titlebar-vidrestart.jpg` (816x639, 98,919 B,
title bar after the 1024x768 -> 800x600 resize + second restore). Transcript:
`%TEMP%\opencode\task14c-window\t14c-resize-after2-transcript.log`. Next: **Task
16**.

Limitations: maximize was not added; minimize behaves like Alt+Tab (engine
`isMinimized` 5 ms sleep); fullscreen/borderless switches can still re-create
the window and have no minimize box by design. One early exploratory run had
the second minimize self-restore after ~1 s; it did not reproduce in the clean
run.

## Task 19 — ping column on the zombie Tab scoreboard (DONE, 2026-11-26)

Change: `src/cgame/cg_sp_hud.cpp` only. `s_sbColumnsZombieSolo` is 5 columns
(name `0.525`, Points/Kills/Headshots `0.125` each, Ping `0.1f`
`CGAME_SB_PING` alignment 2); `CG_SP_GetScoreboardInfo` returns 5 for the solo
zombie path and logs `CG_SP scoreboard: 5 fields, zombie solo table, ping
right`. The header honours alignment 2; the ping column reserves 20 extra
virtual units on its right (24 total with the existing 4) so the zombie score
bars' duplicate `3000` at the board's right edge does not run under the ping
values. Online table, server and network unchanged.

Data path: `SV_CalcPings` -> `svs.clients[].ping` -> `SV_GetClientPing` ->
`clientState.score.ping` (`g_active_mp.cpp:2422`) -> `CG_CopyScoreFromClientState`
(`cg_snapshot_mp.cpp:1536`) -> `ci->score.ping` -> `CG_SP_DrawClientScore` case
3. Both interval dvars are min=max=1 so the value is ms; refresh is per new
snapshot (`sv_fps` 20), and the server average covers up to 32 ACKed frames.

Evidence: JPG `docs/shots/task19-ping-scoreboard.jpg` (800x600, 132,017 B,
10 rows; pings 24/39/33/48/38/27/50/32/49/43; Points 3000, Kills/Headshots 0).
Clean runs `t19-10p-d` (10/10), `t19-8p-c` (8/8, pings 22/12/49/48/42/41/25/40)
and `t19-6p-b` (6/6, pings 25/21/48/48/13/25), all exit 0, zero
Com_ERROR/assert/timeout/Exceeded limit, only the 6 known
`_gameskill.gsc:573/578` errors. Logs `%TEMP%\opencode\t19-*`. Doc:
`docs/task19-ping.md`. Limitations: loopback pings are 12-51 ms, a listen-host
local client shows 0, 999 means inactive, English `Ping` only. Failed attempts
`t19-8p`/`t19-10p-b`/`t19-10p-c` were the known Task 16 client-load flake and
were rerun. Next: **Task 14c** was next and is now DONE; **Task 16 is IN
PROGRESS / WIP** (crash fixed in `78bef4b`, headless asset-wait flake remains).

## Task 15 — Options -> Audio device selection (DONE, 2026-11-26)

Full write-up, menu path and log excerpts: `docs/task15-audio.md`. Evidence JPG
(800x600, 113,651 B): `docs/shots/task15-audio-device.jpg` — Settings -> SOUND,
`SOUND DEVICE` = `Słuchawki (2 – GO:PODCAST)` after a menu-driven NVIDIA -> GO
switch. Logs `%TEMP%\opencode\t15-{final,lvl3,man2,def1,game1}-host.log`; cfgs
`build\Release\main\t15*.cfg` (build output, not committed).

- **Root cause:** the retail `options_sound` menu's device dropdown
  (`options_sound/123`, type 11) is bound to **`ui_sd_xa2_device_name`**;
  `onOpen` does `setfromdvar ui_sd_xa2_device_name sd_xa2_device_name`, Apply
  (`options_sound/128` -> `snd_restart_popmenu/6`) does the reverse and
  `snd_restart`. The port never registered the `ui_` dvar (no entry in
  `bo1_dvardump`), so the dropdown wrote nothing and Apply copied the unchanged
  engine value. There is no `ui_sd_xa2_device_guid` in the menu. Engine path
  `CL_Snd_Restart_f` (`src/client_mp/cl_main_mp.cpp`) was otherwise fine.
- **Fix:** (1) register `ui_sd_xa2_device_name` with the same device enum list
  in `SD_XAudio2EnumerateDevices` (`src/sound/snd_driver_xaudio2.cpp`), so the
  retail menu scripts work unchanged; (2) `SD_BO1SyncDeviceFromUI` copies a
  pending menu value into `sd_xa2_device_name` in `CL_Snd_Restart_f`;
  (3) `CL_BO1ObserveSoundUI` (every `CL_Frame`) only marks a UI change pending
  while `options_sound` is open, so a manual `set sd_xa2_device_name N;
  snd_restart` still wins; (4) `CL_BO1LevelLoadSoundDevice` (`CL_InitCGame`) plus
  a `CL_Frame` `CA_ACTIVE` restart applies a menu change that was left without
  Apply at the next level load; (5) a connected local client may restart its
  own SND/Voice on a listen server (the in-game pause menu was a no-op before);
  (6) `SD_SwitchDevice` bounds-checks/falls back to the first usable device,
  fixes the cinematic GUID index, and logs the enumerated devices + active
  name/GUID/index; `SND_InitMasterVoice` retries default XAudio2 device 0.
- **Verified (final build `BO1Zombies.exe` 11,492,352 B):** menu NVIDIA -> GO
  through the real item handlers + Apply popup:
  `snd_restart: device 2 'S?uchawki (2 ? GO:PODCAST)'`,
  `active device 2/5 ... guid {1ba12087-1817-4504-83c6-928622013f90}`;
  menu change to Realtek, Back, `devmap`:
  `level load picked up UI device 4` -> `active device 4/5`;
  in-game listen-host apply GO -> Nahimic: `active device 3/5`, game continued to
  autoquit; manual engine 0 -> NVIDIA; invalid GUID -> default device 0 (NVIDIA);
  `+set sd_xa2_device_guid {1ba12087-...}` still starts on GO. No
  Com_ERROR/assert/crash in any run. Config left on the GO GUID.
- **Limitations:** the user was off, so no listening test — the engine's active
  device name/GUID/index is the evidence. The device list is enumerated once at
  first SND_Init (new devices need a game restart); an unplugged device falls
  back to the first usable one. A listen-host in-game apply briefly stops audio
  (same as the menu Apply). Task 20/21 untouched and ON HOLD.

## Task 14b — minimal names-only waiting list (DONE, 2026-11-26)

Full write-up and limitations: `docs/task14b-waiting-list.md`. Committed JPG:
`docs/shots/task14b-waiting-list.jpg` (**800x600, 14,657 B**) — the black loading
screen with the exact lowercase header `waiting for players to load:` and exactly
two rows, `Player 1` and `Player 2`, no columns/clipping.

- **Why C++:** in `CA_LOADING`/`CA_PRIMED` `CL_CGameRendering` never calls cgame
  and `SCR_ClearScreen` paints black; cgame does not execute server commands
  before its first snapshot. Task 14 proved on its branch that the retail
  UI/connect menu cannot stay up on a zombie map (`CL_DownloadsComplete` shuts
  down/rebuilds the UI, `SCR_DrawScreenField` skips the MP connect path for
  `zombiemode`). GSC/UI-only cannot cover this interval. Nothing from branch
  `task14-loading-screen` was merged; only the three small cgame hooks were
  reused. The change is 9 source files / 315 inserted lines (Task 14: 852/16).
- **Server:** `SV_BO1UpdateWaitNames` (`sv_main_mp.cpp/.h`, called from
  `SV_Frame` after `SV_EmptyResetCheck`) runs every 500 ms when `zombiemode` is
  on. It lists every `svs.clients[]` in slot order with
  `header.state >= CS_CONNECTED` (demo clients skipped), sanitizes
  `"`/`|`/control chars, falls back to `Player N`, and writes the
  `|`-separated `bo1_waitnames` dvar + reliable
  `v bo1_waitnames "<list>"` (max 512 bytes / 16 rows). It logs
  `bo1_waitnames: N names (M loading): '...'` (tag 16) on a change, re-sends the
  unchanged list every ~2 s while anybody is `CS_CONNECTED`/`CS_CLIENTLOADING`,
  and clears it when no clients remain.
- **Client data path:** `CL_ParseCommandString` (`cl_parse_mp.cpp`) whitelists
  only `v bo1_waitnames "..."` and applies it to the dvar with a 512-byte buffer,
  so the names are available while cgame does not exist yet. A listen host reads
  the shared dvar.
- **Draw/latch:** `SCR_DrawWaitNames` (`cl_scrn_mp.cpp`, at the end of
  `SCR_DrawScreenField`) is guarded by `zombiemode`/`cls.uiStarted` and starts at
  `CA_LOADING`. It shows while `connstate < CA_ACTIVE` OR `CG_BO1IsHudDrawn()` is
  false OR `CG_SP_GetScreenFadeAlpha() >= 0.12`, then latches done per level
  (reset when `< CA_LOADING` or the HUD latch goes true->false in `CG_Init`). A
  centred 320-unit dark panel at 640x480 virtual coordinates (`UI_FillRect`,
  `UI_GetFontHandle`/`UI_TextWidth`/`UI_DrawText`): accent header, left-aligned
  white names, nothing else. It draws no panel while `bo1_waitnames` is empty and
  logs `shown`/`hidden` once per state change.
- **Hooks:** `CG_BO1IsHudDrawn`/`CG_BO1ResetHudDrawn` (`cg_draw_mp.cpp/.h`,
  `cg_main_mp.cpp`) and `CG_SP_GetScreenFadeAlpha` (`cg_sp_hud.cpp/.h`), the
  same validated hunks as Task 14 commit `373495d`.
- **Build:** incremental Win32 Release exit 0 (`t14b-build-1.log`);
  `build\Release\BO1Zombies.exe` **11,489,792 B**, 2026-11-26 11:41:43.
- **Commit:** `eb61fe6` (`task14b: names-only waiting-for-players loading list`).
- **Evidence (no `Com_ERROR:`/`BO1_HEADLESS ASSERT`/`Timing out client`; all
  exit 0):**
  - `t14b-1p-a`: host `bo1_waitnames: 1 names (1 loading): 'Player 1'`; client
    `shown t=14945 ... names='Player 1'` -> `hidden t=17486 ... hud=1`.
  - `t14b-wait-c` (headed P1 800x600, P2 suspended 20 s in
    `CS_CLIENTLOADING`): host `2 names (1 loading): 'Player 1|Player 2'`; P1
    `shown t=17845` -> `hidden t=33949`; P2 `shown t=32443` while loading;
    `task8_round start_of_round t=43150 rn=1 n=1`; round started after the panel
    hid, no deadlock. The JPG is frame `t14b-wait-c_0048_f2.png`.
  - `t14b-10p-a` (dedicated + 10 pure clients):
    `bo1_waitnames: 10 names (10 loading): 'Player 1|...|Player 10'` (10
    distinct, slot order), `start_of_round t=52650 rn=1 n=10`; host + all 10
    clients exit 0; only the 6 known `_gameskill.gsc:573/578` errors. No 10p JPG.
- **Limitations:** English only; a hung client cannot draw its own screen; list
  refresh 500 ms and unchanged re-send ~2 s; 16-row/512-byte cap; no score
  columns. Task 20/21 untouched and ON HOLD.

## Task 14 — loading/waiting status screen (MOVED to branch `task14-loading-screen`, 2026-11-26)

The heavy C++ implementation is **not on `main`**. It lives on branch
`task14-loading-screen` at `d5467d1` (feature commits `373495d`, `8db0d04`,
`d5467d1`); the full write-up `docs/task14-loading.md` and the JPGs
`docs/shots/task14-loading-status.jpg`, `task14-first-frame.jpg` and
`task14-10p-startup.jpg` are on that branch. It was reverted from `main` together
with the cgame/server status code (`cl_scrn_mp.cpp`, `cl_parse_mp.cpp`,
`sv_main_mp.cpp/.h`, `cg_draw_mp.cpp/.h`, `cg_main_mp.cpp`, `cg_sp_hud.cpp/.h`)
and the test-only `bo1_loadstatus_hold_ms` registration in `win_main.cpp`;
Task 15's audio changes in `win_main.cpp` are unaffected.

- **Why:** the user asked to keep the heavy C++ engine change (too many engine
  files) off `main`.
- **Branch content:** option (b), `SCR_DrawLoadStatus` (`cl_scrn_mp.cpp`) over
  the black gap, kept until `CG_BO1IsHudDrawn()` + SP fade alpha < 0.12;
  `SV_BO1UpdateWaitStatus` (`sv_main_mp.cpp`) lists the real `svs.clients[]`
  names in `CS_CONNECTED`/`CS_CLIENTLOADING`, writes `bo1_waitstatus` and
  broadcasts it; `CL_ParseCommandString` applies it before cgame exists; the
  Task 8 timeout switches the text to `starting without Player N (they will join
  next round)`; test-only `bo1_loadstatus_hold_ms` (default 0) holds the screen.
  Branch evidence: `t14-wait4` (host timeout t=33000, Player 1 `1/2 ready` ->
  `starting without Player 2`, hidden t=42247), `t14-handoff2` (no black frame
  between the status and the first game frame), `t14-10p-a` (10/10 in-game, zero
  timeouts/asserts/Com_ERROR, only the 6 known `_gameskill.gsc` errors). Full
  detail is in `docs/task14-loading.md` on the branch.
- **Mainline replacement:** **Task 14b** (minimal names-only "waiting for
  players to load:" list) is **DONE (2026-11-26)**, see the Task 14b section
  above and `docs/task14b-waiting-list.md`. Task 14c (window minimize button) is
  still REQUESTED / not implemented.
- **Branch status:** preserved and pushed; do not merge, delete or move it back
  to `main` without an explicit user request. The branch was built and validated
  on 2026-11-26 (Win32 Release `BO1Zombies.exe` 11,489,280 B); the code is
  unchanged by the mainline revert.
- **Mainline verification after the move (2026-11-26):** Win32 Release
  incremental build exit 0 (`BO1Zombies.exe` 11,485,696 B, 11:27:22); headless
  dedicated smoke (same `+devmap zombie_cod5_prototype` command, `-AutoQuitMs
  30000`) exit 0, map loaded, `sv_running 1`, `level.time 32450` at autoquit, no
  Com_ERROR/assert/Application Error/Steam writes. Logs
  `build\Release\main\console_mp.log` and `games_mp.log`.
- Task 20/21 untouched and ON HOLD.

## Task 13 — scaling, snapshots and the 6/8/10 Tab layout (DONE, 2026-11-26)

Full write-up and tables: `docs/task13-scaling.md`. Evidence JPGs (800x600):
`docs/shots/task13-10p-scaling.jpg` (144,665 B: 10 rows + zinfo **24 alive / 88
left** at round 6), `task13-10p-scoreboard.jpg` (128,804 B),
`task13-8p-scoreboard.jpg` (121,338 B), `task13-6p-scoreboard.jpg` (114,137 B).
Working copies in `%TEMP%\opencode`.

- **Runs:** dedicated + 6/8/10 pure clients on Nacht, `t13-6p-a`, `t13-8p-a`,
  `t13-10p-e`; the 10p run reached round 6 with `start_of_round rn=1..6 n=10`,
  all ten clients exited 0, zero `Timing out client`/`BO1_HEADLESS ASSERT`/
  `Com_ERROR:`/`BO1_SNAPFULL`/`BO1_FARENT`/archive overflow. Only 6 known
  `_gameskill.gsc:573/578` script errors; no crash.
- **Scaling:** live 10p budgets 19/23/39/54/70/**88** for rounds 1-6; 6p 13/16
  and 8p 16/19 live; 4p baseline 10/12/21/29/37/45 by the same formula. **Task
  12 correction:** 78 is the 10p round-5 value; GSC `/` is float, so round 6 is
  `24 + int(54*1.2) = 88` (live `budget=88`, `expected=88`). Do not hardcode 78
  for round 6.
- **AI limit decision: keep 24.** The retail cap is also reached at 4p (r4 29),
  6p (r3 27) and 8p (r3 33), so it is not a 10p regression. At 10p r6 the cap was
  reached in 37 s with `zt=64`; a 20 s kill drain took `level.zombie_total`
  **64 -> 52** while 24 stayed live (`killed=35`), so the cap throttles but does
  not starve the budget. The 32-slot actor pool is shared with dogs/specials (24
  leaves 8 slots), and the measured 10-client snapshot bandwidth at 24 live is
  ~108-136 KB/s (corpse peak ~248 KB/s) against the retail 12,800 B/frame
  (~256 KB/s) dedicated budget; 32 would add ~1/3 and likely cross it on a WAN.
  No `zombie_ai_limit`/`bo1_mod_maxactors` change. A future 32-live trial can use
  `mods/spawnrate` `spawnrate_max_zombies` / `mods/horde` `horde_max_zombies`
  (no engine change).
- **Snapshot/bandwidth:** `snap_ents` peaked at **258 of the 1024** client
  snapshot entities (4x headroom; `SV_BO1TrimSnapshot` never trimmed). Steady
  24-live: 541-682 B compressed / 237-244 entities; the drain/corpse peak
  1,238 B / 258 entities. Server frame mean 4.86-5.31 ms at 24 live (20 fps, 50 ms
  budget). The 23.1 KB figures in the first windows are the one-time baseline
  snapshot, not steady state. No drops/overflow/kicks.
- **Tab layout:** 6/8/10 rows all visible at 800x600, no clipping (Player 10 just
  above the bottom edge), correct name/points/kills/headshots (Player 1 3100/1/1
  from a scripted real headshot, others 3000/0/0), and the existing
  `clientNum % 4` white/blue/yellow/green repeat. The red zombie HUD score column
  still overlaps the backdrop's right edge (pre-existing cosmetic, no row text).
  Task 17 owns the overhead-name/Tab colour identity.
- **Code change:** only the optional zinfo label fit in `CG_SP_DrawTabInfo`
  (`src/cgame/cg_sp_hud.cpp`), so the test counter's "zombies alive"/"left this
  round" labels stay in the left margin instead of covering rows 1/6. The stock
  board is unchanged. Win32 Release rebuild: `BO1Zombies.exe` 11,482,112 B.
- **Test-only:** `mods/task13scale` (round sampler/cleaner/cap-drain + shot
  scheduler) and `mods/zinfo`; normal play stays `fs_mods kbcoop,task8shots`.
  Runner `%TEMP%\opencode\task13-run.ps1`.
- **Harness findings for later tasks:**
  - `g_inactivity` is 120 in the zombie server; a passive client is dropped
    after 120 s. Two early 10p attempts lost all ten at level time ~162 s and the
    empty reset restarted the map before round 6. `+breath_sprint` pulses do not
    count; **500 ms `+back` pulses every 20 s** (forwardmove) keep the clients
    alive. Any long passive test needs an input pulse.
  - One 10p attempt (`t13-10p-d`) hit the known client-load hang (Player 4, 9p
    round 1); the watchdog restart brought it back for round 7. `t13-10p-e` was
    clean 10/10. The runner now watches clients from launch and uses a 180 s
    connect timeout.
  - The old `t13-10p-c` JPG had the zinfo label overlap; the cgame label fit and
    `t13-10p-e` fixed it.
- **Logs:** `%TEMP%\opencode\t13-10p-e-host.log` + `-c1..c10.log`,
  `t13-8p-a-host.log` + c1..c8, `t13-6p-a-host.log` + c1..c6; live logs under
  `build\run\t13-t13-*-host\main\console_mp.log`. Failed attempts
  `t13-10p-a/b` (inactivity kick), `t13-10p-d` (9p flake) remain temp-only.

## Task 12 — retail zombie GSC risk audit (DONE, 2026-11-26)

Full write-up and the 28-row risk table: `docs/task12-risks.md`. JPG:
`docs/shots/task12-risks-10p.jpg` (800x600, **128,341 B**: 10-row Tab scoreboard,
`Player 1`..`Player 10`, 3000 points, Nacht spawn room + zombie, HUD `8 / 24`).
Working copy `%TEMP%\opencode\task12-risks-10p.jpg`.

- **Method.** Retail GSC dumped read-only from the install's fastfiles with
  OpenAssetTools `Unlinker.exe` (T5; GSC comes out as source):
  `common_zombie.ff` -> `%TEMP%\opencode\gsc_common_zombie\`,
  `common_zombie_patch.ff` -> `...\gsc_common_zombie_patch\` (loaded override; line
  numbers in the doc use the patch copy), `mp/zombiemode.csv` ->
  `...\zdump2\mp\zombiemode.csv`, map patches -> `...\t12_*_patch\`.
  `gsctool` was not needed (it wants injected retail offsets; Unlinker handles T5).
- **The clear 4-player breaks were already fixed** and are now documented with
  source proof:
  - `_zombiemode::coop_player_spawn_placement` indexes the four
    `initial_spawn_points` 1:1 (`_zombiemode.gsc:5414-5439`); 10p -> players 5-10
    out of range. Fixed by `mods/task8shots` `level.Player_Spawn_func` ->
    `task8_spawn` `% nstruct` (`_shots.gsc:237, 1010-1024`).
  - `_loadout::give_model` and the map `give_player_model_override` switches have
    cases 0..3 only (`_loadout.gsc:846+`, `zombie_cod5_prototype.gsc:89-131`);
    players 5+ had no body/viewmodel. Fixed by the `task8shots` `% 4` wrapper
    (`_shots.gsc:201-212, 241-264`).
  - The `all_players_spawned` gate waits for every player `ss=playing`
    (`_load_common.gsc:2617-2644`); a hung client deadlocked it. Fixed by Task 8's
    `task8_spawn_timeout` + forced flags.
- **10-player start money is the game's own fallback, not a hardcode.**
  `mp/zombiemode.csv:17-20` has only `zombie_score_start_1p..4p` (MEDIUM column
  500); 5p+ has no row, so `_zombiemode.gsc:1421`
  `set_zombie_var(("zombie_score_start_"+players.size+"p"), 3000, ...)` writes
  3000. Live audit: `score_key=zombie_score_start_10p score_start=3000`, all ten
  players `s=3000`. 1-4p keeps 500. The old Task 8 "3200" is not reproduced; the
  game reports 3000 at 5+.
- **Zombie scaling formula** (`_zombiemode.gsc:3075-3101, 3141-3175`):
  `max = zombie_max_ai 24 + (players-1)*zombie_ai_per_player 6`; round 1 takes
  25% -> 6/8/10 players = **13/16/19** (matches Task 8/11 logs). The live run
  reached `zt=0 ec=19`. `level.zombie_total` is the **remaining** spawn count, so
  `18 + 1 live = 19` at round start.
- **Open items handed to Task 13** (resolved; see the Task 13 section above):
  - the patch zone calls `SetAILimit(24)` and `round_spawning` waits while
    `get_enemy_count() >= level.zombie_ai_limit` (`_zombiemode.gsc:82-87, 3196`),
    so only 24 zombies are alive at once even when the later-round budget is
    larger; raising it needs a `level.zombie_ai_limit` override before
    `_zombiemode::main` and `bo1_mod_maxactors > 32` / `bo1_mod_netents` checked.
  - Ascension monkey (`_zombiemode_ai_ape.gsc:280-293, 842-848`) and Five thief
    (`_zombiemode_ai_thief.gsc:1237-1259`) only get their "4-player" health/damage
    at exactly 4; 5-10p fall to the weaker branch (the thief's `else` is the solo
    25%). Balance only, no crash.
  - Task 13 resolved the 6/8-row layout, the snapshot/bandwidth numbers, the
    later-round scaling and the AI-limit decision (keep 24); `docs/task13-scaling.md`.
- **Known-risks corrections:** `g_entsInSnapshot = 1024` (`sv_init_mp.cpp:403`)
  is a **debug dvar** (printed by `CG_DrawDebug`), not a limit; the client
  snapshot holds 1024 entities and `SV_BO1TrimSnapshot`
  (`sv_snapshot_mp.cpp:2375-2447`) trims with priority; the server rings scale
  with `maxClients` (`sv_init_mp.cpp:864-899`). The actor cap is retail 32,
  `bo1_mod_maxactors` 32..1024 (`actor_mp.h:10-11`, `g_main_mp.cpp:754-761`), and
  the script self-limits to 24. The lobby 4-cap is covered by Task 10
  (`bo1_lobbylist`, `win_main.cpp:1899-1945`; `bo1_lobbystart`,
  `sv_ccmds_mp.cpp:432-449`).
- **Evidence run `t12-audit-1`:** dedicated + 10 pure clients,
  `fs_mods kbcoop,task8shots,task12audit`, `bo1_expectedplayers 10`, `task9_final
  1`; `task8_spawn t=43450 n=10 structs=4 counts=1/3/3/3`, `start_of_round t=53700
  rn=1 n=10`; `task12_audit` at t=54700 (n=10 expected=10 connected=10,
  score_start=3000, max_ai=24, ai_per_player=6, ai_limit=24, zt=18 ec=1,
  structs=4, all ten ss=playing) and t=64700 (zt=13 ec=6); zero
  `BO1_HEADLESS ASSERT`/`Com_ERROR:`/`Timing out client`; host + Players 1-9 exit
  0, Player 10 stopped by the launcher at the host autoquit. 10 non-fatal script
  errors: 6x `_gameskill.gsc:573/578` (known) + 4x
  `animscripts/zombie_utility.gsc:492/519` (known Task 9 class). No engine build
  and no gameplay fix in Task 12; new test-only `mods/task12audit`.
- **Logs:** `%TEMP%\opencode\t12-audit-1-host.log`, clients
  `t12-audit-1-c1..c10.log`; runner `%TEMP%\opencode\task12-run.ps1` (temp-only).


## Task 11b Part A — empty reset, join window, late-join money (DONE, 2026-11-26)

Full write-up and per-scenario table: `docs/task11b-late-join.md`. Evidence JPG:
`docs/shots/task11b-late-join.jpg` (800x600, 119,500 B: 10-row scoreboard, Player 1-10
3000 points, `SPECTATING` / Player 2 / "Press SPACE for 3rd person view"). **Part B
(GUID/HWID mid-game restore, cvar on/off, per identity) is NOT IMPLEMENTED and
NOT TESTED; it is STOPPED / parked with Task 18 (2026-11-26) - do not claim it
passed.**

- **Empty-server reset (engine).** `SV_EmptyResetCheck` in
  `src/server_mp/sv_main_mp.cpp` runs from `SV_Frame` on the dedicated path. After the
  last client (`CS_CONNECTED` or above) leaves, it waits `bo1_empty_reset_delay_ms`
  (default 2000), then queues `map <mapname>` through the command buffer. The reload is a
  fresh level: round 1, new `difficulty_init` grant, no old points/kills/headshots.
  `bo1_empty_reset 0` disables it. Logs
  `bo1_empty_reset: empty for 2000 ms; restarting 'zombie_cod5_prototype' for a fresh game`.
  Control `t11b-control-061619` (`bo1_empty_reset 0`): no reset line and no new
  `task8_spawn`/round 1; the next connect went into the same level.
- **First-join window (GSC).** `mods/task8shots` `task8_spawn` now uses
  `bo1_join_freeze_ms` (default **20000**) from the first player. It still breaks early
  when retail `all_players_connected` fires (full expected group); on expiry it logs
  `task8_join_window expired`, lowers `bo1_expectedplayers` to the connected count, sets
  the flag and **restores the configured expected value immediately**
  (`task8_spawn_timeout ... restore_expected=10`). Without the restore the next game
  started as soon as one client connected. One player alone starts round 1 at the window
  end; no deadlock.
- **Late-join money cvar.** `mods/kbcoop` `kbcoop_apply_join_points` reads
  `bo1_late_join_initial_score`: positive = override (`source=initial-cvar`), unset/0/-1
  = the captured `difficulty_init` money (`source=initial`), a saved session record still
  wins (`source=restore`). Never grants 0 to a no-record joiner; falls back to the
  game's `zombie_score_start_<N>p` table.
- **Test evidence (`mods/task11ded`, inert unless `task11_kill_zombies 1`).** Adds
  `task11b_scores` at every round boundary, `task11b_earn` (one script `DoDamage` kill
  attributed to a player; 500 -> 550, kills=1, the retail kill-score path), a
  spectator-state waiting shot and a post-spawn scoreboard shot. Normal play stays
  `fs_mods kbcoop,task8shots`.
- **Matrix results (Part A):**
  - `t11b-reset-055603`: 1p round 1 500; earned kill 500 -> 550; client left;
    empty reset; 2p round 1 500/500 (old 550 gone). Window 20,000 ms.
  - `t11b-solo-055255`: `open t=15950` -> `expired t=35950 n=1/10`, round 1 n=1 500.
  - `t11b-two-055941`: `open t=17700` -> `expired t=37700 n=2/10`, round 1 n=2
    500/500; Player 3 late at 97.45 s (spectator, score 0), `kbcoop_points apply
    source=initial points=500 cvar=0`, `late_spawn score=500`, round 2 n=3, all 500.
  - `t11b-cvar-060239`: same with `bo1_late_join_initial_score 1234`;
    `source=initial-cvar points=1234`, late_spawn and round 2 Player 3 s=1234.
  - `t11b-ten-060921`: `open t=22850 n=1/9` -> `closed t=36950 n=9/9` (full group),
    round 1 n=9 all 3000; Player 10 late at 66.95 s -> spectator -> `source=initial
    points=3000` -> round 2 n=10 all 3000.
  - `t11b-ten-062023`: all ten stopped; empty reset fired; fresh map loaded. (The fresh
    2p round after it did not start: one client load flaked.)
  - Zero `BO1_HEADLESS ASSERT`/`Com_ERROR` in the evidence runs. The six
    `_gameskill.gsc:573/578` runtime errors in the ten run are the known Task 8/9 class.
- **Limitations:** the ten-player window was configured to 120000 ms because 10 renderer
  clients on one PC need longer to load; the 20 s default was verified at 1/2 players
  (exact 20,000 ms open -> expired). A Task 8/9/11-style run that needs the old timer can
  set `bo1_join_freeze_ms 0` (legacy `task8_connect_timeout_ms`) or a larger value such
  as 120000; the 20 s default intentionally starts the round sooner. Client load flakes
  remain: `t11b-ten-060536` had
  8/9 and `t11b-ten-062023` timed out Player 10 in `CS_CLIENTLOADING`
  (`Timing out client #9(Player 10), state was 4`); the clean late-join run is
  `t11b-ten-060921`. No separate dedicated exe; the reset is in the existing dedicated
  path. **Task 20/21 are ENABLED (2026-11-26); Task 20 is next after the stopped
  Task 18, then Task 21. Task 18 is not implemented on `main`.**
- **Logs:** `%TEMP%\opencode\t11b-reset-055603-host.log`,
  `t11b-solo-055255-host.log`, `t11b-two-055941-host.log`,
  `t11b-cvar-060239-host.log`, `t11b-ten-060921-host.log`,
  `t11b-ten-062023-host.log`, `t11b-control-061619-host.log`; client logs
  `%TEMP%\opencode\t11b-<tag>-c1..c10.log`.

## Task 11 — Windows dedicated server + running-game late join (DONE, 2026-11-26)

Full write-up: `docs/task11-dedicated.md`. Evidence JPGs (800×600):
`docs/shots/task11-dedicated-play.jpg` (128,490 B: 10-row scoreboard, zombie
world, HUD) and `docs/shots/task11-late-join.jpg` (124,873 B: the late joiner's
view after round 1, all 10 rows, Player 10 3000 points). Working copies in
`%TEMP%\opencode\`.

- **No new build target was needed.** The port already has a real dedicated
  path: `BO1Zombies.exe +set dedicated 1` runs without a renderer and without a
  local client; `tools\headless.ps1` without `-Client` is the windowless
  dedicated form (Task 9 used it), and the plain `dedicated 1` run has only a
  server console. The client exe is unchanged. The incremental Win32 Release
  build succeeded (`BO1Zombies.exe` 11,480,576 B, same as Task 10; `copy_mods`
  copied the new test mod). The plain dedicated run needs `localization.txt` +
  the runtime DLLs in its working directory (a bare folder fails at
  `zone\(null)\en_code_pre_gfx_mp.ff`); running from `build\Release` exited 0.
- **Gather/start (server-side lobby):** the server loads
  `zombie_cod5_prototype`; clients `+connect`. The retail `difficulty_init`
  waits for `all_players_connected` with `bo1_expectedplayers` (server dvar);
  when the expected-th client connects, the initial points are granted and
  `start_of_round` fires. No client UI/ready trigger is needed; the admin can
  force a start with the server-console `bo1_lobbystart <map>`
  (`SV_MapRestart` keeps the clients). `bo1_expectedplayers` 10 was used.
- **10-player dedicated run (`t11-play10-b`):** `Server: zombie_cod5_prototype`;
  all 10 `CS_FREE -> CS_CONNECTED -> CS_CLIENTLOADING`;
  `task8_spawn t=42450 n=10 ... counts=1/3/3/3`;
  `task8_probe t=45050 n=10` all `h=100 al=1 ss=playing`;
  `start_of_round t=52650 rn=1 n=10 unfrozen=10`; `task8_zombies ... ec=19`
  (19 zombies, no 4-player cap); `task9_shot` scheduled to Player 1; zero
  `BO1_HEADLESS ASSERT`/`Com_ERROR:`, host + all clients exit 0. JPG
  `task11-dedicated-play.jpg`.
- **Late join (`t11-late-e`):** 9 initial clients with
  `bo1_expectedplayers 9`: `task8_spawn n=9`, `start_of_round rn=1 n=9`.
  Player 10 connected at t=66.75 s: `kbcoop_points apply ... player=Player 10
  source=initial points=3000`; `late_join ... ss=spectator h=100 score=0`
  (no mid-round spawn). A test-only cull killed the 18 remaining zombies
  (`task11ded`), `end_of_round t=102500 rn=1 ec=0`, `late_spawn t=102500
  player=Player 10 ss=playing h=100 al=1 score=3000`; round 2
  `start_of_round t=115000 rn=2 n=10`; the late joiner later moved
  `d=m=200.797` units. Zero `Timing out client`/assert/Com_ERROR; all 10
  clients + host exit 0. JPG `task11-late-join.jpg`.
- **Test helper:** `mods/task11ded` is inert unless `task11_kill_zombies 1`; it
  waits for `kbcoop_late`, waits `task11_kill_delay_ms` (35 s), culls the
  remaining axis actors to end the round, logs
  `late_join/late_state/end_of_round/late_spawn`, and pushes the screenshot
  commands to the late joiner with `SetClientDvar`. Normal dedicated play uses
  `fs_mods kbcoop,task8shots` and does not need it.
- **LAN note:** the headless wrapper binds `127.0.0.1`; for real LAN clients use
  the plain dedicated launcher with `net_ip 0.0.0.0` and allow UDP 3074. The
  evidence ran on loopback on one machine.
- **Task 11b Part A (2026-11-26):** the empty-server reset, 20 s join window and
  no-GUID late-join money cvar are implemented and tested (see the Task 11b
  section at the top); the score-source matrix at 1/2/9+1 players passed. **Part B
  (GUID/HWID restore) is STOPPED / parked with Task 18 (2026-11-26); it is not
  implemented and not tested.** Task 20 (full build) and Task 21 (packaging) are
  ENABLED (2026-11-26); Task 20 runs next after the stopped Task 18, then Task 21.

## Task 10 — SP front-end lobby, 10 players (DONE, 2026-11-26)

Full write-up: `docs/task10-lobby.md`. Evidence JPG:
`docs/shots/task10-lobby-10players.jpg` (800×600, 77,820 B; Player 1-10, in
connect/slot order), also in `%TEMP%\opencode\task10-lobby-10players.jpg`.

- **Root cause of the black front end:** `maps/frontend.gsc` calls the retail
  builtin `wait_for_first_player()`, which this port never registers; the
  `frontend_player_connect` thread dies before `OpenMainMenu("main")`. The UI
  catcher stays off, so no menu is painted. Once the wait is replaced, the stock
  chair path asserts at `g_utils_mp.cpp(982)` (`ent->flags & FL_SUPPORTS_LINKTO`).
- **The mod:** `mods/task10lobby/task10lobby.iwd` (new `.iwd`, 8,721 B) contains
  one file, `maps/frontend.gsc`: stock source + `task10_wait_for_first_player()`,
  `OpenMainMenu("main")` first with a retry until `openmainmenu` returns 1, and
  the chair/`Start3DCinematic`/`frontend_anim` part skipped.
- **The lobby list:** `bo1_lobbylist` repoints the stock
  `menu_players/players_list` listbox at feeder 7 (`UI_BuildPlayerList`, every
  connected client in `com_maxclients` slots), maxRows 10, 26-unit rows, name
  column, hides the Recent Players tab bar and retitles the window `LOBBY`.
  `bo1_lobbylist: feeder 7, maxRows 10, connected players 10` in the evidence
  run; the list refreshes every 3 s, so late joiners appear.
- **Start with 10:** `bo1_lobbystart <map>` sets the ROM `mapname` dvar
  internally and calls `SV_MapRestart` (which calls `SV_ReconnectClients`),
  instead of `map` (which drops clients). `t10-10trans`:
  `bo1_lobbystart: mapname 'frontend' -> 'zombie_cod5_prototype'`,
  `Server: zombie_cod5_prototype`, all 10 `CS_CLIENTLOADING`, every client reached
  state 10, no Com_ERROR/assert, host still `sv_running 1` at autoquit.
- **Engine changes:** `POOLSIZE_FONT` 16 → 32 (the 10 front-end clients exhausted
  the retail font pool: `Exceeded limit of 16 'font' assets`); `bo1_lobbylist`
  and `bo1_lobbystart`; `openmainmenu`/missing-script-menu diagnostics; listbox
  fields in `bo1_menudump`.
- **Distribution:** `docs/task10-lobby.md` has the relative layout
  (`BO1Zombies.exe` + `mods/task10lobby/task10lobby.iwd` + launchers in the
  install root; `fs_b`/`fs_h`/`fs_cdpath` = `%~dp0`, `fs_mods task10lobby`;
  no `fs_game`). Limitation: LAN list, not the Steam/Xbox Live party; the
  patched exe is required.

## Task 9 — all zombie maps, 10 players (DONE, 2026-11-26)

Unattended, fully headless. Order as requested; every zone has a committed
800x600 JPG `docs/shots/task9-<zone>.jpg` and the full table/method is in
`docs/task9-results.md`.

| zone | players | task8_spawn | start_of_round | JPG |
|---|---|---|---|---|
| `zombie_cod5_prototype` | 10/10 | t=28750 n=10 c=1/3/3/3 | t=39000 rn=1 n=10 | 115,921 B |
| `zombie_cod5_asylum` | 10/10 | t=128250 n=10 c=1/3/3/3/0/0/0/0 | t=138500 rn=1 n=10 | 106,032 B |
| `zombie_cod5_sumpf` | 10/10 | t=124150 n=10 c=1/3/3/3 | t=134400 rn=1 n=10 | 152,474 B |
| `zombie_cod5_factory` | 10/10 | t=43550 n=10 c=1/3/3/3 | t=53800 rn=1 n=10 | 174,125 B |
| `zombie_pentagon` | 10/10 | t=51650 n=10 c=1/3/3/3 | t=61900 rn=1 n=10 | 159,064 B |
| `zombie_theater` | 10/10 | t=50350 n=10 c=1/3/3/3 | t=60600 rn=1 n=10 | 152,343 B |
| `zombie_moon` | 10/10 | t=45850 n=10 c=1/3/3/3 | t=50800 rn=1 n=10 | 182,712 B |
| `zombie_cosmodrome` | 10/10 | t=139950 n=10 c=1/3/3/3 | t=157750 rn=1 n=10 | 159,796 B |
| `zombie_coast` | 10/10 | t=45750 n=10 c=1/3/3/3 | t=56000 rn=1 n=10 | 124,544 B |
| `zombie_temple` | 10/10 | t=50150 n=10 c=1/3/3/3 | t=60350 rn=1 n=10 | 249,725 B |
| `zombietron` | 10/10 in-game | none (no hook) | none (no start_of_round) | 217,148 B |

Key points:

- **No stacked-player crash on any map.** The task8shots spawn override uses
  the safe `i % structs` wrap, `EnableInvulnerability` every 50 ms and
  `player_intersection_tracker_override`; all ten players were placed
  (1/3/3/3, asylum 1/3/3/3/0/0/0/0 on 8 structs), reported `h=100 al=1
  ss=playing`, and moved 227.9-1257.4 units from their spawn origins. No server
  assert, no `Com_ERROR:`, no crash; every host/client exit 0.
- **Asylum/sumpf need a dedicated server.** The listen-server host's local
  client hangs at `LOADING... game media` (host log silent; helper kills at
  300 s). A dedicated server loads both; 10 pure clients join. This is a
  recorded workaround, not an engine fix.
- **Round-relative shot fix (mods/task8shots).** `task9_schedule_shots()` with
  `task9_final 1` sets `bo1_clientCommands` at the first `start_of_round`:
  `+scores` at +2.5 s, `screenshotJpeg task9_<map>` at +4.5 s, `-scores` at
  +7.0 s, clean `_play` shot at +9.5 s. Dedicated mode pushes the same string
  to `task9_client` (Player 1) with `SetClientDvar` (the retail
  `_zombiemode::onPlayerConnect_clientDvars` 'v' path), because a server
  `SetDvar` does not reach a remote client.
- **Connect wait.** `task8_connect_timeout_ms 120000`; the earlier 30 s value
  started the round at n=1 on the slow maps before the clients loaded.
- **Known non-fatal issues.** `_gameskill.gsc:573` runtime errors (6-16/map,
  pre-existing Task 8 class); Moon's screenshot client logged 18,643 known
  `cscr_animtree.cpp(1979)` pure-client anim asserts (no crash; DOA-style actor
  anims are absent on a pure client); clients log
  `Com_ERROR: Server Disconnected - Kicked from server due to inactivity.` on
  their normal autoquit; one client stalled in its load on asylum/sumpf/
  cosmodrome and was restarted by the watchdog.
- **zombietron is Dead Ops Arcade, not a normal zombie map.** It loads, 10/10
  clients join, but `_zombiemode_ffotd` never runs (`task8_hook` absent), there
  is no `start_of_round`, no spawn override/invuln/probes, and 19 `bo1_death`
  events happen in ~90 s. The JPG shows the top-down arena and four corner HUD
  panels, not a 10-row zombie scoreboard.
- Evidence: `docs/task9-results.md`; host logs
  `%TEMP%\opencode\task9-ded-<zone>-host.log` (+ `task9-pilot-nacht-host.log`),
  client logs `%TEMP%\opencode\task9-*-c1..c10.log`; launcher
  `%TEMP%\opencode\task9-run.ps1` (temp-only, not committed). Task 20/21 remain
  on hold and were not run.


## Task 8 finalization (unattended, 2026-11-26, base head `37184c0`)

The user was off; all input was automated with SendInput. No
`bo1_testclient_*` / `bo1_clientCommands` was used on the headed host.

- **Probe anchor (GSC)**: `task8_report()` now anchors
  `level.task8_spawn_o[e]` on the first observation when the slot is still the
  -100000 sentinel (a true late joiner that bypassed the task8 spawn wrapper);
  the first report is d=0 and maxd resets, later reports grow. Normal spawns
  keep their recorded origin. `task8_probe_ms` now accepts >=50 ms (was >=1000)
  so the 250 ms jump check samples.
- **un3 hint (engine)**: `corpseFields[68].changeHints = 0` +
  `changeHintsStr = "0"` in `src/qcommon/sv_msg_write.cpp` (same override as
  `actorFields[68]`; field stays encoded, log-only). Release Win32 rebuild
  succeeded: `build\Release\BO1Zombies.exe` 11,478,528 bytes, 00:53.
  Build prerequisite: the 64-bit
  `HKLM\SOFTWARE\Microsoft\Windows Kits\Installed Roots\KitsRoot10` value points
  to the nonexistent `C:\Program Files\Windows Kits\10\`; building with
  `$env:UCRTContentRoot = 'C:\Program Files (x86)\Windows Kits\10\'` works. The
  registry was not changed.
- **Short 10p reconnect run** (`task8-final10`, unattended, `-SoakSeconds 300`,
  Nacht, User 1 headed 800x600 + 9 headless pure clients):
  - 10/10 spawn at `t=34450` (`task8_spawn ... structs=4 counts=1/3/3/3`),
    round 1 at `t=44700` (`task8_round start_of_round ... rn=1 n=10
    unfrozen=10`), no `task8_spawn_timeout`.
  - Player 3's game was recycled by the launcher at 81 s, after its spawn; the
    server logged one `Timing out client #2(Player 3), state was 5`, the
    watchdog relaunched it, in-game again at 181 s.
  - `kbcoop_points apply t=174500 player=Player 3 key=Player 3 source=restore
    points=3000` - the saved session score, not a fresh grant. All ten rows were
    3000 after the rejoin (`task8_headshots`; this run captured the initial grant
    as 3000, while `task8-10a` recorded 3200 - the captured value comes from the
    game, not a constant).
  - Probe: before the kill Player 3 had `d=18.24 m=18.24` (m later 142.097);
    after the rejoin it returned to its recorded spawn point `(0,304,1.125)`,
    `d=0 m=142.097 ss=spectator`; when its spectator view moved it reported
    `d=289.807 m=289.807 o=(-161.217, 73.5718, 71.125)` at `t=290050`. The
    sentinel anchor branch itself was not exercised by this reconnect (the
    entity slot kept its old spawn origin); it covers the true first-spawn late
    joiner case from `task8-10a`.
  - No `Field un3 changed` (only round 1, so the `task8-6d` round-3 trigger was
    not reproduced), no Com_ERROR, no BO1_HEADLESS ASSERT; host exit 0,
    Players 2/4-10 exit 0. Player 3 was killed by the launcher at the shortened
    run end (expected: its restarted helper outlived the 300 s host).
  - Corrected JPG: `docs/shots/task8-10players-scoreboard-fixed.jpg`
    (800x600, 106,707 bytes) - Tab held + F11 via SendInput, all 10 rows,
    Player 3 3000. The old `docs/shots/task8-10players-scoreboard.jpg` is
    untouched. Live shots:
    `build\Release\main\screenshots\task8_10p_{play,scores,late}.jpg`.
- **Space jump runtime check**: solo headed 800x600, `task8_probe_ms 250`,
  `bo1_autoquit 60000`, task8shots; `task8-input.ps1 -Action jump` focused the
  window (`focused=True`) and tapped Space 3x. Probe z: baseline 3.125 ->
  33.458/36.909 -> 17.659/41.919 -> 28.990/41.628 -> back to 3.125 (three
  jumps; peaks 36.9/41.9/41.6 units). Exit 0, no Application Error. The first
  solo attempt (autoquit 90 s) hit a shutdown crash in
  `xaudio2_7.dll+0x3DA72`; the 60 s rerun exited normally.
- Task 8 is DONE; Task 9 (all zombie maps, 10 players) is DONE too (2026-11-26,
  see the Task 9 section above).

## Current session state (2026-11-26, Task 19 done; next Task 14c)

- Tasks 4-7 DONE (commits `c5ce3d3`, `b3f9086`, `77dd988`; JPGs in `docs/shots/`).
  Tasks 8-11 are DONE; Task 10 head `0655524` and the Task 11 commits follow it.
  **Task 11b Part A is DONE** (empty reset, join window, money cvar, 1/2/9+1-player
  matrix; `docs/task11b-late-join.md`); Part B (GUID/HWID restore) waits for
  Task 18. **Task 12 is DONE** (`docs/task12-risks.md`, JPG
  `docs/shots/task12-risks-10p.jpg`). **Task 13 is DONE**
  (`docs/task13-scaling.md`, JPGs `docs/shots/task13-10p-scaling.jpg`,
  `task13-10p-scoreboard.jpg`, `task13-8p-scoreboard.jpg`,
  `task13-6p-scoreboard.jpg`): 10p round 6 budget **88** (float-multiplier
  correction; 78 is round 5), AI limit kept at **24**, snapshot peak 258/1024
  entities and 541-1,238 B per client, 6/8/10 rows all visible. **Task 14's C++
  status screen is MOVED** to branch `task14-loading-screen` (`d5467d1`; not on
  main); the mainline replacement is **Task 14b, DONE (2026-11-26)**
  (`docs/task14b-waiting-list.md`, JPG `docs/shots/task14b-waiting-list.jpg`). **Task 15
  is DONE** (`docs/task15-audio.md`, JPG `docs/shots/task15-audio-device.jpg`):
  the menu's `ui_sd_xa2_device_name` was never registered; it is now registered
  with the device enum, the retail Apply script works, and a UI-only change is
  applied on `snd_restart` or at the next level load. **Task 19 (ping) is DONE
  (2026-11-26)** (`docs/task19-ping.md`, JPG
  `docs/shots/task19-ping-scoreboard.jpg`); Task 14c is DONE, Task 16 is WIP,
  Task 16c (generated build info) and Task 16b (crash report bundle, code
  `a951fd5`) are DONE; Task 17 is DONE and Task 18 is STOPPED / parked, so
  next is Task 20.
  Project rules: detailed
  commit messages, new `AGENTS.md` + PLAN.md Rules (`a02275a`). Task 8 fixes
  landed: model wrapper `456d761`, deadlock fix `298a779`, late-join points
  `c546d4d`. Plan additions: Task 15 sound selector (`0f979f4`), Task 16
  client-load crash (`6d1de1c`), Task 16b crash dump + agent handoff
  (`ed2cdf5`; `win_mini_dumper.cpp` was stubbed `#if 0` before `a951fd5`), Task 17 player
  colours (`860c844`), Task 18 points persistence (`981ab5c`; Win10/11-first
  with Win7 alternatives `85cef5d`), Task 19 ping column (`023133c`), Task 11b
  dedicated-server late-join test (`6b107bd`; Part A after Task 11, Part B
  STOPPED / parked with Task 18), Task 20 full build (`8d2f9bd`, ENABLED,
  next) and Task 21 packaging
  (`187c612`, ENABLED, LAST). Packaging is Task 21, not 19.
- Late-join points: `mods/kbcoop` captures the `difficulty_init` initial grant
  (10p **3000**, 6p 3000, from the game; the old Task 8 3200 is not reproduced —
  the 5p+ `zombie_score_start_<N>p` fallback is 3000) and gives it to a fresh
  late joiner; a
  reconnect restores the session record instead. **Task 11b Part A** adds
  `bo1_late_join_initial_score` (positive override, unset/0/-1 = captured grant,
  never 0 for a no-record joiner; `source=initial-cvar`/`source=initial`).
  `task8-10a` Player 3's 0 points was this missing grant. Headshots: the 0/18
  was melee/body kills (18 x 130 = 2340 points), not a column bug;
  `task8shots` logs `task8_headshots` for the next run. Details below.
- `mods/task8shots`: safe spawn wrap, server-side infinite life
  (`EnableInvulnerability`, `ps.otherFlags` bit 1, every 50 ms), unfreeze,
  `snapacknowledged` notify (fixes the 1-zombie round-1 stall; 13/16/19 zombies for
  6/8/10 players), short 0.6 s walkers, `task8_probe`/`task8_zombies`/`task8_model`
  logging, map-aware model wrapper, bounded connect wait
  (`task8_spawn_timeout`, `bo1_expectedplayers` lowered to the connected count,
  forced `all_players_spawned` fade gate) and
  `level.player_intersection_tracker_override` (no anti-body-stack kill).
- 6-player runs: an earlier run was clean 10 min but invalid (Players 5/6 no model,
  round stuck at 1); the model fix followed; `task8-6c` hit the client-load flake
  (Player 5 hung in `CS_CLIENTLOADING` -> `TIMEDOUT`, old unconditional
  `all_players_connected` deadlocked the lobby on the black screen). Fix `298a779`
  validated with a killed Player 5 (5 survivors spawn, round 1, 12 zombies) and a
  normal 6-player control (13 zombies, no errors). **`task8-6d` (2026-11-25
  23:20-23:31)**: 6/6 in-game at 25-27 s, no timeouts, no watchdog restarts;
  `task8_spawn t=19650 n=6 counts=1/2/2/1`; rounds at 29.9 / 270.4 / 513.9 s;
  round-3 peak `ec=24`; all six `h=100 al=1 ss=playing` and moving (User 1 max
  distance 1296.6 units); no crash/assert; host autoquit, launcher exit 0.
  **`task8-6e` (23:36-23:41, 4-minute evidence run at the user's request)**:
  6/6, `task8_spawn t=20650 n=6 counts=1/2/2/1`, round 1 at 30.85 s, clients
  autoquit at 220 s / host at 240 s; no errors. JPG
  `docs/shots/task8-6players-nacht.jpg` (800x600) shows User 1's HUD and the
  green names Player 2-6 above the models. The F11 shot was taken without Tab
  held (no 6-row scoreboard) - the user said to skip it and use the 8/10-player
  shots instead. User confirmed: zombies spawn, controls, all models visible,
  sound on the correct GO:PODCAST device, console `~` works; crouch (C) and
  prone (Ctrl) confirmed. Jump (Space) is wired: `common.cpp:1611` binds SPACE
  to `+gostand`, and `cl_input_mp.cpp:2591-2600` presses the same jump button as
  `+moveup` (`:1830-1836`); a runtime z-probe is still pending.
- **`task8-8a` (2026-11-25 23:42-23:52, 8 players)**: 8/8 in-game,
  `task8_spawn t=26150 n=8 counts=1/3/2/2`; rounds at 36.35 / 186.85 s; 62
  probes, no timeouts, no `Field un3`, no Com_ERROR/assert; host and all clients
  exit 0. JPG `docs/shots/task8-8players-nacht.jpg` (800x600, 110,831 bytes)
  shows User 1's HUD, Player 2/5/8 models and the eight 3000-point rows.
- **`task8-10a` (23:53-2026-11-26 00:03, 10 players)**: 9/10 at spawn
  (`t=65500 n=9 missing=Player 3`, one `Timing out client`); Player 3 was
  watchdog-restarted, in-game at 114 s, and the round started without it
  (`t=75750 n=9`); round 2 `t=413250 n=10`; peak `ec=23`; no Com_ERROR/assert/
  `Field un3`, only the 6 known `_gameskill.gsc` errors; host and all clients
  exit 0. JPG `docs/shots/task8-10players-scoreboard.jpg` (800x600, 98,978
  bytes) shows all 10 rows: User 1 5540/18/0, bots 3200, Player 3 **0** - the
  pre-fix late-join bug (fixed in `c546d4d`). Player 3's probe `d=0 m=0` is a
  probe-anchor gap, not proof it stood still: its origin moved ~30 units, but
  its late spawn bypassed the task8shots spawn-origin table.
- New non-fatal finding from `task8-6d`: 735 x `Error: Field un3 changed for
  archived eType Actor Corpse when we thought it never would` in round 3 (first
  ~t=580 s, after 47 kills). `sv_msg_write.cpp:1751-1763` prints when a field with
  `changeHints == 1` (NEVER_CHANGES) changes; `corpseFields[68]` copies the MP
  actor table (hint 1) but sets bits=32, while the zombie actor table sets hint 0.
  The field is still encoded (no desync/crash observed). The one-line fix is
  still queued for the Task 8 finalization:
  `corpseFields[68].changeHints = 0` + `changeHintsStr = "0"` (log-only effect).
  Neither 8a nor 10a reached the high-corpse round that triggers it (no
  `Field un3` lines in either log).
- Sound: the Options -> Audio selector was broken (menu writes
  `ui_sd_xa2_device_name`; the port never registered the dvar). **Fixed by Task 15**
  (`docs/task15-audio.md`); the launcher workaround
  `+set sd_xa2_device_guid {1ba12087-1817-4504-83c6-928622013f90}` still works and
  was used in
  `task8-6d`/`6e`: `sd_xa2_device_name "Słuchawki (2 – GO:PODCAST)"` in the
  log; the user confirmed the game is audible on the correct GO:PODCAST device.
- **Task 14's C++ status screen is MOVED off `main`** to branch
  `task14-loading-screen` (`d5467d1`). The branch has the status screen, the real
  `svs.clients[]` missing-player names and the test-only `bo1_loadstatus_hold_ms`;
  `main` does not. The mainline waiting screen is **Task 14b, DONE
  (2026-11-26)** (`docs/task14b-waiting-list.md`).
- Controls: WASD/mouse/LMB/RMB/R/F/sprint/Tab and the console (`~`) confirmed by
  the user in 6d/6e; crouch (C) and prone (Ctrl) confirmed. Jump (Space) is wired
  (`common.cpp:1611` -> `+gostand`; `cl_input_mp.cpp:2591-2600` presses the jump
  button, same as `+moveup` at `:1830-1836`); runtime z-probe verified three
  jumps (z 3.125 -> 41.918 -> 3.125) in the Task 8 finalization.
- Launcher: `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task8-run.ps1`
  (`-Players 6|8|10`); `task8fast{6,8,10}.cfg` in `build\Release\main` (build-only).
  Logs `task8-6b`/`task8-6c-*`/`task8-6d-*`/`task8-6e-*`/`task8-8a-*`/
  `task8-10a-*` in `%TEMP%\opencode`. Four 0-byte untracked artifacts
  (`task8-dry.ps1`, `task8fast{6,8,10}d.cfg`) - do not stage.
- Next: **Task 16 is DONE (2026-11-26)** (crash fixed in `78bef4b`; the
  headless `Present` stall fixed in the follow-up, 10 consecutive 10p clean).
  **Task 16c (generated build
  info) is DONE (2026-11-26, commit `14c389a`, `docs/task16c-build-info.md`, JPG
  `docs/shots/task16c-build-info.jpg`); Task 16b (crash report bundle) is DONE
  (2026-11-26, code commit `a951fd5`, `docs/task16b-crash-report.md`, JPG
  `docs/shots/task16b-crash-report.jpg`); Task 17 is DONE (2026-11-26,
  `docs/task17-player-colors.md`). Task 18 is STOPPED / parked as a future
  feature, so **Task 20 (full build verification) is next, then Task 21
  (packaging)**.
  Task 19 (ping column) is DONE
  (2026-11-26). Task 8, Task 9, Task 10,
  Task 11, Task 11b Part A, Task 12, Task 13 and Task 15 are DONE: Task 9
  covers all eleven zombie
  zones with 10 players and a JPG per map (`docs/task9-results.md`); Task 10 adds
  the SP front-end LAN lobby and `bo1_lobbystart` (`docs/task10-lobby.md`); Task 11
  adds the dedicated-server play + running-game late-join evidence
  (`docs/task11-dedicated.md`, JPGs `docs/shots/task11-dedicated-play.jpg` and
  `docs/shots/task11-late-join.jpg`); Task 11b Part A adds the empty reset, join
  window and money cvar (`docs/task11b-late-join.md`, JPG
  `docs/shots/task11b-late-join.jpg`); Task 12 adds the retail GSC risk audit
  (`docs/task12-risks.md`, JPG `docs/shots/task12-risks-10p.jpg`); Task 13 measures
  the scaling/snapshots and the 6/8/10 Tab layout (`docs/task13-scaling.md`, JPGs
  `docs/shots/task13-10p-scaling.jpg`, `task13-{6p,8p,10p}-scoreboard.jpg`); Task 15
  fixes Options -> Audio
  (`docs/task15-audio.md`, JPG `docs/shots/task15-audio-device.jpg`). **Task 14's
  heavy C++ status screen is MOVED to branch `task14-loading-screen`** (`d5467d1`;
  commits `373495d`, `8db0d04`, `d5467d1`), not on `main`; its
  `docs/task14-loading.md` and JPGs live on that branch. Task 11b
  **Part B** (GUID/HWID restore) is **STOPPED / parked with Task 18** (not
  implemented, not tested). **Task 11c is STOPPED / WIP**
  on branch `task11c-linux-dedicated` (resumable handoff
  `docs/task11c-linux-handoff.md` there; not merged to main); **Task 11d (full
  Linux client) is STOPPED / DEFERRED**; no Linux work is running. Task 14b and
  Task 14c are DONE. **Task 16c (generated build info) is DONE (2026-11-26,
  commit `14c389a`); Task 16b (crash report bundle) is DONE (code `a951fd5`);
  Task 17 (player colours) is DONE (2026-11-26); Task 18 is STOPPED / parked as
  a future feature.**
  Task 18 is Win10/11-first with
  Win7 alternatives as research (`85cef5d`); no Win7 build/run is required. Task
  20 (full build) and Task 21 (packaging) are **ENABLED (2026-11-26)**; Task 20
  runs next after the stopped Task 18, then Task 21 - do not include the Task 18
  WIP. Each task
  remains in its own subagent; commits follow the detailed-message rule in
  `AGENTS.md`.

## What is done

- **Project dir initialized**: `C:\dev\projects\github\bo1zm10` is now a git repo.
  Engine code copied (2481 files, ~72.6 MB) from
  `C:\dev\projects\github\bo1-zombies-decompiled` at `main` commit
  `2ad2356` ("add hitmarker + unlimited pap +spawnrate mods"), `.git` excluded.
- **Project files created**: `README.md` (with credits), `LICENSE` (GPLv3, copied from
  KisakBlack — do not remove licenses), `PLAN.md`, `COMPILING.md`, this file.
  `.gitignore` gained a `build-*/` rule.
- **Toolchain verified** (all present):
  - MSVC 19.44 (VS 2022 Community 17.14), CMake 4.4.4
  - DX SDK June 2010 at `C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)`
    (`Include\d3dx9.h`, `Lib\x86\d3dx9.lib` confirmed)
  - VsDevCmd.bat at `C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat`
  - Game data `C:\dev\projects\github\pluto_t5_full_game` (`main\`, `zone\`, DLLs)
  - PDBs `C:\dev\projects\github\Call of Duty - Black Ops PC Server`
  - **REA MCP** (reverse engineering) is available for disassembly/PDB work.
- **CMake configure test passed**: generator "Visual Studio 17 2022", MSVC 19.44,
  8.3 s configure. Test dir `build-configure-test/` is left in the project (git-ignored
  by the `build-*/` rule) — delete it or reuse it as the real build dir.
- **CMakeLists Win32 fix** (2026-11-25, session 2): the first Release build failed
  because `CMAKE_GENERATOR_PLATFORM "WIN32"` was set after `project()`, so the VS
  generator silently built **x64** (x86-only code: inline asm, `_CONTEXT.Eip`,
  `__readfsdword`, SSE `_si64` intrinsics). Fixed by making it a cache variable
  **before** `project()` with `FORCE`. `build/` now configures Win32
  (`Hostx64/x86/cl.exe`).
- **setup.ps1 run** (2026-11-25): `gamedir.txt` written
  (`C:\dev\projects\github\pluto_t5_full_game`), DLLs/runtime in `build\Release`.
- **opencode.json** (project-local, V2 permissions): `edit` allowed in this repo;
  unattended-run permissions added 2026-11-25 (`{"action":"*","resource":"*",
  "effect":"allow"}`, `{"action":"question","resource":"*","effect":"deny"}`).
- **Task 1 — DONE** (2026-11-25):
  - **Release build succeeded at 03:03**: `build\Release\BO1Zombies.exe`
    (11,239,936 bytes) + `BO1Zombies.pdb` + `main\` + `mods\` (Win32, MSVC 19.44;
    LNK4099 PDB warnings expected/harmless).
  - **Runtime files restored** by re-running
    `setup.ps1 -GameDir "C:\dev\projects\github\pluto_t5_full_game"` (the build
    dir had been recreated): `binkw32.dll`, Steam DLLs (`Steam.dll`,
    `steam_api.dll`, `steamclient.dll`, `tier0_s.dll`, `vstdlib_s.dll`),
    `d3dx9_43.dll`, `xinput1_3.dll`, `msvcp140.dll`, `vcruntime140.dll`,
    `localization.txt` all in `build\Release`. `codlogo.bmp` is absent — it is not
    in the pluto_t5 install; harmless (console-window icon only,
    `win_syscon.cpp:104`, optional load).
  - **Headless verification passed** (~03:17, first try):
    `tools\headless.ps1 -Zombies -Commands "+set QuitOnError 1 +devmap zombie_pentagon" -AutoQuitMs 20000`
    — **exit code 0x0 (quit normally)** after 23 s; 14,424 log lines; no
    WerFault, no visible windows, no Application Error events, Steam install
    untouched. Server booted (`Server: zombie_pentagon`, `sv_running 1`).
    Decisive line (saved log
    `C:\Users\Dell\AppData\Local\Temp\opencode\task1-headless.log`, line 14334):
    `bo1_autoquit: 20002 ms after init; sv_running 1, mapname 'zombie_pentagon', level.time 22600. Quitting.`
    (The `bo1_headless: main thread waits for <rawfile> (entry missing ...)`
    lines are benign: dev-only files absent from the install, none fatal.)
  - Committed: `opencode.json` + this file + `PROGRESS.md`. `status1.md` kept as
    the pre-verification snapshot.

## What is NOT done

- **Task 2 — 4-player LAN co-op** (DONE, 2026-11-25, verified
  host14 + host15):
  All five engine fixes committed (1df6b35 bo1_pureclient, a6ff85a
  bo1_assert_nonfatal, baca68d zombiemode gamestate, da082c5 pure-client
  server-instance loads incl. the per-snapshot actor-anim fallback).
  All temporary traces removed.
  **host15 (the 4-player run)**: host (PID 18484) + c1/c2/c3, all
  four connected — host log `CS_FREE -> CS_CONNECTED (num 1/2/3)` for
  `Unknown Soldier 1/2/3` from 127.0.0.1:29160/29260/29360. The round
  ran ~6.5 min of level time (host killed at level.time 394100),
  THREE round restarts (`loadgame_continue` + `SV_MapRestart(1)` at
  host time 128221/226120/316250 ms) with all four players alive in
  the round — `bo1_death: enter last stand` for clients 0, 1, 2 AND
  3 (e.g. client 3 at level.time 270500 and 338750). Host killed with
  all three clients in-game (Stop-Process, 07:03:46): every client
  handled the disconnect gracefully (back to the menu, no crash), then
  exited 0 on bo1_autoquit. **No WerFault, no Application Error
  events, no EXE_DISCONNECTED on the host before the kill.** c1
  551 s / c2 456 s / c3 368 s in-game, each 2-3 rounds deep (the
  pre-FIX-5 crash was at ~45-70 s into the first round).
  **host14 (3-player check)**: host + c1 (lobby join) + c2
  (mid-round late join), two round restarts, `bo1_death ... client 1`
  at level.time 152800, same clean outcome.
  Client command: `+set bo1_pureclient 1 +set bo1_assert_nonfatal 1
  +wait 300 +connect 127.0.0.1:29060` (the +wait 300 avoids the
  front-end map-load racing the connect handshake — the host13 c2
  flake). Host (`-Client`, slot 0, port 29060, `+set sv_maxclients 4
  +devmap zombie_pentagon`), clients c1/c2/c3 (slots 1-3,
  `build\run\cN`). Logs: `C:\Users\Dell\AppData\Local\Temp\opencode\
  task2-host14.log`, `task2-host15.log`, `task2-c1-4p3.log`,
  `task2-c2-4p3.log`, `task2-c3-4p3.log`.
  **Known non-fatal wart**: `cscr_animtree.cpp(1979): index not in
  [1, xanim_num[SCR_XANIM_CLIENT]] 10 not in [1, 0]` on pure clients
  (script-VM client anim pub empty; benign, logged via
  bo1_assert_nonfatal, host's local client does not get it).
  **Engine change (commit 1df6b35)**: `bo1_pureclient` dvar (common.cpp) — a
  headless -Client run with it set skips `Com_LoadFrontEnd_SP` (no local
  listen server, no `map frontend` at boot). Without it, the `+connect` at
  init was overwritten: the boot `map frontend` runs `SV_SpawnServer` ->
  `CL_MapLoading` (cl_main_mp.cpp:1147), which re-challenges the local client
  to `localhost` (it only keeps a connection when servername is "localhost"),
  so a non-dedicated client always ended up on its own local server.
  Pure client = local client only; it joins the remote server via +connect.
  (First c1 run without the flag: exit 0, connected to its own local server
  `Server: frontend`, host saw no remote clients — the diagnosis.)
  **Second issue (entity-delta desync, first remote-connect ever)**: with
  bo1_pureclient, c1 reached the host (host log: `Client 0 connecting with
  50 challenge ping from 127.0.0.1:29160` -> CS_CONNECTED num 1 ->
  CS_CLIENTLOADING) but then both sides crashed on asserts in the snapshot
  decode path: client `msg_mp.cpp(2440) lc >= nextChanged` (nextChanged 62,
  lc 56, entity delta skip jumped past lastChanged) and host (local cgame)
  `cg_snapshot_mp.cpp(1210) ci->attachedVehEntNum != 0`. These are asserts
  retail compiles out (NDEBUG); the headless build makes them fatal.
  **Engine change (2nd, a6ff85a)**: `bo1_assert_nonfatal` command-line
  flag (assertive.h/.cpp g_bo1AssertNonFatal + win_main.cpp) — Assert_MyHandler
  logs and continues instead of __debugbreak. With it, c1 no longer crashes
  but is stuck in a reconnect loop: `CL_ParseGamestate: bad command byte 80`
   (Com_PrintError, not an assert — retail would hit it too).
    **Desync localized step by step** (per-configstring CSW/CSR traces,
    EIDX/ENTDELTA/FDT traces; diffs in
    `C:\Users\Dell\AppData\Local\Temp\opencode\diff_cs*.py`):
    - msg_t has TWO cursors: a bit lane (`msg->bit`, MSG_ReadBits/ReadBit,
      LSB-first) and a byte lane (`msg->readcount`, MSG_ReadByte/Short/Long/
      Data) sharing one buffer; ReadBits syncs to readcount on byte
      boundaries.
    - **Configstrings IN SYNC**: all 913 (cs, len) identical, cursor delta a
      constant -4 = the `MSG_WriteLong(client->lastClientCommand)` prefix
      (sv_client_mp.cpp:1479) read by the netcode, not CL_ParseGamestate.
    - **Entity index IN SYNC**: both sides read first baseline index=68.
    - **Desync IN entity-delta field values**: for ent=68 server wrote
      changed fields {0,6,7,14,23,29,36,56}, client read {0,6,7,8,12,15,16,
      17,18,19,20,21,27} - match on first 3, diverge at 4th (1-bit shift
      accumulated through field values). Skip-run codec verified symmetric.
    - **FDT trace (host7 + c1)** pins the first shift to **field 1
      (bits=-66 = 0xFFFFFFBE = origin-x OriginFloat)** of the first entity:
      server wrote **19 bits** (1+18, zombiemode=1), client read **25 bits**
      (neither 19 nor 17; the 16-bit MP path would give 17). Next field
      (bits=-65): server 19, client **17** (=1+16, zombiemode=0).
      => server `zombiemode`=1, client `zombiemode`=0 (or divergent branch).
      `zombiemode` is set from the map name at level load (common.cpp:3056
      `Dvar_SetBool(zombiemode, Com_IsZombieMap(mapName))`); the pure client
      may load the level before/without the map name being set.
    - **ORIGIN-W/ORIGIN-R traces (host8 + c1) confirmed the split**:
      server writes origin x/y with `zom=1`, 18 bits; client reads with
      `zom=0`, 16 bits. 2 bits/field drift => bit-lane desync.
    - **ROOT CAUSE**: the client's `zombiemode` dvar is 0 when parsing the
      gamestate. Retail sets it via the SP front end (`main_menu 'setdvar
      zombiemode 1'`); the server sets it from the map name at level load
      (common.cpp:3056). A bo1_pureclient never runs the front end, so it
      stayed 0.
    - **FIX 1 (baca68d, cl_parse_mp.cpp CL_ParseGamestate)**: after
      reading the server's mapname, set `zombiemode` =
      `Com_IsZombieMap(mapname)` (and `legacy_zombiemode` for zombie_cod5_
      maps) — mirrors the server's level-load logic, placed before
      CCS_LoadConstantConfigStrings and the entity-delta decode.
      VERIFIED (host9 + c1): zero `bad command byte` errors, ORIGIN-R
      zom=1 dBit=18, full gamestate parsed.
    - **Second issue (host9 run)**: the client then dropped right after
      its level load: `Com_ERROR: Server script compile error Could not
      find script 'maps/mp/gametypes/_hud_util'` from
      `maps/mp/_utility.gsc(2)`. The client cgame's
      `CGScr_LoadScripts` (cg_main_mp.cpp:2449, server instance, only
      loaded when !com_sv_running) unconditionally loads the MP
      prediction scripts (`maps/mp/_destructible`,
      `maps/mp/gametypes/_spawning` -> includes `maps/mp/_utility` ->
      includes missing `maps/mp/gametypes/_hud_util`, not in the zombie
      install's WADs). The server's `GScr_LoadScripts` (g_scr_main_mp.cpp
      :278) branches on `G_SP_IsSPLevel()` -> `GScr_SP_LoadScripts`
      (level script only, no maps/mp/*); the client's server-instance
      load had no such branch.
    - **FIX 2 (da082c5, cg_main_mp.cpp CGScr_LoadScripts)**: added
      the SP branch — `Com_IsSPLevel()` loads `maps/<mapname>` (level
      script) only; MP maps keep the maps/mp/* loads.
      VERIFIED (host10 + c1): the script compile error is gone, the
      level load completes.
    - **Third issue (host10 run)**: the pure client then CRASHED
      (0xC0000005) in `XAnimCreateTree` (xanim.cpp:795, `anims` NULL):
      `CG_LoadAnimTrees` (cg_main_mp.cpp:3819) loads the anim sets
      (`BG_LoadAnim`/`BG_PostLoadAnim`, which fill
      `animData->generic_human`) only `if ( loading_scripts &&
      com_sv_running )` — a pure client has no local server, so
      `generic_human` stayed NULL, the `generic_human.tree.anims`
      assert at :3828 fired non-fatally (bo1_assert_nonfatal), and
      `CG_LoadAnimTreeInstances` dereferenced it. The listen-server
      test-client path (Task 1) never hit this because it has
      com_sv_running.
    - **FIX 3 (da082c5, cg_main_mp.cpp CG_LoadAnimTrees)**: drop
      the `com_sv_running` condition — load the anim sets whenever
      `generic_human` is missing and scripts load (safe: the
      fastfile is already loaded by then; `BG_FindAnimTree` finds
      `generic_human` in the zombie fastfiles, same as the
      listen-server path).
    - **Fourth issue (host11 run, same crash RVA)**: the second
      NULL was the ACTOR tree. `CG_LoadAnimTreeInstances`
      (cg_main_mp.cpp:3865): `anims = Com_IsSPLevel() ?
      G_SP_GetActorAnims() : Dog_GetAnims()`. `G_SP_GetActorAnims`
      returns `g_actorAnimsSP`, set only by
      `G_SP_FindActorAnimTree` at the SERVER's level start
      (g_sp_levelstart.cpp:462) — NULL on a pure client. `iassert`
      is a NO-OP in Release (assertive.h:67), so
      `XAnimCreateTree(NULL)` at :3870 crashed at xanim.cpp:795
      exactly like the first one.
    - **FIX 4 (da082c5, cg_main_mp.cpp
      CG_LoadAnimTreeInstances)**: when `anims` is NULL on an SP
      level, fall back to
      `cgameGlob->bgs.animData->generic_human.tree.anims` (the
      client's own tree, guaranteed loaded by FIX 3; the same
      generic_human set the listen server uses for its actors).
    - **CONNECTED (host12 + c1, all four fixes)**: c1 exited 0
      after the full 90 s AutoQuitMs, no WerFault, no crash.
      Client timeline: state 4 (27 ms) -> 5 -> 7 -> 9 (27.5 s) ->
      **10 CA_ACTIVE (27.9 s)**, pm_type 4->0. Host log:
      `Client 0 connecting with 100 challenge ping from
      127.0.0.1:29160`, `CS_FREE -> CS_CONNECTED (num 1)`,
      `SV_SendClientGameState() for Unknown Soldier 1`,
      `CS_CONNECTED -> CS_CLIENTLOADING`; on quit
      `1:Unknown Soldier 1 EXE_DISCONNECTED`. The
      `CS_CLIENTLOADING -> CS_ACTIVE` line is Com_DPrintf
      (sv_client_mp.cpp:1801) — not in a normal log.
    - **The zombie lobby auto-starts the round on the headless
      host** (~88 s after the level load: the host client's HUD
      turns on, `bo1_death: enter last stand client 0` at level
      time 481 s proves an active round). c1 joined during the
      lobby and survived the lobby->round transition. No manual
      start command needed for Task 2.
    - **Fifth issue (host13 4-player run)**: c1 (and c3) crashed
      ~45-70 s into the ROUND (not the lobby) with a NULL-dobj
      chain on the render thread: `AimTarget_GetTagPos_0`
      (aim_target.cpp:333 `dobj`) -> `CG_DObjGetWorldTagPos`
      (cg_ents_mp.cpp:2344) -> `CG_DObjGetLocalTagMatrix`
      (:2277) -> `DObjGetBoneIndex` (dobj_utils.cpp:1180) ->
      0xC0000005 at exe+0x7706EB. The target is a ZOMBIE (eType
      17 = ET_ACTOR in zombiemode; the only non-player with a
      non-zero visBone in AimTarget_ProcessEntityInternal,
      aim_target.cpp:169). Root cause: in zombiemode
      `CG_UpdateActorDObj` (cg_actors_mp.cpp:213) takes the tree
      from `CG_SP_GetActorClientTree` ->
      `CG_SP_GetActorClientAnims` -> `G_SP_GetActorAnims()` =
      `g_actorAnimsSP` = NULL on a pure client (the same server
      global as FIX 4, reached per-SNAPSHOT), so `pAnimTree` is
      NULL, `Com_ClientDObjCreate` is skipped (the `if
      ( pAnimTree )` guard at :269), the actor has no client
      DObj, and aim assist (running every frame on the headless
      client, locking onto zombies in view) dereferences it. The
      host's local client never crashes (com_sv_running ->
      `Scr_GetAnims`, and g_actorAnimsSP is set server-side).
    - **FIX 5 (da082c5, cg_actors_mp.cpp
      CG_SP_GetActorClientAnims)**: when the resolved anims are
      NULL, fall back to
      `CG_GetLocalClientGlobals(0)->bgs.animData->generic_human.tree.anims`
      — the same set as FIX 4 / the listen server's actors.
    - **Client boot flake (host13 c2)**: c2 never connected —
      the `+connect` handshake was interrupted by the boot
      front-end map load (log: `127.0.0.1:29060 resolved to ...`
      then `Unwanted challenge response received. Ignored.` x N,
      cl_main_mp.cpp:2613). Timing race: c1/c3 completed the
      challenge round-trip before the front-end `map` ran, c2 did
      not. Fix in the launch command (not the engine): `+wait 300`
      before `+connect` so the handshake starts after the front
      end has settled.
    **TEMPORARY instrumentation**: ALL removed and committed
    (baca68d) — CSW/CSR, EIDX-W/R, ENTDELTA-W/-W-F/-R/-R-F,
    FDT-W/R, ORIGIN-W/R (marked `// zombies: temporary entdelta
    trace` in sv_client_mp.cpp, cl_parse_mp.cpp, sv_msg_write.cpp,
    sv_msg_write_mp.cpp, msg_mp.cpp).
  Engine finds `zone\` via `fs_cdpath` fallback (`db_registry.cpp:3119
  DB_UseInstallZoneIfMissing`) so run folders need no zone junction;
  `CL_Connect_f` accepts 127.0.0.1, ticketless (no Steam client running).

## Verification recipe (Task 1)

- `tools\headless.ps1 -Zombies -Commands "+set QuitOnError 1 +devmap zombie_pentagon" -AutoQuitMs 20000`
  — dedicated server, windowless. Success = exit 0 and a log line
  `bo1_autoquit: ... sv_running 1, mapname 'zombie_pentagon', level.time ...`
  (see `src/win32/win_main.cpp` `Sys_AutoQuitFrame`). `-Client` adds a local
  rendered client on a private desktop for a fuller check.

## Next steps (in order)

1. **Task 1 — compile**: **DONE** (2026-11-25) — Release build at 03:03,
   `setup.ps1` re-run, headless `zombie_pentagon` verified (exit 0,
   `bo1_autoquit ... sv_running 1, mapname 'zombie_pentagon', level.time 22600`),
   committed (see "What is done").
2. **Task 2 — 4-player LAN co-op**: **DONE** (2026-11-25) — verified
   host14 (3 players) + host15 (4 players, late join, 3 round restarts,
   host-disconnect behavior, no crashes). See "What is NOT done" for
   the evidence lines.
3. **Task 3 — 10 players** (COMPLETE, 2026-11-25):
   Engine fixes implemented + committed (3a5c6b7):
   - `bo1_expectedplayers` dvar (common.cpp, default 4, 1..32): `G_f_getnumexpectedplayers`
     returns it when set (the party count retail reads from Party_CountMembers);
     `G_f_numremoteclients` returns expected-1.
   - `G_f_snapshotacknowledged` (g_scr_sp_entity.cpp): the time entry is now the
     array's LAST element (was hardcoded index >= 4 = 4 client slots).
   - `CG_ScoreBarZombieColor` (cg_sp_hud.cpp): clientNum >= 4 cycles the four
     colour dvars (was uninitialised buffer / white). Scorebar materials already
     reuse `scorebar_zom_4` / `scorebar_zom_long_4` for clientNum >= 3.
   - `mods/kbcoop` copied from `bo1z-mp/mp/mods/kbcoop` (late join); host + clients
     start with `+set fs_mods kbcoop` (mods/_stack auto-added by FS_Startup).
   Baseline 10-player run started 07:19 (host slot 0 port 29060, `+set sv_maxclients 10
   +set com_maxclients 10 +set bo1_expectedplayers 10 +set fs_mods kbcoop +devmap
   zombie_pentagon`; c1..c8 early from 07:20, c9 late ~07:24; -ClientMaxFps 15 clients
   / 30 host; AutoQuitMs 700000). gsc-tool (xensik) building in
   C:\Users\Dell\AppData\Local\Temp\opencode\gsc-tool-build for retail _zombiemode.gsc
   inspection.
    **Baseline host CRASHED at 07:31:42 (733 s, ~2 s into round 2)**: `BO1_HEADLESS
    ASSERT: cg_snapshot_mp.cpp(1210): ci->attachedVehEntNum != 0` (our source
    cg_snapshot_mp.cpp:568-577), fatal because the host had no `bo1_assert_nonfatal`.
    Symbolized (llvm-symbolizer, exe + `%%%BO1Zombies.pdb%%%` staged in temp, add
    0x400000 image base to the RVAs): WinMain -> Com_Frame -> SCR_UpdateScreen ->
    CL_CGameRendering -> CG_DrawActiveFrame -> CG_ProcessSnapshots -> CG_SetNextSnap ->
    Assert_MyHandler. The server writes 1023 (ENTITYNUM_NONE) for attachedVehEntNum
    (g_active_mp.cpp:2401); the delta codec default is 0 (msg_mp.cpp:1958), so 0 = a
    field that was not on the wire because the RECEIVER's old state differed from the
    server's old state. Remote clients (bo1_assert_nonfatal) logged NO asserts, so the
    desync is host-cgame specific.
    **Reconnect storm**: in the seconds before the crash ALL 9 clients cycled
    CS_FREE -> CS_CONNECTED -> CS_CLIENTLOADING repeatedly (log lines 20107-20689).
    Cause: SP-derived `SV_MapRestart` (sv_ccmds_mp.cpp:78-79) clears every client's
    connectState and `SV_ReconnectClients` (:41-59) runs a full `ClientConnect` per
    client on EVERY round transition - inherent to the SP-derived code (retail MP keeps
    players connected through round restarts). 10 players = 2.5x the 4-player storm.
    Delta-chain audit (all guards verified sound): client delta request requires
    `cl->snap.valid && serverMessageSequence == snap.messageNum` (cl_input_mp.cpp:321),
    else baseline; cgame rejects a frame with a missing base (cl_parse_mp.cpp:713-736);
    server per-client `frames[32]` ring + entity-ring staleness fallback
    (sv_snapshot_mp.cpp:129-176); archive rings sized for maxClients (sv_init_mp.cpp:
    864-899: numSnapshotClients = 32*maxClients*maxClients = 3200 at 10).
    **Second crash found while diagnosing** (both diagnostic runs, at map load):
    leftover debug print `Com_Printf(0, "cs[%u]=...")` (cl_parse_mp.cpp:458) dumps
    ~906 configstring lines per gamestate; the console flood hit
    `Con_CopyCurrentConsoleLineText` (cl_console.cpp:1449) with a NULL/0
    `circularTextBuffer` - the `IsPowerOf2(msgwnd->textBufSize)` assert
    (cl_console.cpp:925) had fired first and `bo1_assert_nonfatal` swallowed it, then
    the memcpy AV'd (0xC0000005 at +0x22CB03). Print REMOVED (this session); rebuild
    done. Diagnostic settings that are safe: `bo1_assert_nonfatal 1` on the host,
    `cl_shownet 3` + `com_verbosity 15` only AFTER `+wait 3000` (console is fragile
    during the initial gamestate parse).
    Next: 10-player run on the rebuilt exe - host (slot 0, +bo1_assert_nonfatal 1,
    delayed shownet/verbosity) + c1..c8 + c9 late (~4 min in); verify the pass bar;
    if the attachedVehEntNum assert fires non-fatally, extract the shownet context
    (task3-extract-diag.ps1) to see the frame's unchanged/delta/baseline decode.
    **Startup console AV ROOT CAUSE FOUND + FIXED (d014920)**: the faulting
    instruction was the terminator write `circularTextBuffer[pos] = 10` in
    Con_CopyCurrentConsoleLineText. A state-dump diagnostic (per-write log to
    main\bo1_console_diag.log, later removed) caught it: the minicon window's
    `circularTextBuffer`/`textBufSize` fields had been overwritten with ASCII
    text ("876:" / "777 "). Cause: a 4289-char print line (the com_verbosity 15
    server-command queue dump, the `22542: #0  22563: #0 ...` log line) against
    the 4096-byte minicon pool: the wrap memcpy writes lineOffset - poolRemaining
    bytes at pool[0], which runs 54 bytes past the pool end - and miniconText is
    immediately followed by the miniconWindow struct in `con`. The clobbered
    struct then made the next print to that window AV. Fix: cap con.lineOffset
    to textBufSize - 1 at the top of the function (plus the earlier safety nets:
    zero-length early return, window/pool range check against the con global).
    Verified: host survived map load + 700k diagnostic lines, all in-range.
    **GSC 4-player check DONE (no cap)**: xensik gsc-tool has no T5 support;
    lunar-sh gsctool is an in-game DLL dumper (retail offsets, needs injection).
    Instead: OpenAssetTools v0.34.1 prebuilt (C:\Users\Dell\AppData\Local\Temp\
    opencode\oat\Unlinker.exe) dumped the retail zone rawfiles to
    C:\Users\Dell\AppData\Local\Temp\opencode\zdump (common_zombie.ff) and
    zdump2 (zombie_pentagon.ff) - GSCs come out as SOURCE text. _zombiemode.gsc
    (155 KB), _zombiemode_spawner.gsc (136 KB), zombie_pentagon.gsc and the
    kbcoop mod GSCs all use dynamic get_players()/players.size; no 4-player cap
    (score tables are keyed by player count with set_zombie_var fallbacks).
    10-player run started 10:46 (host) / 10:47-10:48 (c1..c8); c9 late ~4 min
    in; round 1->2 transition (reconnect flood, former crash window) ~11:00.
    **Run 10:46-11:11 RESULT (console fix verified)**: host survived the full
    25 min with 10 players, NO crash, NO assert (attachedVehEntNum never fired).
    c1..c8 all reached connection state 10 (client timeline lines); c9 (late,
    11:01:30) also reached state 10 by ~11:02 (late join OK). c1..c8 auto-quit
    at 11:00:36-11:01:33 (700 s AutoQuitMs - too short) as clean CS_ZOMBIE
    disconnects; c9 was killed by an OpenCode server restart at ~11:06 (not a
    game issue); host ran to its 25 min timeout. The round 1->2 transition
    (reconnect flood) did NOT occur with 10 players present: with only host +
    c9 left after the auto-quits the round was still in progress. Remaining
    pass bar: round restart with 10 present (reconnect flood window),
    bo1_death: enter last stand for num >= 5, host-disconnect graceful.
    **Extended run 11:22-11:55 RESULT**: host (TimeoutSec 1800) + c1..c8
    (AutoQuitMs 1800000) + c9 late 11:30:21. All 10 connected (num 0..9
    CS_CONNECTED), NO crash, NO assert. Round 1->2 transition (reconnect
    flood: CS_ZOMBIE->CS_FREE for clients #1..#9) fired at ~11:36 WITH all
    10 present - the former crash window now survives. Last stand fired for
    client 2 (t=308950) and client 0 (t=316600) - both < 5. Host timed out
    11:52:45: all clients went to "Not connected to a server" (graceful),
    zero WerFault. c1..c8 + c9 all exited clean.
    **Movement run 11:58-12:26 RESULT (num >= 5 last stand CONFIRMED)**:
    passive clients only ever die at the 2 lethal fixed spawns (0 and 2), so
    last stand never reached num >= 5. Re-ran with clients given `+forward
    [+/-right]` movement (task3-start-clients-move.ps1) so they walk out of
    their spawns and deaths distribute. Result: `bo1_death: enter last stand`
    for **client 5, client 8, client 9** (all num >= 5, t=273550, mod 0
    damage 363). All 10 connected, NO crash/assert, c9 late-join OK, host
    timed out 12:18:50 -> all clients "Not connected to a server" (graceful),
    zero WerFault, zero visible windows. All processes exited clean.
    **TASK 3 PASS BAR MET (all criteria)**:
    - 9 remote clients CS_CONNECTED (num 1..9) + host = 10: YES (both runs)
    - round runs/restarts with 10: YES (restart flood 11:36 extended run;
      round running 12:xx movement run)
    - bo1_death: enter last stand for num >= 5: YES (clients 5/8/9)
    - late join works: YES (c9 both runs)
    - host disconnect graceful for all: YES (both runs, no crash)
    - no WerFault/Application Error: YES
    - no visible windows: YES

4. **Iteration 2 (added 2026-11-25 by the user)** — Tasks 4-14 in `PLAN.md`
   section "Iteration 2 tasks", in order, each in its own subagent, strictly
   sequential (no parallel runs — not enough resources). Global testing rule:
   one client per test runs **headed** (visible on the user's screen, 800x600,
   all effects off, minimal) and takes screenshots (`+screenshotJpeg name`);
   **Task 4 — 2 players, visible + screenshot — DONE (2026-11-25, Nacht der
   Untoten, fast final run "task4-fast3")**; **Task 5 — 4 players, visible +
   screenshot — DONE (2026-11-25, fast final run "task5-final")**; **Task 6 — 6
   players, spawn-point conflict — DONE (2026-11-25, run "task6-final")**. Tasks
   7-14 stay queued. Evidence and the exact recipes follow; the mechanism notes from
   the paused session are kept because Tasks 6-9 reuse them. Task 14 (new,
   2026-11-25) = keep the loading screen up until the first real world frame,
   show what is loading/loaded/left, no black screen after the progress bar
   reaches 100%. The Task 4 JPG is committed as
   `docs/shots/task4-2players-nacht.jpg` (first file under the new
   screenshot-evidence rule); Task 5 has
   `docs/shots/task5-4players-nacht.jpg` and
   `docs/shots/task5-4players-scoreboard.jpg`; Task 6 has
   `docs/shots/task6-same-spawn-nacht.jpg`,
   `docs/shots/task6-no-overlap-nacht.jpg` and
   `docs/shots/task6-6players-scoreboard.jpg`.

   **Task 4 result — DONE (2026-11-25, Nacht der Untoten, fast run
   "task4-fast3")**
   - **Deliverable screenshot**: `build\Release\main\screenshots\bo1_35400.jpg`
     (800x600 JPEG, map zombie_cod5_prototype, level time 34400 = 2.2 s after
     the 180 turn; 35.4 s after init), copied to
     `C:\Users\Dell\AppData\Local\Temp\opencode\task4_2p.jpg`. It shows the
     Nacht der Untoten room from the visible client's eyes: **Player 2** (server
     client 1, entity 1) in the centre of the frame, standing in a doorway with
     the green overhead name tag **"Player 2"**, pistol in a two-handed aim
     stance; Player 1's own pistol + HUD (500 points, 8/24) at the bottom right.
     The burst around it (bo1_33400 ... bo1_47400, level 31.9-45.9 s) has the
     same view.
   - **Slot -> name table (user instruction 2026-11-25)**: slot 0 = **Player 1**
     (the headed host), slot 1 = **Player 2** (the headless pure client). The
     names are set on each participant's COMMAND LINE with `+set name Player 1`
     / `+set name Player 2` (the engine dvar `name`, userinfo, default "Unknown
     Soldier"). Verified at the server: `Going from CS_CONNECTED to
     CS_CLIENTLOADING for Player 1` (num 0) and `for Player 2` (num 1), and the
     GSC probe prints `name=Player 1` / `name=Player 2` in every task4_probe
     line (`player.playername` is readable from GSC).
   - **Two players**: host log `Client 0 connecting with 0 challenge ping from
     127.0.0.1:29060` -> `Going from CS_FREE to CS_CONNECTED (num 1)` for
     Player 2; the task4shots probe reported `n=2` (entity 0 and entity 1);
     host quit cleanly (`bo1_autoquit: 50011 ms after init; sv_running 1,
     mapname 'zombie_cod5_prototype', level.time 48500`).
   - **Map load check (Nacht)**: `Server: zombie_cod5_prototype`; the only
     warnings are benign dev assets (`WARNING: Could not find zone
     .../en_dev_mp.ff`, `Could not load fx "misc/fx_fire_*"`, missing
     TECHNIQUE_DEPTH_PREPASS on two materials); no missing zone for the map
     itself. The map loads fine in this port.
   - **MOVES**: p0 origin `(0, 424, 1.125)` -> `(-77.0492, 349.939)` = 106.6
     units of walking (harness goto; the walk target is computed from the live
     p0/p1 origins as 100 units directly away from p1).
   - **ROTATES 180 DEGREES**: p0 yaw `-135.582` -> `44.4177` = **180.0 degrees**
     (pre-turn look point `2*p0 - p1`, post-turn look point p1, both from the
     players' live origins; p0 did not drift between the reports).
   - **p1 (Player 2, headless pure client)**: `(72, 496, 1.125)`, yaw 180,
     health 100, alive 1 at 20/40/60/80/100/106 s (slow probe) and at the fast
     run's reports (29.95 / 32.1 / 32.25 s). Its run exited 0x0, window on the
     private desktop only, no WerFault.
   - **FAST timing (user instruction 2026-11-25: no round wait)**: the
     sequence starts on the script's `start_of_round` level notify - measured
     ~29.4 s on Nacht - settles 0.5 s, walks 2 s, turns, and the screenshot is
     taken at level 34.4 s. Wall clock from the launcher start to the chosen
     screenshot: ~52 s (bo1_shots: 35400 ms after init; the previous slow run
     took ~2 min). Level 34.4 s is 5 s into round 1 with the first zombie still
     ~2000 units away.
   - **PRE-ROUND MOVEMENT DOES NOT WORK (finding for Tasks 5-9)**: tested with
     `bo1_testclient_passive 500` at level 19.6-22 s, both players at health 100
     and the client CS_ACTIVE: p0 stayed exactly at its spawn `(0, 424)` with
     yaw -180 after the look/walk/turn sequence (the reports were identical),
     so the harness's usercmds are ignored until the player's sessionState is
     SESS_STATE_PLAYING, which on Nacht begins with round 1 (`start_of_round`,
     ~29.4 s). The earliest usable moment is therefore the round-start notify,
     not the map load. `task4_round_watch()` records the notify time (new dvar,
     so no "dvar set" line on its first set).
   - **Engine fix needed for the fast start (b6ad95f)**: aiming at the remote
     player ~0.6 s after the round start crashed the host with
     `Com_ERROR: CachedTag_UpdateTagInternal: Cannot find dobj on entity`
     (cgame nameplate draw requests the `j_head` tag before Player 2's client
     DObj exists). `cg_main_mp.cpp` now returns "no tag" for a missing DObj
     instead of Com_Error; every caller already falls back to the entity
     origin. Without this fix, Tasks 5-9 would hit the same fatal error when
     the visible client looks at freshly spawned players.
   - **Visible client / window**: `tools\headed.ps1` printed
     `game window (user's desktop) at 524 ms: hwnd=0x7E0228 class='CoDBlackOps'
     title='Call of Duty'`; exit code 0 after 68 s; no WerFault, no Application
     Error events, game install untouched. The 800x600 back buffer was saved as
     800x600 (`bo1_backbuffer: back buffer 800x600 saved to ...`).
   - **Infinite life (finding for Task 8)**: `bo1_testclient_god 1` (with
     `bo1_testclient_passive 500`, real window + `bo1_testclient_realwindow 1`)
     held p0 at script health 100 / alive 1 for the whole run; the harness sets
     FL_GODMODE every frame, so G_Damage returns before the damage callbacks.
     It does NOT protect the other (remote) player; with the fast timing the
     shot lands minutes before the first zombie arrives, so Player 2 is safe.
   - **Exact final command lines** (both use `tools\`, from the repo root):
     - Host (visible, Player 1):
       `powershell -NoProfile -ExecutionPolicy Bypass -File tools\headed.ps1 -Commands "+set bo1_zombies 1 +set name Player 1 +set fs_mods kbcoop,task4shots +set net_port 3074 +set r_normalMap Flat +set r_distortion 0 +set fx_draw 0 +set r_fog 0 +set sm_enable 0 +exec task4fast" -TimeoutSec 110 -SaveLog C:\Users\Dell\AppData\Local\Temp\opencode\task4-fast3-host.log`
     - Client (headless, Player 2):
       `powershell -NoProfile -ExecutionPolicy Bypass -File tools\headless.ps1 -Zombies -Client -MaxSlots 10 -RunDir build\run\c1 -Commands "+set name Player 2 +set bo1_pureclient 1 +set bo1_assert_nonfatal 1 +wait 300 +connect 127.0.0.1:3074" -AutoQuitMs 60000 -TimeoutSec 80 -TailLines 25 -SaveLog C:\Users\Dell\AppData\Local\Temp\opencode\task4-fast3-c1.log`
     - `build\Release\main\task4fast.cfg` (build output, not committed):
       `sv_maxclients 2`, `bo1_expectedplayers 2`, `bo1_assert_nonfatal 1`,
       `net_port 3074`, `task4_final 1`, `bo1_testclient_realwindow 1`,
       `bo1_testclient 1`, `bo1_testclient_god 1`, `bo1_testclient_passive 500`,
       `bo1_shots "27400-47400/500"` (burst: level 25-45 s),
       `r_customMode 800x600`, `r_fullscreen 0`, `r_aaSamples 1`, `com_maxfps 30`,
       the effect cvars below, `bo1_autoquit 50000`,
       `devmap zombie_cod5_prototype`.
       `fs_mods` MUST stay on the command line (FS_Startup reads it before
       +exec); the names likewise (they must be set before the client's userinfo
       is built at connect).
     - Startup timing: launch the client as soon as `Server:
       zombie_cod5_prototype` appears (the map loads ~3 s with a warm cache);
       it connects around level 20 s and the round starts ~29.4 s.
   - **Effects off / minimal (verified names in src, all set on the visible
     client)**: r_aaSamples 1, r_picmip_manual 1, r_picmip 3, r_lodBiasRigid 4,
     r_lodBiasSkinned 4, r_normalMap Flat (it is an ENUM: "Flat"=0,
     "Unchanged"=1, not an int), r_distortion 0, r_dof_enable 0, fx_draw 0,
     r_fog 0, r_fog_disable 1, r_enableDlights 0, r_heroLighting 0,
     r_bloomExpansionSource 0, r_motionblur_enable 0, r_filmTweakEnable 0,
     r_flashLightShadows 0, r_spotLightShadows 0, r_enablePlayerShadow 0,
     sm_enable 0. r_picmip is read-only unless r_picmip_manual 1. Do NOT pass
     r_glow / r_specular / snd_enablefx / voice_enable - not registered here.
   - **800x600 gotcha (fixed in `tools\headed.ps1`)**: R_SetCustomResolution
     parses `r_customMode` with `sscanf("%ix%i")`, so the value must be
     `800x600`; `"800 600"` silently fell back to the default 1024x768 (the first
     final run's JPEGs were 1024x768, the fixed runs are 800x600).
   - **Engine changes made for the real-window screenshot** (all committed):
     - `src/gfx_d3d/r_init.cpp`: the swap chain is D3DSWAPEFFECT_COPY also when
       `bo1_testclient_realwindow 1` (not just headless), so the back buffer keeps
       the presented frame.
     - `src/gfx_d3d/r_screenshot.cpp`: `R_TakeScreenshot` takes the back-buffer
       path (`R_TakeHeadlessClientScreenshot`) when `Sys_IsHeadlessClient()` or
       `bo1_testclient_realwindow`; it logs `bo1_backbuffer: back buffer WxH saved
       to ...`. Reason: the old front-buffer path (`GetFrontBufferData`) failed on
       this machine (`CreateOffscreenPlainSurface` 0x8876086c) and would have
       captured the desktop, not the game's 800x600 frame.
     - `src/win32/win_main.cpp` (from the paused session): `bo1_shots`
       (ms-after-init screenshots, with the "A-B/S" burst token) and
       `bo1_clientCommands` (ms-after-CA_ACTIVE commands) also run in a real
       window when `bo1_testclient_realwindow` is set.
     - `tools\headed.ps1`: launches the real window, 800x600 ('x' form), 30 fps,
       effects off, and reports window/WerFault/log/screenshots/exit code.
   - **`mods/task4shots`** (committed, kept for Tasks 5-8): hooks the map's
     fix-for-the-day script - on Nacht/Five-as-WAW maps the shared
     `_zombiemode_ffotd::main_start/main_end` fires (on Five it is
     `zombie_pentagon_ffotd::*`, both are registered) - starts one probe thread
     per level, and at fixed level times reports every player's name, entity
     number, origin, angles, health and alive flag via
     `SetDvar("task4_probe", ...)`; in `task4_final 1` mode it computes the walk
     target, the anti-p1 pose (`2*p0 - p1`) and the aim from the players' live
     origins and drives them through `SetDvar("bo1_testclient_goto/look", ...)`.
     `println()` is useless for log evidence (SP channel 25 is not logged);
     Dvar_Set logs `dvar set task4_probe ...`.
   - **BO1 SP GSC gotchas (each was a fatal `Com_ERROR: Server script compile
     error`; documented in `_shots.gsc`)**:
     1. no `local` keyword - declare by assignment;
     2. no inline array literals - `a = []; a[0] = ...;`
     3. `get_player_num()` is MP-only - SP uses `getplayers()`;
     4. SP has no `level.time` - use `GetTime()` (ms);
     5. `println` is a global function, not a method (`p println()` = unknown);
     6. SP GSC has no `clientCommand` builtin - screenshots must come from the
        engine (`bo1_shots`);
     7. reading a variable before its first assignment is a compile error
        ("uninitialised variable 'px'") - keep both sides of an `if` inside it;
     8. Five calls `zombie_pentagon_ffotd` (not `_zombiemode_ffotd`); hooking
        only the latter never fires on Five;
     9. `mods/` is COPIED into `build\Release\mods` by the CMake `copy_mods`
        target - editing `mods/task4shots/...` does nothing until a build or a
        manual copy syncs it (the FS search path lists the run folder's mods).
   - **fs_mods gotcha**: `fs_mods` must be set on the **command line**
     (`+set fs_mods kbcoop,task4shots`), not in a cfg. `FS_Startup` builds the
     mod search paths from `Com_StartupVariable` (command-line only) *before*
     `+exec` runs, so a cfg-set `fs_mods` is never added to the path and the
     `_modstack` hooks never fire. `FS_ModStackParse` accepts space/comma/
     semicolon separators, so the comma form avoids quoting.
   - **Other logs**: `C:\Users\Dell\AppData\Local\Temp\opencode\`
     `task4-fast3-host.log`, `task4-fast3-c1.log` (the evidence run),
     `task4-nacht-probe2-host.log` (the slow probe: p0 `(0, 424)` yaw 180,
     p1 `(72, 496)` yaw 180, both alive 20-160 s, round at ~28 s),
     `task4-nacht-final2-*` (the slow variant), and the Pentagon runs kept for
     reference: `task4-final7-*`, `task4-probe7-host.log`.

   **Task 5 result - DONE (2026-11-25, Nacht der Untoten, fast run
   "task5-final")**
   - **Deliverable JPGs (committed, 800x600)**:
     - `docs/shots/task5-4players-nacht.jpg` = `bo1_38000.jpg` (level time
       36750, 38010 ms after init). The visible client (Player 1) stands at
       `(-71.32, 461.84)` in the Nacht spawn room: Player 2 on the left (in the
       HELP doorway), Player 4 centre-right, Player 3 on the right - all three
       full-body models and green name tags readable, own pistol + HUD (500
       points, 8/24) at the bottom right.
     - `docs/shots/task5-4players-scoreboard.jpg` = `bo1_44000.jpg` (level time
       42750, 44015 ms after init): the zombie scoreboard with **Player 1,
       Player 2, Player 3, Player 4**, 500 points each, 0 kills, 0 headshots.
     - Copies in `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\`
       (`task5-4players-nacht.jpg`, `task5-4players-scoreboard.jpg`).
   - **Slot -> name table (naming rule)**: server slot 0 = **Player 1** (headed
     host), slot 1 = **Player 2**, slot 2 = **Player 3**, slot 3 = **Player 4**
     (ascending join order). Host log: `CS_FREE -> CS_CONNECTED (num 1/2/3)`
     then `CS_CONNECTED -> CS_CLIENTLOADING for Player 2/Player 3/Player 4`;
     the GSC probe prints `p1 name=Player 2 ... p3 name=Player 4`. Names come
     from `+set name Player N` on every command line.
   - **Probe run (headless, task5-probe, 18:20)**: `task5_probe t=15000 n=4`,
     all four spawned. Nacht spawns: p0 `(0,424,1.125)`, p1 `(72,496)`, p2
     `(0,304)`, p3 `(72,240)` (72 x 256 unit rectangle). All clients exit 0.
   - **Final run (headed, task5-final, 18:39)**: `task5_ready t=24950 n=4`
     (start_of_round + 4 players). Camera tour, four stops; each stop = walk,
     settle 0.6 s, face exactly away, turn exactly 180.0 degrees onto the
     group's angular bisector, hold 2.6 s. Report pairs (all exactly 180.000):
     k=0 `169.838 -> -10.162`, k=1 `153.858 -> -26.142`, k=2 `171.271 ->
     -8.729`, k=3 `-158.137 -> 21.863`. The chosen shot is stop k=1 (2.45 s
     after the post-turn report).
   - **MOVES**: p0 walked from its spawn `(0,424)` through `(-9.7,357.7)` ->
     `(-71.3,461.8)` -> `(-68.5,395.2)` -> `(-64.5,275.4)`, ~375 units of path.
     At the chosen stop it is 166 units from the group centroid (91 at spawn).
   - **ROTATES 180 DEGREES**: pre-turn yaw 153.858 -> post-turn -26.142 =
     **180.000 degrees** (stop k=1); all four stops exactly 180.000.
   - **4 players**: `n=4` in every probe report; three other players + tags in
     the JPG; the scoreboard lists Player 1-4.
   - **No crash**: host exit 0 after 80 s (`bo1_autoquit: 70019 ms after init;
     sv_running 1, mapname 'zombie_cod5_prototype', level.time 68750`), each
     client exit 0 after 66 s; zero BO1_HEADLESS ASSERT, zero Com_ERROR, zero
     WerFault, zero Application Error events; game install untouched. The
     headed window was on the user's desktop at 525 ms (`hwnd=0x2008A0`,
     `class='CoDBlackOps'`).
   - **Exact command lines** (from the repo root):
     - Host (visible, Player 1):
       `powershell -NoProfile -ExecutionPolicy Bypass -File tools\headed.ps1 -Commands "+set bo1_zombies 1 +set name Player 1 +set fs_mods kbcoop,task5shots +set net_port 3074 +set r_normalMap Flat +set r_distortion 0 +set fx_draw 0 +set r_fog 0 +set sm_enable 0 +exec task5fast" -TimeoutSec 110 -SaveLog C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task5-final-host.log`
     - Clients (headless, Player 2/3/4):
       `powershell -NoProfile -ExecutionPolicy Bypass -File tools\headless.ps1 -Zombies -Client -MaxSlots 10 -RunDir build\run\c1 -Commands "+set name Player 2 +set bo1_pureclient 1 +set bo1_assert_nonfatal 1 +wait 300 +connect 127.0.0.1:3074" -AutoQuitMs 60000 -TimeoutSec 80 -TailLines 25 -SaveLog C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task5-final-c1.log`
       (c2 = Player 3, c3 = Player 4, same line with `build\run\c2` / `c3`).
       The clients took headless slots 0/1/2 (ports 29060/29160/29260) because
       the headed host does not hold a headless slot.
     - `build\Release\main\task5fast.cfg` (build output, not committed):
       `sv_maxclients 4`, `bo1_expectedplayers 4`, `bo1_assert_nonfatal 1`,
       `net_port 3074`, `task5_final 1`, `bo1_mod_fov 100`,
       `bo1_testclient_realwindow 1`, `bo1_testclient 1`,
       `bo1_testclient_god 1`, `bo1_testclient_passive 500`,
       `bo1_shots "27000-62000/500"`,
       `bo1_clientCommands "38000:+scores;39500:screenshotJpeg task5_scores;41500:-scores"`,
       the Task 4 effect cvars, `bo1_autoquit 70000`, `devmap
       zombie_cod5_prototype`.
   - **mods/task5shots** (new, committed): the task4shots hook pattern plus
     PROBE mode (`task5_final 0`, every player at 10-60 s) and FINAL mode (the
     camera tour, `task5_ready` / `task5_stop` / `task5_aimline` dvars). The aim
     is the angular bisector of the two extreme players (`vectortoangles` +
     normalized sum, from the live origins), so all three fit the frame.
   - **Findings for Tasks 6-9**:
     - The Nacht spawn room has a wall/pillar west of the spawns around
       (-100..-40, 300..400): the -102,347 camera target was unreachable (walk
       stuck at (-10,358)), and the -42,347 target ended at (-71,462). Stops
       south/west of the group work.
     - The test-client walk uses the actor path graph (`Path_FindPath`), not a
       straight line: the reached position can differ a lot from the target.
       Always read the reported positions.
     - Momentum: the player slides ~0.5 s after `bo1_testclient_goto` is
       cleared; reports taken at once gave 131-196 degree "turns". A 0.6 s
       settle before reading the position makes every turn exactly 180.000.
     - The zombie scoreboard works in the real window: `+scores` via
       `bo1_clientCommands` shows all four names. The dedicated
       `screenshotJpeg` file can be dropped if a `bo1_shots` frame lands in the
       same frame (single-slot resource callback) - the committed scoreboard
       JPG is a bo1_shots frame (bo1_44000).
     - Slot order is not deterministic: the headless probe (headless host)
       completed the handshakes in reverse launch order, the headed final run
       in launch order. Launch with the intended names and check the host log's
       slot table; rerun with a permutation if it is not ascending.
     - Benign: `Error: Could not load rawfile
       "clientscripts/_destructible.csc"` + `bo1_headless: main thread waits
       for rawfile ...` on every participant (same class as the missing
       `en_dev_mp.ff` dev assets; not fatal).
   - **Logs**: `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\`
     `task5-probe-{host,c1,c2,c3}.log`, `task5-final-{host,c1,c2,c3}.log`,
     helper stdout `task5-{probe,final}-*.out.txt`.

   **Task 6 result - DONE (2026-11-25, Nacht der Untoten, run "task6-final")**
   - **Deliverable JPGs (committed, 800x600)**:
     - `docs/shots/task6-same-spawn-nacht.jpg` = `bo1_37050.jpg` (level 35.75 s):
       Player 1 stands 55 units south of the shared spawn point; **Player 2 and
       Player 3 stand body to body on that one spawn point**, both models and both
       green name tags ("Player 2", "Player 3") readable, HELP door right, own
       pistol + HUD (3000, 8/24).
     - `docs/shots/task6-no-overlap-nacht.jpg` = `bo1_46350.jpg` (level 45.05 s):
       Player 1 stopped by the body collision **31.125 units** from Player 2
       (arm's length, both bodies separate, Player 2's tag + model centre, Player 4's
       tag in the background left).
     - `docs/shots/task6-6players-scoreboard.jpg` = `task6_scores.jpg` (level ~51 s):
       the zombie scoreboard with **Player 1-6** (3000 points each) over the spawn
       room (Player 2 + Player 3 visible behind it).
     - Copies in `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task6-*.jpg`.
   - **Slot -> name table (this run, ascending)**: slot 0 = Player 1 (headed host),
     slot 1 = Player 2 (c1, stands = the collision body), slot 2 = Player 3 (c2,
     walks out of the shared spawn point), slot 3 = Player 4 (c3), slot 4 = Player 5
     (c4), slot 5 = Player 6 (c5). Log: `task6_slots slots t=20250 | slot0=Player 1
     ent=0 | ... | slot5=Player 6 ent=5`.
   - **The spawn conflict (numbers from the log, level time)**:
     - `task6_spawn t=20250 n=6 structs=4 ... | d12=101.823 d23=0 d13=101.823`:
       Player 2 and Player 3 have the IDENTICAL origin `(72, 496, 1.125)` at the
       SetOrigin frame (distance **0.000**), all alive (Player 6 still loading:
       h=0/alive=0, it spawns a moment later).
     - the engine's GJK player push separates them within 0.6 s: 1.45 -> 10.93 ->
       20.41 -> 29.92 -> **33.5908** units (t=20350..20750), stable for 16 s.
     - `start_of_round t=30500`; Player 3 leaves the spawn point (t=37050
       P2-P3 = 174.7, at t=49900 = 185.664 units, origin (86.86,341.3)).
     - Player 1 walks into Player 2: `task6_block end t=44400 d12=31.125
       min12=31.125` - the minimum P1-P2 distance of the WHOLE run is **31.125**
       (never 0): Player 1 cannot enter Player 2's body.
     - 180 degree turn: `task6_turn pre t=46900 yaw=-74.9323` -> `post t=47400
       yaw=105.068` = **exactly 180.0 degrees**, no position drift, view held 2.5 s.
     - all six `h=100 alive=1 ss=playing rn=1` at the end.
   - **No crash**: host exit 0 after 89 s (`bo1_autoquit: 80020 ms after init;
     sv_running 1, mapname 'zombie_cod5_prototype', level.time 78700`), all five
     clients `exit code 0x0`, no BO1_HEADLESS ASSERT, no Com_ERROR, zero WerFault,
     zero Application Error events, install untouched, no visible client window
     (the headed host window appeared at 528 ms, 800x600).
   - **Exact command lines** (from the repo root):
     - Host (visible, Player 1):
       `powershell -NoProfile -ExecutionPolicy Bypass -File tools\headed.ps1 -Commands "+set bo1_zombies 1 +set name Player 1 +set fs_mods kbcoop,task6shots +set net_port 3074 +set r_normalMap Flat +set r_distortion 0 +set fx_draw 0 +set r_fog 0 +set sm_enable 0 +exec task6fast" -TimeoutSec 120 -SaveLog C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task6-final-host.log`
     - Clients (headless, Player 2..6, one per `-RunDir build\run\cN`):
       `tools\headless.ps1 -Zombies -Client -MaxSlots 10 -RunDir build\run\cN -Commands "+set name Player N +set bo1_pureclient 1 +set bo1_assert_nonfatal 1 +wait 300 +connect 127.0.0.1:3074 +exec task6keysM" -AutoQuitMs 78000 -TimeoutSec 115`
       (c1 = Player 2 + task6keys1 = no keys; c2 = Player 3 + task6keys2 =
       `set bo1_clientCommands "17000:+forward;17100:+left"`; c3 = Player 4 +
       task6keys3 = the same with `+right`; c4/c5 = Player 5/6 without a cfg).
       c1 is launched 4 s before c2/c3/c4/c5 (400 ms apart) so the slot order is
       ascending in the headed run.
     - `build\Release\main\task6fast.cfg` (build output, not committed):
       `sv_maxclients 6`, `bo1_expectedplayers 6`, `bo1_assert_nonfatal 1`,
       `net_port 3074`, `task6_final 1`, `task6_wraponly 0`, `bo1_mod_fov 100`,
       `bo1_testclient_realwindow 1`, `bo1_testclient 1`, `bo1_testclient_god 1`,
       `bo1_testclient_passive 500`, `bo1_clientCommands
       "30000:+scores;31000:screenshotJpeg task6_scores;33000:-scores"`,
       `r_customMode 800x600`, `r_fullscreen 0`, `r_aaSamples 1`, `com_maxfps 30`,
       the Task 4 effect cvars, `bo1_autoquit 80000`, `devmap zombie_cod5_prototype`.
       NOTE: `bo1_shots` is NOT in the cfg - the mod schedules it (see below).
     - `build\Release\main\task6keys{1,2,3}.cfg` (build output, not committed):
       keys1 = only comments; keys2/keys3 = `set bo1_clientCommands
       "17000:+forward;17100:+left|right"` (the working way to hold a client key).
   - **mods/task6shots (new, committed)**: the Task 5 hook pattern plus
     `task6_spawn`, the replacement for
     `maps\_zombiemode::coop_player_spawn_placement()`:
     - installed from the `_zombiemode_ffotd::main_start` hook through
       `level.Player_Spawn_func`. `_zombiemode.gsc` threads that hook at the TOP of
       main(), BEFORE `init_function_overrides()`, and that function only sets the
       retail spawn function `if( !IsDefined( level.Player_Spawn_func ) )` - so no
       retail file has to be shadowed. Verified: `task6_spawnfix installed` and
       `task6_spawn` appear, the retail function does not run.
     - assignment by player index with a SAFE WRAP (`i mod structs.size`); the Task 6
       layout puts slots 1+2 on struct 1 (the shared point), slot 3 -> struct 2,
       slot 4 -> struct 3, slot 5 -> struct 2 (a second pair); Player 1 is turned to
       look at the pair.
     - logs `task6_points` (the 4 placeSpawnpoint'ed structs), `task6_slots`,
       `task6_spawn` (origin/angles/health/alive + d12/d23/d13 at the SetOrigin
       frame) and a 100 ms `task6_dist` timeline (d12, d23, min12, min23) to the end
       of the run.
     - FINAL mode: after `start_of_round` (+1.6 s for the intro fade) walk Player 1
       to 55 units south of the pair midpoint and look at it (JPG a); wait until one
       pair member has walked >60 units off the spawn point; then walk INTO the other
       one (goto re-issued at its live origin every 0.3 s), settle 0.6 s, report the
       distance/minimum, look at it (JPG b), turn exactly 180 degrees away and back,
       report the yaw pair and hold 2.5 s.
     - `task6_shots_schedule` sets `bo1_shots` from GSC at the spawn (97 tokens:
       spawn+9 s .. spawn+37.8 s every 300 ms). The string must be ONLY numbers
       (win_main's parser bails on the first non-number token) and the shot counter
       is cumulative, so the whole run is scheduled once.
   - **Findings for Task 7 (10 players, 2-3 on one spawn point)**:
     - the retail spawn function is the only 4-player cap on Nacht; with 6 players
       the last two were written to the map origin. Keep the wrap and the index
       layout; 10 players over 4 structs = 3/3/2/2 or 2/2/3/3 depending on the
       layout, so plan for 2-3 players on the shared point.
     - **remote clients stay FROZEN**: FreezeControls(true) (on connect + on the
       first spawn) -> `ps.pm_flags 0x800` -> PM_PlayerMove zeroes forwardmove/
       rightmove AND velocity (bg_pmove.cpp:1720). The only retail unfreeze is
       `maps\_zombiemode_utility::fade_in()` over the players in get_players() at
       that moment; clients that spawn later never get it. The host's local player is
       always unfrozen (that is why Player 1 could always walk). The mod unfreezes
       everyone at `start_of_round`.
     - **holding a key from the command line does not work**: Com_ParseCommandLine
       splits the process command line at every '+' ("+forward" -> "forward" ->
       "Unknown command", client log line 9447), and a cfg `+forward` is wiped by
       the map's client script (`ForceGameModeMappings()` -> `CL_ClearKeys`). Use
       `set bo1_clientCommands "<ms after CA_ACTIVE>:+forward;<ms>:+left"` in a cfg
       the client execs.
     - **pre-round frames are BLACK** (the zombie `introblack` HUD stays up until
       fade_in at the round start) - shoot from the round start + 1-2 s; with 10
       players the spawn placement happens when the 10th client connects, so the
       visible window is round_start..round_start+~5 s before the players walk.
     - the engine pushes overlapping players apart in ~0.5 s (0 -> 31-34 units, i.e.
       the collision cylinders touching); both stay alive, nobody is stuck, and the
       push direction depends on the spawn geometry (31.125 at (72,496) with 2
       players, 33.59 in the final run after the same pair was re-placed).
     - body collision stops a walking player at 31.125 units (2 x ~15 unit radius);
       a running chase never reaches 0 - the pass-bar number for Task 7.
     - a client hang in the level load (1 in ~6 launches) leaves the server at n=5
       and `all_players_connected` never fires -> no spawn placement; the mod now
       logs `task6_probe ABORT ... reason=no_spawn` instead of a script error (reading
       the undefined `level.task6_spawn_t` killed the sequence thread). Retry.
     - cosmetic, pre-existing: the HUD can show "press F to revive" prompts and the
       scoreboard for players that are alive (h=100) - not a Task 6 regression.
   - **Logs**: `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\`
     `task6-final-{host,c1..c5}.log`, `task6-probe-host.log` (headless probe),
     `task6-dry-host.log` (final mode on a headless host, twice),
     `task6-solo3-host.log` (the key recipe test), helper stdout
     `task6-{probe,dry,final}-*.out.txt`.


   **Task 7 result - DONE (2026-11-25, Nacht der Untoten, run "task7-final" = final13)**
   - **Deliverable JPGs (committed, 800x600)**:
     - `docs/shots/task7-same-spawn-nacht.jpg` = `bo1_48950.jpg` (level 47.7 s):
       the visible client (Player 1) stands ~95 units from the 3-stack and looks at
       it: **Players 2, 3 and 4 body to body on the one spawn point**, all three
       green name tags readable, HELP door right, own pistol + HUD (3000, 8/24).
     - `docs/shots/task7-no-overlap-nacht.jpg` = `bo1_64250.jpg` (level 63.0 s):
       Player 1 walked INTO Player 2 and is stopped by the body collision at
       **31.125 units** - Player 2's tag + body clearly outside Player 1's.
     - `docs/shots/task7-180turn-nacht.jpg` = `bo1_66350.jpg` (level 65.4 s): the
       view after the calibrated **exactly 180.0 degree** turn back onto Player 2.
     - `docs/shots/task7-10players-scoreboard.jpg` = `task7_scores.jpg` (level
       ~78.5 s): the zombie Tab scoreboard with **Player 1-10, all 10 rows**, 3000
       points each, 0 kills / 0 headshots (the Task 13 row-count evidence).
     - Copies in `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task7-*.jpg`.
   - **Slot -> name table (this run, ascending)**: slot 0 = Player 1 (headed host),
     slot 1 = Player 2 (c1, stands = the collision body), slot 2 = Player 3 (c2,
     `+forward`), slot 3 = Player 4 (c3, `+forward`), slot 4 = Player 5, slot 5 =
     Player 6, slot 6 = Player 7, slot 7 = Player 8, slot 8 = Player 9, slot 9 =
     Player 10. Host log: `CS_FREE -> CS_CONNECTED (num 0..9)` and
     `CS_CONNECTED -> CS_CLIENTLOADING for Player 1..10` in order. Probe runs had
     permutations (1,5,2,6,7,4,3,9,8,10), so the mod places by player NUMBER, not
     by slot.
   - **The spawn conflict (numbers from the log, level time)**:
     - `task7_spawn t=32600 n=10 structs=4 wraponly=0 | s0=Player 1 ... o=(0,424) |
       s1=Player 2 o=(72,496) | s2=Player 3 o=(72,496) | s3=Player 4 o=(72,496) |
       ... | d12=101.823 | stack d23=0 d24=0 d34=0`: **three identical origins
       (distance 0.000)**, all 10 placed, Player 10 still loading (h=0, spawns a
       moment later).
     - the engine's player push separates the 3-stack: 0 -> 5.3/6.3/6.1 (0.3 s) ->
       18.2/18.5/14.6 (0.5 s) -> **31.1-31.9** (body contact) from ~0.9 s; stable
       for the rest, nobody stuck or damaged.
     - `start_of_round t=42850` (unfrozen=10, invuln_off=10).
     - the stacked players MOVE: at `t=55500` Player 3 is **197.3 units** and
       Player 4 **49.2** from the stack's spawn point (Player 2 stands); both end
       at the far west wall `(-185.9,483.6)` / `(-189.9,445.8)`.
     - Player 1 walks INTO Player 2: `task7_block end t=62950 target=Player 2
       d=31.125 min=31.1249` - the minimum P1-P2 distance of the WHOLE run is
       **31.125** (never 0): players cannot enter each other's bodies.
     - 180 degree turn: `task7_turn try0 diff=179.995` (one 16-bit angle step
       short) -> `try1 pre=-105.04 post=74.9597 diff=180` = **exactly 180.0
       degrees**, position unchanged `(56.4776,484.887)`, view held 2.5 s.
     - all 10 `h=100 alive=1 ss=playing` at the end.
   - **No crash**: host exit 0 after 122 s (`bo1_autoquit: 112016 ms after init;
     sv_running 1, mapname 'zombie_cod5_prototype', level.time 110750`), all nine
     clients exit 0x0, zero BO1_HEADLESS ASSERT, zero Com_ERROR, zero script
     compile error, zero WerFault, zero Application Error events, install
     untouched, window on the user's desktop at 520 ms (800x600).
   - **Exact command lines** (from the repo root):
     - Host (visible, Player 1):
       `powershell -NoProfile -ExecutionPolicy Bypass -File tools\headed.ps1 -Commands "+set bo1_zombies 1 +set name Player 1 +set fs_mods kbcoop,task7shots +set net_port 3074 +set r_normalMap Flat +set r_distortion 0 +set fx_draw 0 +set r_fog 0 +set sm_enable 0 +exec task7fast" -TimeoutSec 135 -SaveLog C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task7-final-host.log`
     - Clients (headless, Players 2-10, one per `-RunDir build\run\cN`):
       `tools\headless.ps1 -Zombies -Client -MaxSlots 10 -ClientMode 640x480 -ClientMaxFps 10 -RunDir build\run\cN -Commands "+set name Player N +set bo1_pureclient 1 +set bo1_assert_nonfatal 1 +wait 300 +connect 127.0.0.1:3074 +exec task7keysM" -AutoQuitMs 90000 -TimeoutSec 130 -TailLines 25`
       (c1 = Player 2 + task7keys1 = stands; c2 = Player 3 + task7keys2 =
       `set bo1_clientCommands "30000:+forward"`; c3 = Player 4 + task7keys3 = the
       same; c4-c9 = Players 5-10, no cfg. c1 launched 3 s before the rest, then
       900 ms apart, right after the host prints `Server: zombie_cod5_prototype`.)
     - `build\Release\main\task7fast.cfg` (build output, not committed):
       `sv_maxclients 10`, `bo1_expectedplayers 10`, `bo1_assert_nonfatal 1`,
       `net_port 3074`, `task7_final 1`, `task7_wraponly 0`, `bo1_mod_fov 100`,
       `bo1_testclient_realwindow 1`, `bo1_testclient 1`, `bo1_testclient_god 1`,
       `bo1_testclient_passive 500`, `r_customMode 800x600`, `r_fullscreen 0`,
       `r_aaSamples 1`, `com_maxfps 30`, the Task 4 effect cvars,
       `bo1_autoquit 112000`, `devmap zombie_cod5_prototype`.
       NOTE: `bo1_shots` AND `bo1_clientCommands` are NOT in the cfg - the mod
       schedules both from `start_of_round` (round-relative, so a slow client load
       does not break the timing). The scoreboard is
       `"34000:+scores;35500:screenshotJpeg task7_scores;37500:-scores"`.
     - `build\Release\main\task7keys{1,2,3}.cfg` (build output, not committed):
       keys1 = only comments; keys2/keys3 = `set bo1_clientCommands
       "30000:+forward"`.
   - **mods/task7shots (new, committed)**: hooks `_zombiemode_ffotd::main_start/
     end` (+ Five's `zombie_pentagon_ffotd`) like task6shots and replaces
     `maps\_zombiemode::coop_player_spawn_placement()` via `level.Player_Spawn_func`:
     - name-keyed 1/3/3/3 layout: Player 1 -> struct 0 alone, Players 2/3/4 ->
       struct 1 (the 3-stack), Players 5/6/7 -> struct 2, Players 8/9/10 ->
       struct 3; safe wrap `i mod structs.size`; fallback to the slot index when a
       name is not `Player N`. `GetSubStr(name,0,7) == "Player "` +
       `int(GetSubStr(name,7))` (the third GetSubStr arg is the END index).
     - **spawn-window invulnerability** (`EnableInvulnerability`, re-applied every
       50 ms until the round start, `DisableInvulnerability` at `start_of_round`):
       the retail anti-body-stacking kill (below) downed 8 of 10 players in the
       first probe; the flag is the engine's own (ps.otherFlags bit 1).
     - `task7_dist` 100 ms timeline (d12/d13/d14, s23/s24/s34, e1/e2/e3, minima);
       `task7_spawn` has the full origin/health table and the stack distances.
     - FINAL mode (all from `start_of_round`): +1.6 s walk Player 1 to 35 west of
       55 south of the live stack midpoint (due south hides Player 2 behind
       Player 3) and look at it (JPG a); wait until at most one stack member is
       within 40 units; staging walk 55 units south of the standing member, then
       walk INTO it (goto re-issued at its live origin); settle 0.6 s, report
       distance/minimum (JPG b); calibrated exact-180 turn (JPG d).
     - the shot burst is 100 tokens from round+1.0 s every 300 ms; the scoreboard
       commands are set with `SetDvar("bo1_clientCommands", ...)` at the round
       start (win_main.cpp's timer starts on the first frame with a non-empty
       string while CA_ACTIVE).
   - **Findings for Task 8 (10-minute crash resistance; all verified here)**:
     - **Retail anti-body-stacking kill**:
       `maps\_zombiemode_spawner::track_players_intersection_tracker()` (started
       from spawner `init()`, waits 5 s, then every 0.5 s) does
       `dodamage(1000,(0,0,0))` to BOTH players of any pair within 18 units (2D,
       |dz| <= 60). They enter last stand (`bo1_death ... enter last stand client
       N mod 0 damage 363 health -263`, plus `playerNdowns 1`). With 3 players on
       one spawn point the engine push needs ~1.2 s, so the tracker downed the
       whole stack. `EnableInvulnerability()` prevents it; it must be re-applied
       after a late ClientSpawn (its ps reset clears the flag). For Task 8 this is
       the infinite-life mechanism to use (ps.otherFlags bit 1).
     - **`+left`/`+right` turn the VIEW in this SP build** (SP keyboard controls
       turn instead of strafing): a client holding `+forward;+left` walks in a
       ~25-40 unit circle around the spawn (the reported view yaw drifts 180 ->
       203 -> ... and the movement follows it). `+forward` only walks a straight
       line (spawn yaw 180 = west, into the room), so the walkers leave the stack
       and reach the west wall ~200 units away.
     - **Slot order vs name**: `getplayers()` is in ENTITY order = connect order
       (this run ascending, earlier probes 1,5,2,6,7,4,3,9,8,10). Place by
       player name/number if a layout matters.
     - **Tab scoreboard at 10 players (Task 13 evidence)**: all **10 rows** are
       drawn at 800x600 - Player 1..10, correct names/points (3000), 0 kills /
       0 headshots, colours cycle white/yellow/green/blue (4 dvars, repeats are
       expected), no blank/clipped rows; Player 10 sits just above the backdrop's
       bottom edge. The red zombie HUD score column overlaps the board backdrop's
       right edge (cosmetic, same as the Task 6 shot); no row text is covered.
       => the Tab list is NOT capped at 4 or 8 rows; it grows to 10 with the
       defaults.
     - **Client load flakes are common with 10 players on this machine**: (a) a
       client hangs in the map load (autoquit never fires; the helper kills it at
       the timeout), (b) a client crashes `0xC0000005` in
       `VCRUNTIME140.dll+0xECE3` (memcpy) during `CL_InitCGame`'s asset preload,
       right after the `headicon_american` material line (pre-existing, load-time;
       not gameplay), (c) a client that must render the "Server Disconnected"
       notice dies with `Com_ERROR: Exceeded limit of 16 'font' assets`
       (pre-existing font-pool limit). Keep the host autoquit AFTER the clients'
       (clients 90 s, host 112 s) so the clients quit first; retry the run.
       Runs 8-11 failed this way (n<10, no spawn, the mod ABORTs cleanly).
     - **180 turn precision**: the view yaw is a 16-bit angle (step 0.005493 deg),
       so a requested 180 turn printed 180.0055/180.0057 when it landed off the
       grid. Calibrate the post look point by (180 - measured) until the pair
       reads 180.000 (<= 0.006 deg, invisible).
     - **The actor path graph can route backwards**: from a west camera spot the
       walk-into-target goto picked a path node far west and Player 1 wandered 188
       units away (run 12). A 2 s staging walk to a point 55 units south of the
       target first makes the approach land on the body at 31.125.
     - The zombie HUD can show "press F to revive"/downs for players that are
       alive - cosmetic, pre-existing (Task 6 finding).
   - **Logs**: `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\`
     `task7-final-{host,c1..c9}.log` (evidence run), `task7-probe-host.log`
     (headless probe), `task7-dry-host.log` (final mode on a headless host), and
     the failed-load runs' logs (the same names were overwritten each run; the
     helper stdout files `task7-*-launch.out.txt` record the exit codes).

   **Task 8 preparation — READY, WAITING FOR THE USER (2026-11-25, no user run
   started).** `mods/task8shots` (committed) replaces the spawn function via
   `level.Player_Spawn_func` with **User 1 alone on struct 0** and Players 2..N
   ringed over structs 1..3 (6 = 1/2/2/1, 8 = 1/3/2/2, 10 = 1/3/3/3) plus a yaw
   fan for distinct `+forward` directions; **infinite life for all players**
   = `EnableInvulnerability()` (ps.otherFlags bit 1) re-applied every 50 ms for
   the whole run (a late ClientSpawn clears ps) — server-side, no
   `bo1_testclient_*` dvar, the user does **not** type `god`; every
   `start_of_round` unfreezes all players; `task8_probe` every 10 s logs every
   player's origin, distance-from-spawn/max, health, alive, session (split into
   `task8_probe` players 0-4 / `task8_probe2` players 5-9: a dvar string is
   capped at 1023 chars). The user
   client is the **headed host at 800x600** (user instruction 2026-11-25:
   **1440x900 showed a black screen**, PLAN.md updated), name `User 1`, real
   keyboard+mouse, no harness dvar. Cfgs `build\Release\main\task8fast{6,8,10}.cfg`
   (+ `task8keys2..10.cfg`), launcher
   `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task8-run.ps1 -Players 6|8|10`.
   **Dry run (6 players, headless host, 85 s) PASSED**: mod compiled,
   `task8_spawn t=18050 n=6 counts=1/2/2/1`, `start_of_round t=28300 unfrozen=6`,
   every player moved (190.9 / 266.4 / 218.0 / 268.5 / 359.2 / 209.0 units), no
   deaths/hurt/assert/Com_ERROR; the split probe works (`task8_probe` 5 players,
   `task8_probe2` the 6th). Logs `task8-dry-212816-*`. The three 10-minute
   runs, the user's control confirmation and the 6/8/10 JPGs are pending; full
   details in `PROGRESS.md` "Task 8 PREPARATION".

   **Task 8 bug fixes after the live 6-player run (2026-11-25 21:44-21:54) —
   fixed mod validated headless, user runs still to re-run:**
   - **players 5+ were INVISIBLE**: `maps\_loadout::give_model()` switches on the
     entity number with cases 0..3 only, and **the map owns the same hook**
     (Nacht `zombie_cod5_prototype.gsc:30-31` installs its theater
     give/precache override before `_zombiemode::main`). `mods/task8shots` now
     WRAPS the map's hook: `level.task8_map_give_model` keeps the map function,
     `task8_give_model_wrap` calls it with `entity_num % 4` (players 5+ duplicate
     the map's own cast, already precached) and sets `self.entity_num = e` so the
     map's viewmodel override gives them arms. Only maps without their own hook
     get the mod's retail-copy table (zombietron/Five/Kino/default marine). The
     install is once per level (`main_end` calls it again at t=0; installing
     twice recursed). Logs `task8_model t=... e=... c=... m=...`.
     **6b regression/fix**: the first version replaced the map hook with the
     marine table; Nacht's theater precache does not contain the marine ->
     `model 'c_usa_jungmar_mp_snip_fb_zm' not precached` -> all bodies invisible.
     Final validation `task8-dry6-222714`: e=0..5 with
     `c_usa_dempsey_body`, `c_rus_nikolai_body`, `c_jap_takeo_body`,
     `c_ger_richtofen_body`, **e=4 `c_usa_dempsey_body`**, **e=5
     `c_rus_nikolai_body`**; 0 not-precached / 0 stack overflow / 0 `_shots.gsc`
     errors; zombies still 13 at 6 players; players move and stop inside the room.
   - **only ONE zombie per round**: `maps\_utility::wait_network_frame()` waits
     for a level `snapacknowledged` notify that this port never raises
     (`scr_const.snapacknowledged` only declared), so `round_spawning()` blocked
     after the first zombie. `task8_snapnotify_watch()` raises the notify every
     50 ms; new `task8_zombies` probe logs `level.zombie_total` +
     `get_enemy_count()`. Validated round 1: **13 / 16 / 19** zombies at 6 / 8 /
     10 players (retail formula int((24+(N-1)*6)*0.25)); the live run had 1.
   - **walkers parked at the west wall**: the client cfgs now hold `+forward`
     for 0.6 s then `-forward` (~115 units, out of the stack but inside the
     room; repeated at +240 s/+480 s after a possible restart reload), and the
     launcher tells the user to stay in the playable room.
   - Validation logs: `task8-dry-220118` (6p), `task8-dry8-220333` (8p),
     `task8-dry10-220521` (10p), final wrapper check `task8-dry6-222714` (6p) in
     `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\`; no asserts / Com_ERROR /
     WerFault from the mod, all processes exited cleanly. (The pre-existing
     `_gameskill.gsc:573` saveddvar errors appear in Task 7 too.)
   - **Sound device finding (not fixed, user report 2026-11-25):** Options ->
     Audio does not switch the active device. The engine uses the XAudio2 enum
     pair `sd_xa2_device_name`/`sd_xa2_device_guid` and `CL_Snd_Restart_f`
     (`cl_main_mp.cpp:1647`, `snd_restart`) copies name -> guid; the SP menu
     writes `ui_sd_xa2_device_name`, which the port never reads. Workaround to
     test: `+set sd_xa2_device_name "<exact device name>"` (or the GUID) on the
     command line. Likely later fix: copy `ui_sd_xa2_device_name` into
     `sd_xa2_device_name` inside `CL_Snd_Restart_f`.
   - **For Task 9**: the model override already follows the map; both the model
     override and the `snapacknowledged` notify are needed on every map and
     should later move to the general shipped mod.

   **Task 8 deadlock fix (2026-11-25, after the live 6-player run) - DONE,
   validated headless; ready for the user rerun:**
   - The live run `task8-6c` deadlocked when Player 5 hung in its map load
     (`CS_CLIENTLOADING`, c5 log stops in the graphics preload). The retail
     `task8_spawn` blocked in `flag_wait("all_players_connected")`, so
     `post_all_players_connected` -> `round_start` never ran; the host stayed
     on the black intro screen (only the cgame Tab scoreboard drew: User 1 +
     Players 2/3/4/6, Player 5 missing) and the survivors stayed spectators at
     `(214, 40, 69)` until `4:Player 5 EXE_TIMEDOUT`.
   - `mods/task8shots/maps/task8shots/_shots.gsc`: `task8_spawn` now waits with
     a no-progress timeout (`task8_connect_timeout_ms`, default 30000; reset by
     each new join). On timeout it logs `task8_spawn_timeout t=... expected=N
     n=<connected> missing= Player N`, lowers `bo1_expectedplayers` to the
     connected count, calls `flag_set("all_players_connected")`, and
     `task8_spawned_watch` forces `all_players_spawned` (the intro fade-in
     gate) after 15 s. `task8_wait` logs `n=<connected>/<expected>` every 5 s.
     It also installs `level.player_intersection_tracker_override =
     task8_no_intersection_kill` (skips the retail anti-body-stacking
     `dodamage(1000)` while `task8_invuln` is on; fixes the one-frame
     ClientSpawn race that downed Players 3+6 at the forced spawn in
     validation).
   - `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task8-run.ps1`: client
     watchdog. Detection: a dead helper (non-zero/early exit, or exit before
     in-game) or a live client whose map-load log stopped growing (25 s quiet
     after 90 s). It does NOT use the host's `EXE_TIMEOUT`/`EXE_DISCONNECTED`
     lines (the SP round-transition reconnect storm drops+rejoins every client,
     and normal autoquit also logs `EXE_DISCONNECTED`; validation showed both
     cause false restarts). It kills only that client's own game process (pid
     from the helper's `pid:` line, else a BO1Zombies whose command line
     carries its `fs_h` run folder), waits up to 110 s for the server slot to
     free, then relaunches with the same name/run folder and the remaining
     soak time (2 restarts max). WATCHDOG events are in the summary; attempt
     logs are kept as `<tag>-cN-attemptM[-live].log`. `-HeadlessHost` /
     `-SoakSeconds` are validation-only switches.
   - Validation: **controlled failure `t8val-kill5b`** (Player 5 killed at
     16.6 s during `CS_CLIENTLOADING`): `task8_spawn_timeout t=45300
     expected=6 n=5 missing= Player 5`; 5 spawn `counts=1/1/2/1`;
     `task8_round t=55550 rn=1 n=5`; zombies peak 12 (5-player formula);
     probe t=110050 all 5 `h=100 al=1 ss=playing`, moved 123-247 units;
     `bo1_death 0`; no assert/Com_ERROR. **Normal `t8val-normal`**: no
     timeout, spawn t=18650 n=6 `1/2/2/1`, round t=28850 n=6, 13 zombies, all
     6 `h=100 ss=playing`, movement 79-130 units, `bo1_death 0`.
     **Watchdog `t8val-watch4`** (headless host, 240 s soak, Player 5 killed at
     25 s): `WATCHDOG: restarting Player 5 (attempt 1/2)`, slot free, Player 5
     in-game at 113 s; no false restarts; host exit 0.
   - Logs in `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\`:
     `t8val-kill5b-*`, `t8val-normal-*`, `t8val-watch4-*` (+ launcher out).
   - **Task 8 is ready for the 6-player user rerun.** The 10-minute runs and
     JPGs are still pending; the on-screen "waiting for Player N to finish
     loading" text is Task 14 (PLAN updated) - the mod logs the missing player
     via `task8_spawn_timeout` / `task8_wait`.

   **Task 8 follow-up (2026-11-26) - late-join points fixed, headshot column verified:**
   - `task8-10a` Player 3 was watchdog-restarted, rejoined at 114 s, spectated
     round 1, respawned after round 2 and still had 0 points. Root cause is the
     retail grant: `_zombiemode.gsc::difficulty_init()` (the patch script the game
     loads) waits for `all_players_connected`, reads
     `set_zombie_var("zombie_score_start_<N>p", 3000, false, 2)` from
     `mp/zombiemode.csv` and sets `score`/`score_total`/`old_score` for the players
     connected at that moment. kbcoop's late path (`spawn_client` ->
     `spawnSpectator`, and `respawn_between_rounds` -> `level.spawnPlayer`) never
     runs it; `onPlayerConnect` sets score 0. The 10p row is 3200; 6p is 3000.
   - `mods/kbcoop/maps/kbcoop/_kbcoop.gsc`: `kbcoop_points_init()` captures the
     value the game actually granted (first positive score after the flag, re-read
     after 0.5 s; not a hardcoded 3200/500). Each connect starts
     `kbcoop_apply_join_points()`: score > 0 -> leave it (normal difficulty_init);
     score 0 -> session record if present (returning), otherwise the captured
     initial (fresh). It sets score/score_total/old_score and calls
     `maps\_zombiemode_score::add_to_player_score()` so the HUD/scoreboard update.
     `kbcoop_track_points()` saves each score every 1 s; normal death/round respawns
     do not run the connect path, so points cannot reset/refarm. Dvars:
     `kbcoop_join_points_disable`, `kbcoop_join_points_initial`,
     `kbcoop_join_points_persist`, `kbcoop_points_quiet`; evidence `kbcoop_points`.
   - Task 18 hook: `kbcoop_player_key()` uses the display name because the engine
     exposes no XUID/GUID to GSC yet (client fields have `playername`;
     `gclient.sess.cs.xuid` has no script accessor). The store is `level` (one game),
     not on disk; Task 18 owns the GUID accessor and cross-session persistence.
   - Validation (headless 6p `t8points`, 300 s, Player 3 killed at 25 s and 150 s):
     `task8_spawn_timeout t=47650 expected=6 n=5 missing= Player 3`; round 1
     t=57900 n=5; `kbcoop_points initial captured t=48150 points=3000 players=5`;
     `kbcoop_points apply t=101700 player=Player 3 source=initial points=3000`;
     `task8_headshots t=105050 ... Player 3 s=3000`, others 3000. The real
     second reconnect in that run raced the watchdog slot wait and was refused; the
     restore branch was then verified directly in a solo run by seeding a 2500
     record, zeroing the score and calling the real apply:
     `kbcoop_points apply t=3950 player=User 1 source=restore points=2500`;
     `kbcoop_points restoretest ... score=2500 expected=2500`;
     `task8_headshots ... User 1 s=2500`. The 6p real second reconnect was retried
     as `t8restore` but that host and all clients hit the pre-existing Task 16
     client-load stall before the run, so it is not counted. No kbcoop script error;
     the 6 `_gameskill.gsc:573/578` coop_healthscalar/coop_invuln_remover errors are
     pre-existing.
   - Headshots: `task8_headshots_test 5` -> `task8_headshots ... User 1 hs=5` and
     `task8_hs_before.jpg` shows Headshots 5; a forced real head hit
     (`DoDamage(..., "head")`) -> `hs 0 -> 1`, `k=1`, score 600 and
     `task8_hs_kill.jpg` shows Kills 1/Headshots 1. The field, transport and cgame
     column all work. 10a's 18 kills were not headshot kills: 5540 - 3200 = 2340 =
     18 * 130, the melee award (50 kill + 80 `zombie_score_bonus_melee`,
     `_zombiemode.gsc:737`); `_gameskill.gsc:3053-3057` increments only on a
     `head`/`helmet` killing hit location, so a knife/body run correctly shows 0.
     `task8shots` now logs `task8_headshots` (k/hs/s per player every 5 s) for the
     next run. No engine rebuild, no PLAN.md edit; a real aim/hit-location issue
     needs a separate per-bullet hitloc reproduction. The forced-field and
     forced-kill checks used temporary test dvars removed after the test; the final
     mod only has the probe.
   - Evidence: `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\t8points-*`,
     `t8hskill.log`, `build\Release\main\screenshots\task8_hs_before.jpg`,
     `task8_hs_kill.jpg`.

## Session 2026-11-25 ~14:3x-17:0x (Task 4 completion, resumed after the pause)

- The pause (subagent `ses_ded4ff62cffe7ZrSHNlIZEaLyI`) is resolved.
- Task 4 went through: Pentagon runs (kept as reference), then Nacht der
  Untoten after the map-policy change, then the user's fast-test change and
  name requirement. The final evidence is the **fast** Nacht run
  `task4-fast3`: names Player 1/Player 2 on the command lines, the sequence
  starts on `start_of_round` (~29.4 s), the turn completes at ~32.2 s, the
  screenshot bo1_35400.jpg is at level 34.4 s (~52 s wall clock from the
  launcher start), p0 moved 106.6 units and turned exactly 180.0 degrees.
- Findings this session: pre-round movement does NOT work on Nacht (usercmds
  ignored until SESS_STATE_PLAYING at round 1, ~29.4 s); aiming at a remote
  player right after spawn hit a fatal `CachedTag_UpdateTagInternal: Cannot
  find dobj on entity` in the cgame nameplate code, fixed in cgame_mp
  (missing client DObj now returns no tag instead of Com_Error, b6ad95f); the
  real-window screenshots need the COPY swap chain + back-buffer path
  (r_init.cpp/r_screenshot.cpp); `r_customMode` must be the `800x600` form;
  GSC probe/print/SetDvar gotchas are documented in `_shots.gsc` and above.
- Runs this session: probe4/probe5 (GSC compile failures fixed step by step),
  probe6/probe7 (Pentagon probe), final runs 1-7 (Pentagon), Nacht probe,
  Nacht final (200-unit walk blocked by a wall), Nacht final2 (100-unit walk,
  slow at level 107 s), fast run 1 (pre-round, no movement - finding), fast run
  2 (round-start crash, dobj finding), fast run 3 = the evidence run.
  All game processes were stopped at the end; no busy headless slots.
- All other state: Tasks 1-3 DONE; iteration 2 Tasks 4-14 in `PLAN.md`
  (Tasks 4-7 DONE, Tasks 8-14 queued); sequential-subagent rule; commit+push
  rule.

## Task 4 STOP note (user instruction 2026-11-25, superseded by Task 5)

- **Task 4 is finished (2026-11-25, Nacht der Untoten, fast run
  "task4-fast3")**. The "no Task 5 dispatch" part of this note was superseded:
  the user later dispatched Task 5, which is also **DONE** (2026-11-25, fast run
  "task5-final", evidence above). Tasks 6-14 stay queued for later sessions;
  resume by re-reading this file + `PLAN.md`. All BO1Zombies processes are
  stopped; there are no busy headless slots.
- Task 4 subagent: `ses_ded104d7fffeX4UTwZ4tsuWikZ` (resumed 2026-11-25 after
  the pause; Nachprobe + Nacht final, evidence above). Task 5 ran in its own
  subagent later the same day. **Tasks 6 and 7 are also DONE** (2026-11-25, see
  the Task 6/Task 7 result blocks above); Tasks 8-14 stay queued.
- **Screenshot evidence rule (user instruction 2026-11-25, also in
  `PLAN.md`):** every task from 5 on must deliver at least one **JPG committed
  to the repo** that confirms success (`docs/shots/task<N>-<what>.jpg`,
  800x600 JPEG, also copied to `%TEMP%\opencode\`), linked from this file and
  `PROGRESS.md` with a one-line description. A task is not done without its
  JPG(s).
- **Player naming rule (user instruction 2026-11-25, also in `PLAN.md`):**
  every test names its players **Player 1, Player 2, ...** — host = Player 1,
  joining clients next in join order — via `+set name "Player N"` (the `name`
  dvar is userinfo; the default is "Unknown Soldier"). Evidence uses the
  slot -> name table; probe prints names where GSC allows; a `+scores`
  screenshot can show them.
- **Fast test rule (user instruction 2026-11-25, also in `PLAN.md`):** do not
  wait for the zombie round (~88 s lobby countdown) in visibility/movement
  tests. `bo1_testclient_passive` is a floor: the harness only drives usercmds
  when `CS_ACTIVE` + player + `health > 0` + `SESS_STATE_PLAYING`, so use
  0-1000 ms, not 88000+. Take the move + 180-degree-turn + screenshot evidence
  in the pre-round phase. Tasks 4-7 and 9 use this rule; Task 8 (10-min crash
  resistance) and Task 13 (zombie scaling) still need real rounds. If a map's
  scripts block movement before round start, record the earliest moment that
  movement works.
- **Map policy (user instruction 2026-11-25, also in `PLAN.md`):** Tasks 4-8
  run on **Nacht der Untoten** (`+devmap zombie_cod5_prototype`, the smallest
  zombie map in the install: 585 KB English asset file). **The Task 4 evidence
  above is the Nacht run** (the earlier Pentagon runs are kept only as
  reference). Task 9 order: the four classic maps first -
  `zombie_cod5_prototype` (Nacht), `zombie_cod5_asylum` (Verrueckt),
  `zombie_cod5_sumpf` (Shi No Numa), `zombie_cod5_factory` (Der Riese) - then
  all remaining maps sorted by `zone\Common\<zone>.ff` size, smallest first:
  `zombie_pentagon` (Five, 45.99 MB), `zombie_theater` (Kino, 46.58),
  `zombie_moon` (Moon, 49.17), `zombie_cosmodrome` (Ascension, 50.64),
  `zombie_coast` (Call of the Dead, 51.05), `zombie_temple` (Shangri-La, 54.29),
  `zombietron` (Dead Ops Arcade, 87.49).
- **Task 14 queued (user instruction 2026-11-25):** loading screen hand-off —
  after the progress bar reaches 100% the screen goes black for ~1-3 s (server
  level build + GSC/precache + client CA_LOADING until the first snapshot +
  first render). Fix: keep the waiting screen visible until `CA_ACTIVE` AND the
  first real world frame, show what is loading / loaded / left, then swap
  straight to the game with no black frames.

## Key code locations (from the code walk)

- `game_sp/g_scr_sp_players.cpp:138` — `G_f_getnumexpectedplayers`: counts connected
  offline; `Scr_Error("SP party count is not ported")` when `onlinegame`/`systemlink`.
  Retail: `Party_CountMembers` (SP 0x005ae190). `:156` `numremoteclients` hardcodes
  `partyMembers = 1`.
- `game_sp/g_scr_sp_entity.cpp:1141` — `G_f_snapshotacknowledged`: hardcodes
  "index >= 4 = time entry" (4 client slots); breaks >4 players.
- `cgame/cg_sp_hud.cpp` — zombie scorebars: `scorebar_zom_1..4` materials (clientNum
  0..3 switch at :294-304), 4 color cases (:526-540), 4-player loops (:512, :520,
  :803).
- `client_mp/cl_main_pc_mp.cpp:356` — `CL_Connect_f`: accepts IP/LAN, default port
  3074; `:342` `CL_CDKeyValidate`: ticketless when no Steam client.
- `server_mp/sv_init_mp.cpp:1084` — `sv_maxclients` (default 18, max 30 non-dedicated,
  32 dedicated); `qcommon/common.cpp:2271` — `com_maxclients` (default 18, max 32);
  engine client arrays are `[32]` everywhere (`g_clients[32]`, `clientinfo[32]`,
  `g_spPlayerGravity[32]`).
- `server_mp/sv_init_mp.cpp:561` — zombie `SV_SpawnServer` reconnect handling
  (clears connect state, "loadingnewmap" out-of-band, restores ACTIVE clients).
- `tools/headless.ps1` — N headless slots on one PC (private desktops, ports
  29060+100*slot); without `-Client` = dedicated server. Useful for a 10-player
  smoke test without real friends.
- `mods/` — native mod system, `_modstack` hooks (`maps/_modstack.gsc`); copy
  `bo1z-mp/mp/mods/kbcoop` (late-join GSC) here and start with `+set fs_mods kbcoop`.
- `data/main/playlists_sp.info` — offline stand-in for the retail online WAD entry;
  `playlist_enabled` defaults 0 unranked, so `sv_maxclients` is not forced to
  `party_maxplayers` offline.

## Rules (from the user)

- All edits/commits in `bo1zm10`. Do NOT edit: `bo1z-mp`, `bo1-zombies-decompiled`,
  `KisakBlack`, the PDB folder, `pluto_t5_full_game`. Exceptions with **full access
  rights** (user-granted 2026-11-25: read/write/modify, merge PRs, compile; upstream
  GitHub PRs may be used to fix bugs): `C:\dev\projects\github\OpenAssetTools` (T5
  PRs at https://github.com/Laupetin/OpenAssetTools/pulls),
  `C:\dev\projects\github\gsc-tool`, `C:\dev\projects\github\gsctool`.
- Commit each bigger change. Keep `LICENSE`. Keep `handoff.md` current.
- **After each git commit: push to origin** (`git@github.com:lstolcman/bo1zm.git`,
  remote added 2026-11-25).
- Native .exe only — no wasm/web changes.
