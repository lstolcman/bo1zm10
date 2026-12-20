# Task 90 - previous-session points leak on the HUD after map restart

Status: DONE 2026-12-20

Branch: `task90-restart-points-leak` from `main` (`c3071f7`); start commit
`5b9cd10` (`task90: add task spec and queue entry`). Final commit subject
`task90: reset score-bar HUD caches on map restart and CG init` (not pushed).

## What happened

Owner report (2026-12-20): after a zombie map restart in the same server/client
processes, players saw different points on the HUD instead of the fresh
starting 500. The latest server log showed `kbcoop_points initial captured ...
points=500` and `task8_headshots ... s=500 | ... s=500` after an R fast
restart, so the server grant looked correct and the symptom had to be checked
on the client HUD.

Baseline reproduction on `main` (`build-dist\Release\BO1Zombies.exe`, 11,853,312 B,
SHA-256 `ABE3A608210DA5C98399C630543B8E404E942FAC1B0CA9E4DA51E84C6BF894F3`,
banner `BO1 5b9cd10 2026-12-20T06:21:36Z Release Win32`) used two headed Windows
clients (`Player1`, `Player2`) on `zombie_cod5_prototype` with the stock
`BO1Zombies.exe +set dedicated 1` server, `+set fs_mods kbcoop,task90probe,task8shots`.
A temporary untracked build-output probe mod `task90probe` set Player1 to 1234
points through `maps\kbcoop\_kbcoop::kbcoop_set_score` (Player2 stayed at 500);
this is the same grant function kbcoop uses, and the server log confirmed
`task8_headshots ... s=1234 | ... s=500`. All command lines sent to the game or
server were slash-prefixed (`/rcon login`, `/rcon set`, `/rcon bo1_gameover_force`,
`/rcon map_restart`, `/rcon map zombie_cod5_sumpf`, `/disconnect`, `/connect`).

The client `s_scoreBarShown[32]` cache (read-only probe at the Release address
found by the unique 32-int pattern `1234, 500, 0...`, `0x792B00C` in this
build) showed `1234, 500` before each restart. After every restart path the
cache started animating from those previous-session values down toward 500
while the server log and Tab scoreboard already showed 500 / 500:

- game-over R fast restart (`CG_MapRestart(0)`): baseline samples
  `665/469 -> 633/476 -> 608/481 -> 549/488` on the two clients; visible
  screenshots `633/476` (`baseline-r-slow1\after-R-c2-045.png`) and
  `572/486` (`baseline-r-slow1\after-R-c2-053.png`) while the server logged
  `kbcoop_points initial captured ... points=500 players=2` and
  `task8_headshots ... s=500 | ... s=500`. Broader baseline run
  (`baseline-paths2`): c1 max `665`, c2 max `705`.
- RCON `map_restart` (clients reload through `CL_InitCGame` -> `CG_Init`):
  baseline c1/c2 max `793`; visible screenshot `653/410`
  (`baseline-paths2\MR-after-c1-041.png`).
- RCON `map zombie_cod5_sumpf` (explicit map reload -> `CG_Init`): baseline
  c1 max `736`, c2 max `893`; visible screenshot `633/476`
  (`baseline-paths2\MAP-after-c2-035.png`).
- `/disconnect` to the frontend menu, fresh second server, `/connect` in the
  same client processes (`CG_Init`): client PIDs unchanged; baseline c2 max
  `690`, visible screenshot `531/488`
  (`baseline-paths2\CONN-after-c2-035.png`).

The server side never leaked in any baseline run: every restart logged
`kbcoop_points initial captured ... points=500 players=2` and
`task8_headshots ... s=500 | ... s=500`; the game-over scoreboard/Tab rows
showed the raw 500 / 500. Only the HUD points animation carried old values.

