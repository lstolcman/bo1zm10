# Bug - "Attempting to save while dead" error popup on a direct map start (fixed 2026-11-28)

Status: **DONE** (headless verified). One-file engine fix.

## What happened

Starting a zombie map directly (`+devmap zombie_cod5_prototype`, the headless/headed test
path) showed an error menu over the spawn:

```
Error
server script runtime error Attempting to save while dead
maps/_autosave.gsc(79)  SaveGame( "levelstart", &"AUTOSAVE_LEVELSTART", imagename, true );
```

with the console stack `throwing script exception: Attempting to save while dead`,
`Error: started from: (file 'maps/_autosave.gsc', line 37) wait(0.5)`.
Owner screenshots: `docs/shots/task48c-owner-error-1.png`,
`docs/shots/task48c-owner-error-2.png` (originals `dev/bugs/1.png`, `dev/bugs/2.png`). The same
map started from Zombies -> Online -> Private Match did not show it.

## Root cause

`G_f_savegame` (the `SaveGame` builtin, SP 0x007fad20 port in
`src/game_sp/g_scr_sp_players.cpp`) calls
`Scr_Error("Attempting to save while dead")` when `g_entities[0].health < 1`.

On the direct-map start the retail `_autosave.gsc` "levelstart" thread reaches `SaveGame`
while the local player has not spawned yet. The new diagnostic line proves it:

```
bo1_savegame: skipped 'levelstart' while the player is not alive (health 0, level.time 1800)
```

`level.time` is 1800 ms and health is 0; the player entity becomes alive a moment later.
From the front-end private-match path the autosave runs after the spawn, so health is
already >= 1 and the error never fires. `Scr_Error` opens `error_popmenu` with
`com_errorMessage`, which is the popup in the screenshots.

## Fix

`src/game_sp/g_scr_sp_players.cpp`, `G_f_savegame`: when `g_entities[0].health < 1`, log at
developer 16 and return instead of calling `Scr_Error`. The caller's GSC thread continues;
no error menu, no script exception. A save with a live player is unchanged.

The yellow `TECHNIQUE_BUILD_FLOAT_Z(1) ... using TECHNIQUE_NONE(255)` lines in the owner
screenshots are the developer console tail, shown only because the test run passed
`+set developer 1`; they are pre-existing runtime material warnings and are not part of this
bug. Headed evidence runs should not set `developer 1`.

## Validation

Headless `build\run\t48c-savefix` (`+devmap`, `developer 1`, shots 12/20/28 s, autoquit 32 s):

| Check | Result |
|---|---|
| `bo1_savegame: skipped 'levelstart' ... health 0, level.time 1800` | present (line 17023) |
| `Attempting to save`, `script runtime error`, `com_errorMessage` | absent |
| `bo1_12000.jpg` / `bo1_20000.jpg` / `bo1_28000.jpg` | normal spawn/game frames, no popup |
| exit code / WerFault / crashdumps | 0 / none / 0 |

## Limitations

- The level-start autosave is skipped on the early path (it could not run before the player
  existed). Later saves with a live player behave as before.
- This does not change the normal front-end private-match start, which already avoided the
  error.
