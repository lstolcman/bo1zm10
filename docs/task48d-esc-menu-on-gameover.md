# Bug - ESC does nothing on the zombie game-over scoreboard (fixed 2026-11-28)

Status: **DONE** (headless verified; owner confirmed the ESC/QUIT path, Task 48e).

## What happened

After a real zombie death the ESC pause menu worked until the scoreboard/intermission
appeared. From then on ESC did nothing: no RESUME, no SETTINGS, no QUIT, so the player could
not leave the game from the game-over screen without killing the process.

- Owner report: "once the player is dead by zombie, esc works (resume game, quit, etc).
  when the scoreboard shown, esc does not work".
- Headed check: `+map zombie_cod5_prototype`, at the scoreboard, SendInput ESC twice with the
  window focused. `build\run\t48d-esc\before-esc.png`, `after-esc-1.png`, `after-esc-2.png`
  were identical; no menu appeared.
- Headless check before the fix: `bo1_clientCommands "25000:togglemenu;35000:togglemenu"`
  logged `catchers 0 menu 0` for the first call (menu opened) and the menu was gone by the
  second call.

## Root cause

`CG_SP_DrawIntermission` (`src/cgame/cg_sp_hud.cpp`) calls `UI_CloseAll(localClientNum)` on
every frame of the game-over screen. `UI_CloseAll` runs `Menus_CloseAll` and
`UI_SetActiveMenu(localClientNum, UIMENU_NONE)`, so the `UIMENU_INGAME` menu opened by
`CL_ToggleMenu_f` (the ESC bind `togglemenu`) was closed again in the same or next frame.

Before the scoreboard the player is `pm_type 0`, `CG_SP_DrawIntermission` is not called, and
ESC works normally; that is why the bug appears exactly when the scoreboard/intermission
starts.

## Fix

`src/cgame/cg_sp_hud.cpp`, `CG_SP_DrawIntermission`: return early when
`UI_GetActiveMenu(localClientNum) == UIMENU_INGAME`. This skips `UI_CloseAll` and also stops
drawing the scoreboard/hint over the pause menu. When the menu closes (RESUME or a second
ESC), the next frame draws the game-over screen again. The first-frame hint latch runs before
the early return, so the hint timer is unaffected.

## Validation

Headless forced game over (`build\run\t48d-esc-hl`,
`bo1_gameover_force_at 15000`, `bo1_clientCommands "25000:togglemenu;35000:togglemenu"`,
shots 32/38/42/48 s):

| Check | Result |
|---|---|
| first `togglemenu` | `bo1_menu: toggle state 10 catchers 0 menu 0 allow 1` (opened) |
| `bo1_32000.jpg` | `RESUME CARNAGE` / `SETTINGS` / `RESTART LEVEL` / `QUIT` over the game-over world |
| second `togglemenu` | `catchers 10 menu 2` - the menu was **still open** 10 s later (before the fix it would already be closed) |
| `bo1_42000.jpg` / `bo1_48000.jpg` | menu closed again; scoreboard + `Press R to restart` return |
| exit / WerFault / crashdumps | 0 / none / 0 |

Evidence: `docs/shots/task48d-esc-menu.jpg`.

## Limitations

- The ESC menu does not set `cl_paused`; the server keeps simulating behind it, exactly as
  ESC already behaves during normal play in this port. On the game-over screen there is no
  live gameplay, so this only matters for the menu being usable.
- The normal `R` restart path and the Task 48b game-over drawing are unchanged; the early
  return only runs while `UIMENU_INGAME` is the active menu.
