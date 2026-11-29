# Grid runs (3–10 players)

The `Run N Players.bat` scripts are gone. Use `dist\Join server DEBUG.hta` and pick the client count (1-10) in its **Clients to start** panel; the grid is the same one these scripts used.

- `COLS=5`, `DECOR_W=20`, `DECOR_H=55`, `MARGIN=25`, first window at `(0,0)`.
- `STEP_X = width + 20 + 25`, `STEP_Y = height + 55 + 25`: `685x560` at 640x480, `845x680` at 800x600.
- Row 1 sits at `Y=0`, row 2 at `Y=STEP_Y`, so the lower row clears the upper window's title bar. A full 10-player row still needs roughly a 3400 px-wide desktop, which is what the selectable count is for.

Positions are passed as `vid_xpos` / `vid_ypos` and printed in the launcher's status box after a start. See [../../README.md](../../README.md) for the launcher, and [../README.md](../README.md) for what replaced which script.
