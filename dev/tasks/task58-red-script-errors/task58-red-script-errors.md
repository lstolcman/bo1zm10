# Task 58 - remove the per-down red `_gameskill.gsc:2201` script-runtime blocks

Status: DONE 2026-11-30 (option C; GSC-only)

## Scope

Remove the **per-down** red script-runtime block that appears in the host console
when a zombie puts a player into last stand:

```
******* script runtime error *******
cannot cast undefined to bool: (file 'maps/_gameskill.gsc', line 2201)
if ( !maps\_load_common::map_is_early_in_the_game() )
      *
Error: called from:
(file 'maps/_gameskill.gsc', line 2235)
 if ( self shouldShowCoverWarning() )
           *
Error: called from:
(file 'maps/_gameskill.gsc', line 1875)
  self redFlashingOverlay( overlay );
       *
Error: called from:
(file 'maps/_gameskill.gsc', line 1949)
  old_style_health_overlay();
  *
Error: started from:
(file 'maps/_utility.gsc', line 10153)
  self waittill( msg );
       *
Error: ************************************
```

The owner log has exactly one such block per downed player (9 players: 8
`bo1_death: ... enter last stand` lines plus one `player8downs` down). The call
chain is `old_style_health_overlay()` -> `redFlashingOverlay()` ->
`shouldShowCoverWarning()` -> `maps\_load_common::map_is_early_in_the_game()`,
which reads `level.early_level[level.script]`. Only a dev block sets that value,
so outside `mapkit` it is undefined and `if ( !<undefined> )` throws.

**In scope:** the 9 `_gameskill.gsc:2201` blocks per run (one per down, 2-3 test
players in this item). **Out of scope:** the ~351 `_zombiemode.gsc` stats /
leaderboard blocks (`Stats not implemented in BO1 Black.`, `setdstat: Could not
find member name zombie_*`, etc.). Those stay untouched and are not filtered.

Log filtering (`Select-String -NotMatch ...`) is **not** a fix and is not
acceptable. The running server must stop throwing.

Reference note (read-only, not edited):
`todos/bugs/red-script-errors-when-zombie-hits-player.md`.

## Conditions

- Dedicated host on `zombie_cod5_prototype` (Nacht der Untoten), headed clients
  at 640x480, one Windows machine.
- 2-3 real headed clients, `bo1_expectedplayers` equal to the client count, and
  `bo1_join_freeze_ms 120000` only if the short window cannot form one round.
- `/god` is **OFF** for the down test. The players are idle so zombies can hit
  them; the down itself is the trigger and must still happen after the fix.
- Mods on the host search path: `kbcoop task8shots` (the normal Task 8 shape).
- Build: Release `dist\game` rebuilt from the current HEAD with
  `dist\_COMPILE_RELEASE.bat`, so the staged `mods\` matches the repo.

## Reproduction plan

1. Rebuild/stage with `dist\_COMPILE_RELEASE.bat`; record the exe SHA256 and
   `version.txt`.
2. HTA smoke: `dist\Server Host.hta` (Dedicated ticked, `zombie_cod5_prototype`,
   640x480) plus one real client from `dist\Server Join.hta`. Both must boot and
   the client must reach the world.
3. Control run on unmodified HEAD: headed dedicated host + 3 clients, expected
   3, run long enough for zombies to down every player. Count
   `_gameskill.gsc', line 2201` blocks and the `bo1_death: ... enter last stand`
   lines they follow.
4. Apply option C from the note: `level.enable_cover_warning = false;` in
   `mods/task8shots/maps/task8shots/_shots.gsc` `main_start()` (the
   `_zombiemode_ffotd::main_start` hook that runs at the top of
   `_zombiemode::main`, before `_gameskill` overlays), with a comment naming
   `shouldShowCoverWarning` / `level.early_level[level.script]`. Stage the mod
   (`xcopy mods\task8shots -> dist\game\mods\task8shots`) and rerun the same
   scenario.
5. If option C does not remove the blocks (measured, not guessed), fall back to
   option B: a mod-owned `maps/_gameskill.gsc` override following the
   `mods/hitmarker/maps/_zombiemode_ffotd.gsc` pattern. The retail script must
   first be found (fastfile extraction) or shown not to exist anywhere on the
   machine. A partial `_gameskill.gsc` that changes game behavior is not
   acceptable.
6. Confirm the normal cover-warning path is not needed for gameplay (the flag
   only disables a dev warning), the round continues, and the `_zombiemode.gsc`
   stats blocks are unchanged (still present, out of scope).

## Acceptance criteria

