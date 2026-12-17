# Task 82 - Game over reconnect/R restart state and empty-server reset

**Status: DONE (2026-12-17).** Branch `fix/gameover-map-state`, commit
`96a2d68` (`task82: canonical game-over latch, reconnect state and empty reset`),
continued after Task 81 on the same branch, not pushed. Working tree source changes: six files
(`src/game_sp/g_sp_level_exit.{h,cpp}`, `src/game_sp/g_scr_sp_players.cpp`,
`src/game/g_client_fields.cpp`, `src/client_mp/g_client_mp.cpp`,
`src/server_mp/sv_main_mp.cpp`). All final validation used **zombie maps only**
(`zombie_cod5_sumpf`, `zombie_cod5_factory`, `zombie_cod5_asylum`,
`zombie_theater`); no MP map was loaded. No native Linux ELF, no
`bo1zombies_dedicated.exe`, no WSL and no LXC client were used: servers were
native Windows `BO1Zombies.exe +set dedicated 1` and the same full Windows exe
under Wine 10 on the Debian 13 LXC (`192.168.100.113`, 3.5 GB RAM / no swap).
The production Wine server on UDP 29000 was not touched.

Build: Release x86 `build-dist\Release\BO1Zombies.exe`, 11,837,440 B,
SHA-256 `A99F092F141ECC2FDD48401E73D59A1E84C9AC0986B16B21AF532D317B973D18`,
banner `BO1 913cafd-dirty 2026-12-17T10:47:54Z Release Win32`; the same exe
SHA-256 was copied to `/opt/bo1zm-wine-server/task82/run/BO1Zombies.exe`.
Build log `%TEMP%\opencode\task82\build-win.log`; no new warnings/errors.

## What happened (headed repro before the fix)

Before the fix (Task 81 build, SHA-256
`88328A584FC205715D18163BB0AC356AD66C46F76B3386FEDFF27BDE0B5A2954`), 3 headed
Windows 640x480 clients on `zombie_cod5_sumpf`, Windows stock
`BO1Zombies.exe +set dedicated 1`:

- Case B reproduced the state defect: `bo1_gameover_force` set the latch;
  all 3 clients disconnected during game over; `SV_EmptyResetCheck` returned
  early on `G_SP_IsGameOver()`, so no `bo1_empty_reset` ran and a rejoin saw
  the old scoreboard/hint instead of fresh round 1. Exact pre-fix lines
  (`%TEMP%\opencode\task82\repro-win-caseB\PASS-FAIL.txt`):
  - `FAIL: caseB all 3 clients leave during game over; empty reset timer starts`
  - `FAIL: caseB game over does not block the 2-second empty reset - no bo1_empty_reset while game over latch was set`
  - `FAIL: caseB next join has no scoreboard and no R hint - m0=False flag1=True staleFrame=True staleHint=True comerr=False`
  - `FAIL: caseB next join starts fresh round 1 with no R press - start_of_round_rn1=False fresh=False notOver=True`
- Case A/C: with the forced diagnostic the Task 48 latch was already set, so
  the reconnected client got M1 and R worked; the pre-fix run
  `repro2-win-caseA2` showed the same reconnect/game-over UI behaviour. The
  failure in the ordinary game-over path was that the three server game-over
  representations (`s_gameOver`, `g_reloading`, `pm_type == 5`) were not one
  latch, so `missionfailed` or a GSC `sessionstate = "intermission"` game over
  could leave `G_SP_IsGameOver()` false and rely on the `pm_type == 5` scan
  (which loses its evidence once reconnected slots are spectators).
- Pre-fix Case C had the same blocked empty timer
  (`repro-win-caseC`: `FAIL: caseC last client leaves during game over; empty timer starts`);
  the active game over itself survived and R worked.