Conditions: Windows 10, native `BO1Zombies.exe` headed clients and dedicated
server, 2 players, `zombie_cod5_prototype` and `zombie_cod5_sumpf`, RCON and
client console commands slash-prefixed, screenshots via `PrintWindow` under
`%TEMP%\opencode\task90\`. To make the stale animation observable in saved
frames, both clients were pinned to one CPU each and CPU-starved to ~1-2 fps
(20 busy helper threads per pinned CPU) right after the first new-level `Fade in`
log line. At the valid `com_maxfps` minimum of 20 the animation converges while
the loading screen/black fade still covers the HUD, which is why normal-speed
captures only showed the settled 500; the same cache values were present, just
finished animating before the fade lifted.

## Root cause

`src/cgame/cg_sp_hud.cpp` keeps `static int s_scoreBarShown[32]` and
`static scoreBarRow_s s_scoreBarRows[32]` as process globals. A fresh client
process starts with both zeroed, so a fresh start animates 0 -> 500. On a map
restart inside the same process:

- `CG_MapRestart()` (`src/cgame_mp/cg_servercmds_mp.cpp`) reset the game-over
  and other per-session UI state but never cleared `s_scoreBarShown` or
  `s_scoreBarRows`. `CG_ScoreBarColumnValue()` therefore started from the last
  session's score (1234 / 500) and walked the HUD points down toward 500.
- `CG_Init()` (`src/cgame_mp/cg_main_mp.cpp`) rebuilt the level and reset
  `s_zombietronScoreBar` through `CG_SP_ResetZombietronHud()`, but also never
  cleared the score-bar caches, so a same-process map reload or menu/new-match
  kept the old values too.
- `CG_MapRestart()` did not call `CG_SP_ResetZombietronHud()`, so the
  zombietron HUD counters had the same stale-on-restart gap.

Server grant/restore logic (`kbcoop_points_init`, initial capture, Task 18
points record) was correct and was not changed.

## Fix

- `src/cgame/cg_sp_hud.h` / `src/cgame/cg_sp_hud.cpp`: new
  `CG_SP_ResetScoreBarHud()` clears `s_scoreBarShown` and `s_scoreBarRows` for
  all 32 slots with `memset`.
- `src/cgame_mp/cg_main_mp.cpp` `CG_Init()`: call `CG_SP_ResetScoreBarHud()`
  alongside the existing new-level HUD reset.
- `src/cgame_mp/cg_servercmds_mp.cpp` `CG_MapRestart()`: call
  `CG_SP_ResetScoreBarHud()` and `CG_SP_ResetZombietronHud(localClientNum)`
  with the existing game-over UI reset.
- Normal animation is preserved: a fresh or restarted level still animates from
  0 toward the actual points (0 -> 500 in the validation) instead of showing the
  previous session's number. The arrays are only read by the zombie HUD path
  (`ownerdraw 288` / `354`, gated on `zombiemode`); multiplayer maps and
  non-zombie code paths are unchanged, and no server, kbcoop GSC, starting-money
  or restore rule was changed.
- No server-side extension was needed because every baseline server log and
  Tab scoreboard already agreed on 500.

## Build

Built from `COMPILING.md` with the VS 2022 x86 developer prompt (`VsDevCmd.bat
-arch=x86`, `UseEnv=true`, `-DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK
(June 2010)"`) using the existing `build-dist` tree and
`%TEMP%\opencode\task90\build90.bat`:

- baseline main build: `build-baseline.log`, exit 0, 11,853,312 B,
  SHA-256 `ABE3A608210DA5C98399C630543B8E404E942FAC1B0CA9E4DA51E84C6BF894F3`,
  banner `BO1 5b9cd10 2026-12-20T06:21:36Z Release Win32`.
- fixed build: `build-fix.log`, exit 0, 11,853,824 B, SHA-256
  `43FBDC65DCE476F9012B224BB69EE9541A0AA4D6DA910D4A6AFEF7AF8081875D`,
  banner `BO1 5b9cd10-dirty 2026-12-20T07:20:01Z Release Win32`.
