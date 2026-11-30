# Task 57 - verify the 10-player spawn-stack report on `zombie_cod5_prototype`

Status: DONE 2026-11-30 (verification-only, no code change)

## Scope

Verify, on the current `main` HEAD, the owner's 2026-11-29 report that a
10-player game on `zombie_cod5_prototype` (Nacht der Untoten) "spawns near one
spawn point", sometimes leaves bodies stuck, and shows a body clipped/embedded at
the stairs (`dev/bugs/stacked too many players.png`).

This is a **verification-first** item. Task 54 (`72fa1d1`) replaced the placement
with balanced `3/3/2/2` plus a 32-unit grounded ring, and the 2026-11-29 10p
round-2 fix removed the retail anti-stack kill for >4 players. If those changes
already cover the report on two clean 10-player headed runs, this task records
the finding as verification-only (no code change). Code is changed only if the
symptom still reproduces with evidence, and then only for the real cause.

Reference note (historical, read-only, not edited):
`todos/bugs/spawn-stack-prototype-10p.md`.

## Conditions

- Dedicated server, 10 headed clients, 640x480, ultra-low settings, one Windows
  machine. Map `zombie_cod5_prototype`. Normal play: `task8_final 0`,
  `task8_invuln 0` (no god mode; `/god` OFF for the movement/stuck check).
- `+set bo1_expectedplayers 10` and `bo1_join_freeze_ms 120000` so the group
  forms one round. `sv_maxclients 11` only if the known pre-existing
  `getplayers()` off-by-one hides the tenth client (a separate queued item).
- Two independent runs (the owner says "sometimes"). Each run covers the initial
  `task8_spawn` placement; at least one also covers the round-end / round-2
  respawn path through the retail `player_respawn_point` / `spectator_respawn`
  route (forced with `mods/task11ded` `task11_kill_zombies 1` and a mid-round
  late joiner, or by letting a round end), recording which path each run used.
- Real launchers must work: `dist\Server Host.hta` (dedicated, 640x480, map
  `zombie_cod5_prototype`, minimum players 10) and `dist\Server Join.hta` (one
  client). HTA logs: `Documents\BO1ZombiesServer` (host) and
  `Documents\BO1Zombies` (client).

## Reproduction / verification plan

