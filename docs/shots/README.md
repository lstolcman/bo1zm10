# Task screenshots (iteration 2 evidence)

One JPG per task (or more where the task has several checkpoints) that proves
the task's success. The user asked for a visible JPEG confirmation with every
task, so the files live in the repo and are linked from `handoff.md` and
`PROGRESS.md`.

Naming: `task<N>-<what>.jpg` (e.g. `task5-4players.jpg`, `task9-pentagon.jpg`),
800x600 JPEG, small (a few hundred KB max).

Where they come from:

- headed runs: the engine's `screenshotJpeg <name>` (writes to
  `<rundir>\main\screenshots\`), copy the chosen one here;
- headless runs: `bo1_shots`, `bo1_clientCommands "...:+screenshotJpeg name"`,
  or a GSC probe `clientCommand("screenshotJpeg name")`;
- the working copy for quick review also goes to
  `C:\Users\Dell\AppData\Local\Temp\opencode\`.

A task is not done until its JPG(s) are committed and linked in the docs.
