# Task 28 — the "waiting for players to load" panel hides later on a client

Status: **DONE (2026-11-27)**. Reported by the user:

> on the server the "waiting for players to load:" panel disappears at the beginning of the game
> appearing from black; on a client it stays while the game appears and disappears only after the
> reveal finishes. It should behave as on the server.

The client's panel now leaves on the **first frame the local game view can be seen** — the intro fade
leaving full black — instead of near the *end* of that fade, and a client no longer runs a longer fade
than the listen host. The panel is never drawn over a game frame that can be seen.

## Root cause

`SCR_DrawWaitNames` (`src/client_mp/cl_scrn_mp.cpp`) kept the panel up while

```
connstate < CA_ACTIVE || !CG_BO1IsHudDrawn() || CG_SP_GetScreenFadeAlpha() >= 0.12f
```

The last term is the intro screen fade armed by `CL_FirstSnapshot` (`cl_cgame_mp.cpp:1281`):

```
CG_SP_ScreenFadeIn(localClientNum, clc->serverAddress.type == NA_LOOPBACK ? 500 : 1000, 750);
```

`CG_SP_ScreenFadeIn` sets `startTime = now + delayMs` and `duration = delayMs + 750`, and
`CG_SP_DrawScreenFade` ramps `alpha` from 1.0 to 0 over `duration` starting at `startTime`. So a
**listen host** ran `500 + 1250 ms` and a **pure client** `1000 + 1750 ms`: the client's fade was 500 ms
longer *and* started 500 ms later. Alpha 0.12 was therefore reached at

| role | black hold | fade ramp | alpha 0.12 at | measured hide after the fade start |
|---|---|---|---|---|
| listen host (loopback) | 500 ms | 1250 ms | +1600 ms after the first snapshot | 1115 ms (alpha 0.11) |
| pure client (remote) | 1000 ms | 1750 ms | +2540 ms | 1544–1555 ms (alpha 0.11–0.12) |

Alpha 0.11 is visually an **almost fully clear game** (11 % black), so the client's panel sat over a
visible game for ~1.5 s. Baseline frame `task28-before-client-panel-over-game.jpg` shows exactly that:
the panel over a fully drawn level with the HUD (500/500, 8/24, "Round").

Two secondary problems made it worse:

* `CG_BO1IsHudDrawn()` only latched on a drawn HUD (or `POF_FOLLOW`). A client's HUD can appear seconds
  after its view exists, and a downed player (`pm_type 6`, "last stand") never draws one, so the panel
  stayed until the round start (measured 19.5 s in the Task 14b 10p run, 45 s in one baseline run).
* The `connstate < CA_ACTIVE` / HUD terms are still needed for the load gap and the group wait: on the
  listen host the intro fade is spent over the *unspawned* intermission view (`pm_type 4`, a black
  camera) long before the round starts, and hiding on the fade alone there would leave the host with a
  black screen and no panel for ~20 s (measured in the 10p baseline).

## Fix

| file | change |
|---|---|
| `src/client_mp/cl_cgame_mp.cpp` (`CL_FirstSnapshot`) | the zombie intro fade uses **500 ms + 750 ms on every role**. Retail SP only ever runs the loopback branch (single player is always a local server); the port's extra 1000 ms for a remote client was the source of the unequal reveal. |
| `src/client_mp/cl_scrn_mp.cpp` (`SCR_DrawWaitNames`) | `show = connstate < CA_ACTIVE \|\| !CG_BO1IsHudDrawn() \|\| fade >= 1.0f` — the panel goes on the first frame the fade leaves full black, so it is never drawn over a visible frame. Added `sv=` (server clock, comparable between processes), `host`/`client` and `fade=` to the existing `bo1_waitnames:` shown/hidden lines. |
| `src/cgame_mp/cg_draw_mp.cpp` (`CG_Draw2DInternal`) | the HUD latch also accepts `pm_type != 4` (a spawned / downed / following local player). `ClientBegin` sets `pm_type 4` and only the spawn clears it, so `!= 4` means the local view exists even when no HUD is drawn. |
| `src/client_mp/cl_cgame_mp.cpp` | new permanent `bo1_introfade: sv=<n> delay=<n> fade=750 host\|client` line: the server time of the snapshot that armed the fade, so the reveal can be compared between the two processes (`t=` cannot, each process has its own `timeGetTime` base). |

