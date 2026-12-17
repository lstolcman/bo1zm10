# Task 85 - Game-over scoreboard background camera (zombies)

**Status: DONE (2026-12-17).** Branch `fix/gameover-camera` from
`fix/gameover-map-state` (`96a2d68` / `706480b`, Task 81/82), merged with the docs-only
`main` updates at `c664142` (`ab11fcd` merge) so the Task 85 spec/rows are present.
Working source changes are seven files under `src/` (listed below), plus this write-up,
the Task 85 spec Result, the README Task 85 row and `handoff.md`. Not pushed.
All validation used **zombie maps only** (`zombie_cod5_sumpf`, `zombie_cod5_prototype`,
`zombie_cod5_factory`); no MP map was loaded. Servers were native Windows
`BO1Zombies.exe +set dedicated 1` and the same full Windows exe under Wine 10 on the
Debian 13 LXC (`192.168.100.113`, 3.5 GB RAM/no swap). WSL, native Linux ELF,
`bo1zombies_dedicated.exe` and the production Wine server on UDP 29000 were not used or touched.
All commands sent to a game/server were `/`-prefixed through the game client console
(`/rcon login task85rcon`, `/rcon bo1_gameover_force`, `/rcon set bo1_roundminplayers 1`,
`/rcon map ...`, `/disconnect`, `/connect host:port`, `/cmd ...`).

Builds (Release x86 `build-dist\Release\BO1Zombies.exe`, `cmake --build build-dist --config Release --target BO1Zombies`):

| | bytes | SHA-256 | banner |
|---|---|---|---|
| before (branch code, no fix) | 11,837,440 | `35E3A1D916C5960BD193EBD9A8DE3AFD7C93FD9838299E18C629CE19F0AA9F09` | `BO1 ab11fcd 2026-12-17T14:01:11Z Release Win32` |
| after (final fix) | 11,840,512 | `FA41695B6B6597EC95AB8D2556B0AC3A54FF3935E8EFF855E8D36F04504AE06F` | `BO1 ab11fcd-dirty 2026-12-17T14:32:50Z Release Win32` |

Build logs: `%TEMP%\opencode\task85\build-baseline.log`, `build-fix.log`,
`build-fix2.log` (exit 0, no new warnings/errors). The final exe SHA-256 was copied to
the LXC at `/opt/bo1zm-wine-server/task85/run/BO1Zombies.exe` and verified with
`sha256sum` before every final Wine run.

## What happened (reproduced before the fix)

3 headed Windows 640x480 clients (`nosnd`, `bo1_pureclient 1`,
`fs_mods kbcoop,task8shots`) on `zombie_cod5_sumpf` or `zombie_cod5_prototype`:

