# Task 63 — GSC player scans miss the tenth client with `sv_maxclients 10`

**Status: DONE 2026-11-30**

Sources (reference only, do not edit):

- `handoff.md` current-state block (Task 56 limitation and Task 60 listen-slot policy).
- `docs/task56-late-join-mode.md` Limitations: "with `sv_maxclients 10` this port
  accepts the tenth client as num 10 but `getplayers()` scans only 0..9, so run C
  uses `sv_maxclients 11`".
- `docs/task60-listen-server-slots.md`: a listen host uses slots `0..sv_maxclients-1`,
  a dedicated server keeps the retail demo path (slot 0 reserved, players `1..sv_maxclients`).

## Goal

With `sv_maxclients 10` and no `sv_maxclients 11` workaround, a client that the server
has admitted on slot 10 must be visible to every game-side player scan:

- `getplayers()` (`src/game_sp/g_scr_sp_players.cpp:75-111`);
- `getnumconnectedplayers()` (`:113-128`);
- `getnumexpectedplayers()` (`:137-181`);
- the last-stand active/standing count (`src/game_sp/g_sp_player_state.cpp:144-161`).

The round gate, spawn placement, scoring and last-stand logic consume those scans, so a
hidden tenth client currently means `task8_probe2 n=9`, a stalled expected-player gate and
a round that starts with nine visible players.

The fix belongs in the game-side scan bound. Server admission (`SV_DirectConnect`) and
the launchers are not changed. The game-side client/entity arrays are sized by
`com_maxclients` (32, `src/game_mp/g_main_mp.cpp:1063` `level.maxclients =
com_maxclients->current.integer`; `src/server_mp/sv_init_mp.cpp:867` allocates
`svs.clients` for `maxClients` = `sv_dedicatedmaxclients` = 32), so scanning to
`level.maxclients` is safe and `G_GetPlayer(i)` stays inside its own 32 assertion
(`src/game_mp/g_active_mp.cpp:2897`).

## Conditions / known behaviour

- Game-side arrays: 32 clients. Script scans: `i < sv_maxclients` (10 here), so slots
  10..31 are never visited even though the server can put a player there.
- Dedicated demo-enabled admission uses `startIndex = 1`, `endIndex = sv_maxclients + 1`
  (`src/client_mp/sv_client_mp.cpp:1020-1035`): ten players occupy slots 1..10, the tenth
  on slot 10. Listen hosts use `0..9` (Task 60), so the listen path is a regression check.
- `getplayers()` still filters `sess.connected == CON_CONNECTED` and the optional team;
  `getnumconnectedplayers()` still requires `CS_ACTIVE && connectState == CA_ACTIVE`;
  the frontend map path keeps its own semantics.
- A demo client occupies slot 0 on the dedicated path; slot 0 is already inside the old
  0..9 range, so widening the scan to 32 does not add a demo client that was not counted
  before. No `bIsDemoClient` filter is added (documented in the result).

## Control (current exe, before the fix)

Dedicated `zombie_theater`, `sv_maxclients 10` (never 11), `com_maxclients 10`,
`bo1_expectedplayers 10`, `bo1_join_freeze_ms 120000`, demo-enabled admission forced with
`+set demo_usefilesystem 1 +set demo_enabled 1`, ten headed 640x480 clients. Expected:

- `SV_DirectConnect: 10, ...` — the tenth client is accepted on slot 10;
- `task8_probe2 n=9` (slot 10 invisible) and no `n=10`;
- the retail `all_players_connected` flag never matches (9 connected vs 10 expected), so
  the round gate only opens through the window timeout, or starts with nine.

## Fixed (rebuilt exe)

Same shape. Expected:

- `task8_probe2 n=10`, `getplayers().size == 10`;
- `getnumconnectedplayers == 10` and the retail flag raises
  (`task8_join_window closed ... flag=1` / `task8_strict_wait ... reason=flag`), or the
  new `bo1_getplayers` / `bo1_getnumconnected` diagnostics show `n=10 max=32`;
- `start_of_round ... n=10`, all ten probes `h=100 ss=playing`;
- no `sv_maxclients 11` on any command line.

## Mode B (regression)

Headed listen host CREATE MATCH (`%TEMP%\opencode\bo1-private-input.ps1` navigates to the
lobby; extend it to Start Match) plus nine headless/log-only or headed joiners,
`sv_maxclients 10`. All ten must be visible and the round must start (Task 60's 0..9
policy unchanged). Headed joiners may hit the known `EXE_CONFIGSTRINGMISMATCH`; if so,
record it and use log-only joiners.

## Build / launcher checks

- Release rebuilt with `dist\_COMPILE_RELEASE.bat` from an x86 VS 2022 Developer Command
  Prompt; record the exe SHA-256 and `version.txt`.