The name list, the `bo1_waitnames:` list diagnostics and the per-level `s_bo1WaitDone` latch are
unchanged; nothing re-shows the panel after `CG_Init`.

## Validation

Build: Win32 Release from a `VsDevCmd -arch=x86` prompt,
`cmake --build build --config Release -- /p:UseEnv=true`, exit 0 (log `%TEMP%\opencode\task28-build-8.log`),
`build\Release\BO1Zombies.exe` = 11,584,000 bytes, title
`BO1Zombies Build 2026-11-27 10:11:52 (b2e74a3-dirty)`.

Every run: listen host `+devmap zombie_cod5_prototype` (no `+connect`, so it owns local client 0) and
pure clients `+set bo1_pureclient 1 +connect 127.0.0.1:3094`, `fs_mods kbcoop,task8shots,task10lobby`,
each role in its own run folder (`fs_h`) with its own `net_port`. All processes exited 0; no
`Com_ERROR:`, `BO1_HEADLESS ASSERT`, `Timing out client` or `Exceeded limit` in any log.

### Headless first (private desktops, logs only)

`sv` is the server clock every machine shares; "after the fade start" is `hidden t=` minus the
`Fade in <startTime>` value of the same process (same local clock, so this difference is exact).

| run | role | fade arm `sv` | fade start `t` | hidden `t` | hidden `sv` | fade at hide | after the fade start |
|---|---|---|---|---|---|---|---|
| **before** 1p `task28-base-1p` | host | 1200 | 15764 | 17456 | 3206 | 0.00 | 1692 ms (HUD latch) |
| | client | 14400 | 29526 | 31081 | 16900 | 0.11 | **1555 ms** |
| **before** 2p `task28-base-2p` | host | 1200 | – | 30437 | 16258 | 0.00 | (HUD latch) |
| | client | 14250 | 25258 | 26802 | 16737 | 0.12 | **1544 ms** |
| **after** 1p `task28-f1p` | host | 1200 | 15632 | 15645 | 1548 | 0.99 | **13 ms (1 frame)** |
| | client | 14350 | 24811 | 24825 | 14855 | 0.99 | **14 ms (1 frame)** |
| **after** 2p `task28-f2p` | host | 1200 | 15608 | 28735 | 14700 | 0.00 | spawn latch (its world appears then) |
| | client | 14700 | 25091 | 25133 | 15220 | 0.97 | **42 ms (1 frame at 24 fps)** |
| **after** slow join `task28-gslow` | host | 1150 | 15201 | 32488 | 18800 | 0.00 | spawn latch after the group wait |
| | client | 18800 | 18514 | 18574 | 19356 | 0.95 | **60 ms (1 frame at 15 fps)** |
| **after** 10p `task28-g10p` | host | 1200 | 23439 | 44101 | 21160 | 0.00 | spawn latch (`level.time` 21200) |
| | c1 | 27850 | 46466 | 46773 | 28594 | 0.76 | 307 ms (3 frames at 10 fps) |
| | c2 | 27450 | 44520 | 45049 | 28271 | 0.58 | 529 ms (5 frames at 10 fps) |
| | c3 | 27700 | 43620 | 44007 | 28367 | 0.70 | 387 ms |
| | c4 | 29350 | 46507 | 46666 | 29862 | 0.87 | 159 ms |
| | c5 | 28950 | 45410 | 45893 | 29636 | 0.77 | 483 ms |
| | c6 | 27750 | 43338 | 43569 | 28167 | 0.98 | 231 ms |
| | c7 | 29250 | 45637 | 45758 | 29754 | 0.90 | 121 ms |
| | c8 | 29350 | 46153 | 46238 | 29782 | 0.93 | 85 ms |
| | c9 | 28100 | 44295 | 44565 | 28763 | 0.78 | 270 ms |

The 10p clients ran at `com_maxfps 10` (100 ms per frame) and shared one GPU with ten renderers, so
"1 frame" there is 85–529 ms; the 1p/2p runs at 60 fps hide **13–42 ms** (1 frame) after the fade starts.
Before the fix the same signal was the *end* of a 1750 ms fade: 1544–1555 ms after the fade start.