A real GSC intermission game over was also observed on Wine in the failed
password probe run `t82-wine-caseA-final2`: after `bo1_gameover_force` was
rejected (`Bad rcon`), zombies killed the 3 players and the server logged
`bo1_gameover: server latch set (waiting for R, no map_rotate)` with all three
probes switching to `ss=intermission`, without any `bo1_gameover_force`
execution. That confirms the GSC sessionstate trigger now drives the latch.

## Root cause

- Three game-over representations existed:
  - `s_gameOver` in `src/game_sp/g_sp_level_exit.cpp`, set only by `ExitLevel`
    (and `bo1_gameover_force`).
  - `g_reloading`, set by `missionfailed` in
    `src/game_sp/g_scr_sp_players.cpp`; `G_SP_IsGameOver()` ORed it in.
  - `pm_type == 5`, set by `IntermissionClientEndFrame`
    (`src/game_mp/g_active_mp.cpp:1839`) from the GSC sessionstate setter at
    `src/game/g_client_fields.cpp:438`; a real GSC intermission game over set
    no server latch at all.
- `G_SP_SetGameOver(false)` returned early when `s_gameOver` was already false,
  so a restart from `missionfailed`/`pm_type == 5` sent no reliable `M 0`.
- `G_SP_ResetLevelExit()` cleared `s_gameOver` on a new level without telling
  clients; Task 81 added reliable `M 0` in `ClientBegin`, and Task 82 also
  broadcasts/logs `M 0` from the level reset when the latch was set.
- `SP_QuickRestart` checks the canonical latch and keeps the `pm_type == 5`
  entity scan only as a fallback. `G_SP_SetGameOver(false)` now always
  broadcasts `M 0` on every transition out of game over.
