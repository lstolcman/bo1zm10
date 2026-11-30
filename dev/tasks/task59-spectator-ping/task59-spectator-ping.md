# Task 59 - spectator scoreboard/HUD shows the spectator's own ping, not the observed player's

Status: DONE 2026-11-30

## Scope

In spectator mode the spectator's scoreboard/HUD shows the **observed player's
ping** instead of the spectator's own. Expected:

- the spectator's own row (or a distinct spectator row) shows the spectator's
  own connection ping;
- the observed player's row shows that player's ping;
- switching the observed player must not change the spectator's own value.

This is a value/row-selection fix only. The ping column layout, its Task 19
width and 20-unit inset, and the scoreboard tables stay untouched.

In scope:

- `src/cgame/cg_sp_hud.cpp` (`CG_SP_GetScoreboardInfo`, `CG_SP_DrawClientScore`
  case 3, `CG_SP_DrawTeamOfClientScore`, `CG_DrawCompetitiveModeScores`) and the
  cgame state it reads (`cgameGlob->clientNum`, `bgs.clientinfo[]`,
  `numScores`/`s_scoreBarRows`);
- `src/cgame_mp/cg_main_mp.cpp:3084` (`cgameGlob->clientNum = clientNum` from
  `clc->clientNum`) and the score copy path
  `src/cgame_mp/cg_snapshot_mp.cpp` (`CG_CopyScoreFromClientState`);
- `src/server_mp/sv_main_mp.cpp:955` (`SV_CalcPings`),
  `src/game_mp/g_active_mp.cpp` (`G_UpdateClientInfo`,
  `SpectatorClientEndFrame`) and `src/server/sv_game.cpp:721`
  (`SV_GetClientPing`), if measurement shows the server fills the spectator's
  own `score.ping` from the observed player.

Out of scope: the ping column layout/inset, the online/zombietron tables, the
`bo1_waitnames` connecting-player status issue
(`todos/bugs/connecting-player-visible-before-load.md`), and any HUD element
other than the scoreboard rows.

Reference note (read-only, not edited):
`todos/bugs/spectator-shows-observed-player-ping.md`.

## Conditions

- One Windows machine, headed clients at 640x480, ultra-low settings.
- Host search path `fs_mods "kbcoop task8shots"` (the normal Task 8 shape) or
  the Mode B private match; map `zombie_cod5_prototype` (Nacht der Untoten) for
  Mode A.
- Spectator path: a late joiner with `bo1_late_join_mode 0` (Task 56's
  spectator path) and/or a dead player; the spectator watches another player
  (`ps.clientNum` = observed slot, own slot different).
- Observed-player switching through the cgame/server `follownext` command
  (`Cmd_FollowCycle_f`, `src/game_mp/g_cmds_mp.cpp:1294`), typed in the
  spectator's console through automated SendInput.
- `/god` must be OFF while producing a down. If it is needed during loading it
  is toggled off again and the `]/god` echo is recorded.
- Build: Release `dist\game` rebuilt from this task's tree with
  `dist\_COMPILE_RELEASE.bat`.

## Reproduction plan

1. Record the baseline: `git rev-parse HEAD`, the staged `dist\game` exe
   SHA256 and `version.txt`.
2. Add a temporary/permanent `bo1_pingdbg` diagnostic (external boolean dvar,
   default absent = off):
   - server: once per second, for every client slot, print `slot`,
     `ent->s.number`, `ent->s.clientNum`, `ps.clientNum`, `spectatorClient`,
     `sessionState`, `SV_GetClientPing(slot)` and `sess.cs.score.ping`;
   - cgame: once per second while the scoreboard is drawn, print
     `cgameGlob->clientNum`, `snap->ps.clientNum`, `numScores` and every row's
     `clientNum`/`infoValid`/`score.ping`.
3. Rebuild Release with `dist\_COMPILE_RELEASE.bat`; record the new exe SHA256
   and `version.txt`.
4. HTA smoke: `dist\Server Host.hta` dedicated + one `dist\Server Join.hta`
   client must boot/connect; record the launcher logs.
5. Mode A (dedicated): 3 headed clients, `bo1_expectedplayers 3`, low freeze;
   one player joins late with `bo1_late_join_mode 0` (or is downed) so it
   spectates. With automated SendInput, open the spectator's console, type
   `follownext`, and capture the scoreboard JPG with Tab held. Compare the
   spectator's own row ping and the observed player's row ping with the
   `bo1_pingdbg` server values for both slots. Repeat with at least two
   different observed players.
6. Mode B (headed listen host): 640x480, Zombies -> Online -> CREATE MATCH ->
   Start Match; the host is the spectator (downed by zombies) or a headless
   joiner is the observed player; capture the host's scoreboard with automated
   Tab + screenshot. Headless/log-only joiners are allowed while the
   `EXE_CONFIGSTRINGMISMATCH` item is open.
