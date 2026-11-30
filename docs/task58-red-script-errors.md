# Task 58 - remove the per-down `_gameskill.gsc:2201` red script-runtime blocks

Status: DONE 2026-11-30. GSC-only (option C); one commit on `main`, not pushed.

## What happened

When a zombie put a player into last stand, the host console printed one red
`******* script runtime error *******` block per downed player. The owner's
9-client run on `zombie_cod5_prototype` had **9** of these blocks: 8 directly
after a `bo1_death: ... enter last stand` line and the ninth after
`dvar set player8downs 1` (the engine did not write a `bo1_death` line for that
one down either). The block and the call chain were:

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

`old_style_health_overlay()` runs on the last-stand health-overlay thread, so
this was one block per down, not one per damage tick. The other 351 blocks in
the owner log are the `_zombiemode.gsc` stats/leaderboard errors
(`Stats not implemented in BO1 Black.`, `setdstat: Could not find member name
zombie_*`, ...); they are **out of scope** and were not touched.

Reference note (read-only, not edited):
`todos/bugs/red-script-errors-when-zombie-hits-player.md`.

## Root cause

Retail `maps/_gameskill.gsc` `shouldShowCoverWarning()` (called from
`redFlashingOverlay()` at line 1875) reaches
`maps\_load_common::map_is_early_in_the_game()` at line 2201. That function
reads `level.early_level[level.script]`; only a developer block sets that array.
Outside `mapkit` the value is undefined, so `if ( !<undefined> )` throws
`cannot cast undefined to bool`.

The same flag is already used by the mapkit empty layout:
`mods/mapkit/maps/mapkit/mapkit_main.gsc:13-14`:

```
// _gameskill shouldShowCoverWarning reads level.early_level[level.script], set only by a dev block (undefined here)
level.enable_cover_warning = false;
```

The red screen flash during the down is the game's own
`redFlashingOverlay()`/last-stand visual, not the error text. The error is
thrown from the same health-overlay thread, which is why the two appear
together.

## Why the text is red

