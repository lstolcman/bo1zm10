# dev/tasks - task registry, queue and post-run summaries

This directory is the **single source of truth** for task status and order.
`PLAN.md` holds only the goal, scope, project layout, toolchain and rules;
`docs/` holds the detailed write-ups; `PROGRESS.md` and `handoff.md` are logs.
Only rows in **section A** with status `TO BE STARTED` are work to do.

Convention:

- Folder: `dev/tasks/taskNN-short-name/`
- Spec: `dev/tasks/taskNN-short-name/taskNN-short-name.md`
- Status is written near the top (`TO BE STARTED`, `IN PROGRESS`, `DONE`, ...).
- **Every task file ends with a horizontal rule (`---`) and a
  `## Result / detailed summary` section.** The implementing agent fills that
  section after the run with what happened, what was fixed, conditions, root
  cause, validation, files/evidence and limitations. Do not put the result at
  the top of the file.
- Completed tasks are short pointer stubs; their full results stay in
  `docs/taskNN-*.md` (or `handoff.md` for the early tasks). Do not duplicate a
  write-up into a stub.
- Task folders are not `todos/`: `todos/` is reference-only and must never be
  implemented. Files under `dev/tasks/` are meant to be implemented when queued.
- One numbered task = one fresh subagent, strictly sequential. See `AGENTS.md`.

## A. Queue - actionable only

