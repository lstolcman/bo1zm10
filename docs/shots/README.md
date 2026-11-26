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
| `task9-zombie_cod5_prototype.jpg` | 9 (DONE 2026-11-26) | Nacht der Untoten with 10 players: all ten Tab rows (User 1 + Player 2-10, 3000 points) over the spawn room. |
| `task9-zombie_cod5_asylum.jpg` | 9 (DONE 2026-11-26) | Verrueckt with 10 players: all ten Tab rows (Player 1-10, 3000 points) over the asylum interior. |
| `task9-zombie_cod5_sumpf.jpg` | 9 (DONE 2026-11-26) | Shi No Numa with 10 players: all ten Tab rows over the swamp hut, several player models visible. |
| `task9-zombie_cod5_factory.jpg` | 9 (DONE 2026-11-26) | Der Riese with 10 players: all ten Tab rows over the mainframe room, several player models visible. |
| `task9-zombie_pentagon.jpg` | 9 (DONE 2026-11-26) | Five with 10 players: all ten Tab rows over the war room. |
| `task9-zombie_theater.jpg` | 9 (DONE 2026-11-26) | Kino der Toten with 10 players: all ten Tab rows over the theater lobby. |
| `task9-zombie_moon.jpg` | 9 (DONE 2026-11-26) | Moon with 10 players: all ten Tab rows over the lunar receiving area; known non-fatal pure-client anim asserts. |
| `task9-zombie_cosmodrome.jpg` | 9 (DONE 2026-11-26) | Ascension with 10 players: all ten Tab rows over the cosmodrome floor, several player models visible. |
| `task9-zombie_coast.jpg` | 9 (DONE 2026-11-26) | Call of the Dead with 10 players: all ten Tab rows over the snowy exterior, several player models visible. |
| `task9-zombie_temple.jpg` | 9 (DONE 2026-11-26) | Shangri-La with 10 players: all ten Tab rows over the temple steps. |
| `task9-zombietron.jpg` | 9 (DONE 2026-11-26) | Dead Ops Arcade (zombietron): top-down arena and the four corner arcade HUD panels; this zone does not run a normal zombie round/scoreboard. |
| `task13-6p-scoreboard.jpg` | 13 (DONE 2026-11-26) | 6-player Tab scoreboard at 800x600: Player 1-6, Player 1 3100/1/1 (scripted headshot), the rest 3000/0/0; four-colour repeat, no clipping. |
| `task13-8p-scoreboard.jpg` | 13 (DONE 2026-11-26) | 8-player Tab scoreboard at 800x600: Player 1-8, Player 1 3100/1/1, the rest 3000/0/0; no clipping. |
| `task13-10p-scoreboard.jpg` | 13 (DONE 2026-11-26) | 10-player Tab scoreboard at 800x600: Player 1-10, Player 1 3100/1/1, the rest 3000/0/0; Player 10 just above the backdrop's bottom edge, no clipping. |
| `task13-10p-scaling.jpg` | 13 (DONE 2026-11-26) | 10-player round 6 at the 24-live cap: all 10 Tab rows plus the zinfo counter **24 zombies alive / 88 left this round**, a zombie in the foreground. |
