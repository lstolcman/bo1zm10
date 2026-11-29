# Dev join scripts — the launchers that replaced them

The `.bat` wrappers that used to live here are gone. `dist\Join server DEBUG.hta` replaced all of them:

| Old script | Now |
|---|---|
| `Run All Clients.bat` (10 clients, 25 px gap) | `Join server DEBUG.hta`, pick `10` clients |
| `grid_runs\Run N Players.bat`, `Run.bat N` | `Join server DEBUG.hta`, pick `N` clients |
| `Join Player 1.bat` … `Join Player 10.bat` | the same window; the client count decides how many start |
| `Host 1 Player.bat` … `Host 10 Players.bat` | `dist\Server Host.hta`, **Minimum players** box |
| `Join Ryzen.bat` | `dist\Server Join.hta`, host IP `192.168.1.21`, port `3074`, your name |

The grid is unchanged: `COLS=5`, `DECOR_W=20`, `DECOR_H=55`, `MARGIN=25`, so `STEP_X=685` and `STEP_Y=560` for 640x480 and `845x680` at 800x600, with the first window at `(0,0)`. Positions are passed to the game as `vid_xpos` / `vid_ypos` (`src/gfx_d3d/r_init.cpp:1149-1150`). The launcher prints every position it starts into its status box, so the old tables are not needed.

One thing the scripts could do and the launcher does not: put a *single* client at an arbitrary position. `Server Join.hta` starts its window at `(0,0)`; for anything else, change `vid_xpos` / `vid_ypos` in `Server Join.hta` or use the DEBUG launcher's grid.

Details and the full argument list: [../README.md](../README.md).
