# Task 63 - GSC player scans miss the tenth client with `sv_maxclients 10`

Status: **DONE** (2026-11-30). Fixed in the game-side player scans
(`src/game_sp/g_scr_sp_players.cpp`, `src/game_sp/g_sp_player_state.cpp`); server
admission and the launchers are unchanged. Release `dist\game` rebuilt with
`dist\_COMPILE_RELEASE.bat`, exe SHA256
`B21A0ABAFAC85A39DD11D479188CF89808C2F825937F9073E23EB925638D5749`,
`version.txt` `f384dee05c68024f679ccc12aef820537ee2aa8d-dirty` (build date
`2026-11-30T08:49:43.3+00:00`, release).

## Symptom

The dedicated demo-enabled admission path reserves slot 0 and admits players
`1..sv_maxclients` (`endIndex = sv_maxclients + 1`). With `sv_maxclients 10` the tenth
player is accepted on slot 10, but the GSC scans only visited slots `0..sv_maxclients-1`
(0..9). Control run `t63-ctl1`:

```
SV_DirectConnect: 10, 0 -> 2769
bo1_slots join slot=10 state=3 name='Player 10' demo=0 ...
task8_join_window expired t=137750 opened=17750 n=9/10 freeze_ms=120000 flag=0
task8_spawn t=145750 n=9 ... s0=Player 1 e=1 ... s8=Player 9 e=9
task8_round start_of_round t=148000 rn=1 n=9 unfrozen=9 invuln_off=9
Timing out client #10(Player 10), state was 5
```

`state was 5` is `CS_ACTIVE`: Player 10 was connected and active on slot 10 while
`task8_spawn`/`getplayers()` reported nine. Retail `all_players_connected()` never matched
`getnumconnectedplayers()` (9) against `getnumexpectedplayers()` (`bo1_expectedplayers`
10), so the join window ran its full 120 s and round 1 started with nine visible players.
This is the same defect Task 56 recorded; run C there used `sv_maxclients 11` to avoid it.

## Root cause

`getplayers()`, `getnumconnectedplayers()`, `getnumexpectedplayers()` and the last-stand
active/standing count looped `i < sv_maxclients->current.integer`. `sv_maxclients` is
the player cap, not the size of the game-side client/entity arrays:

- `level.maxclients = com_maxclients->current.integer` in `G_InitGame`
  (`src/game_mp/g_main_mp.cpp:1063`), and `com_maxclients` is 32
  (`AllocatePerLocalClientMemory` sets it to `sv_dedicatedmaxclients` 32 at startup).
- `svs.clients` is allocated for `maxClients` = 32
  (`src/server_mp/sv_init_mp.cpp:867`), and `G_GetPlayer()` asserts `clientNum < 32`
  (`src/game_mp/g_active_mp.cpp:2897`).

Slot 10 was therefore valid memory and a valid connected client, but outside the scan.

## Fix

`src/game_sp/g_scr_sp_players.cpp`:

- `G_f_getplayers` (loop now `:111`): `for (int i = 0; i < level.maxclients; ++i)`;
  the `sess.connected == CON_CONNECTED` and optional team filters are unchanged.
- `G_f_getnumconnectedplayers` (`:137`): same bound; `CS_ACTIVE && connectState ==
  CA_ACTIVE` unchanged.
- `G_f_getnumexpectedplayers` frontend (`:179`) and normal (`:203`): same bound; the
  frontend-map and `bo1_expectedplayers` branches keep their own semantics.
- Task 63 diagnostics (change-only, no per-frame output):
  `bo1_getplayers n=<count> max=<level.maxclients> sv_maxclients=<dvar>` and
  `bo1_getnumconnected n=<count> max=<level.maxclients>`.

`src/game_sp/g_sp_player_state.cpp`:

- `G_SP_ShouldEnterLastStand` both loops now use `level.maxclients` (`:149`, `:163`).
- One line per last-stand decision:
  `bo1_laststand active=<n> standing=<n> max=<level.maxclients>`.

No server admission change, no `sv_maxclients 11`, no `bIsDemoClient` filter. A demo
client occupies slot 0, which was already inside the old `0..9` range, so widening the
scan does not add a demo client that was not counted before. `bo1_getplayers` can log a
team-filtered call from retail scripts between the unfiltered probe calls (n=9 next to
n=10); the `task8_probe*` lines call it with no team filter.

## Validation

All runs used `dist\game\BO1Zombies.exe` SHA256 `B21A0ABA...D5749`,
`sv_maxclients 10`, `com_maxclients 10`, `bo1_expectedplayers 10`, 640x480, map
`zombie_cod5_prototype` (Mode B: `zombie_theater` from Create Match). The control used
the Task 62 exe (`BA9A4E87...EA6EAA`) copied from `build\run\t62-fix1\host` into a temp
source folder; no `sv_maxclients 11` appears in any run log.