- `copy_mods` refreshed `build-dist\Release\mods` from this branch's `mods/`
  before testing (kbcoop matched the repo file); the temporary probe mod
  `build-dist\Release\mods\task90probe\` is untracked build output and the
  pre-existing untracked `task89probe` was left untouched. Both test runs used
  copies of the rebuilt exe in their own client directories (fixed run client
  exe SHA-256 matched `43FBDC65...`).

## Validation

Harness scripts under `%TEMP%\opencode\task90\` (`paths.ps1`, `t90lib.ps1`,
probe mod `build-dist\Release\mods\task90probe`) ran the same 4 restart paths
with two headed clients and one stock dedicated server per match, screenshots
and memory samples every ~200 ms for 10 s from the new-level `Fade in` with
clients CPU-throttled, then restored clients and waited for the fresh round
and settled 500 / 500. Logs and screenshots are in
`%TEMP%\opencode\task90\baseline-paths2\` (before) and
`%TEMP%\opencode\task90\fixed-paths\` (after). Additional baseline evidence:
`baseline-r-slow1\`, `baseline-r2\`, `diag-maprestart1\`.

Baseline (`baseline-paths2`, `Expect=baseline`): 51 PASS / 1 FAIL, where the
single FAIL was the older Com_ERROR check matching the expected intentional
`Com_ERROR: PLATFORM_DISCONNECTED_FROM_SERVER` produced by `/disconnect`
(raw=2; no real error). Per-path stale-cache evidence (all PASS as baseline
reproductions):

| Path | Client 1 cache range | Client 2 cache range | Server / settled |
|---|---|---|---|
| R game-over fast restart | max 665 (>500) | max 705 (>500) | initial captured 500; task8_headshots 500/500; settled cache 500/500 |
| RCON `map_restart` | max 793 (>500) | max 793 (>500) | `CL_InitCGame`; 500/500; settled 500/500 |
| RCON `map zombie_cod5_sumpf` | max 736 (>500) | max 893 (>500) | `CL_InitCGame`; initial captured 500; 500/500; settled 500/500 |
| disconnect -> menu -> new server -> connect | max 510 (>500) | max 690 (>500) | same client PIDs; `CL_InitCGame`; initial captured 500; 500/500; settled 500/500 |

Fixed (`fixed-paths`, `Expect=fixed`): **52 PASS / 0 FAIL**:

- Fresh start: round started, `kbcoop_points initial captured ... points=500 players=2`,
  `task8_headshots ... s=500 | ... s=500`; `fresh-c1.png` / `fresh-c2.png`
  HUD 500 / 500.
- Every path (R, RCON `map_restart`, RCON `map zombie_cod5_sumpf`,
  disconnect/new-match): both clients reached the new-level `Fade in` with
  rendering throttled; post-restart cache samples never exceeded fresh 500
  and stayed >= 0 (0 -> 500 animation only): R c1 `297..338`, c2 `338..435`;
  MR c1 `181..245`, c2 `181..460`; MAP c1 `181..338`, c2 `101..460`;
  CONN c1 `0..469`, c2 `101..485`. Visible in-game screenshots show both rows
  ticking up from the fresh animation only, e.g.
  `R-after-c2-035.png` (397 / 397), `MAP-after-c2-036.png` (397 / 397),
  `CONN-after-c1-030.png` (397 / 397). After restoring speed every path
  logged `kbcoop_points initial captured ... 500`, `task8_headshots ... s=500 |
  ... s=500` and a fresh `start_of_round`; settled cache and screenshots were
  500 / 500 (`R-settled-c1.png`, `...-settled-c1/c2.png`), Tab scoreboard
  500 / 500 plus HUD 500 / 500 (`CONN-tab-c1.png`).
- Same-process checks: MR/MAP/CONN logged `bo1_ccs: CL_InitCGame` after the
  restart command; CONN kept the same client PIDs before and after the new
  server match.
- Negative in-game point update: `addscore` +123 (500 -> 623) then -200
  (623 -> 423) via the probe using `maps\_zombiemode_score::add_to_player_score`;
  server logged `before=500 after=623` and `before=623 after=423`,
  `task8_headshots` showed 623 / 500 then 423 / 500, caches reached 623/500 and
  423/500 on both clients, screenshots `gain-623-c1.png` and `spend-423-c1.png`.
- Errors: 0 unexpected `Com_ERROR` (raw 2 = intentional
  `PLATFORM_DISCONNECTED_FROM_SERVER` on `/disconnect` only), 0 script
  runtime/compile errors, 0 crash/assert files under the run directory; no
  client/server process exited early.

## Files and evidence

- `src/cgame/cg_sp_hud.cpp`, `src/cgame/cg_sp_hud.h` - reset helper and
  prototype.
- `src/cgame_mp/cg_main_mp.cpp` - `CG_Init()` call.
- `src/cgame_mp/cg_servercmds_mp.cpp` - `CG_MapRestart()` calls.
- `docs/task90-restart-points-leak.md` - this write-up.
- Evidence (`%TEMP%\opencode\task90\`): `build-baseline.log`, `build-fix.log`,
  `baseline-r-slow1\`, `baseline-paths2\`, `fixed-paths\` (harness.log,
  PASS-FAIL.txt, `*-mem.csv`, PNG screenshots, client/server console logs).
- Untracked build-output probe mod: `build-dist\Release\mods\task90probe\`.

## Limitations

- No server-side bug was found, so no kbcoop/engine server code changed;
  `task8_headshots`/`kbcoop_points` stayed at the fresh 500 in every run.
- Because the client fade/loading overlay hides the animation at normal frame
  rates, visual stale-number screenshots required CPU-throttling clients to
  ~1-2 fps after the new-level first snapshot; the cache reads and before/after
  screenshots confirm the same animation starts from 0 after the fix. Normal
  frame-rate settled behaviour (500 / 500) was checked after restoring speed in
  every run.
- Game-over was entered with the built-in diagnostic `/rcon bo1_gameover_force`
  (same flow used by Tasks 85/86); natural zombie-death game over was not
  separately re-run. 10-player/AI gameplay, Wine 10 LXC and multiplayer maps
  were not run (owner rule: zombie maps only; server fix not needed);
  production Wine server UDP 29000/PID 88 was untouched.
- `build-dist` remains untracked ignored build output; `build-dist\Release\mods\task89probe`
  was left in place untouched, and `dev/tasks/task91-*` / `task92-*` untracked
  spec directories were not staged or modified.