7. Compare with a non-spectating client's own row as a control.

## Acceptance criteria

- The spectator's own row/HUD shows its own `SV_GetClientPing` value (within the
  same sample window).
- The observed player's row shows that player's value.
- Switching the observed player changes only the observed row; the spectator's
  own value does not change with the watched player.
- No new `Com_ERROR`, assert, or crash folder; normal players' rows unchanged.
- Exact before/after values, exe hash, `version.txt`, client logs and at least
  one scoreboard JPG in `docs/shots/task59-*.jpg` showing both rows are
  recorded in `docs/task59-spectator-ping.md`.

## Files (expected)

- `src/cgame/cg_sp_hud.cpp` and/or `src/cgame_mp/*` / `src/game_mp/g_active_mp.cpp`
  (fix, plus the inert `bo1_pingdbg` diagnostics);
- `dev/tasks/task59-spectator-ping/task59-spectator-ping.md`,
  `docs/task59-spectator-ping.md`, `dev/tasks/README.md`, `handoff.md`,
  `PROGRESS.md`;
- `docs/shots/task59-*.jpg`.

---

## Result / detailed summary

**DONE 2026-11-30.** Full write-up: `docs/task59-spectator-ping.md`.

- **Root cause**: `SpectatorClientEndFrame` copies the observed player's ps
  (`ps.clientNum`) into the spectator's `client->ps`
  (`src/game_mp/g_active_mp.cpp:1998`). When a late joiner is spawned as a
  spectator, `ClientSpawn` runs `ClientEndFrame` (that copy) and then
  `BG_PlayerStateToEntityState(&client->ps, &ent->s, ...)`
  (`src/client_mp/g_client_mp.cpp:743-746`), so `ent->s.clientNum` becomes the
  observed slot (`s->clientNum = ps->clientNum`, `src/bgame/bg_misc.cpp:3052`).
  `G_UpdateClientInfo` used `ent->s.clientNum` for
  `SV_GetClientPing(clientNum)` and stored the observed player's ping in the
  spectator's own `sess.cs.score.ping`.
- **Fix**: `G_UpdateClientInfo` now indexes by the entity's own slot
  (`ent - g_entities`, `g_active_mp.cpp:2339`) and `ClientSpawn` restores
  `ent->s.clientNum = index` after the final conversion
  (`g_client_mp.cpp:752`). No scoreboard layout/width/inset change.
- **Diagnostics**: `+set bo1_pingdbg 1` logs server slot/ps/spec/sess/svPing/
  cs.ping once per second and the cgame scoreboard rows; inert without the
  dvar.
- **Build**: `dist\_COMPILE_RELEASE.bat`, exe SHA256
  `B346B3E5...ACFD9`, `version.txt` `5890c01...-dirty` (release).
- **Before** (Mode A, slot 3 watching slot 1, `t=91950`): own
  `SV_GetClientPing(3)=23` but `cs.ping=21` = slot 1's value; trace showed
  `s.clientNum=1` on slot 3.
- **After Mode A** (`t59-b5`, final exe; 2 players held alive with `cmd god` +
  late spectator): watching Player 1 `t=53050` own 20, observed 24 (JPG Player 3
  `21`, Player 1 `24`, Player 2 `23`); watching Player 2 `t=60050` own 22,
  observed 24 (JPG Player 3 `22`, Player 1 `23`, Player 2 `24`).
  `%TEMP%\opencode\t59-b5-*`.
- **After Mode B** (`t59-mb4`, CREATE MATCH listen host, host spectator slot 0,
  two headed joiners with god): watching Player 3 own 15, observed 21 (JPG host
  `14`, Player 2 `21`, Player 3 `21`); watching Player 2 own 15, observed 22
  (JPG host `14`, Player 2 `22`, Player 3 `20`). `%TEMP%\opencode\t59-mb4-*`.
- **Evidence JPGs**: `docs/shots/task59-mode-a-watch-p1.jpg`,
  `task59-mode-a-watch-p2.jpg`, `task59-mode-b-watch-p3.jpg`,
  `task59-mode-b-watch-p2.jpg`.
- **HTA**: dedicated host booted; join client connected and reached
  `CL_InitCGame 6.44s`, but not `CS_ACTIVE` within 120 s (known client-load
  stall). Logs `%TEMP%\opencode\t59-hta3.out.txt`, `build\run\t59-hta3\*`.
- **Limitations**: loopback pings fluctuate +-3 ms; no pre-fix board JPG (the
  pre-fix screenshot runs left the console open; before evidence is the server
  `cs.ping`); Mode B used `zombie_theater` (lobby default) and god on the
  joiners so the host could be downed without ending the round; `bo1_pingdbg`
  is off by default.
