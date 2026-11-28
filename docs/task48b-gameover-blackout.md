# Task 48b - zombie game over: no script blackout, captions stay until R

Status: **DONE** (headless verified 2026-11-28; the owner confirmed the headed 800x600 run).
Follow-up to `docs/task48-gameover-r-restart.md` (scoreboard, delay, R restart, no `map_array`).

## What happened

After a real zombie death the game-over screen was correct for ~18 s (world, `GAME OVER`,
`You Survived 1 Round`, scoreboard, `Press R to restart`), then the world, the two captions and
the hint disappeared and only the scoreboard was left on pure black. This was independent of
Task 48's latch: the scoreboard stayed, the R key still restarted the map.

Headless repro `build\run\t48-fade-repro`: 75 s JPG was correct; 105/135/165/195/225 s JPGs
showed a pure-black world with the scoreboard still full-bright and no captions/hint.

## Root cause

The level script's end-of-game sequence creates two fullscreen-capable HUD elements of its own;
the cgame screen fade, the intermission camera and the scoreboard were not involved
(`bo1_diag2d`: `fade=0.00`, `showScores=0`, `CG_SP_DrawIntermission` called every 5 s to 225 s).

`bo1_hud` dump (`build\run\t48-fade-hud\main\console_mp.log`), every 5 s from the first
intermission frame:

- `arch[7] type=8 w=640 h=480 mat='black'` - a script HUD material that covers the whole
  virtual screen. Its target color is alpha 0 at the game over and is changed to alpha 255 with
  `fadeStartTime` about 2 s after `pm_type` becomes 5; `fadeTime` 1000 ms. It is sorted after the
  captions and before `CG_SP_DrawScoreboard`'s second draw, so it hides the world, `GAME OVER` /
  `You Survived` and the Task 48 hint, while the scoreboard still draws on top.
- `arch[10]` / `arch[11] type=1 alignScreen=0x22` - the `GAME OVER` and
  `You Survived 1 Round` caption elements. The script removes them at the same moment
  (present in the dumps up to ~104 s, absent from the 109 s dump on).

The black element is the retail "fade to black after the quote" the port no longer wants, because
this port waits for R on that screen instead of reloading.

## Fix

- `src/cgame/cg_sp_hud.cpp` - `CG_SP_ShouldSkipGameOverHudElem()`: while the zombie game-over
  screen is active (`nextSnap->ps.pm_type == 5` or the Task 48 server flag `M 1`), skip a HUD
  material element that covers at least 640x480 and resolves to the `black` material. Nothing
  else is filtered; normal icons, the low-health overlay (alpha 0 then) and text are untouched.
- `src/cgame/cg_sp_hud.cpp` - the two caption elements are captured at the first intermission
  frame (`CG_SP_CaptureGameOverCaptions`), resolved to their localized strings, and redrawn every
  frame after the scoreboard (`CG_SP_DrawGameOverCaptions`). The live copies are skipped once
  captured, so exactly one copy is on screen. The cache is reset by `CG_SP_ResetGameOverHint`
  on restart / leave.
- `src/cgame/cg_hudelem.cpp` - `CG_Draw2dHudElemList` calls
  `CG_SP_ShouldSkipGameOverHudElem` before drawing each element; one `bo1_gameover: suppressed
  script fullscreen black HUD element` line is logged per local client.

Non-zombie intermission (`zombiemode 0`) is unchanged: the predicate returns false.

## Validation

Headless real death, `build\run\t52-fade-fix2` (800x600, `devmap zombie_cod5_prototype`,
`bo1_autoquit 200000`, shots 85-180 s):

```
17554: bo1_gameover: intermission frame local client 0 at 83286 ms
17559: bo1_gameover: suppressed script fullscreen black HUD element (local client 0)
17592: bo1_gameover: hint shown local client 0 after 3000 ms (delay 3000)
17750: bo1_gameover: server latch set (waiting for R, no map_rotate)
17751: bo1_gameover: client 0 got server flag 1
```

| JPG | Result |
|---|---|
| `bo1_90000.jpg` | world + GAME OVER + You Survived 1 Round + scoreboard + hint |
| `bo1_110000.jpg` | same screen (this was already black before the fix) |
| `bo1_140000.jpg` | same |
| `bo1_180000.jpg` | same, 97 s after the game over |

Run exited 0 after 212 s; no WerFault, no Application Error event. Crashdumps checked during the
run and after it exited: 0 reports. The autosave error popup seen in the first headed run
(`Attempting to save while dead`) was a separate bug, fixed in Task 48c
(`docs/task48c-autosave-while-dead.md`).

## Limitations / leftovers

- A client that connects after the script removed the captions gets the world, scoreboard and
  hint, but cannot show `GAME OVER` / `You Survived` because the server no longer has those HUD
  elements. Task 48's joiner scoreboard/hint path is unchanged.
- The filter only runs while the zombie game-over screen is active; a script blackout during
  normal play (cinematics, level fades) is drawn as before.
- `todos/findings.md` stays an untracked owner file; `main` is not pushed.