| # | Task | Status | Spec | Notes |
|---|---|---|---|---|
| 4 | Task 51 - INTZ on modern GPUs + headed FPS A/B | DONE 2026-11-30 | `dev/tasks/task51-intz-modern-gpu/task51-intz-modern-gpu.md` | One commit on `main` (cherry-picked from `e873a4a`). INTZ now enabled (RESZ gate dropped); +11.7…+16.3% FPS. `docs/task51-intz-modern-gpu.md` |
| 54 | Task 54 - balanced round-robin spawn placement, no stuck / in-ground players | DONE 2026-11-29 | `dev/tasks/task54-balanced-spawn-placement/task54-balanced-spawn-placement.md` | 10-player headed dedicated run, 640x480; GSC-only. `docs/task54-balanced-spawn-placement.md` |
| 55 | Task 55 - strict expected-player gate (`bo1_strict_wait`) | DONE 2026-11-29 | `dev/tasks/task55-strict-wait/task55-strict-wait.md` | 10-player headed dedicated run, 640x480; GSC-only. `docs/task55-strict-wait.md` |
| 56 | Task 56 - late-join mode: spectate until next round or spawn immediately | DONE 2026-11-29 | `dev/tasks/task56-late-join-mode/task56-late-join-mode.md` | 10-player headed dedicated run, 640x480; GSC-only. `bo1_late_join_mode` 0/1. `docs/task56-late-join-mode.md` |
| 69 | Task 69 - dedicated server as a separate Windows executable | DONE 2026-12-05 | `dev/tasks/task69-dedicated-exe/task69-dedicated-exe.md` | Second target `bo1zombies_dedicated`, no renderer/DirectX; client untouched. Branch `69-70-dedicated-server`; `docs/task69-dedicated-exe.md`. |
| 70 | Task 70 - Linux 32-bit dedicated server under WSL | DONE 2026-12-05 | `dev/tasks/task70-linux-dedicated/task70-linux-dedicated.md` | `-m32` ELF, assets from `/mnt/c` in place; headed Windows client joins to CA_ACTIVE over the WSL eth0 IP, 60 s soak clean. Fixed the dedicated `Live_GetNecessaryBandwidth` stub (snapshots). `docs/task70-linux-dedicated.md` |
| 71 | Task 71 - Linux curl CA bundle + Debian 13 build/run | DONE 2026-12-05 | `dev/tasks/task71-curl-ca-debian13/task71-curl-ca-debian13.md` | `CURL_CA_BUNDLE=/etc/ssl/certs/ca-certificates.crt` baked + `CURLOPT_CAINFO`; heartbeat `HTTP 204 ok` on Ubuntu WSL and Debian 13.8 Docker; `tools/debian13-docker-test.sh` all PASS. `docs/task71-curl-ca-bundle-debian13.md` |
| 72 | Task 72 - 10-player soak on every map + NaN assert audit | DONE 2026-12-06 (21/22 PASS; `windows/zombie_coast` hard-blocked) | `dev/tasks/task72-10-player-soak/task72-10-player-soak.md` | 11 maps x Windows/Linux, 20 min, 10 players with `/god`; 21 PASS. Pentagon's 1022-entity limit fixed by freeing 175 `noclass` entities; Coast client pools grown (`0x10000`/`0x17FFFE`) and `dvardump task8_zombies` metrics wired (`round=1`, zombies 9, zt 1). `windows/zombie_coast` FAIL: pre-existing client `clientscripts/_zombiemode.csc` burst thread passes objects to `playfx`/`playsound` (lines 1244-1297), exception cleanup crashes the client at 733 s (`0x006B1DF9`); dedicated server healthy. NaN audit: dedicated `ConvertQuatToMat` stub was uninitialised stack (Linux 27,561 asserts in 5 min, fixed, 0 after). `docs/task72-10-player-soak.md` |
| 73 | Task 73 - Coast retest: Linux WSL dedicated | DONE 2026-12-06 (3/3 PASS, headed) | `dev/tasks/task73-coast-linux/task73-coast-linux.md` | 3 x 20 min, 10 headed visible clients, `SendInput` `/god`; new `tools\soak10-headed.ps1`; task8shots strict gate (`+set bo1_strict_wait 1`) holds round 1 until all ten god-on lines; 0 deaths/Com_ERROR/asserts; task-72 client crash did not reproduce; `docs/task73-coast-linux.md` |
| 74 | Task 74 - Coast retest: Windows dedicated | HELD 2026-12-06 (1/3 PASS; death-path server crash -> task 77) | `dev/tasks/task74-coast-windows/task74-coast-windows.md` | 3 x 20 min, 10 headed visible clients; fixed the dedicated `Vec2NormalizeTo` stub that flooded 498k NaN asserts (run 1); run 2 PASS (20 min, 0 deaths/Com_ERROR/asserts, exit 0); run 3 FAIL on the first real zombie death: dedicated `0xC0000005` at `0x004485F9`, exit 3 (owner knifing, task 77); task-72 client crash did not reproduce. `docs/task74-coast-windows.md` |
| 75 | Task 75 - Coast retest: stock exe server | DONE 2026-12-07 (3/3 PASS, headed) | `dev/tasks/task75-coast-stock/task75-coast-stock.md` | 3 x 20 min, 10 headed god clients, `BO1Zombies.exe +set dedicated 1`; new `-StockServer` (engine log, `WM_CHAR` console, hidden, `g_inactivity 0`); 0 deaths/`Com_ERROR`/asserts, exit 0; the death check found a null-`bgs` crash (`0xC0000005` at `0x004DFFDA`) in `SV_UpdateBots`, fixed with a scoped `bgs`; post-fix 35 zombie deaths exit 0, death JPGs, post-fix 5-min 10-player PASS; `docs/task75-coast-stock.md` |
| 76 | Task 76 - dead zombies stand: server/client animtree mismatch | DONE 2026-12-07 | `dev/tasks/task76-dead-zombie-animtree/task76-dead-zombie-animtree.md` | `generic_human` 956/957 mismatch: the shared 35-name AI-only seed is now applied by both realms, all 11 maps match every tree (coast 957/957); fixed the dedicated `ui_gv_reloadSpeedModifier` null crash (0x004485F9); death anims play/fall (shots), 2 x 5-min 10-player coast PASS with 39/40 zombie deaths, Linux 957/928/946 + deaths. `docs/task76-dead-zombie-animtree.md` |
| 77 | Task 77 - dead zombies stand: reproduce on main, fix on a main-based branch | TO BE STARTED | `dev/tasks/task77-animtree-main/task77-animtree-main.md` | main build + 10-player 20-min stock server test; standalone commit on branch from `main`, cherry-picked to the dedicated branch |
| 67 | Task 67 - crash report upload to Cloudflare R2 | DONE 2026-12-04 | `dev/tasks/task67-crash-upload-cloudflare/task67-crash-upload-cloudflare.md` | `crashserver/` Worker + 30-day lifecycle + 1 GB cap; headed Yes/No, dedicated/headless auto, 20 MB ceiling, retry marker. `docs/task67-crash-upload-cloudflare.md`; branch `23-crash-upload-r2` |

Task 38, Task 39 and Task 47 are done and documented in `docs/`; they were never given
numbered PLAN entries. Task 50 is parked on another branch, hence the jump to 51.

