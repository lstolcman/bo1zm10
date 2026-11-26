# Task 19 — ping column on the zombie Tab scoreboard

Status: **DONE (2026-11-26)**. The normal LAN/`devmap` zombie scoreboard now
shows a right-aligned `Ping` column as its last column, in milliseconds. The
name column shrank from `0.625` to `0.525`; Points, Kills and Headshots keep
their widths, values and colours. No server, network or online-table change was
needed: the existing `score.ping` field already reaches cgame.

## Change

File: `src/cgame/cg_sp_hud.cpp` only.

- `s_sbColumnsZombieSolo` (`:649`) is now 5 columns:

  | # | type | width | header | alignment |
  |---|---|---|---|---|
  | 0 | 0 name | `0.525f` | `""` | 0 |
  | 1 | 2 points | `0.125f` | `CGAME_SB_POINTS` | 1 |
  | 2 | 6 kills | `0.125f` | `CGAME_SB_KILLS` | 1 |
  | 3 | 11 headshots | `0.125f` | `CGAME_SB_HEADSHOTS` | 1 |
  | 4 | 3 ping | `0.1f` | `CGAME_SB_PING` | 2 |

  The widths sum to `1.0`. The type-3 ping case and right alignment already
  existed in `CG_SP_DrawClientScore`, so no new column type was added. The SP
  online table `s_sbColumnsZombieOnline` (`:652`) was not changed.
- `CG_SP_GetScoreboardInfo` (`:685`) returns `*numFields = 5` for the solo
  zombie path and still returns `8` for the `onlinegame`/`systemlink` table.
  It also logs one line when the table/count changes:
  `CG_SP scoreboard: 5 fields, zombie solo table, ping right`. The line is not
  per row or per frame.
- `CG_SP_DrawScoreboard_ListColumnHeaders` (`:756`) now honours alignment `2`
  for the header, so `Ping` sits over the right-aligned values. The
  Points/Kills/Headshots headers stay centred exactly as before.
- The ping column reserves 20 extra virtual units on its right (plus the
  existing 4 from `CG_SP_DrawListString`), in both the header and the row.
  Reason: the red zombie score bars behind the rows draw their own points
  (`3000`) at the right edge of the board. Without the inset, `Ping` and its
  values ran under that text. This is a ping-column-only inset; the other four
  columns are unchanged.

At the default `cg_scoreboardWidth 500`, the list is `482` virtual units wide:
name `253.05`, points/kills/headshots `60.25` each, ping `48.2`. At 800x600
the ping values end about 30 screen pixels before the column edge, clear of
the scorebar points. `Player 1`..`Player 10` remain fully legible; no
truncation or ellipsis was needed.

The header string is not hardcoded: `UI_SafeTranslateString("CGAME_SB_PING")`
resolves to `Ping` from the retail localized English data, as visible in the
JPG. `UI_SafeTranslateString` is the same path as `Points`, `Kills` and
`Headshots`.

## Data path (existing, verified)

1. Server: `G_UpdateClientInfo` writes
   `client->sess.cs.score.ping = SV_GetClientPing(clientNum) / g_ScoresPing_Interval`
   (`src/game_mp/g_active_mp.cpp:2422`).
   `SV_GetClientPing` returns `svs.clients[clientNum].ping`
   (`src/server/sv_game.cpp:721`).
2. `SV_CalcPings` (`src/server_mp/sv_main_mp.cpp:954`) runs every server frame.
   For an active client it averages `messageAcked - messageSent` over up to 32
   ACKed frames, caps the result at `999`, gives a local/listen client with no
   netchan remote address `0`, and gives an inactive/unconnected client `999`.
3. The value travels as `clientState_s.score.ping`; cgame copies it in
   `CG_CopyScoreFromClientState` (`src/cgame_mp/cg_snapshot_mp.cpp:1536`):
   `ci->score.ping = cg_ScoresPing_Interval->current.integer * cs->score.ping`.
4. Both `g_ScoresPing_Interval` (`src/game_mp/g_main_mp.cpp:1812`) and
   `cg_ScoresPing_Interval` (`src/cgame_mp/cg_scoreboard_mp.cpp:1838`) are
   registered with minimum = maximum = `1`, so the displayed number is
   milliseconds (the divide and multiply are both by 1).
5. `CG_SP_DrawClientScore` case `3` prints `va("%i", score->ping)`; type `2`
   (right alignment) is handled by `CG_SP_DrawListString`.

Refresh: `CG_CopyScoreFromClientState` runs for every client in each new
snapshot (`cg_snapshot_mp.cpp:886-894`), and the board reads the current
`ci->score.ping` each draw. The server's `sv_fps` default is 20, so the value
refreshes at snapshot rate (about every 50 ms); `SV_CalcPings` itself averages
up to 32 snapshot frames, so a real ping change can take up to ~1.6 s to show.

Which table was active: the test is a dedicated server + `devmap` clients, not
`onlinegame` and not `systemlink`, so `CG_SP_GetScoreboardInfo` selected the
solo table. The client log confirms it:
`CG_SP scoreboard: 5 fields, zombie solo table, ping right`.

## Build

Incremental Win32 Release, exit code 0:

```
$env:UCRTContentRoot='C:\Program Files (x86)\Windows Kits\10\'
cmake --build build --config Release
```