- `src/qcommon/common.cpp:574-590` - `Com_PrintError` prefixes `^1` (the
  engine's red colour code) and calls `Com_PrintMessage(channel, dest, 3)`.
- `src/qcommon/common.cpp:420-501` - `Com_PrintMessage` prints when
  `!v6 || error == 2 || error == 3`; `v6` is only true for `channel >= 31` that
  is hidden, so `error == 3` bypasses every channel filter. Lines 497-498
  append the same text to `console_mp.log`.
- `src/clientscript/cscr_parser.cpp:2098` - `RuntimeErrorInternal` calls
  `Com_PrintError`, so every block gets the red `^1`.

## Why it is non-fatal

- `src/clientscript/cscr_parser.cpp:2030-2034` - `Scr_IgnoreErrors(inst) &&
  inst != SCRIPTINSTANCE_CLIENT` clears `abort_on_error`, so the server script
  instance only prints the block instead of taking the `Com_Error` branch.
- `src/clientscript/cscr_debugger.cpp:5346-5349` - `Scr_IgnoreErrors` returns
  `gScrDebuggerGlob[inst].disableBreakpoints`; the non-client/server instance
  has breakpoints disabled (`cscr_debugger.cpp:3443` sets
  `disableBreakpoints = 1` for `inst != 0`).
- The Release control run below printed the same 3 blocks and the round
  continued to `GAME OVER / You Survived 1 Round`, so this is not a Debug-only
  effect.

## Fix (option C)

`mods/task8shots/maps/task8shots/_shots.gsc`, `main_start()`:

```
	// Task 58: _gameskill::shouldShowCoverWarning() (line 2235) calls
	// maps\_load_common::map_is_early_in_the_game() (line 2201), which reads
	// level.early_level[level.script]. Only a dev block sets that array, so outside
	// mapkit the value is undefined and the last-stand health overlay throws
	// "cannot cast undefined to bool" once per downed player. This dev flag is the
	// one mods/mapkit/maps/mapkit/mapkit_main.gsc:14 uses to skip the warning path.
	level.enable_cover_warning = false;
	SetDvar( "task8_cover_warning", "off t=" + GetTime() );
```

Why this placement is early enough: `mods/task8shots/maps/task8shots/_hooks.gsc`
registers `main_start` on both `zombie_pentagon_ffotd::main_start` and
`_zombiemode_ffotd::main_start`. `_zombiemode.gsc` threads
`_zombiemode_ffotd::main_start` at the top of `main()`, and
`maps\_modstack::run` starts each hook as a level thread that runs immediately
up to its first wait. The flag is therefore set in the same frame as the zombie
game's main, long before the first last-stand overlay. The fix run logs
`task8_cover_warning "off t=0"` at level start.

The flag only skips the campaign "get to cover" warning element. The red
damage/last-stand overlay itself is unaffected: the fixed run's
`docs/shots/task58-laststand-c1.jpg` still shows the red full-screen
overlay and the last-stand pistol, and all three players still went down
(`task8_hurt ... h 100 -> 40`, then `h 40 -> 2`, plus `playerNdowns 1`).

Option B (a mod-owned `maps/_gameskill.gsc` override) was **not needed** and
was not created. Before deciding that, the machine was searched for an
extracted T5 script: the only `_gameskill.gsc` outside the retail fastfiles is
`C:\dev\projects\github\gsc-tool\test\data\raw\iw5\maps\_gameskill.gsc`, which
is IW5/MW3 test data, not T5. No copy exists in `pluto_t5_full_game`,
`Call of Duty - Black Ops PC Server`, `C:\dev`, `C:\Users`,
`C:\LanPartyGames` or the repo. A raw-string search of
`common_zombie.ff`, `common_zombie_patch.ff` and `patch.ff` found none of
`enable_cover_warning`, `shouldShowCoverWarning`, `early_level` or
`map_is_early_in_the_game` (the fastfile name tables are not plain text).

## Validation

### Build and stage

- `dist\_COMPILE_RELEASE.bat` from an x86 VS 2022 prompt, with
  `C:\dev\software\git\cmd` on `PATH` (the batch uses `git` for `version.txt`).
- `dist\game\BO1Zombies.exe` SHA256:
  `BE29353315D5B587B1F8D38F85280218EACF621FA75B63DCAA6E756B03E3924B`
- `dist\game\version.txt`:
  `build date: 2026-11-30T01:53:04.5+00:00`,
  `build hash: 79e0fb8a9711eacca96c97f4952548bd76677dd2-dirty`,
  `build type: release`.
- The fix is GSC only; after editing it, `mods\task8shots` was copied into
  `dist\game\mods\task8shots`, so the control and fixed runs used the same
  exe.

### HTA smoke (`build\run\t58-hta`)

- `dist\Server Host.hta` (Dedicated ticked, `zombie_cod5_prototype`, 640x480):
  host booted and logged `Server: zombie_cod5_prototype`.
- `dist\Server Join.hta`: client connected
  (`Going from CS_CONNECTED to CS_CLIENTLOADING for Ryzen3600`,
  `CL_InitCGame: 6.38 seconds`) and reached the world at the end of the
  one-player join window:
  `dvar set task8_hurt t=140800 alive Ryzen3600 e=1 0 -> 1 h=100 ss=playing`.
- The smoke helper waited for `CS_CLIENTLOADING -> CS_ACTIVE`, which this gated
  join never logs; the `h=100 ss=playing` line is the world-entry evidence.
  This is a harness expectation issue, not a launcher failure.

### Control run (unmodified HEAD, `build\run\t58-control`)

3 headed clients, `bo1_expectedplayers 3`, `bo1_join_freeze_ms 120000`,
`kbcoop task8shots`, `/god` OFF, `start_of_round t=39050 rn=1 n=3
unfrozen=3 invuln_off=3`.

```
bo1_death: time 103700 enter last stand client 1 mod 7 damage 60 health -20
dvar set player1downs 1
... block at host log line 14288 ...
bo1_death: time 107850 enter last stand client 2 mod 7 damage 60 health -20
dvar set player2downs 1
... block at host log line 14339 ...
dvar set task8_hurt t=116300 hurt Player 3 e=3 h 100 -> 40 alive=1 ss=playing
dvar set player3downs 1
dvar set task8_hurt t=117550 hurt Player 3 e=3 h 40 -> 1 alive=1 ss=playing
... block at host log line 14381 (no bo1_death line for Player 3, same as the owner's ninth down) ...
```

Counts: **3** `_gameskill.gsc', line 2201` blocks, 3 players downed
(`task8_hurt` 6 health-drop lines: 3 x `100 -> 40`, 3 x `40 -> 2`), 2
`bo1_death` lines, 120 `script runtime error` lines, 552 `_zombiemode.gsc`
references, 0 `Com_ERROR`, 0 assert.

### Fixed run (`build\run\t58-fix-c` and `build\run\t58-fix-d`)

- `task8_cover_warning "off t=0"` (fix-d host log line 13346).
- `start_of_round t=39000 rn=1 n=3 unfrozen=3 invuln_off=3`.
- Same downs: Player 3 `h 100 -> 40` at 97550 and `h 40 -> 2` at 97800
  (`player3downs`), Player 1 `h 100 -> 40` at 104050 and `h 40 -> 2` at 105050
  (`player1downs`), Player 2 `h 100 -> 40` at 109300 and `h 40 -> 2` at 110800
  (`player2downs`). Two `bo1_death` lines (client 3 at 97650, client 1 at
  104950); Player 2's down has no engine `bo1_death` line, the same pattern as
  the owner run.
- **0** `_gameskill.gsc', line 2201` blocks in both `t58-fix-c` and
  `t58-fix-d`.
- `script runtime error` 117 (3 fewer than the control), `maps/_gameskill.gsc`
  references 1 (a `Redundant asset: 'rawfile','maps/_gameskill.gsc'` load
  line, not a runtime error), `_zombiemode.gsc` references 552 (unchanged),
  0 `Com_ERROR`, 0 assert, no crash folder or `.dmp`.
- The round reached the normal game-over screen:
  `BO1_MUSIC ... mus_zombie_game_over`; `docs/shots/task58-gameover-c3.jpg`
  shows `GAME OVER / You Survived 1 Round` and `Downs 1` for each of the three
  players.
- `docs/shots/task58-laststand-c1.jpg` shows the red last-stand overlay
  and pistol; the visual down overlay is unchanged.

### Stats blocks unchanged (out of scope)

In all three accepted logs the `_zombiemode.gsc` stats path has exactly the
same counts: 552 file references, 66 `Stats not implemented in BO1 Black.`,
66 `setdstat: Could not find member name`, 189
`nazizombies_set_new_zombie_stats`/`wait 0.1` references. The owner's 9-player
log had 99 + 99 of the two stat messages (11 stat members x 9 players) inside
its 351-block stats total; the fix does not touch that code.

## Files and evidence

- Fix: `mods/task8shots/maps/task8shots/_shots.gsc`.
- Doc: this file; spec `dev/tasks/task58-red-script-errors/task58-red-script-errors.md`.
- Host logs: `build\run\task58-before.log` (control),
  `build\run\task58-after.log` (fix-d), copies
  `%TEMP%\opencode\task58-before-host.log`,
  `%TEMP%\opencode\task58-after-host.log`; run folders
  `build\run\t58-control`, `build\run\t58-fix-c`, `build\run\t58-fix-d`,
  `build\run\t58-hta`.
- Client logs: `%TEMP%\opencode\t58-control-c{1,2,3}.log`,
  `t58-fix-d-c{1,2,3}.log`.
- JPGs: `docs/shots/task58-laststand-c1.jpg`,
  `docs/shots/task58-gameover-c3.jpg`.
- HTA smoke: `build\run\t58-hta\host-new.log`,
  `build\run\t58-hta\client-new.log`.

## Limitations

- Only `zombie_cod5_prototype` with 3 headed clients was rerun on this build;
  the owner's 9-client scenario was not repeated (the control already matches
  its 1-block-per-down pattern exactly).
- The fix lives in `task8shots`, which the default `dist` launchers put on
  `fs_mods`. A mod stack without `task8shots` would still run the retail
  `_gameskill` path and print the block; moving the flag to `mods/_stack` is a
  possible follow-up if non-task8shots stacks must be covered.
- The `_zombiemode.gsc` stats/leaderboard blocks remain (66 per 3-player run,
  351 in the owner's 9-player run); they are a separate task.
- `CS_ACTIVE` is not logged for the HTA one-client gated join; world entry is
  proven by the `h=100 ss=playing` spawn line.
- `task8_cover_warning` is written once at level start (`t=0`), not per round;
  it is evidence that the hook ran.
