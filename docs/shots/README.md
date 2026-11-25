# Task screenshots (iteration 2 evidence)

One JPG per task (or more where the task has several checkpoints) that proves
the task's success. The user asked for a visible JPEG confirmation with every
task, so the files live in the repo and are linked from `handoff.md` and
`PROGRESS.md`.

Naming: `task<N>-<what>.jpg` (e.g., `task5-4players-nacht.jpg`,
`task9-pentagon.jpg`), 800x600 JPEG, small (a few hundred KB max).

Where they come from:

- headed runs: the engine's `screenshotJpeg <name>` (writes to
  `<rundir>\main\screenshots\`), copy the chosen one here;
- headless runs: `bo1_shots`, `bo1_clientCommands "...:+screenshotJpeg name"`,
  or a GSC probe `clientCommand("screenshotJpeg name")`;
- the working copy for quick review also goes to
  `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\`.

A task is not done until its JPG(s) are committed and linked in the docs.

## Committed shots

| file | task | shows |
|---|---|---|
| `task4-2players-nacht.jpg` | 4 (DONE 2026-11-25) | 2 players on Nacht: Player 2 in the doorway with the green name tag, Player 1's pistol + HUD (500 points, 8/24); level 34.4 s. |
| `task5-4players-nacht.jpg` | 5 (DONE 2026-11-25) | 4 players on Nacht: Player 2 (left), Player 4 (centre-right) and Player 3 (right) with green name tags; the visible Player 1 stands away from the group after the 180.0 degree turn; level 36.75 s. |
| `task5-4players-scoreboard.jpg` | 5 (DONE 2026-11-25) | The zombie scoreboard with Player 1 / Player 2 / Player 3 / Player 4, 500 points each, 0 kills, 0 headshots; level 42.75 s. |