## B. Completed - do not start

| Task | Status | Spec | Result |
|---|---|---|---|
| Task 1 - compile the game | DONE 2026-11-25 | `dev/tasks/task1-compile-exe/task1-compile-exe.md` | `handoff.md` |
| Task 2 - stock 4p zombies over LAN | DONE 2026-11-25 | `dev/tasks/task2-stock-4p-lan/task2-stock-4p-lan.md` | `handoff.md` |
| Task 3 - 10-player zombies | DONE 2026-11-25 | `dev/tasks/task3-10-players/task3-10-players.md` | `handoff.md` |
| Task 4 - 2 players, visible + screenshot | DONE 2026-11-25 | `dev/tasks/task4-2players-visible/task4-2players-visible.md` | `handoff.md` |
| Task 5 - 4 players, visible + screenshot | DONE 2026-11-25 | `dev/tasks/task5-4players-visible/task5-4players-visible.md` | `handoff.md` |
| Task 6 - 6 players, spawn conflict | DONE 2026-11-25 | `dev/tasks/task6-6players-spawn-conflict/task6-6players-spawn-conflict.md` | `handoff.md` |
| Task 7 - 10 players, spawn conflict | DONE 2026-11-25 | `dev/tasks/task7-10players-spawn-conflict/task7-10players-spawn-conflict.md` | `handoff.md` |
| Task 8 - 10-minute crash resistance | DONE 2026-11-26 | `dev/tasks/task8-10min-crash-resistance/task8-10min-crash-resistance.md` | `handoff.md` |
| Task 9 - all zombie maps, 10 players | DONE 2026-11-26 | `dev/tasks/task9-all-zombie-maps/task9-all-zombie-maps.md` | `docs/task9-results.md` |
| Task 10 - SP front-end lobby | DONE 2026-11-26 | `dev/tasks/task10-front-end-lobby/task10-front-end-lobby.md` | `docs/task10-lobby.md` |
| Task 11 - Windows dedicated server | DONE 2026-11-26 | `dev/tasks/task11-windows-dedicated/task11-windows-dedicated.md` | `docs/task11-dedicated.md` |
| Task 11b Part A - dedicated late join | DONE 2026-11-26 | `dev/tasks/task11b-dedicated-late-join/task11b-dedicated-late-join.md` | `docs/task11b-late-join.md` |
| Task 12 - GSC risk audit | DONE 2026-11-26 | `dev/tasks/task12-gsc-risk-audit/task12-gsc-risk-audit.md` | `docs/task12-risks.md` |
| Task 13 - zombie scaling | DONE 2026-11-26 | `dev/tasks/task13-zombie-scaling/task13-zombie-scaling.md` | `docs/task13-scaling.md` |
| Task 14b - names-only waiting list | DONE 2026-11-26 | `dev/tasks/task14b-waiting-list/task14b-waiting-list.md` | `docs/task14b-waiting-list.md` |
| Task 19 - ping on the Tab scoreboard | DONE 2026-11-26 | `dev/tasks/task19-ping-scoreboard/task19-ping-scoreboard.md` | `docs/task19-ping.md` |
| Task 14c - window minimize button | DONE 2026-11-26 | `dev/tasks/task14c-window-minimize/task14c-window-minimize.md` | `docs/task14c-window.md` |
| Task 15 - audio device selection | DONE 2026-11-26 | `dev/tasks/task15-audio-device/task15-audio-device.md` | `docs/task15-audio.md` |
| Task 16 - client-load `0xC0000005` crash | DONE 2026-11-26 | `dev/tasks/task16-client-load-crash/task16-client-load-crash.md` | `docs/task16-crash.md` |
| Task 16b - crash report bundle | DONE 2026-11-26 | `dev/tasks/task16b-crash-report/task16b-crash-report.md` | `docs/task16b-crash-report.md` |
| Task 16c - generated build info | DONE 2026-11-26 | `dev/tasks/task16c-build-info/task16c-build-info.md` | `docs/task16c-build-info.md` |
| Task 17 - player colours | DONE 2026-11-26 | `dev/tasks/task17-player-colors/task17-player-colors.md` | `docs/task17-player-colors.md` |
| Task 20 - full build verification | DONE 2026-11-26 | `dev/tasks/task20-build-verification/task20-build-verification.md` | `docs/task20-build-verification.md` |
| Task 21 - final packaging | DONE 2026-11-26 | `dev/tasks/task21-packaging/task21-packaging.md` | `docs/task21-package.md` |
| Task 22 - sound device GUID + rescan | DONE 2026-11-26 | `dev/tasks/task22-sound-device-guid/task22-sound-device-guid.md` | `docs/task22-sound-device-guid.md` |
| Task 23 - client zombie animations | DONE 2026-11-27 | `dev/tasks/task23-client-zombie-anims/task23-client-zombie-anims.md` | `docs/bug-client-zombie-anims.md`, `docs/task23-31-final-verification.md` |
| Task 24 - window title | DONE 2026-11-27 | `dev/tasks/task24-window-title/task24-window-title.md` | `docs/task24-window-title.md` |
| Task 25 - zombie damage (unchanged) | DONE 2026-11-27 | `dev/tasks/task25-zombie-damage/task25-zombie-damage.md` | `docs/task25-zombie-damage.md` |
| Task 26 - crash folder: zip only | DONE 2026-11-27 | `dev/tasks/task26-crash-zip-only/task26-crash-zip-only.md` | `docs/task26-crash-zip-only.md` |
| Task 27 - windowed resize + maximize | DONE 2026-11-27 | `dev/tasks/task27-window-resize/task27-window-resize.md` | `docs/task27-window-resize.md` |
| Task 28 - waiting panel hides on client | DONE 2026-11-27 | `dev/tasks/task28-waiting-panel-hide/task28-waiting-panel-hide.md` | `docs/task28-waiting-panel-hide.md` |
| Task 29 - waiting panel header layout | DONE 2026-11-27 | `dev/tasks/task29-wait-panel-layout/task29-wait-panel-layout.md` | `docs/task29-wait-panel-layout.md` |
| Task 30 - host server address on Tab | DONE 2026-11-27 | `dev/tasks/task30-server-address/task30-server-address.md` | `docs/task30-server-address.md` |
| Task 31 - player name edit box | DONE 2026-11-27 | `dev/tasks/task31-player-name-edit/task31-player-name-edit.md` | `docs/task31-player-name.md` |
| Task 32 - player name row parity | DONE 2026-11-27 | `dev/tasks/task32-player-name-row/task32-player-name-row.md` | `docs/task32-player-name-row.md`, `docs/task32-33-verification.md` |
| Task 33 - ASCII sound device names | DONE 2026-11-27 | `dev/tasks/task33-sound-device-ascii/task33-sound-device-ascii.md` | `docs/task33-sound-device-names.md` |
| Task 34 - name cursor, rename, quit crash | DONE 2026-11-27 | `dev/tasks/task34-player-name-cursor-quit/task34-player-name-cursor-quit.md` | `docs/task34-player-name-cursor-and-quit.md` |
| Task 35 - `onlinegame` = network session | DONE 2026-11-27 | `dev/tasks/task35-onlinegame-session/task35-onlinegame-session.md` | `docs/task35-onlinegame-session.md` |
| Task 36 - rawfile pool 2048 | DONE 2026-11-27 | `dev/tasks/task36-rawfile-pool-2048/task36-rawfile-pool-2048.md` | `docs/task36-rawfile-pool-2048.md`; Task 37 corrects the image count |
| Task 38 - console `connect` from front end | DONE 2026-11-27 | `dev/tasks/task38-console-connect-local-server/task38-console-connect-local-server.md` | `docs/task38-console-connect-local-server.md` |
| Task 39 - client crash after join | DONE 2026-11-27 | `dev/tasks/task39-client-actor-anims-after-join/task39-client-actor-anims-after-join.md` | `docs/task39-client-actor-anims-after-join.md` |
| Task 37 - other-pool budgets + `r_image` list fix | DONE 2026-11-28 | `dev/tasks/task37-pool-budget-followups/task37-pool-budget-followups.md` | `docs/task37-pool-budget-followups.md`; no pool changed, image 4608 -> 8192 recommended to the owner |
| Task 40 - headed private-match rename to "CREATE MATCH" | DONE 2026-11-28 | `dev/tasks/task40-create-match-rename/task40-create-match-rename.md` | `docs/task40-create-match-rename.md`; label key is `@MPUI_CUSTOM_MATCH_CAPS`, lobby title unchanged |
| Task 42 - front-end seated-player camera | DONE 2026-11-28 (camera) | `dev/tasks/task42-front-end-camera/task42-front-end-camera.md` | `docs/task42-front-end-camera.md`; script camera entity was set and ignored (zombiemode gate + no `CAM_EXTRACAM_ENTITY` in the main view); QUIT still lands on `mp_array` (Task 48, not this task), `main` not pushed |
| Task 43 - skip the boot "Press Any Key" splash by default | DONE 2026-11-28 | `dev/tasks/task43-skip-press-any-key/task43-skip-press-any-key.md` | `docs/task43-skip-press-any-key.md`; new `bo1_skip_press_any_key` (default 1, no archive flag) sets `ui_skipMainLockout` in `Com_Init`, permanent `bo1_frontend:` log line; cfg opt-out lasts one boot unless passed as `+set`; QUIT -> `mp_array` unchanged (Task 48), `main` not pushed |
| Task 44 - Settings > Game mouse/keyboard input | DONE 2026-11-28 | `dev/tasks/task44-settings-game-input/task44-settings-game-input.md` | `docs/task44-settings-game-input.md`; the Task 34 `options_game` copy now owns cloned items (`owned->parent = menu`), so `Item_SetFocus` no longer rejects every stock row through the unopened asset menu; fixed in both flows, `main` not pushed |
| Task 45 - shorten/reposition the front-end version text | DONE 2026-11-28 | `dev/tasks/task45-version-text-ui/task45-version-text-ui.md` | `docs/task45-version-text-ui.md`; the line is `CG_DrawVersion`, not a menu item, so the fix is in `cg_draw_debug.cpp` (centred, 12 virtual units lower) plus the shortened zombies `version`; full identity stays in `bo1_version`/`bo1_buildinfo`, `main` not pushed |
| Task 46 - "left the game" shows the current player name | DONE 2026-11-28 | `dev/tasks/task46-disconnect-name/task46-disconnect-name.md` | `docs/task46-disconnect-name.md`; `CL_Disconnect` flushes a pending `userinfo` (`dvar_modifiedFlags & 2`) before `disconnect`, so a rename made while paused reaches the server before the drop; A/B/C headless + headed frame, no `SV_DropClient` change needed, `main` not pushed; a second headed client could not join (pre-existing `EXE_CONFIGSTRINGMISMATCH`) |
| Task 47 - rare "zombie anim is STILL" | DONE 2026-11-28 (see limitation) | `dev/tasks/task47-zombie-anim-still/task47-zombie-anim-still.md` | `docs/task47-zombie-anim-still.md`; pool exhaustion rejected by measurement (peak 47/1024); the replay watermark is now per entity (a global one dropped a whole transition set a client had never applied) and pentagon's `ai_zombie_quad_jump_down_vent` is seeded (client tree 928 = server, `resolved=38/38`); `bo1_animcmd_debug` is the permanent headroom/drop/stall diagnostic; the exact freeze did not reproduce, `main` not pushed |
| Task 49 - `MENU_INTEL` header, loading background | DONE 2026-11-28 | `dev/tasks/task49-loading-header-background/task49-loading-header-background.md` | `docs/task49-loading-header-background.md`; header stays exactly `MENU_INTEL` via `bo1_loading_header`, `loadscreen_<map>` now retries per loading frame, and the post-progress intro fade cross-fades the loading art/header instead of going black; headless 1p/2p/10p + headed 800x600, `main` not pushed |
| Task 48 - game-over scoreboard / Press R / same map | DONE 2026-11-28 | `dev/tasks/task48-gameover-r-restart/task48-gameover-r-restart.md` | `docs/task48-gameover-r-restart.md`; both auto-transitions suppressed, `bo1_gameover_hint_delay_ms` 3000, R forwarded to the server, dedicated late joiner covered; headless solo/2p/ded + headed 800x600, `main` not pushed; follow-ups 48e host QUIT -> main menu `docs/task48e-quit-host-leave-game.md` and 48f private-match front-end assert `docs/task48f-private-match-quit-frontend-assert.md` |
| Task 47b - anim command hash pairing (zombie freeze) | DONE 2026-11-29 | `dev/tasks/task47b-zombie-anim-hash-pairing/task47b-zombie-anim-hash-pairing.md` | `docs/task47b-zombie-anim-hash-pairing.md`; `SV_SP_WriteAnimCommands` sorted the command array but not the parallel hash array, so records carried another command's anim hash and the client drove the wrong leaf under a 0-weight parent; fixed by sorting `{command, hash}` pairs. Controls `t52-fight-diag2a/b` 28/27 stalls with 72/67 bogus `body/body` drops; fixed `t52-fight-diag3a/b` 0 stalls/svstall/root drops over 15 min each and 0 of 2768/3911 store-vs-hit mismatches; `bo1_animcmd_store`, chain dumps and the server `svstall` watchdog are the permanent diagnostics; `main` not pushed |
| Task 57 - verify 10-player spawn-stack report on `zombie_cod5_prototype` | DONE 2026-11-30 | `dev/tasks/task57-spawn-stack-prototype-10p/task57-spawn-stack-prototype-10p.md` | `docs/task57-spawn-stack-prototype-10p.md`; verification-only, no code change. Two clean headed 10p runs: `task8_spawn counts=3/3/2/2`, `task8_spawnchk below_z=none`, all ten `h=100 ss=playing`, `bo1_death 0`, all ten moved. Round-2 path (`2 + 8` `task11ded` late joiners): `start_of_round rn=2 n=10`, ten distinct grounded origins, 0 `mod 0` damage. Report did not reproduce; `main` not pushed |
| Task 58 - remove per-down `_gameskill.gsc:2201` red blocks | DONE 2026-11-30 | `dev/tasks/task58-red-script-errors/task58-red-script-errors.md` | `docs/task58-red-script-errors.md`; option C `level.enable_cover_warning = false` in `task8shots` `main_start()`; 3p control 3 blocks -> 0 with the same three downs, `_zombiemode.gsc` stats untouched; `main` not pushed |
| Task 59 - spectator scoreboard shows its own ping | DONE 2026-11-30 | `dev/tasks/task59-spectator-ping/task59-spectator-ping.md` | `docs/task59-spectator-ping.md`; `G_UpdateClientInfo` indexes the entity's own slot and `ClientSpawn` restores `ent->s.clientNum`, so a spectator's `cs.ping` is `SV_GetClientPing(own)`; Mode A dedicated (2 players + late spectator) and Mode B CREATE MATCH listen host (host spectator + 2 joiners) both show own/observed rows correctly, 4 JPGs in `docs/shots/task59-*.jpg`; `main` not pushed |
| Task 60 - listen-server slot accounting (`sv_maxclients 10`) | DONE 2026-11-30 | `dev/tasks/task60-listen-server-slots/task60-listen-server-slots.md` | `docs/task60-listen-server-slots.md`; listen players always occupy `0..sv_maxclients-1` (host slot 0, 9 joiners), `Demo_IsEnabled()` no longer widens the range, dedicated path unchanged; Mode B CREATE MATCH demo 0/1 + HTA-style `+devmap` demo 1 all `task8_probe2 n=10`, dedicated 10 joiners on 0..9; `main`, not pushed |
| Task 61 - connecting-player gate (no body before the reveal, `CONN` not 999) | DONE 2026-11-30 | `dev/tasks/task61-connecting-player-gate/task61-connecting-player-gate.md` | `docs/task61-connecting-player-gate.md`; `kbcoop` holds every spawn 1500 ms after `begin` (`bo1_join_reveal_ms`) so no `ClientSpawn` exists during the client's `CL_FirstSnapshot` 500+750 ms fade; not-yet-`CS_ACTIVE` snapshot rows carry the 10-bit `PING_BITS` 1023 sentinel + `attachedVehEntNum 1023`, cgame maps it to -1 and the board draws `CONN`; control 999/body-at-begin vs fixed CONN/no-body-then-spawn; 10p `n=10` all playing; Mode 0 still spectates; item 9 assert did not fire; `main`, not pushed |
| Task 62 - game-over R restart: restarted level starts with the already-connected clients | DONE 2026-11-30 | `dev/tasks/task62-black-screen-restart/task62-black-screen-restart.md` | `docs/task62-black-screen-restart.md`; `bo1_level_restart` (1 only on `fast_restart`) + `task8_spawn` waits for the `SV_ReconnectClients` batch, logs `task8_join_window restart ... skipped=1`, raises `all_players_connected` once; control (Task 61 exe, 120000) black + `start_of_round` after 121 s vs fixed `start_of_round` ~10 s, 20000 ms and non-dedicated CREATE MATCH A/B pass; fresh join window unchanged; `main`, not pushed |
| Task 63 - GSC player scans see the tenth client with `sv_maxclients 10` (no 11 workaround) | DONE 2026-11-30 | `dev/tasks/task63-getplayers-off-by-one/task63-getplayers-off-by-one.md` | `docs/task63-getplayers-off-by-one.md`; all four game-side scans (getplayers, getnumconnected, getnumexpected, last-stand) use `level.maxclients` (32); control slot-10 client `CS_ACTIVE` while `task8_spawn n=9`, fixed `n=10` + `start_of_round n=10`; listen Mode B 10/10; `main`, not pushed |
| Task 64 - headed client `EXE_CONFIGSTRINGMISMATCH` on a listen host | DONE 2026-11-30 | `dev/tasks/task64-configstring-mismatch/task64-configstring-mismatch.md` | `docs/task64-configstring-mismatch.md`; the constant table is loaded after `Com_LoadLevelFastFiles` in `CL_InitCGame` and the omitted constants are refilled from it (demos keep the immediate path); control `mp_array` fallback 685916579 vs server -626359222 -> `EXE_CONFIGSTRINGMISMATCH`, fixed rows=1243 -626359222 with `refilled 775/kept 481`, `CS_ACTIVE`; CREATE MATCH theater and HTA pentagon joins unchanged; `main`, not pushed |
| Task 65 - listen-host `attachedVehEntNum` assert (verify) | DONE 2026-11-30 | `dev/tasks/task65-attachedveh-assert/task65-attachedveh-assert.md` | `docs/task65-attachedveh-assert.md`; verification-only, no code change: A1/B3 9/9 and A2/A3 8/9 (one known `LOADING... clients` timeout each, `sv_timeout 240`/`EXE_TIMEDOUT`), no assert/crash; `/map_restart` reconnect clean (B3 ~11 s hitch); restart "Not Responding" with a loading client is a separate open issue (B1/B2 evidence; B3 j9 full dump, no host stack). |
| Task 41 - warning-free Release build + `/god` late-join soak | DONE 2026-11-30 | `dev/tasks/task41-warning-free-build-god-soak/task41-warning-free-build-god-soak.md` | `docs/task41-warning-free-build-and-god-soak.md`; refreshed onto `db02b7a`, one commit on the Task 41 branch, **not merged**; 0 warnings, 1254 TUs, exe 11,397,632 B / `5336A374...`; 180 s god-host soak at h=100, JPGs `docs/shots/task41-god-soak-20261130-*`; HTA join still hits the known one-client `CS_ACTIVE` stall. |