1. Rebuild Release with `dist\_COMPILE_RELEASE.bat` from an x86 VS 2022
   developer prompt; `dist\game` must hold the new Release exe + `mods\`.
   Record the exe hash and `version.txt`.
2. HTA smoke: launch a real dedicated host from `dist\Server Host.hta` and one
   real client from `dist\Server Join.hta`; verify both boot and the client
   connects; keep the launcher logs.
3. Retarget the `%TEMP%\opencode\t54-headed10p.ps1` model to `dist\game` and the
   current repo assets. Every process gets its own run directory, so each
   process writes its own `main\console_mp.log` and JPGs.
4. Run 1 and run 2: 10 headed clients, `-DurationSec` long enough for the round,
   `+set bo1_join_freeze_ms 120000`; capture `task8_points`, `task8_spawn`,
   `task8_spawnchk`, `task8_probe`/`task8_probe2` (`t=`, `d=`, `m=`, `h=`,
   `ss=`), `task8_round`, `task8_spawnwarn` (in solid / fallback), `bo1_death`,
   `task8_hurt`, client JPGs, and client `console_mp.log` connect state.
5. Round-2 run (one of the two, or an extra run kept as evidence): arm
   `mods/task11ded` (`task11_kill_zombies 1`, `bo1_late_join_mode 0`), let a
   mid-round late joiner arm the cleaner, record the round-end respawn
   (`start_of_round rn=2`), and check the second-round origins for several
   players on one `player_respawn_point` / a body in geometry.
6. Compare any run JPG with `dev/bugs/stacked too many players.png`.
7. If it reproduces: keep that run as the "before" evidence, diagnose the real
   cause (GSC-only fix in `mods/task8shots` preferred; engine only if the
   evidence points there), rerun to a clean accepted run.

## Acceptance criteria

Verification-only result is accepted when **two clean runs** show, in order:

- `task8_spawn ... counts=3/3/2/2` (the balanced Task 54 placement) and
  `fallbacks=` visible with the placement table,
- `task8_spawnchk ... below_z=none`,
- every placed player visible in `task8_probe`/`task8_probe2` with `h=100
  ss=playing` (ten bodies; the tenth may need `sv_maxclients 11` because of the
  known off-by-one - record that),
- `bo1_death 0` in the accepted run (and `task8_hurt` only the spawn-window
  `alive 0 -> 1` transitions, no `h 100 -> ...` damage lines),
- movement is provable: `task8_probe`/`task8_probe2` `d=`/`m=` grows after the
  round start (held `+forward` window), so nobody is frozen/stuck,
- 2-3 client JPGs (different clients, 640x480) of the spawn room, inspected
  against `dev/bugs/stacked too many players.png`: no body inside the floor or
  the stairs, no overlapping bodies at one point, readable name tags,
- round-2 path (when exercised): `start_of_round rn=2`, all players `h=100
  ss=playing`, no `mod 0 damage` / last-stand lines, origins recorded.

If a run reproduces the report, the acceptance run is the post-fix rerun pair,
and the reproduced run becomes the before evidence.

## Evidence paths

- Run directories: `build\run\task57-*` (git-ignored), per-client
  `main\console_mp.log` + `main\screenshots\*.jpg`.
- Host log copy: `%TEMP%\opencode\t57-*-host.log`; per-client copies
  `%TEMP%\opencode\t57-*-cN.log`; JPGs `%TEMP%\opencode\t57-*-cN-bo1_*.jpg`.
- HTA smoke: `Documents\BO1ZombiesServer\main\console_mp.log`,
  `Documents\BO1Zombies\main\console_mp.log`.
- Result write-up: `docs/task57-spawn-stack-prototype-10p.md`.
- Tracked JPGs (1-3): `docs/shots/task57-*.jpg`.

## Files

- this spec
- `docs/task57-spawn-stack-prototype-10p.md` (result + evidence)
- `docs/shots/task57-*.jpg` (1-3 tracked JPGs)
- `dev/tasks/README.md` (one row, section B, after completion)
- `handoff.md`, `PROGRESS.md` (current-state bullet / dated section)
- only if a real cause is found: `mods/task8shots/maps/task8shots/_shots.gsc`
  (+ `mods/README.md`)

## Commit

Exactly one commit on `main` (not pushed), subject `task57: ...` <= 72 chars,
body per `AGENTS.md` (What happened / Conditions / Root cause / Fix /
Validation / Files/evidence / Limitations). No WIP commits.

---

## Result / detailed summary

DONE 2026-11-30, verification-only: the report did **not** reproduce on HEAD
`4fb5b68`, so no spawner code was changed. One commit on `main` (not pushed).
Full write-up with the exact log lines: `docs/task57-spawn-stack-prototype-10p.md`.

**Build / launcher.** Release rebuilt with `dist\_COMPILE_RELEASE.bat`
(`dist\game` exe SHA256 `5B8F9270...30770C`, `version.txt` `4fb5b68-dirty`).
The real `dist\Server Host.hta` (dedicated, 640x480, Nacht, min players 10)
booted `Server: zombie_cod5_prototype` and `bo1_expectedplayers 10`; the real
`dist\Server Join.hta` client connected (`Going from CS_CONNECTED to
CS_CLIENTLOADING for Ryzen3600`, `CL_InitCGame: 6.41 seconds`) and reached the
world (`h=100 ss=playing`, score 500) after the one-client join window expired.

**Initial placement, two clean runs (`t57-a6`, `t57-a7`).** Both:
`task8_spawn ... counts=3/3/2/2 fallbacks=0` with ten distinct origins
(z=1.125); `task8_spawnchk ... below_z=none`; `start_of_round rn=1 n=10
unfrozen=10 invuln_off=10`; all ten `h=100 ss=playing` at t=52050 and t=98050;
`bo1_death 0`, `Timing out client 0`, `Com_ERROR 0`; all ten `d/m` grew
86.9-425.3 after a held W. JPG `t57-a6-c5-bo1_60000.jpg` shows four separate
bodies with readable tags. No pile, no stuck body, no below_z violation.

**Round-2 path (`t57-b2`).** 2 initial + 8 `task11ded` late joiners (mode 0):
`start_of_round t=97200 rn=2 n=10`; the t=98050 probes show ten distinct
grounded origins around the four structs, all `h=100 ss=playing`; 0
`mod 0 damage`; the later nine `bo1_death` are `mod 7` zombie downs at
136-155 s (normal combat, not a spawn stack). The 500-row score feed matches
the owner screenshot.

**Conclusion.** The owner's screenshot is consistent with the round-2 respawn
score feed plus a body at the stair wall, and the Task 54 ring can point a
first-person camera at a nearby wall for the first seconds; no current build
produced two bodies at one spawn origin or a body stuck in the floor/stairs.
Rejected controls: `t57-a5` (tenth client never loaded, no round) and `t57-b`
(initial client never connected) - pre-existing 10-client load flakiness.

**Limitations.** The tenth client is `h=0 alive=0` on the placement line while
still loading (h=100 at the first probe). `sv_maxclients 11` is required for
ten visible `getplayers()` entries (pre-existing off-by-one; HTA hardcodes 10).
The outward ring yaw gives some clients a dark wall close-up (cosmetic).
Accepted-run `script runtime error` 6-8 is the retail `_gameskill` class.

**Files.** Spec, `docs/task57-spawn-stack-prototype-10p.md`,
`docs/shots/task57-10p-spawn-c5.jpg`, `task57-10p-spawn-c1.jpg`,
`task57-round2-c2.jpg`, `dev/tasks/README.md`, `handoff.md`, `PROGRESS.md`.
No code change.