`build\Release\BO1Zombies.exe` = **11,490,816 bytes**, 2026-11-26 12:16:55
(before this task: 11,489,792 bytes, 11:41:43). Build logs:
`%TEMP%\opencode\t19-build-1.log` (first layout) and `t19-build-2.log` (with
the 20-unit inset). No Task 20 full rebuild was run. Commit: **`275443c`**.

## Evidence runs

Runner: existing `%TEMP%\opencode\task13-run.ps1`, one run at a time, dedicated
server + pure clients, Player 1 headed at 800x600, round 1, Tab held through
`bo1_clientCommands`, 10/8/6 clients.

### 10 players (committed evidence)

- Command: `-Players 10 -MaxRound 1 -HostAutoQuitMs 120000 -Tag t19-10p-d`.
- Host: `task8_spawn ... n=10 structs=4 counts=1/3/3/3`,
  `start_of_round rn=1 n=10 unfrozen=10`, `task13_round ... n=10`.
- JPG: `build\run\t13-t19-10p-d-c1\main\screenshots\task13-10p-scoreboard.jpg`,
  copied to **`docs/shots/task19-ping-scoreboard.jpg`** —
  **800x600, 132,017 bytes**, SHA-256
  `6AF2FA7557236DD5B703248F649FC733B9D0B5584BB026264F41E194575AD0DF`.
- What it shows: all 10 rows; headers `Points`, `Kills`, `Headshots`, `Ping`
  at the far right; Points `3000`, Kills `0`, Headshots `0` on every row;
  player colours unchanged. Ping values:
  `24, 39, 33, 48, 38, 27, 50, 32, 49, 43` ms for Player 1..10.
- All 10 clients reached state 10; host and all clients exit 0;
  `Timing out client = 0`, `BO1_HEADLESS ASSERT = 0`, `Com_ERROR: = 0`,
  `Exceeded limit = 0`; only the 6 known `_gameskill.gsc:573/578` script
  errors.
- Logs: `%TEMP%\opencode\t19-10p-d-{host,c1..c10}.log`,
  `t19-10p-d-run.out.txt`.

### 8 players

- Command: `-Players 8 -MaxRound 1 -HostAutoQuitMs 110000 -Tag t19-8p-c`.
- Host: `task8_spawn ... n=8 counts=1/3/2/2`, `start_of_round rn=1 n=8`.
- JPG: `build\run\t13-t19-8p-c-c1\main\screenshots\task13-8p-scoreboard.jpg`
  — **800x600, 123,777 bytes** (copy:
  `%TEMP%\opencode\t19-8p-scoreboard-final.jpg`).
- Ping values: `22, 12, 49, 48, 42, 41, 25, 40` ms for Player 1..8; Points
  `3000`, Kills `0`, Headshots `0`; no overlap or clipping; all 8 rows.
- All 8 in-game and exit 0; zero timeouts/asserts/Com_ERROR/Exceeded limit;
  only the 6 known `_gameskill.gsc` errors.

### 6 players

- Command: `-Players 6 -MaxRound 1 -HostAutoQuitMs 110000 -Tag t19-6p-b`.
- Host: `task8_spawn ... n=6 counts=1/2/2/1`, `start_of_round rn=1 n=6`.
- JPG: `build\run\t13-t19-6p-b-c1\main\screenshots\task13-6p-scoreboard.jpg`
  — **800x600, 116,565 bytes** (copy:
  `%TEMP%\opencode\t19-6p-scoreboard-final.jpg`).
- Ping values: `25, 21, 48, 48, 13, 25` ms for Player 1..6; Points `3000`,
  Kills `0`, Headshots `0`; no overlap or clipping; all 6 rows.
- All 6 in-game and exit 0; zero timeouts/asserts/Com_ERROR/Exceeded limit;
  only the 6 known `_gameskill.gsc` errors.

### Failed attempts (test-environment flakiness, not a Task 19 regression)

- `t19-8p` (first 8p): Player 1 stayed in `CS_CLIENTLOADING` (state 4) and was
  `EXE_TIMEDOUT`; 7 players spawned, no screenshot. `t19-8p-b` was clean.
- `t19-10p-b` (first inset run): Player 3's client helper exited with
  `-1073741819` (`0xC0000005`) during map load; 9 players spawned. The JPG
  still had 10 rows with a stale Player 3 row (`999` ping, 0 points), so it
  was not used.
- `t19-10p-c`: Player 1 timed out in `CS_CLIENTLOADING`; 9 players spawned, no
  screenshot.
- These are the known client-load flake class of Task 16. Reruns with the same
  build were clean; the final evidence above is from those clean reruns.

## Limitations

- These are loopback UDP pings (12-51 ms observed), not internet latency. The
  values are real `SV_GetClientPing` samples; no latency was invented.
- A listen-server host's local client has no netchan remote address and shows
  `0` (`SV_CalcPings`); this dedicated-server run has no local player, so every
  row is a real remote value.
- `999` appears for an inactive/unconnected client or a ping above the cap; it
  is not a normal in-game value.
- Ping is a 32-frame average and refreshes at snapshot rate; it is not a
  per-frame instantaneous sample.
- English only. `CGAME_SB_PING` resolved to `Ping`; a language pack without
  that key would fall back through `UI_SafeTranslateString` instead.
- The 20-unit ping inset is there only because the zombie score bars draw
  duplicate points at the board's right edge; the other columns and the online
  table are untouched.
- No Task 20 full rebuild, no Task 14c/21 work. Task 20/21 remain ON HOLD.
