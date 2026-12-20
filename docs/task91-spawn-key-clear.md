# Task 91 - held movement keys must not be cleared by player-spawn callbacks

**DONE 2026-12-20.** Branch `task91-spawn-key-clear` from `main` `c3071f7`.
Start commit `task91: add task spec and queue entry`; implementation commit
`task91: stop spawn callback clearing held keyboard keys` (not pushed). Zombie
maps only; multiplayer code untouched.

Builds (`%TEMP%\opencode\task91\`):

- Baseline (`main` + task spec only): `build-dist\Release\BO1Zombies.exe`,
  11,853,312 B, SHA-256
  `04A75C6AE18680F03044E399F758824CF2C12616F870245CDED1B8450A8B143D`, banner
  `BO1 ec4dc25 2026-12-20T07:31:59Z Release Win32`, log
  `build-baseline.log` (exit 0). `copy_mods` refreshed `build-dist\Release\mods`
  from this branch's repo (`mods\kbcoop` etc.); existing untracked
  `task89probe`/`task90probe` build output was left untouched.
- Fixed: `build-dist\Release\BO1Zombies.exe`, 11,853,312 B, SHA-256
  `49BCFEACC9A4B382A272BAE6DC6BC92B5B6E606955D73AB2C6106016A86627F1`, banner
  `BO1 ec4dc25-dirty 2026-12-20T08:07:46Z Release Win32`, log `build-fix.log`
  (exit 0, no warnings). Test-only probe mod
  `build-dist\Release\mods\task91probe\` was created as untracked build output
  (never committed).

## What happened

Owner report (2026-12-20): while a zombie server runs, an existing player
holding `W` moves forward; when another player joins mid-round, the existing
player stops moving with `W` still physically held and only resumes after
releasing and pressing `W` again. The owner also reported the same held-key
drop when the local player returns from spectator/rejoin, and required keys to
follow the physical keyboard (a player not holding `W` while respawning must
stay still; no synthetic movement).

Conditions of the reproduced runs: native Windows `BO1Zombies.exe` dedicated
server (`+set dedicated 1`), `zombie_coast`, headed 800x600 `Player1` driven by
real `SendInput` `W` down/up through the foreground game window, and full
`BO1Zombies.exe` pure clients as joiners (the no-input joiners/`Player3`
negative control ran as full normal clients on a private desktop with
`+set bo1_headless 1 +set bo1_headless_client 1 +set bo1_pureclient 1`, so
their windows could not steal the headed client's foreground focus). Server
movement and position were sampled every 0.25 s by a temporary server GSC probe
using `getnormalizedmovement()` (`forwardmove`/`rightmove` from the server's
stored `usercmd`) and each player's origin.

Before the fix (`%TEMP%\opencode\task91\baseline-join4\`, 8/8 baseline checks
PASS):

- `Player1` held `W` and moved 360.45 units before the join (9 trail probes,
  `maxFm=1`; `P1-holding-W-moving-before-join.png`).
- `Player2` joined mid-round (`kbcoop_join_mode ... mode=1 path=immediate`,
  `ss=playing`). At the join the last-join probe already showed `Player1
  fm=0`; over the next 1.8 s (8 probes) `Player1` had `minFm=0 maxFm=0
  dist=0.00` while `W` was still physically held (`P1-after-join-still-holding-W.png`).
- Releasing and pressing `W` again gave `fm=1` and 89.30 units of movement in
  1.0 s (`P1-after-repress-W.png`); the final release gave `fm=0`.

Before the fix, own spectator return (`%TEMP%\opencode\task91\baseline-spectator3\`,
9/9 baseline checks PASS, `bo1_late_join_mode 0`):

- `Player2` joined mid-round as spectator and held `W` through the round-end
  respawn (`fm=1` while spectator); `Player3` was a spectator not holding `W`.
- At round end both respawned `ss=playing`. With `W` still held on `Player2`,
  the next 1.8 s showed `Player2` `minFm=0 maxFm=0 dist=6.61` (only spawn
  settling), while `Player3` (not holding `W`) stayed still (`fm=0`,
  `dist=2.09`). Re-pressing `W` resumed `Player2` movement (`fm=1`,
  `dist=103.74`). Screenshots: `B-spectator-holding-W.png`,
  `B-spawned-still-holding-W.png`, `B-after-repress-W.png`.

## Root cause

Confirmed code trace:

1. `CG_Player()` (`src/cgame_mp/cg_players_mp.cpp`) runs the client script
   `playerspawned` once for every player entity that appears, for the local
   client.
2. `CGScr_LoadClientScripts_SP()` (`src/cgame_mp/cg_main_mp.cpp`) loads
   `clientscripts/_callbacks::playerspawned` for zombie levels.
3. Stock `clientscripts/_callbacks.csc::playerspawned(localClientNum)` invokes
   `level._playerCBFunc(localClientNum)`; stock `clientscripts/_zombiemode.csc`
   registers `on_player_spawn`, which calls
   `ForceGameModeMappings(localClientNum, "default")`.
4. `CScr_ForceGameModeMappings()` in `src/cgame/cg_scr_sp_client.cpp`
   unconditionally called `CL_ClearKeys(localClientNum)` (at the end of the
   function and inside the `default` gamepad branch), even with
   `gpad_enabled 0`. For `zombietron` with `gpad_enabled 0` it still reached
   the unconditional clear.
5. `CL_ClearKeys()` (`src/client_mp/cl_input_mp.cpp`) memsets `playersKb`
   (`kbutton_t[47]`), wiping the held `+forward` state (`kb[2]`). `CL_KeyMove()`
   then computes `forwardmove = 0` until a new `+forward` key-down arrives.
6. A remote player's new entity triggers step 1 on every existing client; the
   local player's own respawn after spectator triggers the same path for that
   local client. `GamerProfile_ExecControllerBindings()` in
   `src/win32/win_gamerprofile.cpp` only does controller-binding work when the
   profile gamepad is enabled; with the default `gpad_enabled 0` the builtin had
   no work besides wiping keyboard state.

## Fix

`src/cgame/cg_scr_sp_client.cpp`, `CScr_ForceGameModeMappings()` only:

- After the existing two-parameter validation, return immediately when
  `gpad_enabled` is false: no controller mapping work and no `CL_ClearKeys()`.
- With `gpad_enabled` true, map `"default"`/`"zombietron"` to tracking ids and
  keep a per-local-client `static int s_forceGameModeMappingApplied[MAX_LOCAL_CLIENTS]`
  (0 none, 1 default, 2 zombietron). First application or an actual mode change
  runs the same mapping code as before (`GamerProfile_ExecControllerBindings`
  for `default`; the three `exec thumbstick_default.cfg` /
  `buttons_default.cfg` / `buttons_zombietron` commands for `zombietron`) and
  calls `CL_ClearKeys()` once. A repeated call for the same applied mode
  returns before any mapping or key-clear work.
- Unknown mode names and out-of-range local client numbers return without
  mapping/clearing.
- Stock scripts/fastfiles, menus, callbacks, network, pmove/movement, late-join
  timing, round logic, points/game-over/reconnect code and unrelated key-clear
  callers were not changed. No synthetic movement state was added.

## Validation (after fix)

All runs: native Windows full `BO1Zombies.exe`, zombie maps only
(`zombie_coast`), dedicated server `+set dedicated 1`, own run dirs/ports
(29740/29840+), all started PIDs stopped by the harness, no Wine/LXC or
production server touched. Command lines sent to the server/game are
slash-prefixed (`/disconnect`, `/connect ...`); no `bo1_testclient_*` or
`bo1_clientCommands` used. Harness scripts are under
`%TEMP%\opencode\task91\` (`t91lib.ps1`, `baseline_join.ps1`,
`baseline_spectator.ps1`, `fixed_join.ps1`, `fixed_spectator.ps1`,
`fixed_paths.ps1`, `gpad_join.ps1`); each has hard deadlines and cleanup.

| Run / evidence dir | Result | Evidence |
|---|---|---|
| `fixed-join` (`%TEMP%\opencode\task91\fixed-join\`) | **5/5 PASS** | A held `W`; hidden full clients `Player2` and `Player3` both reached `kbcoop_join_begin` at server `t=73250` and spawned `ss=playing` during the hold. A's 15 moving probes across both joins: `minFm=1 maxFm=1 dist=599.87 zeroProbes=0` (no key re-press). Release: `fm=0`. Screenshots `A-holding-W-before-joins.png`, `A-moving-after-B-join.png`, `A-moving-after-C-join.png`, `A-released-W-stopped.png`. |
| `fixed-spectator` (`%TEMP%\opencode\task91\fixed-spectator\`) | **8/8 PASS** | Mode 0: B held `W` as spectator through round-end respawn; respawn probe `Player2 ss=playing fm=1`; next 1.8 s `minFm=1 maxFm=1 dist=141.00` with no re-press. C not holding `W`: `minFm=0 maxFm=0 dist=1.21`. Release B: `fm=0 dist=0`. Screenshots `B-spectator-holding-W.png`, `B-spawned-moving-with-W.png`, `B-released-W-stopped.png`. |
| `fixed-paths3` (`%TEMP%\opencode\task91\fixed-paths3\`) | **6/6 PASS** | Normal round 1 start; mode 1 immediate mid-round join; scripted down of `Player2` logged `bo1_death: time 58300 enter last stand client 2 mod 0 damage 354 health -254` + `player2downs 1`, `killplayer_done h=2`, then respawn/recovered `Player2 ss=playing al=1 h=100`; round 2 starts with `n=2 rn=2` both playing; same process `/disconnect` -> frontend ready -> `/connect 127.0.0.1:29740` -> `CL_InitCGame map='zombie_coast'` and `Player2 ss=playing al=1 h=100`. |
| `gpad-join` (`%TEMP%\opencode\task91\gpad-join\`) | **5/5 PASS** | Client A launched with `+set gpad_enabled 1` (client log confirms `dvar set gpad_enabled 1`, final `gpad_enabled "1"`). A held `W` across mid-round `Player2` spawn in the repeated `default` mode: 17 moving probes `minFm=1 maxFm=1 dist=647.78 zeroProbes=0` (no key wipe); release `fm=0 dist=6.19` (coast velocity decay after input zero). Screenshots `A-gpad1-holding-W-before-join.png`, `A-gpad1-after-join-still-moving.png`. |

`gpad_enabled 1` mapping-mode-change check (source + build, no physical gamepad
available): the rebuilt fixed binary contains the mode-tracking branch. With
`gpad_enabled 1`, a first call or a change between `"default"` and
`"zombietron"` still runs the original controller binding path
(`GamerProfile_ExecControllerBindings` or the three `exec` commands) and calls
`CL_ClearKeys()` once; repeated calls for the already-applied mode return before
`GamerProfile_ExecControllerBindings`, commands or `CL_ClearKeys()`. The
`gpad-join` run proves the repeated-mode branch at runtime under
`gpad_enabled 1`; the mode-change branch was not driven through a real gamepad
or gamepad menu in this headless run.

Negative checks:

- Every run's `PASS-FAIL.txt` has only PASS lines; no `Com_ERROR` in baseline,
  fixed join, fixed spectator or gpad runs; no script compile error, no assert
  (`assert=0`), no crash dumps/crash folders. The one `Com_ERROR:
  PLATFORM_DISCONNECTED_FROM_SERVER` in `fixed-paths3` is the expected engine
  message from the intentional `/disconnect` reconnect test.
- Stock script runtime errors are unchanged between baseline and fixed for the
  same scenario: `baseline-join4` 2 vs `fixed-join` 2 (`maps/_zombiemode.gsc`
  lines 3474/3475: cannot cast undefined to string), `baseline-spectator3` 23
  vs `fixed-spectator` 23 (`maps/zombie_coast_amb.gsc` lines 291-301,
  `animscripts/utility.gsc` line 667). The longer `fixed-paths3` run had 104
  stock runtime-error mentions across `maps/zombie_coast_amb.gsc`,
  `maps/_gameskill.gsc`, `maps/_utility.gsc` and `animscripts/utility.gsc`
  from the downed/reconnect/round-2 sequence; no `task91probe` or engine errors.
- `bo1_emergency.log` in each run contains only the 64-byte build banner
  header, identical in baseline and fixed; no assert/crash entry.
- Releasing `W` always returned `fm=0`: baseline join/spectator, fixed join,
  fixed spectator (`dist=0` on flat spawn) and gpad join; coast runs showed
  normal velocity decay after `fm=0` (8.57 units over 0.9 s in fixed-join, 6.19
  in gpad-join).
- Multiplayer untouched: only `src/cgame/cg_scr_sp_client.cpp` SP client
  builtin table changed; no MP source/config/maps were touched or run.

## Files / evidence

- Changed: `src/cgame/cg_scr_sp_client.cpp`, `dev/tasks/task91-spawn-key-clear/task91-spawn-key-clear.md`,
  `dev/tasks/README.md`, `docs/task91-spawn-key-clear.md`, `handoff.md`.
- Build logs: `%TEMP%\opencode\task91\build-baseline.log`,
  `%TEMP%\opencode\task91\build-fix.log`.
- Evidence dirs: `%TEMP%\opencode\task91\baseline-join4\`,
  `baseline-spectator3\`, `fixed-join\`, `fixed-spectator\`, `fixed-paths3\`,
  `gpad-join\` (each with `harness.log`, `PASS-FAIL.txt`, screenshots where
  applicable, and copied `*-console_mp.log` server/client logs).
- Untracked build-only test mod: `build-dist\Release\mods\task91probe\` (not
  committed; server-side trace/round cleaner/`killplayer` used only by the
  harness).

## Limitations

- No physical gamepad was attached; `gpad_enabled 1` mapping-mode-change
  behavior is covered by source review plus the fixed build and runtime
  repeated-same-mode join test, not by a real controller/menu switch.
- The "death/respawn" check in `fixed-paths3` used scripted damage to enter
  last stand (`bo1_death ... enter last stand`, `player2downs 1`, health drops
  to 2) followed by the game's normal respawn/heal to `h=100 ss=playing` and a
  round transition; it did not wait for natural zombie combat or a manual
  revive.
- Joiners/no-input negative client were full `BO1Zombies.exe` pure clients on
  a private desktop (headless-client flags to use D3D9Ex off the user's
  desktop), not visible headed windows; the headed client `Player1`/`Player2`
  under test were real foreground windows receiving `SendInput` keys. This was
  required so a newly launched join window could not steal focus and clear
  keys through the OS focus path during the held-key observation.
- `zombie_coast` emits pre-existing stock map/ambient script runtime errors
  (same counts baseline vs fixed in matching runs); the temporary test probe
  and round cleaner live only in untracked build output.