- `SV_EmptyResetCheck` returned early while `G_SP_IsGameOver()` was true
  (Task 48's zero-player dedicated rule), so game over blocked the normal
  2-second empty reset. With connected clients the existing connected branch
  still keeps resetting the timer, so wait-for-R-forever with any connected
  player is unchanged.
- Reconnect state: `ClientBegin` only sent `M 1`; it did not put the rejoining
  slot into intermission, and the GSC/kbcoop late-join path
  (`bo1_late_join_mode 1`) set `sessionstate = "playing"` and called
  `spawnPlayer`, so the reconnected client was a live first-person player
  with a pistol underneath the game-over scoreboard. The pre-fix screenshot
  `repro2-win-caseA2\caseA-reconnected-gameover-c1.png` shows that view
  (identical on unmodified Task 81 build).

## Fix

- `src/game_sp/g_sp_level_exit.cpp/.h`:
  - One canonical latch `s_gameOver`. `G_SP_IsGameOver()` returns that latch
    (gated to zombies). All triggers call `G_SP_SetGameOver(true)`:
    `missionfailed` (`g_scr_sp_players.cpp`), `ExitLevel`
    (`g_main_mp.cpp`, already present), and the GSC `sessionstate == intermission`
    transition (`g_client_fields.cpp`), plus `bo1_gameover_force`.
  - `G_SP_SetGameOver(true)` sets once and broadcasts reliable `M 1`;
    `G_SP_SetGameOver(false)` always broadcasts reliable `M 0` and logs
    `bo1_gameover: server latch cleared (waiting for R, no map_rotate)` even
    when the latch was not the evidence (fallback path).
  - `G_SP_ResetLevelExit()` clears the latch and, when it was set, broadcasts
    `M 0` and logs `bo1_gameover: server latch cleared on level reset`;
    `ClientBegin` still sends per-client `M 0` on a fresh SP/zombie level
    (Task 81 helper).
  - `SP_QuickRestart` keeps the `pm_type == 5` scan only as a fallback; R still
    goes through the reliable `bo1_quickrestart` server command.
- `src/game_sp/g_scr_sp_players.cpp`: `missionfailed` sets the canonical latch.
- `src/game/g_client_fields.cpp`: the GSC `sessionstate = "intermission"`
  setter sets the canonical latch. While the latch is set, attempts to set a
  client to `playing`/`dead`/`spectator` keep it in the intermission state so a
  late-join/reconnect spawn script cannot put a live body back under the
  scoreboard.
- `src/client_mp/g_client_mp.cpp`: `ClientBegin` puts a client entering while
  `G_SP_IsGameOver()` is true into `SESS_STATE_INTERMISSION` (then
  `IntermissionClientEndFrame` makes it invisible with no viewmodel) and sends
  `M 1`; a fresh level still gets `M 0`.
- `src/server_mp/sv_main_mp.cpp`: `SV_EmptyResetCheck` no longer returns early
  during game over. After the last client leaves, the normal
  `bo1_empty_reset_delay_ms` (2000 ms) queues `map <current>` fresh; the map
  reload clears the latch and the next join starts round 1. While a client
  stays connected, the timer keeps resetting and the scoreboard/R wait stays
  forever.
- Client UI reset already lived in Task 81's shared
  `CG_BO1ResetGameOverState` (`CG_Init`, `CL_RestartCGame`, `CL_Disconnect`,
  `CL_SetupForNewServerMap`, `CG_MapRestart`/`CG_BO1SetGameOver(false)`); Task
  82 reuses it unchanged and adds the reconnect intermission state above.
- Task 48's zero-player dedicated rule is superseded; Task 48 docs/spec note
  the change below.

### Exact command / slash-rule note

- The diagnostic command is spelled **`bo1_gameover_force`** (registered in
  `G_SP_RegisterGameOverCommands`, `src/game_sp/g_sp_level_exit.cpp`; the timed
  variants are `bo1_gameover_force_at` and `bo1_gameover_restart_at`). There is
  no `bo11_gameover_force`/`bo11 gameover force` spelling in code.
- All command lines in the final Task 82 harness are sent through the game
  client console with the `/` prefix: `/rcon login task82rcon`,
  `/rcon bo1_gameover_force`, `/rcon set bo1_roundminplayers 1`,
  `/rcon map ...`, `/rcon map_restart`, `/rcon map_rotate`,
  `/rcon set sv_mapRotation ...`, `/disconnect`, `/connect host:port`.
  Plain console text while connected becomes `cmd say ...` chat (probe
  `probe-console1`: `]disconnect` became `(Dead)Player1: disconnect`), while
  `/disconnect` disconnects and loads the front end.
- A raw-channel probe (`%TEMP%\opencode\task82\probe-console2/3`) recorded
  that this engine's server console and raw RCON reject a leading slash
  (`Unknown command "/status"`, RCON `/status` 37 bytes vs plain `status`
  310 bytes). The final harness therefore routes every server command through
  the client console `/rcon ...` input line, which CL_Rcon_f sends as the
  engine's RCON packet; no bare server command line is used in final runs.

## Owner observations investigated

- **Underground / broken map view under the scoreboard with
  `bo1_gameover_force`**: exact command confirmed as `bo1_gameover_force`.
  Pre-existing, not a Task 82 latch/broadcast bug. `IntermissionClientEndFrame`
  (`g_active_mp.cpp:1829`) sets `pm_type = 5`, ET_INVISIBLE, viewmodelIndex 0;
  `CG_CalcViewValues` (`cg_view_mp.cpp:2327`) for `pm_type == 5` copies
  `ps->origin` directly into `refdef.vieworg` without adding
  `viewHeightCurrent`, so the camera is at foot/ground level. The forced
  test switch puts alive players into intermission at their spawn positions;
  natural game over uses the same branch at the death position. The same
  view appeared in Task 48's headed screenshot
  (`docs/shots/task48-headed-hint.jpg`) and in the unmodified Task 81 build
  (`repro2-win-caseA2\caseA-gameover-c1..c3.png`) identically to the Task 82
  build (`t82-win-caseA-final3\caseA-gameover-c1..c3.png`). No camera change
  was made in Task 82; this remains a separate visual-polish item if wanted.
- **Reconnected client showing a player/view like map start underneath the
  scoreboard**: root cause was the reconnect slot being spawned live
  (`kbcoop_join_playing ... ss=playing`, pistol visible) because `ClientBegin`
  only sent M1. Fixed by intermission session state in `ClientBegin` plus the
  script-sessionstate guard. Post-fix client logs/probe:
  `task8_probe ... Player1 ... ss=intermission` (Windows) and `Player4 ...
  ss=intermission` (case C), no `kbcoop_join playing` for the rejoining slot;
  screenshots `t82-win-caseA-final3\caseA-reconnected-state-c1.png` (and
  `caseA-reconnected-state-c2/c3.png`) show no pistol/intermission state
  matching the other clients. Pre-fix comparison screenshot:
  `repro2-win-caseA2\caseA-reconnected-gameover-c1.png`.
- **Non-reconnected clients showing the strange view**: unchanged by
  reconnect and identical before/after fix (compare
  `caseA-gameover-c2/c3.png` with `caseA-reconnected-state-c2/c3.png` and the
  Task 81 build screenshots); same `pm_type == 5` foot-origin intermission
  camera branch above. No Task 82 change.

## Validation

Harness: `%TEMP%\opencode\task82\t82.ps1` (Windows PowerShell; all commands
slash-prefixed through the game client console `/rcon` path; evidence in
`%TEMP%\opencode\task82\<run-tag>\` with `harness.log`, `PASS-FAIL.txt`,
server/client logs and PNGs). Every final run had 0
`bo1_quickrestart: the game is not over`, 0 server `Com_ERROR`, 0 server
`Bad rcon`, 0 asserts; client logs show only the intentional
`Com_ERROR: PLATFORM_DISCONNECTED_FROM_SERVER` from console `/disconnect`.

| Run | Server | Result | Key exact PASS lines |
|---|---|---|---|
| `t82-win-caseA-final3` | Windows stock `+set dedicated 1` | **15 PASS / 0 FAIL** | `PASS: caseA setup: 3 clients enter game over on zombie_cod5_sumpf - forced game over via client console /rcon bo1_gameover_force`; `PASS: caseA server flag 1 delivered to all 3 clients`; `PASS: caseA client 1 exits to menu while client 2 and 3 stay in game over - clientFrontend=True serverSawLeave=True`; `PASS: caseA reconnected client sees scoreboard and Press R hint - flag1=True frame=True hint=True hintMs=3033`; `PASS: caseA server sent M 1 to the reconnecting client`; `PASS: caseA reconnected client is in intermission state, not a live player body - ssIntermission=True noLivePlayingLog=True`; `PASS: caseA R from reconnected client 1 forwarded to server`; `PASS: caseA R restarts round 1 for all 3 clients - start_of_round_rn1=True fast=True`; `PASS: caseA after R client 1 game-over UI cleared - m0=True tailBad=False comerr=False` |
| `t82-wine-caseA-final3` | Wine 10 LXC | **15 PASS / 0 FAIL** | Same 15 Case A PASS lines (`hintMs=3008`, reconnect intermission state true, R restart round 1) |
| `t82-win-caseB-final` | Windows stock | **8 PASS / 0 FAIL** | `PASS: caseB all 3 clients leave during game over; empty reset timer starts`; `PASS: caseB game over does not block the 2-second empty reset - afterEmptyLogMs=40`; `PASS: caseB empty reset clears server game-over latch`; `PASS: caseB next join has no scoreboard and no R hint - m0=True flag1=False staleFrame=False staleHint=False comerr=False`; `PASS: caseB next join starts fresh round 1 with no R press - start_of_round_rn1=True fresh=True notOver=True` |
| `t82-wine-caseB-final` | Wine 10 LXC | **8 PASS / 0 FAIL** | Same 8 Case B PASS lines (`afterEmptyLogMs=717` is the harness scp observation delay; reset/log occurred, fresh round n=1) |
| `t82-win-caseC-final4` | Windows stock | **14 PASS / 0 FAIL** | `PASS: caseC last client leaves during game over; empty timer starts - emptyLogDelayMs=75`; `PASS: caseC one player rejoins inside the 2-second grace - fromEmptySeenMs=217 connected=True emptyResetRan=False`; `PASS: caseC rejoined client sees active game over scoreboard and Press R hint - flag1=True frame=True hint=True hintMs=3027`; `PASS: caseC rejoined client is in intermission state, not a live player body - ssIntermission=True`; `PASS: caseC R starts fresh round 1 for the rejoined player - start_of_round_rn1=True` |
| `t82-wine-caseC-final` | Wine 10 LXC | **14 PASS / 0 FAIL** | Same 14 Case C PASS lines (`fromEmptySeenMs=733 connected=True emptyResetRan=False`, `ssIntermission=True`, R restart round 1) |
| `t82-win-rconmap-final` | Windows stock | **7 PASS / 0 FAIL** | `PASS: rconmap 3 clients enter game over on zombie_cod5_sumpf`; `PASS: rconmap clients reload zombie_cod5_factory after RCON map`; `PASS: rconmap client 1..3 clean new-level UI - init=True m0=True staleFrame=False staleHint=False comerr=False mapOk=True`; `PASS: rconmap fresh round after map change without R press - start_of_round=True`; `PASS: rconmap server has no bo1_quickrestart: the game is not over` |
| `t82-wine-rconmap-final` | Wine 10 LXC | **7 PASS / 0 FAIL** | Same 7 Task 81 map regression PASS lines |
| `t82-win-rrestart-final` | Windows stock | **9 PASS / 0 FAIL** | `PASS: rrestart 3 clients enter game over on zombie_cod5_sumpf`; `PASS: rrestart game over waits for R (no auto-restart after 6 s) - noAuto=True stillUI=True`; `PASS: rrestart R from client 2 forwarded to server`; `PASS: rrestart fresh round 1 for all 3 after R - start_of_round_rn1=True`; `PASS: rrestart after R client 1..3 game-over UI cleared - m0=True tailBad=False comerr=False` |
| `t82-wine-rrestart-final` | Wine 10 LXC | **9 PASS / 0 FAIL** | Same 9 normal game-over R restart PASS lines |
| `t82-win-listen-final` | Windows listen-host CREATE MATCH | **16 PASS / 0 FAIL** | `PASS: listen host CREATE MATCH starts zombie_theater`; `PASS: listen host+joiners enter game over - roundPlaying=True`; `PASS: listen joiner 3 exits to menu during game over`; `PASS: listen joiner 3 reconnects during game over - resolved=True load=True active=True`; `PASS: listen reconnected joiner sees scoreboard and Press R hint`; `PASS: listen reconnected joiner is in intermission state, not a live player body - ssIntermission=True`; `PASS: listen R from reconnected joiner 3 forwarded to host`; `PASS: listen fresh round 1 with clean UI after R - start_of_round_rn1=True`; `PASS: listen host has no bo1_quickrestart: the game is not over` |
| `t82-win-extra-final2` | Windows stock | **18 PASS / 0 FAIL** | `PASS: extra map_restart clients reload zombie_cod5_sumpf`; `PASS: extra map_restart client 1..3 clean reload UI ... m0=True staleFrame=False staleHint=False mapOk=True comerr=False`; `PASS: extra map_restart fresh round and no game-over UI`; `PASS: extra explicit map zombie_cod5_factory clients reload`; `PASS: extra explicit map fresh round and no game-over UI`; `PASS: extra map_rotate rotation queue is zombie-only (asylum selected, no mp map loaded)`; `PASS: extra map_rotate clients reload zombie_cod5_asylum`; `PASS: extra map_rotate fresh round and no game-over UI` |
| `t82-wine-extra-final` | Wine 10 LXC | **18 PASS / 0 FAIL** | Same 18 extra map-path PASS lines |

Case C harness detail: the SP front end is itself a local listen server and
`CL_Connect_f` spends several seconds shutting it down before sending the
connect packet, so a client reconnecting from the front end cannot reach the
server inside 2 seconds. Case C therefore starts a standby pure headed client
(`bo1_pureclient 1`, no `+connect`, no local front-end server) while the game
is running, pre-types `/connect host:port` into its console via window
messages, then presses Enter the moment the server logs
`bo1_empty_reset: server is empty`; the measured reconnect was 217 ms
(Windows) / 733 ms (Wine) from empty-log observation and the 2-second reset
did not run.

## Client crash analysis (`20261217-114851-913cafd-dirty-client`)

- Folder: `C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps\20261217-114851-913cafd-dirty-client`
  (zip extracted read-only to `%TEMP%\opencode\task82\crash-20261217-114851\`).
- Signature: assert `C:\projects_pc\cod\codsrc\src\win32\win_localize.cpp(140): localization.language`,
  exception `0x80000003` at `0x00B274E8` (`BO1Zombies.exe+0x7274E8`),
  thread 22140. PDB-symbolized stack: `Assert_MyHandler` ->
  `DB_LoadXAssets` -> `Com_Init_Try_Block_Function` -> `Com_Init` ->
  `WinMain` (`Win_GetLanguage()` called by `DB_LoadXAssets` during startup;
  `assertive.cpp:588`/`win_localize.cpp:140`).
- Context: the report's `command_line` contains **only the exe path** (no
  harness args), and its dvars are startup defaults (`bo1_pureclient 0`,
  empty `fs_mods`, no map/gametype), unlike the harness client/Task 81 crash
  report which has full args/dvars. Its `console_mp.log` copy is our live
  harness `t82-win-caseA-final2\client1` log (shared-read copy; the emergency
  lines were appended to the shared log then overwritten by the live CRT
  writer, see `Sys_HeadlessEmergencyLog` comment in `win_main.cpp:171`). Our
  harness client1 continued through the entire run to 11:50:46 and passed
  Case A; it logged no assert and no crash. The crashing process was a
  separate no-args/wrong-working-directory launch from that exe path, where
  `Win_InitLocalization` could not resolve `localization.txt`
  (`Sys_ResolveLooseFile` only checks the working directory and the install
  dir; `fs_cdpath` was not set), leaving `localization.language` null and the
  later `Win_GetLanguage` assert firing during startup.
- Classification: pre-existing startup/working-directory localization issue,
  not caused by Task 82 (no Task 82 code in the stack, no map load, no
  server/game-over state reached). Owner observed it crashed once and then
  worked afterward, consistent with a one-off wrong working-directory launch.
  It is **not** the earlier pre-existing fastfile DB crash
  `20261217-102023-743bda4-dirty-client` (`db_assetnames.cpp(691)` name null
  material in `DB_LinkXAssetEntry` / `0xC0000005` at `0x006D694F` on
  `DB_Thread` while loading `zombie_cod5_asylum`); different assert, stack
  and phase. It did not reproduce in any final harness run (every client is
  started with its working directory containing `localization.txt` and
  `+set fs_cdpath`). No fix was made in Task 82; recorded as a limitation.

## Limitations / follow-ups

- Cases A/B/C and regressions use the documented `bo1_gameover_force`
  diagnostic for deterministic game-over on demand; a natural death game over
  was observed once on Wine (GSC sessionstate trigger logged the canonical
  latch and all probes entered `ss=intermission`) but the real death timer
  path is not separately automated in all six cases.
- The `pm_type == 5` camera at foot/ground level under the scoreboard is a
  pre-existing intermission-camera behaviour (same on Task 48 and Task 81
  builds) and was not changed.
- Listen-host CREATE MATCH smoke ran on native Windows only (Wine LXC runs
  covered dedicated server mode only).
- `map_rotate` remains intentionally suppressed while the zombie latch is set
  (Task 48 wait-for-R policy, unchanged); map_rotate regression was run in
  normal play with a zombie-only queue.
- The new `win_localize.cpp(140)` crash is a pre-existing wrong-cwd/startup
  localization issue and was not fixed here; no reproduction in harness runs.
