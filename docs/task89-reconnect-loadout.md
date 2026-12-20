# Task 89 - restore guns, ammo, perks, points and equipment when a disconnected or kicked player reconnects

Status: DONE 2026-12-20

Branch: `task89-reconnect-loadout` from `main` `c3071f7` (start
`e7d2e1d` `task89: add task spec and queue entry`)

GitHub issue: none

## What happened

A player who left a running zombie match (server `/kick`, client
`/disconnect`, timeout or abrupt client drop) and rejoined the same server
session with the same player name got the normal fresh spawn: starter
M1911/knife, no perks, default equipment and only the previously saved
session points from the existing Task 8 points record. Guns bought or found
during the session, Pack-a-Punch variants/options, clip/stock and
alternate-mode ammo, perks, equipment counts and the selected weapon/offhand
were lost on every reconnect. The baseline reproduction on branch HEAD (before
the fix) confirmed it: after `setup_a` (score 4321, PaP M1911 2/9, Ray Gun
options 5 7/13, Thompson 11/77, Monkey Bomb 1/1, Juggernog/Speed Cola/Mule
Kick/Quick Revive, selected Ray Gun and Monkey offhand), `/disconnect` and
`/connect` produced `h=100 maxh=100 score=4321 num_perks=0`,
`perks=[]`, `list=[knife_zm,m1911_zm]`, no loadout restore log, and only
`kbcoop_points apply ... source=restore points=4321` (`%TEMP%\opencode\task89\baseline3\`, 16 PASS / 0 FAIL).

## Conditions

- Zombie maps only. Headed Windows clients (`BO1Zombies.exe`), dedicated
  server `BO1Zombies.exe +set dedicated 1`, `fs_basepath build-dist\Release`,
  `fs_mods kbcoop,task89probe,task8shots`, own temp `fs_homepath` directories
  under `%TEMP%\opencode\task89\`, own ports 29459/29620/...; no Wine/LXC,
  no production server or Wine PID touched.
- `bo1_late_join_mode 1` (immediate spawn) and `0` (spectator until round end)
  were both validated; default rejoin timing is unchanged.
- Commands sent from client consoles always start with `/` (`/disconnect`,
  `/connect 127.0.0.1:<port>`, `/rcon ...`). No `bo1_testclient_*` or
  `bo1_clientCommands` was used.
- Temporary probe mod `build-dist\Release\mods\task89probe\` (not tracked, not
  staged) supplied scenario setup and read-only snapshots. A `task89_holdgod`
  probe dvar was enabled for reconnect tests so idle zombies could not kill
  the observed player during the multi-second harness roundtrips; death tests
  were run without it. The probe mod is test scaffolding only.

## Root cause and design

Stock zombie spawn (`_zombiemode_load::onPlayerSpawned`, `spawned_player`,
`give_loadout`) always builds a fresh character for the new client entity;
`ClientDisconnect` frees the old entity and clears its fields. The only
continuity path was the existing Task 8 points record. Task 89 adds a
session-only, in-memory profile keyed by `kbcoop_player_key()` in `level`,
captured while the player is `sessionstate == "playing"`, alive and not
downed, and consumed on the connection's first real playing spawn.

Why the implementation has its current shape:

- **Engine snapshot instead of guessing from GSC.** `heldWeapons[]`,
  `BG_WeaponName`, options, clip-only counts, `offHandIndex`, offhand classes
  and alternate-mode rows (which are held weapon slots with
  `inventoryType == WEAPINVENTORY_ALTMODE`) are only reliably visible through
  the engine. A read-only `kbcoop_loadout_snapshot` builtin was added to
  `src/game_mp/g_client_script_cmd_mp.cpp` (+ declaration in the header,
  registered in the player function table next to `getweaponslist`).
  It returns flat 12-field rows per non-empty held slot: `name, model,
  options.i, clip, stock, isCurrent, inventoryType, offhandClass,
  offhandSlot, weapClass, clipOnly, altOwner` (`altOwner` names the base
  primary for an alt-mode row, else `"none"`), then a 5-field trailer:
  current offhand name, `offhandPrimary`, `offhandSecondary`, current
  `ps->weapon` name, user-cmd weapon name. Nothing is modified.
- **Alt-mode selected weapon.** The client rejects selecting an alt mode
  directly unless the base primary was selected first
  (`cg_weapons.cpp::CG_UpdateLastWeaponForAlt`). The `altOwner` row field is
  used to switch to the base primary, wait 0.3 s, then switch to the saved
  alt-mode weapon. On `zombie_theater` the PaP M16 (`m16_gl_upgraded_zm`,
  alt `gl_m16_upgraded_zm`) restored with `current=gl_m16_upgraded_zm` and
  both clip/stock pairs (`17/88` and `1/5`).
- **Restore order.** Perks are restored first with stock
  `maps\_zombiemode_perks::give_perk`, so `SetPerk` updates SP/session/PS
  perk bits, HUD, Juggernog max health, Deadshot flag, Quick Revive lives and
  `perk_think`; Mule Kick must exist before the third primary is added.
  Fresh primaries not in the saved list are removed before adding saved
  primaries, keeping the stock `player_too_many_weapons_monitor` 2/3-primary
  limit satisfied. Equipment/offhand fresh items not saved are removed, saved
  items are given through the stock helpers (`player_give_cymbal_monkey`,
  `GiveWeapon`, `set_player_lethal_grenade`/`set_player_tactical_grenade`/
  `set_player_placeable_mine`/`set_player_equipment`) and exact clip/stock
  values are set with `SetWeaponAmmoClip`/`SetWeaponAmmoStock` on every
  saved primary, alt-mode and offhand row. `SwitchToWeapon` restores the
  selected gun (through the alt owner when needed); `SwitchToOffhand` and the
  class setters restore offhand selection/classes.
- **Timing.** The restore thread waits for `spawned_player`, waits 0.3 s for
  the stock starting gear/offhand init, and only acts when
  `sessionstate == "playing"`, `IsAlive`, health > 0 and no `revivetrigger`.
  A late-join spectator spawn (`bo1_late_join_mode 0`) does not notify
  `spawned_player` and is ignored; the spectator body keeps its starter
  loadout until the next-round real respawn. Task 56 immediate spawn and
  normal spawns restore on the same condition. Game-over reconnects stay in
  `sessionstate == "intermission"` and never enter the playing branch.
- **Capture cadence and death rule.** A 0.25 s loop in `level` captures the
  snapshot/perks and refreshes the existing saved points record while valid
  (capture logs only when the signature changes). `player_downed`/`death`
  notifies (`kbcoop_loadout_death_watch`) and the fallback state check clear
  the saved guns/perks/equipment on down/death/spectator/intermission while
  leaving the points record alone. A later spawn in the same connection
  captures the fresh state again for future disconnects; it is not restored
  again on that connection.
- **Dvar.** Server dvar `bo1_reconnect_restore_profile` (default 1) gates the
  new capture/restore path. `0` logs `disabled`, skips capture/restore and
  makes `kbcoop_apply_join_points()` fall through to the fresh-player initial
  grant instead of the saved session record; `kbcoop_join_points_persist` and
  `kbcoop_join_points_disable` still act independently (`persist=0` restored
  the loadout but applied initial 500 points; `disable=1` disabled points
  while the loadout still restored). `kbcoop_track_points()` also skips
  saving session points when the dvar is 0.
- **Solo Quick Revive counter.** If the solo branch is reached, stock
  `give_perk("specialty_quickrevive")` increments `level.solo_lives_given`
  and sets `self.lives = 1`. Restore decrements an existing positive counter
  before calling stock `give_perk`, so the counter returns to the
  pre-disconnect value instead of granting an extra life. (On a dedicated
  server a solo `/disconnect` latches Task 82/85 game over before any
  rejoin, so that branch is not reachable in the normal solo flow; see
  Limitations.)

## Files changed

- `src/game_mp/g_client_script_cmd_mp.cpp`, `src/game_mp/g_client_script_cmd_mp.h`:
  read-only `kbcoop_loadout_snapshot` builtin and registration.
- `mods/kbcoop/maps/kbcoop/_kbcoop.gsc`: `kbcoop_loadout_init`,
  `kbcoop_reconnect_restore_on`, `kbcoop_loadout_log/join/summary/sig`,
  `kbcoop_snap_find_inv/offc`, `kbcoop_loadout_capture/clear/death_watch/
  connect/restore`; `spawn_client` starts the connect thread; join points and
  points tracker honor the dvar.
- `mods/README.md`: `bo1_reconnect_restore_profile` row and reconnect
  loadout/log documentation.
- `dev/tasks/task89-reconnect-loadout/task89-reconnect-loadout.md`: Result.
- `dev/tasks/README.md`: Task 89 row DONE.
- `handoff.md`: top Current state block.
- No `bugs/`, `todos/`, multiplayer maps, or other task spec directories were
  modified or staged.

## Build

- Command (x86 VS 2022 developer prompt, `UseEnv=true`):
  `cmake --build C:\dev\projects\github\bo1zm10\build-dist --config Release --target BO1Zombies`
  in `%TEMP%\opencode\task89\build2.bat`; log
  `%TEMP%\opencode\task89\build2.log`, exit 0, 0 warnings.
- Artifact: `build-dist\Release\BO1Zombies.exe`, 11,856,384 bytes, SHA-256
  `24F118E57FF0B1D220E01FAF64364BB0603C2625368450A357B0C4AB629EDA5E`.
- Banner in server logs: `BO1 e7d2e1d-dirty 2026-12-20T05:07:21Z Release Win32`.

## Validation

All runs were native Windows; each used a fresh dedicated server and fresh
clients with `+set logfile 2`, under `%TEMP%\opencode\task89\<run>\`
(`PASS-FAIL.txt`, `harness.log`, `server-console_mp.log`,
`client*-console_mp.log`, screenshots). Every run below had **0 server
`Com_ERROR`, 0 unexpected client `Com_ERROR`, 0 script runtime/compile errors
and 0 asserts**.

| Run | Result | Focus / key evidence |
|---|---|---|
| `baseline3` | 16 PASS / 0 FAIL | Branch-HEAD kbcoop baseline (`git show HEAD:mods/kbcoop/maps/kbcoop/_kbcoop.gsc` copied temporarily to the build output): same-name `/disconnect` + `/connect` gives `h=100 maxh=100 score=4321 num_perks=0`, `perks=[]`, `list=[knife_zm,m1911_zm]`, `kbcoop_points apply ... source=restore points=4321`, no loadout restore log; screenshot `after-baseline-reconnect.png`. |
| `reconnect1-m1c` | 21 PASS / 0 FAIL | Mode 1 `/disconnect` + `/connect`: full `setup_a` profile restored exactly (`m1911_upgraded_zm(2/9)`, `stielhandgranate(1/1)`, `ray_gun_zm(7/13)o5`, `zombie_thompson(11/77)`, `zombie_cymbal_monkey(1/1)`, 4 perks, score 4321, 3 primaries intact after 4 s), exact list `[knife_zm,m1911_upgraded_zm,ray_gun_zm,zombie_thompson,stielhandgranate,zombie_cymbal_monkey]`, current `ray_gun_zm`, offhand monkey, `lethalvar=stielhandgranate`, `tacvar=zombie_cymbal_monkey`, no duplicate restore; `after-reconnect.png`. |
| `reconnect1-kick-m1c` | 20 PASS / 0 FAIL | Server `/rcon kick Player1`, fresh same-name client: restore log, exact list/ammo/perks/score 4321, after-4 s intact; `after-reconnect.png`. |
| `reconnect1-drop-m1b` | 20 PASS / 0 FAIL | Abrupt drop (old client process killed, no `/disconnect`; server `1:Player1 EXE_TIMEDOUT` / `CS_ZOMBIE -> CS_FREE` under `sv_timeout 20`), then same-name client: restore log and all exact state checks, score 4321, after-4 s intact; `after-reconnect.png`. |
| `reconnect0-m0d` | 27 PASS / 0 FAIL | `bo1_late_join_mode 0`: reconnect takes `path=spectator`, no restore before respawn, spectating body is starter-only (`ss=spectator al=1 h=100 maxh=100 score=4321` restored by existing points path, `list=[knife_zm,m1911_zm,stielhandgranate]`, perks empty); after `endround` restore log and all saved state restored; stock round-start grenade award raised frag `1/1 -> 2/2` (normal round-start behavior); `after-mode0-respawn.png`. |
| `alttest4` | 19 PASS / 0 FAIL | `zombie_theater`, PaP M16 (`m16_gl_upgraded_zm` 17/88) + alt-mode `gl_m16_upgraded_zm` (clip requested 2 clamped by engine to max 1, stock 5), alt mode selected before disconnect: restore keeps both rows (`alt=m16_gl_upgraded_zm`), current `gl_m16_upgraded_zm`, `psweapon/cmdweapon=gl_m16_upgraded_zm`, score 2468, 2 perks; `after-alt-reconnect.png`. |
| `neg-dvar0` | 16 PASS / 0 FAIL | `bo1_reconnect_restore_profile 0`: `kbcoop_loadout ... disabled player=Player1 key=Player1 dvar=0`, no capture/restore after reconnect, fresh body `h=100 maxh=100 score=500 num_perks=0`, `perks=[]`, `list=[knife_zm,m1911_zm]`, `kbcoop_points apply ... source=initial points=500`, after-4 s still 500; `after-dvar0.png`. |
| `neg-persist0` | 15 PASS / 0 FAIL | `kbcoop_join_points_persist 0` with default restore dvar: loadout restored (Ray Gun 7/13 options 5, 4 perks, 3 primaries, monkey/frag, etc.) while points apply `source=initial points=500`, not saved 4321, no `source=restore`; after-4 s still 500; `after-persist0.png`. |
| `neg-pointsdisable` | 14 PASS / 0 FAIL | `kbcoop_join_points_disable 1`: `kbcoop_points "disabled t=0"`, no points apply, loadout still restored (`num_perks=4`, exact guns) with `score=0`; after-4 s 0; `after-pointsdisable.png`. |
| `neg-differentname` | 22 PASS / 0 FAIL | Player1 disconnects; new joiner `Player3` connects: fresh `h=100 score=500 num_perks=0`, `perks=[]`, starter `[knife_zm,m1911_zm]`, no restore for Player3; then Player1 reconnects with Player3 still in game and restores its own full 4321 profile; Player3 remains fresh/starter; `after-differentname.png`. |
| `neg-death2` | 18 PASS / 0 FAIL | `setup_death` (score 3456, Juggernog, Ray Gun 5/12, Monkey 1/1, frag 2/2) -> `down` -> bleedout to spectator -> `endround` -> respawn: loadout cleared on death (`clear ... reason=death_notify`), respawn is fresh `h=100 maxh=100 num_perks=0 score=3276`, `perks=[]`, starter list only, no saved Ray Gun/Monkey, no loadout restore log; score drops 3456->3276 by the stock 5% downed penalty (`penalty_downed`, rounded up to ten) and is kept, not reset; `after-normal-death-respawn.png`. |
| `neg-diedisconnect` | 19 PASS / 0 FAIL | Down/bleedout to spectator, loadout cleared, `/disconnect` while dead, reconnect same name: fresh body (`h=100 maxh=100 score=3276 num_perks=0`), no saved perks/guns/equipment, no loadout restore log, points restored from the existing session record (`source=restore points=3276`); `after-dead-disconnect-reconnect.png`. |
| `neg-gameover2` | 15 PASS / 0 FAIL | `/rcon bo1_gameover_force` with 2 clients, `/disconnect` and `/connect` during game over: reconnect sees game-over flag and stays `ss=intermission` (no live playing spawn), loadout cleared on `state_intermission`, no loadout restore/capture after reconnect, no `kbcoop_join playing`; Task 82/85 state not disturbed; `after-gameover-reconnect.png`. |
| `neg-twoplayer2` | 30 PASS / 0 FAIL | Two named players with distinct profiles (Player1 `setup_a` score 4321 / 4 perks / PaP M1911+Ray Gun+Thompson+Monkey; Player2 `setup_death` score 3456 / Jugg only / Ray Gun 5/12+Monkey+frag): Player2 reconnects first and restores only Player2 state while Player1 is untouched; Player1 reconnects later and restores only Player1 state; each restore log contains its own guns only, each restore occurs once, lists have no duplicates, both intact after 4 s; `after-twoplayer.png`. |

Additional observations from the runs:

- `kbcoop_loadout` evidence lines: `capture` shows character changes with
  per-gun `clip/stock` and `o<options>` (`ray_gun_zm(7/13)o5`), `restore`
  logs the saved summary and `pts=<score>`, `clear` logs
  `reason=death_notify` or `reason=state_intermission`, `disabled` logs
  `dvar=0`. All restored values match engine getters (no value above engine
  limits; the alt-mode clip request of 2 was clamped to engine max 1 before
  capture and restored as 1).
- Perk effects: Juggernog restored max health (`h=250 maxh=250` versus fresh
  `h=100 maxh=100`), Mule Kick allowed three primaries with no
  `player_too_many_weapons_monitor` point drain over 4 s, Quick Revive,
  Speed Cola, Double Tap etc. are present in `GetPerks()` and were restored
  through stock `give_perk`.
- Checked all 14 listed runs' server and client logs: 0 server `Com_ERROR`,
  0 unexpected client `Com_ERROR` (only the intentional
  `PLATFORM_DISCONNECTED_FROM_SERVER` from `/disconnect` or
  `Server Disconnected - Kicked` from `/rcon kick`), 0 script runtime/compile
  errors, 0 assertion lines.
- Each `PASS-FAIL.txt` is under the run directory named above; screenshots
  are PNGs in the same run directory.

## Limitations and notes

- Session-only in `level`, as specified: a map change, server restart or the
  default dedicated empty-server reset (`bo1_empty_reset`) clears the saved
  loadout and points. Reconnect tests keep a second client connected (or use
  the probe's test-only `bo1_empty_reset 0` where noted) so the session
  survives.
- Stock behavior still applies after restore: in `bo1_late_join_mode 0` the
  next round-start grenade award can raise a saved frag count (observed
  `1/1 -> 2/2`), and a normal co-op down applies the stock 5% downed point
  penalty (`3456 -> 3276`) while the saved points record itself is kept and
  not reset. Task 89 does not change normal death/points rules.
- A solo `/disconnect` latches Task 82/85 game over (`bo1_gameover: server
  latch set`) before any reconnect can occur; the rejoin is held in
  `ss=intermission` with no live playing body and no loadout restore (extra
  observation in `%TEMP%\opencode\task89\neg-soloqr2\`, not counted as a pass
  run because that script still expected a playing respawn). Therefore the
  solo Quick Revive restore branch is implemented conservatively (counter
  preservation before stock `give_perk`) but not directly reachable through
  normal solo disconnect; co-op Quick Revive restore is validated in the
  mode 1/0 and two-player runs.
- The validation harness uses the temporary probe mod to set up realistic
  inventory states; no real box purchase animation/machine purchase was
  scripted. All restore calls use the same builtins/stock helpers described
  above.
- Speed Cola/Double Tap were verified as owned via `GetPerks()` and stock
  `give_perk` path, not by a timed reload benchmark. Weapon `model` was saved
  and passed through on restore but the test weapons used model 0; weapon
  options were verified with `o=5` on Ray Gun.
- No Wine/LXC run was needed; nothing outside `build-dist\Release\BO1Zombies.exe`
  and the temporary `build-dist\Release\mods\task89probe\` probe directory was
  built or deployed. No push was made.
