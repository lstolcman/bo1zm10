# Task 17 — match the overhead player-name colours to the Tab scoreboard

Status: **DONE (2026-11-26)**. Every zombie co-op client 0..9 now has one stable
colour, used by both its overhead name tag and its Tab scoreboard row. With the
default `cg_zombieClientColors 1` the ten clients have ten distinct colours (no
more `clientNum % 4` repeat); with `cg_zombieClientColors 0` both places use the
old `g_TeamColor_MyTeam` green (the literal-match option).

User request:

> "every player has green color name above the palyer model. however in 'stats'
> (tab) - each player has different color. pls can colors in stats be matched to
> color above head? it is easier to distinguish the player"

## Root cause

Two independent colour paths:

- **Overhead names:** `CG_DrawNames` (`src/cgame/cg_draw_names.cpp:169`) calls
  `CG_RelativeTeamColor(entnum, color, localClientNum)`. In zombie co-op every
  player is on the same team and the local client's team matches, so
  `CG_RelativeTeamColor` (`src/cgame/cg_drawtools.cpp`) always took the
  `cg_TeamColor_MyTeam` branch — one green for the whole team.
- **Tab rows:** `CG_ScoreBarZombieColor("cg_ScoresColor_Gamertag", clientNum,
  textColor)` (`src/cgame/cg_sp_hud.cpp`, the mini score board at `:323` and the
  full Tab row at `:909`) picked `cg_ScoresColor_Gamertag_<clientNum % 4>`, so
  clients 4-9 repeated the first four colours.

Nothing tied a client's overhead colour to its Tab row.

## Change

### Shared helper (`src/cgame/cg_drawtools.cpp/.h`)

```cpp
void CG_ZombieClientColorsRegister();   // cg_ScoresColor_Gamertag_0..9 + the toggle
bool CG_ZombieClientColorsEnabled();    // cg_zombieClientColors
void CG_ZombieClientColor(int clientNum, float *color); // one palette colour
void CG_ZombieClientColorsLogOnce();    // one line, tag 16, on the first Tab draw
```

`CG_ZombieClientColor` maps `clientNum` 0..9 to `cg_ScoresColor_Gamertag_<N>`
(register-if-missing, never overwrites a value a config already supplied). If a
dvar is missing or is not a colour/external-string, it falls back to the built-in
ten-colour table below, so 0..9 always have a defined colour. Clients outside
0..9 keep the old `clientNum % 4` cycle.

### Palette

| client | dvar | default (float) | 0-255 bytes | note |
|---|---|---|---|---|
| 0 | `cg_ScoresColor_Gamertag_0` | 1.000, 1.000, 1.000 | 255,255,255 | existing SP value, preserved |
| 1 | `cg_ScoresColor_Gamertag_1` | 0.486, 0.812, 0.933 | 123,207,237 | existing SP value, preserved |
| 2 | `cg_ScoresColor_Gamertag_2` | 0.965, 0.792, 0.314 | 246,201,80 | existing SP value, preserved |
| 3 | `cg_ScoresColor_Gamertag_3` | 0.514, 0.925, 0.533 | 131,235,135 | existing SP value, preserved |
| 4 | `cg_ScoresColor_Gamertag_4` | 0.000, 1.000, 1.000 | 0,255,255 | new, cyan |
| 5 | `cg_ScoresColor_Gamertag_5` | 1.000, 0.550, 0.000 | 255,140,0 | new, orange |
| 6 | `cg_ScoresColor_Gamertag_6` | 1.000, 0.300, 0.950 | 255,77,242 | new, magenta |
| 7 | `cg_ScoresColor_Gamertag_7` | 0.600, 1.000, 0.200 | 153,255,51 | new, lime |
| 8 | `cg_ScoresColor_Gamertag_8` | 1.000, 0.550, 0.750 | 255,140,191 | new, pink |
| 9 | `cg_ScoresColor_Gamertag_9` | 0.600, 0.450, 1.000 | 153,115,255 | new, lavender |

The first four are the retail SP zombie values set by
`Com_ExecStartupConfigs` (`src/qcommon/common.cpp:1634-1637`, white / pale blue /
gold / pale green); the change preserves them exactly and only adds `_4.._9`.
Clients 0..3 therefore still look exactly as they did before Task 17. The six new
hues avoid the enemy red-ish and zombie dark-red colours.

### Toggle

`cg_zombieClientColors` (bool, default **1**, saved):

- **1** — the per-client palette above is used by both the overhead name and the
  Tab row. This is the user's "easier to distinguish" option (plan option b).
- **0** — literal match (plan option a): both the overhead name and the Tab row
  use `g_TeamColor_MyTeam` (the old green, `102,179,102` in the evidence run).

### Call sites

- **`CG_RelativeTeamColor`** (`cg_drawtools.cpp`): only the normal my-team branch
  of a zombie game uses the palette. The spectator branch, the
  `teamIndicator == 3` alt-team branch, the enemy branches and the alpha
  save/restore are unchanged. With the toggle at 0 this branch is the old
  `cg_TeamColor_MyTeam` green.
