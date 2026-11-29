# Task 56 - late-join mode: spectate until next round or spawn immediately

Status: TO BE STARTED

## Goal

The owner wants a run-time option (a dvar passed on the `.exe` command line)
that chooses what happens when a player joins a zombie game already in progress:

1. **wait / spectate** - the current kbcoop behavior: the joiner spectates the
   team and spawns at the end of the round.
2. **immediate** - the joiner respawns (spawns) immediately and plays the
   current round.

## Files

- `mods/kbcoop/maps/kbcoop/_kbcoop.gsc` (`spawn_client`,
  `respawn_late_joiners`, points/freeze helpers)
- `mods/README.md` (kbcoop dvar table)
- `dist/README.md`, `dist/Join.bat`, `dist/Server Join.hta` (document/expose the
  dvar; keep the launchers working)
- `docs/task56-late-join-mode.md`
- `PROGRESS.md`, `handoff.md`, this task file

## Implementation

1. New dvar `bo1_late_join_mode` (default **0**):
   - `0` = wait: current `spawnSpectator()` path; respawn at the next round end
     (`respawn_between_rounds`).
   - `1` = immediate: after `kbcoop_apply_join_points` /
     `kbcoop_track_points`, spawn the player playing right away instead of
     spectator. Use the existing `level.spawnPlayer` / `maps\_zombiemode::spawnPlayer`
     path (the same function `respawn_between_rounds` calls), place at a valid
     `initial_spawn_points` / `player_respawn_point` near the team, set
     `spectator_respawn`, unfreeze (`FreezeControls(false)` after
     `spawned_player`), and ensure the player is not killed by the retail
     anti-body-stack tracker (the `task8_no_intersection_kill` >4 override
     covers 5-10 players; for 2-4 players place the joiner away from the others
     or briefly `EnableInvulnerability` until the bodies separate).
2. Keep mode 0 exactly as today. Log `kbcoop_join_mode t= n= mode= path=` on
   every late connect.
3. Do not change the normal first-spawn path.
4. The dvar is passed on the command line (`+set bo1_late_join_mode 1`), no
   menu required; document it in the dist launchers' comments/README.

## Test (headed, 10 players, dedicated server, 640x480)

Harness: `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\t54-headed10p.ps1`
(one dedicated server + N headed 640x480 clients, per-process logs and JPGs).

Run **A - mode 0 (wait)** and **B - mode 1 (immediate)** with the same shape:

```
-Tag t56-a -Players 2 -DurationSec 40 `
-HostExtra "+set bo1_late_join_mode 0 +set bo1_expectedplayers 2 +set bo1_join_freeze_ms 5000 +set task8_final 0 +set task8_invuln 0"
```

After the round starts, launch a 3rd client that connects mid-round
(`+connect 127.0.0.1:3074`, `name Player 3`). For mode 1 the same run with
`+set bo1_late_join_mode 1`.

Expected:
- A: Player 3 `kbcoop_join ... ss=spectator`, no mid-round spawn, spawns after
  the round ends.
- B: Player 3 `ss=playing` within a few seconds, `task8_probe` shows Player 3
  with a growing `d=`/`m=` when a key is held, health 100, no `bo1_death` /
  tracker down.
- Both: no `Com_ERROR`, no `script runtime error`, host and clients exit
  normally.

Capture the logs and at least one JPG per mode (spectator `SPECTATING` text in
A, Player 3 in the world in B).

## Commit

One commit on `main` (stage only your files; the working tree has owner WIP).
Subject `task56: late-join spectate/immediate mode dvar`. Detailed body per
`AGENTS.md`.