- **`/rcon bo1_gameover_force` on sumpf, Windows stock and Wine 10 LXC:**
  the scoreboard + `Press R to restart` appeared, but all 3 connected clients showed the
  bottom half of the screen as the under-map water plane (`force-gameover-c1.png`,
  `force-gameover-c2.png`, `force-gameover-c3.png` in `t85-before-win-force\` and
  `t85-before-wine-force2\`). Disconnecting client 1 and reconnecting it gave the same
  under-map view (`force-reconnected-c1.png` in both).
- **Natural game over (idle players killed by zombies, `zombie_cod5_prototype`), Windows stock and Wine 10 LXC:**
  connected clients received the retail GSC end-screen camera pose and looked correct
  (`natural-gameover-c1..c3.png` in `t85-before-win-natural2\` and
  `t85-before-wine-natural\`). Reconnecting client 1 lost that pose: its background became
  a foot-level/spawn view with the flat pale under-floor plane across the lower half
  (`natural-reconnected-c1.png` in both runs).
- All before runs had no `bo1_gameover: intermission camera` line in client logs; the
  new camera PASS checks were `FAIL: ... camera ... missing/line=` in the before
  `PASS-FAIL.txt` files. (Harness attempt `t85-before-win-natural` using `/cmd kill` is
  excluded: direct `player_die` mod 13 left `ss=playing` and did not trigger the GSC
  game-over flow; natural runs instead wait for real zombie downs/kills.)

The owner report's `bo1_gameover_force` background is the first case. Natural connected
clients were already using the scripted end screen camera, which is the intended
behaviour and must not be shifted by a blanket view-height offset.

## Conditions and root cause

- Windows 10 19044 x64, Release x86 build; 3 headed clients 640x480; zombie maps only.
- **Natural game over** goes through the retail GSC end screen: after the last player
  goes down, the script moves connected players onto authored game-over camera
  origins/angles (for prototype, for example:
  `SetClientViewAngle() - (20, 0, 0)` in the server log and probe origins
  `(-108, 804, 250)`, `(60, 924, 26)`, `(-248, 516, 214)` depending on the run/slot).
  `CG_CalcViewValues` (`src/cgame_mp/cg_view_mp.cpp:2327`, `pm_type == 5`) intentionally
  copies `ps->origin`/`ps->viewangles` directly into `refdef.vieworg`/viewangles — the
  scripted origin is already the camera, not a standing body foot. That path is correct
  for connected natural game over.
- **`bo1_gameover_force` (test switch)** sets every connected slot to
  `SESS_STATE_INTERMISSION` and broadcasts `M 1`, but it never runs the GSC end-screen
  camera placement. Alive players remain at their spawn **foot** origins (sumpf
  `z=(10213, 536, -528.875)`, `(9927, 612, -528.875)`, `(10130, 611, -528.875)`).
  `CG_CalcViewValues` then puts the camera at floor height; the near plane clips through
  the floor/water plane and the lower half shows the world from underneath.
- **Reconnected client during game over**: Task 82's `ClientBegin` holds the rejoining
  slot in `SESS_STATE_INTERMISSION` (correctly preventing a live first-person body), but
  the kbcoop late-join spawn script still spawns it at a normal spawn point foot origin
  (`(10209, 392, -528.875)` on sumpf) or briefly `(0,0,0)` before the spawn. It never
  receives the GSC end-screen camera pose (that script ran before it joined), so the
  same foot-origin `pm_type == 5` path put its camera under the floor.
- Adding `viewHeightCurrent` unconditionally to every zombie `pm_type == 5` view would
  have fixed force/reconnect but raised the authored natural end-screen camera by 60
  units (wrong camera); the fix therefore distinguishes the two camera modes.

## Fix

- `src/game_sp/g_sp_level_exit.{h,cpp}`
  - Tracks the game-over camera mode beside the Task 82 latch:
    `s_forceGameOverEyeHeight` (forced game over without the GSC camera script) and a
    per-client synced scripted pose (`origin[3]`, `viewangles[3]`). State is cleared on
    latch set/clear and `G_SP_ResetLevelExit`.
  - Reliable `"V 1"` / `"V 0"` server command selects eye-height mode (1) or scripted
    camera pose mode (0).
  - `G_SP_ForceGameOver`: if game over was not already active, sets eye-height mode and
    sends `V 1` to all connected clients after Task 82's `M 1`; if game over was already
    active from the GSC end screen, it keeps the scripted mode/pose.
  - `G_SP_IntermissionCameraOnClientBegin` (called from `ClientBegin` while the latch is
    set): forced game over -> send `V 1`; natural game over -> copy the scripted
    origin/angles from a connected intermission client, mark this client for sync and
    send `V 0`; if no connected intermission source exists (rejoin in the 2 s grace with
    nobody left), fall back to `V 1`.
  - `G_SP_IntermissionCameraSync` (called from `IntermissionClientEndFrame` every frame)
    keeps a synced joiner on that scripted camera pose even after kbcoop's spawn script
    places it at a normal spawn point.
- `src/client_mp/g_client_mp.cpp`: `ClientBegin` calls
  `G_SP_IntermissionCameraOnClientBegin(clientNum)` in the Task 82 intermission branch
  (still sends `M 1`, still holds `SESS_STATE_INTERMISSION`; Task 81 fresh-level `M 0`
  branch untouched).
- `src/game_mp/g_active_mp.cpp`: `IntermissionClientEndFrame` calls
  `G_SP_IntermissionCameraSync` after the Task 82 invisible/no-viewmodel setup.
- `src/cgame_mp/cg_servercmds_mp.{h,cpp}`: new reliable `'V'` command stores the
  per-client eye-height flag; `CG_BO1ResetGameOverState` resets it with the Task 81 UI
  reset (covers cgame init, map load, restart and disconnect/reconnect).
- `src/cgame_mp/cg_view_mp.cpp`: the zombie `pm_type == 5` branch keeps the scripted
  pose for `V 0`; for `V 1` it offsets `refdef.vieworg[2]` by
  `ps->viewHeightCurrent` (standing eye height 60; fallback 60 if below 30). It logs
  `bo1_gameover: intermission camera local client N mode=<scripted|eye>
  eyeHeight=... origin=(...) vieworg=(...) angles=(...)` when the selected camera
  pose changes (diagnostic only).
- Task 82 latch/`M 0`/`M 1`/reconnect `SESS_STATE_INTERMISSION`/empty-reset/wait-for-R
  and Task 81 reset code are unchanged.

## Validation

Harness: `%TEMP%\opencode\task85\85.ps1` (adapted from Task 82 `82.ps1`; same headed
Windows clients, slash-prefixed client console commands, `/rcon` routed through the
client console, evidence under `%TEMP%\opencode\task85\<run-tag>\` with `harness.log`,
`PASS-FAIL.txt`, server/client logs and PNG PrintWindow screenshots). `-ClientExeDir`
selects the baseline exe for the before Wine runs (the server and Windows clients must
run the same code version). Natural runs use `zombie_cod5_prototype`, 3 idle clients,
wait for zombies to kill them (no `bo1_gameover_force`); force runs use
`zombie_cod5_sumpf` + `/rcon bo1_gameover_force`. Both disconnect/reconnect client 1
during game over and capture connected + reconnected screenshots.

### Before (baseline exe, 35E3...)

| Run | Server | Result | Key exact lines / screenshots |
|---|---|---|---|
| `t85-before-win-force` | Windows stock | 5 PASS / 6 FAIL (camera checks) | `PASS: force forced game over via client console /rcon bo1_gameover_force enters game over on all 3`; `FAIL: force client 1..3 game-over camera is at eye height - line=`; after reconnect `FAIL: force reconnected client 1..3 ...`; screenshots `force-gameover-c1..3.png`, `force-reconnected-c1..3.png` show under-floor water plane |
| `t85-before-win-natural2` | Windows stock | 6 PASS / 6 FAIL (camera checks) | `PASS: natural natural zombie deaths trigger game over latch for 3 idle clients - map=zombie_cod5_prototype no bo1_gameover_force`; `PASS: natural scoreboard and Press R hint shown on all 3 connected clients`; `PASS: natural reconnected client sees scoreboard and Press R hint ... hintMs=3022`; `FAIL: natural client/reconnected ... camera is at eye height - line=`; `natural-gameover-c1..3.png` valid scripted view, `natural-reconnected-c1.png` under-floor pale plane |
| `t85-before-wine-force2` | Wine 10 LXC | 5 PASS / 6 FAIL (camera checks) | same 6 camera FAILs and force PASS lines as Windows; `hintMs=3008`; screenshots `force-gameover-c1..3.png`, `force-reconnected-c1..3.png` under-floor water plane |
| `t85-before-wine-natural` | Wine 10 LXC | 6 PASS / 6 FAIL (camera checks) | `PASS: natural natural zombie deaths trigger game over latch for 3 idle clients ...`; `PASS: natural scoreboard and Press R hint shown on all 3 connected clients`; `PASS: natural reconnected client sees scoreboard and Press R hint ... hintMs=3036`; `FAIL: natural ... camera is valid (missing)`; `natural-reconnected-c1.png` broken spawn/foot view |

### After (final exe, FA41...)

| Run | Server | Result | Key exact PASS lines |
|---|---|---|---|
| `t85-final2-win-force` | Windows stock | **11 PASS / 0 FAIL** | `PASS: force forced game over via client console /rcon bo1_gameover_force enters game over on all 3`; `PASS: force client 1 game-over camera is valid (eye) - mode=eye eyeHeight=60 nonZero=True line=... origin=(10213.000, 536.000, -528.875) vieworg=(10213.000, 536.000, -468.875)`; `PASS: force client 2 ... vieworg=(9927.000, 612.000, -468.875)`; `PASS: force client 3 ... vieworg=(10130.000, 611.000, -468.875)`; `PASS: force client 1 exits to menu while clients 2 and 3 stay in game over`; `PASS: force client 1 reconnects to zombie_cod5_sumpf during forced game over`; `PASS: force reconnected client sees scoreboard and Press R hint - ... hintMs=3006`; `PASS: force reconnected client is in intermission state, not a live player body - ssIntermission=True`; `PASS: force reconnected client 1 game-over camera is valid (eye) - ... origin=(10209.000, 392.000, -528.875) vieworg=(10209.000, 392.000, -468.875)`; clients 2/3 eye camera PASS |
| `t85-final2-win-natural` | Windows stock | **12 PASS / 0 FAIL** | `PASS: natural natural zombie deaths trigger game over latch for 3 idle clients - map=zombie_cod5_prototype no bo1_gameover_force`; `PASS: natural client 1/2/3 game-over camera is valid (scripted) - mode=scripted eyeHeight=0 nonZero=True` (`(184,149.1,218) angles=(24.197,-127.601,0)`, `(-12,1092,208) angles=(0,-65.001,0)`, `(184,149.1,218)`); `PASS: natural scoreboard and Press R hint shown on all 3 connected clients`; `PASS: natural client 1 reconnects to zombie_cod5_prototype during natural game over`; `PASS: natural reconnected client sees scoreboard and Press R hint - ... hintMs=3046`; `PASS: natural reconnected client is in intermission state, not a live player body - ssIntermission=True`; `PASS: natural reconnected client 1 game-over camera is valid (scripted) - ... origin=(-12.000, 1092.000, 208.000) ... angles=(0.000, -65.001, 0.000)` (same scripted pose as connected client 2/3 camera); clients 2/3 scripted PASS |
| `t85-final-win-caseA` | Windows stock | **15 PASS / 0 FAIL** | Task 82 Case A all 15 PASS, including `PASS: caseA reconnected client sees scoreboard and Press R hint - flag1=True frame=True hint=True hintMs=3008`, `PASS: caseA reconnected client is in intermission state, not a live player body - ssIntermission=True noLivePlayingLog=True`, `PASS: caseA R restarts round 1 for all 3 clients - start_of_round_rn1=True fast=True`, `PASS: caseA after R client 1..3 game-over UI cleared - m0=True tailBad=False comerr=False`, `PASS: caseA server has no bo1_quickrestart: the game is not over` |
| `t85-final-win-caseB` | Windows stock | **8 PASS / 0 FAIL** | `PASS: caseB game over does not block the 2-second empty reset - afterEmptyLogMs=23`; `PASS: caseB empty reset clears server game-over latch`; `PASS: caseB next join has no scoreboard and no R hint - m0=True flag1=False staleFrame=False staleHint=False comerr=False`; `PASS: caseB next join starts fresh round 1 with no R press - start_of_round_rn1=True fresh=True notOver=True` |
| `t85-final-win-caseC` | Windows stock | **14 PASS / 0 FAIL** | `PASS: caseC one player rejoins inside the 2-second grace - fromEmptySeenMs=189 connected=True emptyResetRan=False`; `PASS: caseC rejoined client sees active game over scoreboard and Press R hint ... hintMs=3050`; `PASS: caseC rejoined client is in intermission state, not a live player body - ssIntermission=True`; `PASS: caseC R starts fresh round 1 for the rejoined player - start_of_round_rn1=True`; `PASS: caseC after R client 4 game-over UI cleared - m0=True tailBad=False comerr=False` |
| `t85-final-win-rrestart` | Windows stock | **9 PASS / 0 FAIL** | `PASS: rrestart game over waits for R (no auto-restart after 6 s) - noAuto=True stillUI=True`; `PASS: rrestart R from client 2 forwarded to server`; `PASS: rrestart fresh round 1 for all 3 after R - start_of_round_rn1=True`; all 3 `after R ... game-over UI cleared` |
| `t85-final-win-rconmap` | Windows stock | **7 PASS / 0 FAIL** | `PASS: rconmap clients reload zombie_cod5_factory after RCON map`; all 3 `clean new-level UI - init=True m0=True staleFrame=False staleHint=False comerr=False mapOk=True`; `PASS: rconmap fresh round after map change without R press - start_of_round=True`; `PASS: rconmap server has no bo1_quickrestart: the game is not over` |
| `t85-final-wine-force` | Wine 10 LXC | **11 PASS / 0 FAIL** | `PASS: force forced game over via client console /rcon bo1_gameover_force enters game over on all 3`; `PASS: force client 1 game-over camera is valid (eye) - ... origin=(10213.000, 536.000, -528.875) vieworg=(10213.000, 536.000, -468.875)`; clients 2/3 eye PASS; `PASS: force reconnected client 1 game-over camera is valid (eye) - ... origin=(10209.000, 392.000, -528.875)`; reconnect scoreboard/hint PASS `hintMs=3039`, `ssIntermission=True` |
| `t85-final-wine-natural` | Wine 10 LXC | **12 PASS / 0 FAIL** | `PASS: natural natural zombie deaths trigger game over latch for 3 idle clients ...`; connected scripted cameras PASS (`(10,518,64)`, `(4,-16,48)`, `(10,518,64)`); `PASS: natural reconnected client sees scoreboard and Press R hint ... hintMs=3038`; `PASS: natural reconnected client is in intermission state, not a live player body - ssIntermission=True`; reconnected client 1 scripted camera matches connected client 2 pose `(4, -16, 48) angles=(0, 90, 0)` |
| `t85-final-wine-caseA` | Wine 10 LXC | **15 PASS / 0 FAIL** | all Task 82 Case A PASS lines (`hintMs=3014`, `ssIntermission=True`, `R restarts round 1 ... rn=1`, clean UI) |
| `t85-final-wine-caseB` | Wine 10 LXC | **8 PASS / 0 FAIL** | all Case B PASS lines (`afterEmptyLogMs=739`, fresh round 1, no scoreboard/hint) |
| `t85-final-wine-caseC` | Wine 10 LXC | **14 PASS / 0 FAIL** | all Case C PASS lines (`fromEmptySeenMs=729 connected=True emptyResetRan=False`, `ssIntermission=True`, R fresh round 1) |
| `t85-final-wine-rrestart` | Wine 10 LXC | **9 PASS / 0 FAIL** | all wait-for-R + R fast_restart + clean UI PASS lines |
| `t85-final-wine-rconmap` | Wine 10 LXC | **7 PASS / 0 FAIL** | all Task 81 RCON `map zombie_cod5_factory` clean reload/fresh round PASS lines |

Screenshots reviewed after the fix:

- Windows force: `t85-final2-win-force\force-gameover-c1..c3.png` and
  `force-reconnected-c1..c3.png` show normal in-map eye-level views under the
  scoreboard (sumpf interior / shelves / floor), no under-floor/water plane.
- Windows natural: `t85-final2-win-natural\natural-gameover-c1..c3.png` and
  `natural-reconnected-c1..c3.png` show valid scripted game-over views; reconnected
  client 1 now shows the same scripted camera view as the connected clients.
- Wine force: `t85-final-wine-force\force-gameover-c1..c3.png` and
  `force-reconnected-c1..c3.png` show normal eye-level sumpf views.
- Wine natural: `t85-final-wine-natural\natural-gameover-c1..c3.png` and
  `natural-reconnected-c1..c3.png` show valid scripted game-over views (no pale
  under-floor plane).

Log scan across all 14 final runs: **0** server `bo1_quickrestart: the game is not over`,
**0** server `Com_ERROR`, **0** `Bad rcon`, **0** asserts/crash markers; client
`Com_ERROR` only the intentional `PLATFORM_DISCONNECTED_FROM_SERVER` from console
`/disconnect` (none unexpected). No new crashdump folder was created (latest
`crashdumps` entries are pre-existing Task 84 `82ba252-dirty-server` reports from 13:07-13:13).

### LXC state

- `/opt/bo1zm-wine-server/task85/run/BO1Zombies.exe` = final exe SHA-256
  `FA41695B...4AE06F`; task85 helper scripts `task85-run.sh`, `task85-fifo.sh`,
  `task85-stop.sh`; run dirs `/opt/bo1zm-wine-server/runs/t85-*` (inert).
- All task85 Wine servers stopped after each run; only the production server
  (`BO1Zombies.exe` PID 88, UDP 29000) remains; `free -m` remained ~3500 MB total /
  ~2000 MB free after runs.

## Files / evidence

- Changed source: `src/cgame_mp/cg_servercmds_mp.{h,cpp}`,
  `src/cgame_mp/cg_view_mp.cpp`, `src/client_mp/g_client_mp.cpp`,
  `src/game_mp/g_active_mp.cpp`, `src/game_sp/g_sp_level_exit.{h,cpp}`.
- Docs/registry: this file, Task 85 spec Result, `dev/tasks/README.md` Task 85 row,
  `handoff.md` Current state.
- Evidence root: `%TEMP%\opencode\task85\` (harness `85.ps1`, baseline/fixed exe copies
  in `baseline\` and `fixed\`, build logs, before runs `t85-before-*`, final runs
  `t85-final2-win-force`, `t85-final2-win-natural`, `t85-final-win-*`,
  `t85-final-wine-*`). Latest client/server logs and PNGs are inside each run folder
  (`clients\clientN-console_mp.log`, `server-home\main\console_mp.log` or
  `server-console_mp.log`, `PASS-FAIL.txt`, `harness.log`).

## Limitations / follow-ups

- Natural game-over validation was run on `zombie_cod5_prototype` (idle 3 clients killed
  by zombies, ~60-160 s) and force validation on `zombie_cod5_sumpf`; the same scripted
  end-screen pose path is used on other zombie maps, but not every map was re-run in this
  task. `bo1_gameover_force` remains a test switch.
- The `bo1_gameover_force` connected path uses the standing eye-height offset (60) at
  each player's spawn, not a map-authored end-screen camera point (the retail script only
  places players during a real game over). It fixes the under-floor/underground view;
  views naturally remain each player's own spawn view.
- Listen-host CREATE MATCH smoke was not re-run: the owner validation rule restricts
  servers to full `BO1Zombies.exe +set dedicated 1` on Windows stock and Wine LXC. The
  Task 81 dedicated RCON `map` regression (both servers, 7/7 each) and all Task 82
  Cases A/B/C + R restart regressions (both servers) were run and pass.
- The existing Task 82 `win_localize.cpp(140)` wrong-cwd startup crash and the
  pre-existing intermittent material-name DB worker crash were not touched.
- No push, no merge into `main` or `fix/gameover-map-state`; `bugs/` remains untracked.