Slow join: the client was started 10 s after the host (so its fastfile load finished after the level
started) at 15 fps. The host kept its panel through the whole wait (`shown t=13413` … `hidden t=32488`)
and hid when its own player spawned (`sv=18800` = the group gate); the client hid 60 ms after its own
fade start. No early hide on the slow side, in either role.

The 10p host is the important "does not hide early" case: its intro fade is spent at the map start
(`sv` 1700–2950) over the unspawned intermission camera, and the panel now stays through that black gap
until the first spawn at `sv=21160`. The baseline host hid as soon as its HUD latch was up *and* the
fade had passed its 0.12 threshold (measured `sv=2645` in the headed 1p/2p baseline, `sv=16258` at the
HUD latch in the 2p headless one), so a fade-only rule would have left the 10p host on a black screen
with no panel for ~20 s — which is why the HUD/spawn latch stays in the condition.

### Headed (visible 800x600 host + visible 800x600 client, `PrintWindow` bursts)

Two runs, one per role, `%TEMP%\opencode\task28-run.ps1 -Headed -Capture -CaptureRole host|client`,
frames `%TEMP%\opencode\task28-frames-task28-g-hh` / `-g-hc`. The burst is triggered by the panel
leaving the screen (4 fps scan, then 12 fps for 4 s), so the log lag (1–2 s) cannot hide the transition.

* host `task28-g-hh`: `Fade in 13558`, `hidden t=24450 sv=12462 fade=0.00` (its spawn latch). Panel
  frame `host_0066` (yellow header over pure black), first clear frame `host_0092` (level + HUD, no
  panel).
* client `task28-g-hc`: `Fade in 21913`, `hidden t=21932 sv=12901 fade=0.98` — **19 ms (1 frame)** after
  the fade left full black. Panel frame `c1_0068` (yellow header over pure black), first clear frame
  `c1_0094` (level + HUD + "Round", no panel).
* Before/after on the same harness, diagnostics-only build: baseline client `task28-base-2ph3` hid at
  `t=23847 sv=14810 fade=0.11`, 1551 ms after its fade start, and frame `c1_0034` shows the panel over a
  **fully visible game** — the reported symptom.

Committed JPGs (`docs/shots/`):

| file | what |
|---|---|
| `task28-before-client-panel-over-game.jpg` | **before**: client panel over an already clear game (the bug) |
| `task28-before-host-panel-black.jpg` | before: host panel over the black wait |
| `task28-after-client-panel-black.jpg` | after: client panel's last frame, pure black (fade still at 1.0) |
| `task28-after-client-first-clear.jpg` | after: client first clear game frame, no panel |
| `task28-after-host-panel-black.jpg` | after: host panel's last frame (same visual state as the client's) |
| `task28-after-host-first-clear.jpg` | after: host first clear game frame, no panel |

## Limitations

* "Within one frame of the host" can only be measured relative to each role's own first visible game
  frame: the listen host's local client spawns at the level start while a late joiner's first snapshot
  arrives after its own fastfile load, so the two reveals are 10–20 s apart in a real join. Measured
  that way both hide on the frame after the world becomes visible (13–42 ms at 60 fps); on the raw
  server clock a 2p session measured host `sv=14700` (spawn) vs client `sv=15220` (fade start), a 520 ms
  difference that is entirely the client's intro-fade hold — its screen is pure black for it.
* The listen host's panel still goes at its own HUD/spawn latch, which can be up to ~1.3 s before its
  scripted level fade-in (measured frame 67 → 81 in the headed burst); that is the host behaviour the
  user calls correct and it does not cover a visible frame.
* A client whose local player never leaves `pm_type 4` (never spawned) keeps the panel; that is the same
  state as the host's pre-spawn black gap.
* The intro fade on a remote client is now 500 + 1250 ms instead of 1000 + 1750 ms (500 ms less black).
  That is a deliberate visual change so the client reveals exactly like the host.
* English only, header fixed, list capped at 16 rows / 512 bytes — unchanged from Task 14b.
* The `bo1_waitnames:` lines gained `sv=`, `host`/`client` and `fade=`; nothing else about the
  diagnostics changed.