- `dist\Server Host.hta` dedicated + one `dist\Server Join.hta` client must boot/connect.

## Acceptance

- Control reproduces the miss: slot-10 client accepted, scans report 9, gate stalls.
- Fixed: all four scans see ten (slot 10 included), the round starts with `n=10`, all ten
  `h=100 ss=playing`, no `sv_maxclients 11` anywhere.
- Listen Mode B stays 10/10 with `sv_maxclients 10`.
- No new `Com_ERROR`, assert or crash folder.
- One commit: spec, engine fix + diagnostics, result doc, tracked evidence, task registry,
  `handoff.md`, `PROGRESS.md`.

---

## Result / detailed summary

DONE 2026-11-30. Full write-up: `docs/task63-getplayers-off-by-one.md`.

- **Fix.** All six game-side player-slot loops now scan `level.maxclients`
  (`com_maxclients` 32), not `sv_maxclients` (10): the four in
  `src/game_sp/g_scr_sp_players.cpp` (`getplayers` `:111`, `getnumconnectedplayers`
  `:137`, `getnumexpectedplayers` frontend `:179` and normal `:203`) and the two in
  `src/game_sp/g_sp_player_state.cpp` (`G_SP_ShouldEnterLastStand` `:149`, `:163`).
  The filters and the frontend/`bo1_expectedplayers` branches are unchanged. No server
  admission change, no `sv_maxclients 11`, no `bIsDemoClient` filter (slot 0 was already
  in the old 0..9 range). New permanent change-only diagnostics:
  `bo1_getplayers n=... max=... sv_maxclients=...`,
  `bo1_getnumconnected n=... max=...`, and per-decision
  `bo1_laststand active=... standing=... max=...`.
- **Build.** `dist\_COMPILE_RELEASE.bat` from an x86 VS 2022 prompt; exe SHA256
  `B21A0ABAFAC85A39DD11D479188CF89808C2F825937F9073E23EB925638D5749`,
  `version.txt` `f384dee05c68024f679ccc12aef820537ee2aa8d-dirty`, build date
  `2026-11-30T08:49:43.3+00:00`, release.
- **Control (Task 62 exe `BA9A4E87...EA6EAA`, `t63-ctl1`).** Dedicated
  `demo_usefilesystem 1 demo_enabled 1`, `sv_maxclients 10`, ten headed clients.
  `SV_DirectConnect: 10` and `bo1_slots join slot=10 state=3 name='Player 10'` show the
  tenth client admitted on slot 10; `task8_spawn ... n=9` (Players 1-9 only),
  `task8_join_window expired ... n=9/10 ... flag=0` after 120000 ms, and
  `start_of_round n=9` reproduce the miss. `Timing out client #10(Player 10), state was
  5` confirms it was `CS_ACTIVE` while omitted.
- **Fixed (`t63-fix1`).** Same shape: `bo1_getplayers n=10 max=32 sv_maxclients=10`,
  `bo1_getnumconnected n=10 max=32`, `task8_join_window closed ... n=10/10 ...
  flag=1` at t=49450, `task8_spawn ... n=10 ... s9=Player 10 e=10`, `start_of_round
  t=59650 rn=1 n=10`, and the t=52050/54050/56050 probes show all ten `h=100
  ss=playing` (Player 10 `e=10`). `bo1_laststand active=10 ... max=32` on the downs.
  No `sv_maxclients 11`; `Timing out client 0`.
- **Mode B (`t63-mb3`).** CREATE MATCH listen host + 9 joiners, `sv_maxclients 10`:
  slots 0..9, `task8_strict_wait close ... reason=full n=10/10`,
  `start_of_round t=86550 rn=1 n=10`, probes at 87.2 s / 97.2 s all ten `h=100
  ss=playing`. Task 60's 0..9 listen policy is unchanged.
- **HTA (`t63-hta2`).** `Server Host.hta` dedicated started `zombie_pentagon` with
  `sv_maxclients 10`; `Server Join.hta` connected (`SV_DirectConnect: 1`, client
  `CL_InitCGame: 9.29 seconds`, host `CS_CONNECTED -> CS_CLIENTLOADING`); the known
  client-load stall still prevents `CS_ACTIVE` within 120 s. `launcher_server.json`
  restored.
- **No new `Com_ERROR`/assert/crash folder.** Newest crash folder is
  `20261130-054323-...`, before these runs. Limitations: the control's known load stall
  timed out Player 1 (relaunched) and Player 10 after the round started; the fixed run
  had zero timeouts. The last-stand "tenth is last standing" case was not forced; nine
  downs show `active=10`. Mode B used the extended Task 60 harness (per-PID focus +
  front-end wait); `bo1-private-input.ps1` does not click Start Match. The HTA join
  stall is pre-existing. One commit; `main`, not pushed.

