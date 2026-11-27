# Round restart stall with a late joiner (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records a known defect found during testing and parked for later. It is **not**
> part of any task set. When running the project task list (`PLAN.md`, `PROGRESS.md`,
> `handoff.md`), skip `todos/`. Do not change the round flow, `task8_round`, `kbcoop_points`
> or the late-join code because of this file.
>
> Observed once on the headed listen-server + headed pure client path; not reproduced on the
> dedicated/headless path.
>
> Promote an item from here into a real task only after an explicit user decision.

Date: 2026-11-27

## Why this exists

While testing the client zombie animation fix, one round restart stalled after a late joiner.
The user asked to save the bug for later instead of chasing it in the same session.

## Current behavior / evidence

Host log (`%TEMP%\opencode\host-fix8\main\console_mp.log`), round-end transition:

```
task8_round arm t=414700
kbcoop_points init t=414700
```

No following `start_of_round` line. The server stayed in the round-end state
(playerState `pm=6`, round end) until the session was stopped.

Conditions at the time:

- headed host from `build\Release\BO1Zombies.exe`, `+devmap zombie_cod5_prototype`,
  `+set net_port 3094`, `bo1_expectedplayers 1`
- one headed pure client joined late (after the round had started)
- loopback, two `-HomePath` folders

## What to look at later

- `task8_round` arm path: does the round-end timer only advance for a living player, and a
  spectator-only client set leaves it idle?
- `kbcoop_points init` runs (so the round-end callback fired), but `start_of_round` never
  follows; check whether the late joiner's spectator state or the `pm=6` playerState blocks
  the restart gate.
- Existing Task 8 round/state code (`kbcoop` mod) and the `task8_round` dvar trace.

Not reproduced headless (`tools\launch.ps1 -Mode Join -Headless` with 4/6/8/10 players), so
the headed listen host + late join combination is part of the trigger.

## References

- `docs/bug-headed-join.md` (headed join fix from the same session)
- `docs/bug-client-zombie-anims.md` (client animation fix from the same session)
- `%TEMP%\opencode\host-fix8\main\console_mp.log`