| # | Mode | Client slots | `task8_* n=` | Retail gate | Round |
|---|---|---|---|---|---|
| control `t63-ctl1` | dedicated, `demo_usefilesystem 1 demo_enabled 1` | `1..10` (slot 10 = Player 10) | `task8_spawn n=9`, probe `n=9` | `expired ... n=9/10 flag=0` after 120000 ms | `start_of_round n=9` |
| fixed `t63-fix1` | same shape | `1..10` (slot 10 = Player 10) | `task8_spawn n=10`, probe `n=10` | `closed ... n=10/10 flag=1` at t=49450 | `start_of_round n=10` |
| Mode B `t63-mb3` | listen CREATE MATCH + 9 joiners | `0..9` (Task 60 policy) | probe `n=10` | `task8_strict_wait close reason=full n=10/10` | `start_of_round n=10` |

Fixed dedicated (`%TEMP%\opencode\t63-fix1-host.log`):

```
bo1_getplayers n=10 max=32 sv_maxclients=10
bo1_getnumconnected n=10 max=32
task8_join_window closed t=49450 opened=16850 n=10/10 freeze_ms=120000 flag=1
task8_spawn t=49450 n=10 ... s9=Player 10 e=10 ...
task8_round start_of_round t=59650 rn=1 n=10 unfrozen=10 invuln_off=10
task8_probe2 t=52050 n=10 ... | Player 10 e=10 o=(99.7128, 512, 1.125) d=... h=100 al=1 ss=playing
bo1_laststand active=10 standing=10 max=32
```

The probes at t=52050/54050/56050 have all ten `h=100 ss=playing`; the run later reaches
game over normally (`bo1_death 9`).

Mode B (`%TEMP%\opencode\t63-mb3-host.log`):

```
task8_strict_wait close t=76250 reason=full n=10/10 expected=10 ...
task8_round start_of_round t=86550 rn=1 n=10 unfrozen=10 invuln_off=10
task8_probe2 t=87200 n=10 ... | Player 10 e=9 ... h=100 al=1 ss=playing
```

Ten `SV_DirectConnect` lines `0..9`, no `EXE_SERVERISFULL` rejection (the count of that
string in the log is the localize asset name).

## HTA smoke

`dist\Server Host.hta` (Dedicated ticked, `launcher_server.json` `minplayers=1
dedicated=true latejoin=1`) started `Server: zombie_pentagon`, `sv_maxclients 10`,
`bo1_level_restart "0"`. `dist\Server Join.hta` clicked Join:
`SV_DirectConnect: 1, 0 -> 3880`, host `CS_CONNECTED to CS_CLIENTLOADING`, client
`CL_InitCGame: 9.29 seconds`. The host did not log `CS_CLIENTLOADING to CS_ACTIVE`
within 120 s - the known client-load stall also recorded for Tasks 59/60/62, not a
launcher failure. `launcher_server.json` was restored.

## Files / evidence

- Source: `src/game_sp/g_scr_sp_players.cpp`, `src/game_sp/g_sp_player_state.cpp`.
- Write-up: this file; spec
  `dev/tasks/task63-getplayers-off-by-one/task63-getplayers-off-by-one.md`.
- JPGs (fixed dedicated, 640x480): `docs/shots/task63-fixed-10p-player10.jpg`
  (Player 10's own view, ten 3000 score rows), `docs/shots/task63-fixed-10p-world.jpg`
  (world view with the ten-row board).
- Logs: `%TEMP%\opencode\t63-ctl1-host.log` (control),
  `t63-fix1-host.log` (fixed), `t63-mb3-host.log` (Mode B),
  `t63-hta2-console.log` and `Documents\BO1ZombiesServer\main\console_mp.log` (HTA),
  `t63-build.log`; run folders under `build\run\t63-*`.

## Limitations

- The control's known client-load stall cost Player 1 (timed out in loading, relaunched
  by the harness) and Player 10 (timed out as `state was 5` after the round started).
  The miss is still proven: Player 10 was `CS_ACTIVE` on slot 10 while `task8_spawn`
  listed only Players 1-9. The fixed run had `Timing out client 0`.
- The `getnumexpectedplayers` scan branch is only reached when `bo1_expectedplayers` is
  unset; in these runs it returns the dvar 10. The fixed `flag=1` still proves
  `getnumconnectedplayers() == getnumexpectedplayers() == 10`.
- The last-stand scan is exercised by the nine downs in the fixed run
  (`bo1_laststand active=10`); a targeted "tenth player is the last one standing" case
  was not forced.
- Mode B used the Task 60/62 `t60-modeb` harness extended with per-PID window lookup and
  a wait for the front-end marker (the older `bo1-private-input.ps1` does not click
  Start Match). Headed joiners stayed at `ss=playing`; no `EXE_CONFIGSTRINGMISMATCH` hit
  in this run.
- HTA join still stalls before `CS_ACTIVE` (known); boot/connect is proven by
  `CL_InitCGame` and the host's `CS_CONNECTED -> CS_CLIENTLOADING`.