## C. Parked / stopped / moved - do not start

| Task | Status | Spec | Where the work lives |
|---|---|---|---|
| Task 11b Part B - GUID/HWID restore, cvar per identity | STOPPED (with Task 18) | `dev/tasks/task11b-late-join-part-b/task11b-late-join-part-b.md` | not implemented; blocked on Task 18 |
| Task 11c - Linux dedicated server | STOPPED / WIP | `dev/tasks/task11c-linux-dedicated/task11c-linux-dedicated.md` | branch `task11c-linux-dedicated` |
| Task 11d - full Linux client | STOPPED / DEFERRED | `dev/tasks/task11d-linux-client/task11d-linux-client.md` | no work on `main` |
| Task 14 - heavy loading screen | MOVED off `main` | `dev/tasks/task14-loading-screen/task14-loading-screen.md` | branch `task14-loading-screen` (`d5467d1`) |
| Task 18 - points persistence | STOPPED / parked future feature | `dev/tasks/task18-points-persistence/task18-points-persistence.md` | branch `task18-points-persistence` (`e56df26`); `todos/feature/points-persistence-and-loadout.md` is reference-only |
| Task 50 - parked plan entry | PARKED on another branch | `dev/tasks/task50-parked-plan/task50-parked-plan.md` | no spec available here |
| Task 53 - SP front-end chair cuffs and seated hands | ON HOLD (not queued) | `dev/tasks/task53-frontend-chair-cuffs/task53-frontend-chair-cuffs.md` | promoted from `todos/feature/frontend-chair-cuff-hands.md` (2026-11-29); intentionally kept out of section A; do not start until the owner explicitly un-holds it |

Nothing in sections B or C is a work item. Headless mode never overrides this:
do not start a parked task without an explicit user request.