- **`CG_ScoreBarZombieColor`** (`cg_sp_hud.cpp`): when
  `dvarName == "cg_ScoresColor_Gamertag"`, zombie mode is on and the client is
  0..9, it calls `CG_ZombieClientColor` (toggle 1) or `cg_TeamColor_MyTeam`
  (toggle 0). The `cg_ScoresColor_Player` row-bar path, the `arcademode` path,
  the `scorebar_zom_N` / `scorebar_zom_long_N` materials and the row layout are
  untouched. Clients outside 0..9 still use the `% 4` fallback.
- **One-time log** on the first Tab draw (not per frame, not per row), tag 16:

  ```
  bo1_clientcolors: cg_zombieClientColors=1 mode=per-client literal=(102,179,102) palette 0=(255,255,255) 1=(123,207,237) 2=(246,201,80) 3=(131,235,135) 4=(0,255,255) 5=(255,140,0) 6=(255,77,242) 7=(153,255,51) 8=(255,140,191) 9=(153,115,255)
  ```

  With the toggle at 0 the same line says `mode=literal-green`. The table is the
  live dvar value (0-255 bytes), not a hardcoded copy.

## Build

Incremental Win32 Release, exit code 0:

```
$env:UCRTContentRoot='C:\Program Files (x86)\Windows Kits\10\'
cmake --build build --config Release
```

`build\Release\BO1Zombies.exe` = **11,552,256 bytes**, 2026-11-26 15:46:59 (a
rebuild at 16:02:17 after adding explicit `__cdecl` to the new functions kept the
same size; that is the final binary). Build logs
`%TEMP%\opencode\t17-build-1.log` (and `t17-build-2.log`, `t17-build-3.log`). The
binary reports `BO1 f9461b0-dirty` because the task changes were uncommitted at
build time. Only `src/cgame/cg_drawtools.cpp/.h`, `src/cgame/cg_sp_hud.cpp` and
the new test mod changed. Commit: **`7e98695`**.

## Evidence runs

All runs: dedicated server + pure clients on `zombie_cod5_prototype` (Nacht),
round 1, Player 1 headed 800x600 at 30 fps, `fs_mods
kbcoop,task8shots,task13scale,zinfo,task17shots`, Task 13 runner (temp-only copy
`%TEMP%\opencode\task17-run.ps1`). The Tab shot is Task 13's `bo1_clientCommands`
schedule; the overhead shot is the new `task17shots` mod's schedule. No parallel
game runs. Each run's host and all clients exited 0; every run had zero
`Com_ERROR:`, `BO1_HEADLESS ASSERT`, `Timing out client`, `Exceeded limit`,
`BO1_SNAPFULL`, `BO1_FARENT` and zero `0xC0000005`; the only script errors were
the six known `_gameskill.gsc:573/578` lines.

### 10 players, palette (main evidence)

- `t17-10p-a`, 10/10 in-game, `start_of_round rn=1 n=10 unfrozen=10`
  (`t=56400`), `task13_round n=10 budget=19`.
- Tab shot: `build\run\t13-t17-10p-a-c1\main\screenshots\task17-10p-scoreboard.jpg`
  → **`docs/shots/task17-player-colors.jpg`**, 800x600, **131,792 B**, SHA-256
  `38390031AAB247B7D1445A4C24F8F4E1246C1C8683143EA37367A41984B84ED9`.
  Shows 10 rows with ten distinct colours (no 4-colour repeat), Task 19's Ping
  column at the right, Points 3000 on every row, and the unchanged Task 13
  layout. Ping values 24/43/38/46/22/29/42/16/31/36 ms.
- Overhead shot: same run, frame 2 of the same schedule →
  **`docs/shots/task17-overhead-colors.jpg`**, 800x600, **102,868 B**, SHA-256
  `182402EA19BE85DF89B757456DB75A8FFC3DC0A207321737B36FE530EEBF357D`.
  `task17_status ... found=1 clear=1 host=Player 1 target=Player 2
  target2=Player 3 distance=110 spot2=(-107.596,401.13,1.125)
  spot3=(-107.596,446.87,1.125)`: the test mod parked Player 2 and Player 3 on
  the open floor in front of Player 1, so the frame shows real overhead tags
  `Player 2` (pale blue) and `Player 3` (gold).
- The two frames are from the same 10-player run but are not the same frame (the
  Tab overlay covers the 3D view, so a simultaneous overhead+Tab shot is not
  possible). Player 2 and Player 3 are the same clients in both frames.
- Matching check: both places read the same helper/dvar. Pixel samples from the
  two JPGs (JPEG/alpha shifts them a few counts from the dvar bytes
  `123,207,237` and `246,201,80`):

  | player | Tab row brightest pixels | overhead brightest pixels |
  |---|---|---|
  | Player 2 | (135,199,224) at 101,268 | (131,206,229) at 303,269 |
  | Player 3 | (234,198,120) at 123,296 | (237,200,86) at 425,269 |

  The logged table is the authoritative RGB; the pixel samples show the rendered
  Tab text and the rendered overhead text are the same colour family, not two
  different palettes.

### 8 players