- Control run: N test players downed -> N (or N-1 if one is revived before the
  overlay) `_gameskill.gsc:2201` blocks, each following a `bo1_death: ... enter
  last stand` line (the owner's 9-player run had 9).
- Fixed run: **0** `_gameskill.gsc:2201` blocks, with the same downs still
  recorded (`bo1_death` count not suppressed), round continuing, no
  `Com_ERROR`, no assert, no crash folder.
- `_zombiemode.gsc` stats blocks remain present and unchanged (out of scope).
- Exact before/after counts, log paths, exe hash and `version.txt` recorded in
  `docs/task58-red-script-errors.md`.

## Why the text is red / why it is non-fatal (verified source)

- `src/qcommon/common.cpp:574-590` - `Com_PrintError` prefixes `^1` (red) and
  calls `Com_PrintMessage(channel, dest, 3)`.
- `src/qcommon/common.cpp:420-501` - `Com_PrintMessage` prints when
  `!v6 || error == 2 || error == 3`; `v6` is only true for `channel >= 31` that
  is hidden, so `error == 3` bypasses the channel filters. Lines 497-498 append
  the same text to `console_mp.log`.
- `src/clientscript/cscr_parser.cpp:2098` - `RuntimeErrorInternal` calls
  `Com_PrintError`, so every block gets the red `^1`.
- `src/clientscript/cscr_parser.cpp:2030-2034` - `Scr_IgnoreErrors(inst) &&
  inst != SCRIPTINSTANCE_CLIENT` clears `abort_on_error`, so the server script
  instance only prints the block instead of `Com_Error`; the round continues.
  A Release build (`developer 0`) prints the same blocks.

## Files (expected)

- this spec
- `mods/task8shots/maps/task8shots/_shots.gsc` (option C; option B adds a
  `maps/_gameskill.gsc` override instead)
- `docs/task58-red-script-errors.md` (result + evidence)
- `dev/tasks/README.md` (one row, section B, after completion)
- `handoff.md`, `PROGRESS.md` (current-state bullet / dated section)
- tracked evidence only if a useful JPG exists

## Commit

Exactly one commit on `main` (not pushed), subject `task58: ...` <= 72 chars,
body per `AGENTS.md` (What happened / Conditions / Root cause / Fix /
Validation / Files/evidence / Limitations). No WIP commits.

---

## Result / detailed summary

DONE 2026-11-30. Option C was sufficient: `level.enable_cover_warning = false;`
in `mods/task8shots/maps/task8shots/_shots.gsc` `main_start()` (plus the
evidence line `task8_cover_warning off t=0`) removed the per-down
`maps/_gameskill.gsc:2201` blocks. Option B was not needed and no
`_gameskill.gsc` override was created.

**Build.** Release rebuilt with `dist\_COMPILE_RELEASE.bat`; `dist\game`
`BO1Zombies.exe` SHA256
`BE29353315D5B587B1F8D38F85280218EACF621FA75B63DCAA6E756B03E3924B`,
`version.txt` `79e0fb8a9711eacca96c97f4952548bd76677dd2-dirty`. HTA smoke on
the real `dist\Server Host.hta` / `dist\Server Join.hta` booted and connected;
the client reached `h=100 ss=playing` at the join-window expiry.

**Control (`build\run\t58-control`, unmodified HEAD):** 3 headed clients,
`start_of_round rn=1 n=3`; all three players downed; **3**
`_gameskill.gsc:2201` blocks (host log lines 14288, 14339, 14381), 2
`bo1_death` lines plus `player3downs`, 120 `script runtime error` lines, 552
`_zombiemode.gsc` references, 0 `Com_ERROR`.

**Fix (`build\run\t58-fix-c`, `build\run\t58-fix-d`):** same three downs,
**0** `:2201` blocks, 117 `script runtime error` lines (exactly 3 fewer), 1
`_gameskill.gsc` reference (a `Redundant asset` load line), 552
`_zombiemode.gsc` references (unchanged, out of scope), 0 `Com_ERROR`, no
crash. The red last-stand overlay still appears and the round ends normally at
`GAME OVER / You Survived 1 Round`; JPGs
`docs/shots/task58-laststand-c1.jpg` and
`docs/shots/task58-gameover-c3.jpg`.

Full evidence and the red/non-fatal source citations:
`docs/task58-red-script-errors.md`; host logs
`build\run\task58-before.log`, `build\run\task58-after.log` and
`%TEMP%\opencode\task58-*-host.log`. Limitations: tested on
`zombie_cod5_prototype` 3p only; the fix requires `task8shots` on `fs_mods`
(default launchers); the `_zombiemode.gsc` stats blocks remain by scope.