- `t17-8p-a`, 8/8, `start_of_round rn=1 n=8` (`t=47850`).
- Tab shot 800x600, **124,329 B** (`task17-8p-tab-1.jpg`), all 8 rows, distinct
  colours 0..7, Ping 21/33/45/40/17/45/46/42, no clipping.
- Overhead shot 800x600, **102,089 B**, Player 2 pale blue and Player 3 gold.

### 6 players

- `t17-6p-a`, 6/6, `start_of_round rn=1 n=6` (`t=38650`).
- Tab shot 800x600, **117,094 B**, all 6 rows, distinct colours 0..5, Ping
  21/29/11/44/42/35.
- Overhead shot 800x600, **98,994 B**, Player 2 pale blue and Player 3 gold.

### Toggle 0 — literal green

- `t17-6p-off-a`, 6/6, every client started with
  `+set cg_zombieClientColors 0`, `start_of_round rn=1 n=6`.
- Client log: `bo1_clientcolors: cg_zombieClientColors=0 mode=literal-green
  literal=(102,179,102) palette ...` (the palette is still registered, it is just
  not used).
- Tab shot **`docs/shots/task17-tab-green.jpg`**, 800x600, **114,971 B**,
  SHA-256 `85AF268032754B9728C69D997FE0239F0E65516549710647FE06D07EE6C8E3C7`:
  all six rows are the same green.
- Overhead shot **`docs/shots/task17-overhead-green.jpg`**, 800x600,
  **98,574 B**, SHA-256
  `9B6AB70AA5374CFD1F163176E0ECB9A9654A3E7C188D097C92933422B55762D8`:
  `Player 2` and `Player 3` are the same green as the rows.

### Failed final-binary 10p attempt (known load flake)

After the 16:02:17 rebuild (explicit `__cdecl` only, no behaviour change) a fresh
10p run `t17-final-10p` hit the known Task 16 client-load flake: Player 8 and
Player 10 stayed in `CS_CLIENTLOADING` (state 4), the server logged
`Timing out client #7(Player 8), state was 4` and
`Timing out client #9(Player 10), state was 4`, and round 1 started with 8/10.
The same binary then passed `t17-final-6p` (6/6, both shots, zero
`Com_ERROR`/assert/timeout). The committed 10p/8p evidence is from the clean
`t17-10p-a` / `t17-8p-a` runs above; this failed attempt is not used as evidence
and is not a Task 17 regression.

## What was not changed

- Spectator, `teamIndicator == 3` alt colours and enemy team colours: untouched
  code paths.
- The `cg_ScoresColor_Player` row-bar colour path and the four `scorebar_zom` /
  `scorebar_zom_long` materials: untouched.
- Task 13's layout, Task 19's Ping column and the server/network path: no
  change (the colours are cgame-only).
- Normal play does not load `task17shots`; it is inert unless `task17_overhead 1`.

## Files

- `src/cgame/cg_drawtools.cpp`, `src/cgame/cg_drawtools.h` — palette, helper,
  toggle registration, one-time log, `CG_RelativeTeamColor` hook.
- `src/cgame/cg_sp_hud.cpp` — `CG_ScoreBarZombieColor` hook, shared
  registration call, log call on the first Tab draw; the four old
  `cg_ScoresColor_Gamertag_0..3` registrations moved into the shared function.
- `mods/task17shots/maps/task17shots/_hooks.gsc` and `_task17shots.gsc` —
  test-only overhead-shot staging (inert without `task17_overhead 1`).
- `%TEMP%\opencode\task17-run.ps1` — temp-only runner (copy of the Task 13
  runner plus the `task17shots` mod, the per-client toggle and the shot wait).
- Logs: `%TEMP%\opencode\t17-{10p-a,8p-a,6p-a,6p-off-a}-{host,c1..cN}.log`,
  run summaries `t17-*-run.out.txt`; live copies under
  `build\run\t13-t17-*-host\main\console_mp.log` and `...-c1\main\console_mp.log`.

## Limitations

- The overhead close-up is a staged frame: a test mod teleports two players in
  front of Player 1 on the spawn-room floor. Without it a normal Nacht spawn does
  not put another player in Player 1's view, so a plain Tab frame cannot show an
  overhead tag at the same time.
- Ten colours is the practical limit of this palette: pale blue (1) vs cyan (4)
  and pale green (3) vs lime (7) are the closest pairs at 800x600; the test JPGs
  show them apart, but on a washed-out stream/screenshot they are the first
  pair to confuse.
- Clients 0..3 keep the retail SP defaults. A user config that changes
  `cg_ScoresColor_Gamertag_0..3` (or 4..9) still wins; the log prints the live
  values so a changed palette is visible.
- A valid but deliberately black dvar stays black (the helper only falls back
  when the dvar is missing or the wrong type). This preserves an intentional
  user choice.
- The overhead name alpha is the name tag's fade alpha and the Tab row alpha is
  the scoreboard alpha; the RGB is identical, the transparency is not.
- The six `_gameskill.gsc:573/578` script errors are the known Task 8/9 class and
  are not caused by this change.
- No Task 20 full rebuild and no Task 21 packaging work. Task 20/21 remain ON
  HOLD.
