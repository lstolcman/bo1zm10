# Task 89 - restore guns, ammo, perks, points and equipment when a disconnected or kicked player reconnects

Status: DONE 2026-12-20 (branch `task89-reconnect-loadout`)

Branch: create from `main` when starting (for example
`task89-reconnect-loadout`)

GitHub issue: none

## Goal

When a player is disconnected from a running zombie match (kicked, console
`/disconnect`, timeout, network drop) and reconnects to the same server session
with the same player name, their next real spawn restores the character state
they had when they disconnected:

- **guns/ammo/Pack-a-Punch:** all held primary and secondary weapon names
  (including up to three primaries when Mule Kick is owned and any
  Pack-a-Punch upgraded variants), each gun's loaded clip and reserve stock,
  alternate-mode ammo (for example the M16 grenade launcher), weapon
  options/camo and model, and the weapon they had selected;
- **perks:** the perks they owned (Juggernog, Speed Cola, Double Tap, Quick
  Revive, Stamin-Up, PhD Flopper, Deadshot Daiquiri, Mule Kick, etc. as
  available on the map);
- **points:** their points balance, through the existing session points
  record;
- **equipment/offhand:** held lethal/tactical equipment (frag grenades, monkey
  bombs, etc.), their counts, and the selected offhand/equipment class.

Existing rejoin timing stays unchanged and is governed by `bo1_late_join_mode`.

Focus is zombie maps only. Do not change multiplayer maps.

## Agreed decisions (owner, 2026-12-20)

- **Scope:** the full restorable character state for the session: guns,
  ammo/Pack-a-Punch state, perks, points and equipment/offhand. Not restored:
  kill/headshot/down stats, disk/HWID persistence, multiplayer.
- **Lifetime:** session only, in memory in `level` (same lifetime as the
  existing points record). A server restart or map change clears it.
- **Rejoin timing:** keep the existing behavior, adjusted by
  `bo1_late_join_mode`:
  - `0` (default): a mid-round reconnect spectates until the next round's
    spawn, then respawns with the restored state;
  - `1`: immediate spawn with the restored state;
  - normal spawn paths (round has not started, or any other real spawn) also
    restore on that connection's first real playing spawn.
- **Death rule:** normal death keeps today's zombie behavior — guns, perks and
  equipment are lost on death/respawn, while points are kept. Clear the
  saved guns/perks/equipment snapshot when the player dies or is
  dead/spectating. If a player disconnects while dead/spectating (or dies
  before disconnecting), the reconnect starts with the normal starter loadout,
  no saved perks and normal default equipment — not pre-death state. Points
  continue to follow the existing kbcoop session points record in that case.
- **Identity:** reuse `kbcoop_player_key()` (player name in practice, the same
  key as the session points record). Reconnecting with a different name does
  not restore; duplicate names collide as they already do for points.
- **Toggle (owner, 2026-12-20):** defined by server dvar
  `bo1_reconnect_restore_profile` (renamed by the owner from
  `bo1_reconnect_restore_loadout` because it gates the full restorable
  profile, not only guns):
  - `1` (default): restore the saved guns/ammo/Pack-a-Punch loadout, perks,
    equipment and session points after rejoin;
  - `0`: no restore — the reconnecting player starts from scratch: normal
    starter loadout, no saved perks, default equipment, and the fresh-player
    initial points grant instead of the saved session points (capture/restore
    off for the new restore path). The existing `kbcoop_join_points_persist`
    and `kbcoop_join_points_disable` dvars still apply independently.

## Context and current behavior

- Every drop reason (kick, `/disconnect`, timeout, transmit error) reaches
  `SV_DropClient` -> `SV_FreeClient` -> `ClientDisconnect`
  (`src/client_mp/g_client_mp.cpp:784`). `ClientDisconnect` notifies
  `menuresponse` with `disconnect`, calls `Scr_PlayerDisconnect` (executes
  `CodeCallback_PlayerDisconnect` from `maps/_callbacksetup`), then
  `G_FreeEntity` and `ClientClearFields`. On reconnect the client is a new
  entity; stock zombie spawn gives the fresh starting state, so the previous
  guns, perks, equipment and session points restoration are the only
  continuity paths.
- `mods/kbcoop/maps/kbcoop/_kbcoop.gsc` is the co-op default mod and already
  owns per-connect/session state:
  - `wrap_spawn_client()` replaces `level.spawnClient` (saving
    `level.kbcoop_spawn_client`); `spawn_client()` runs on every connect.
  - `spawn_client()` starts `kbcoop_apply_join_points()` and
    `kbcoop_track_points()`, waits for `begin`/reveal (`bo1_join_reveal_ms`),
    then runs the normal, Task 56 immediate (`kbcoop_spawn_immediate`) or
    spectator path. Late-join round-end respawn is `respawn_between_rounds()`.
  - Points use `kbcoop_player_key()` (name fallback) and in-memory
    `level.kbcoop_saved_points` / `level.kbcoop_has_record`
    (`kbcoop_points_init`, `kbcoop_capture_initial_points`,
    `kbcoop_apply_join_points`, `kbcoop_track_points`,
    `_kbcoop.gsc:436-597`). The tracker writes `self.score` every 1 s while
    connected; the apply thread restores the saved value only when a
    connecting player still has score 0, and normal death/respawn does not
    reset or refarm points. Saved-points lookup happens in connect, not at
    spawn.
  - `self waittill("spawned_player")` is the existing signal used after a body
    spawn (see `unfreeze_after_spawn`, `kbcoop_join_spot_cleanup`).
  - The existing points code is the starting point for the session points
    part: do not duplicate or double-grant points; extend it for the new
    toggle and verify it alongside the restored loadout.
- Relevant existing GSC player builtins in
  `src/game_mp/g_client_script_cmd_mp.cpp`:
  - Weapons: `GetWeaponsList` (zombie mode includes alternate modes),
    `GetWeaponsListPrimaries`, `HasWeapon`, `GetCurrentWeapon`,
    `GiveWeapon(name, model, options)` (`G_GivePlayerWeapon` +
    `G_InitializeAmmo`), `TakeWeapon`, `SwitchToWeapon`;
  - Ammo: `GetWeaponAmmoClip`/`GetWeaponAmmoStock` and
    `SetWeaponAmmoClip`/`SetWeaponAmmoStock`;
  - Perks: `GetPerks`, `SetPerk`, `UnsetPerk`, `ClearPerks`, `HasPerk`. In
    zombie/SP levels `SetPerk` calls `G_SP_SetPerk`
    (`src/game_sp/g_sp_player_state.cpp:17-100`), which updates the SP side
    storage (`G_SP_PlayerBuiltinState(...).perks`), the session perk bits and
    matching KB `ps.perks` bits (including `specialty_endurance`).
  - Offhand/equipment: `GetCurrentOffhand`, `SwitchToOffhand`,
    `SetOffHandPrimaryClass`/`SetOffHandSecondaryClass`,
    `GetOffHandPrimaryClass`/`GetOffHandSecondaryClass` and
    `ps.offHandIndex`; probe how held offhand items (frag grenades, monkey
    bombs) show up in `heldWeapons[]` and how their counts are read/set.
  - `getguid`/`getxuid` exist but are zero/not stable in this LAN setup, which
    is why points fall back to the player name.
- A spectator's `client->ps` can be replaced with the observed player's ps in
  `ClientEndFrame` (`src/client_mp/g_client_mp.cpp:764`), so snapshot only when
  `sessionstate == "playing"` and the player is alive. Verify the actual
  `sessionstate`/`IsAlive` values on death, bleeding out and respawn in the
  probe.
- `maps/_callbacksetup.gsc` is retail script; an engine-side or GSC hook must
  not overwrite it. Check in the probe whether a thread waiting on the
  disconnect/death notify can snapshot before fields are cleared; otherwise
  periodic polling is the fallback.
- Mule Kick (`specialty_additionalprimaryweapon`) allows a third primary
  weapon; restoring perks and three primary guns in the wrong order may drop
  or reject one. Probe and document the working order.
- Task 82/85 game-over/intermission reconnects hold the client without a live
  body; do not disturb that state. Task 61 reveal gating and Task 56 late-join
  behavior must not change.

## Implementation plan

### 1. Probe first

Run headed clients + dedicated server and log under
`%TEMP%\opencode\task89\`:

- What `GetWeaponsList()` / `GetWeaponsListPrimaries()` return at spawn, after
  wall buys and box weapons, after Pack-a-Punch, for alternate-mode or
  dual-wield guns, and with Mule Kick's third primary.
- When `spawned_player` fires relative to stock starting-gear/perk/equipment
  assignment, and whether a spectator spawn fires it (a spectator spawn must
  not consume the pending restore).
- `sessionstate`, `IsAlive`, health, perk list (`GetPerks()`), equipment and
  weapon lists during death, spectating, round-end respawn and immediate
  spawn. Confirm normal death clears perks/equipment and keeps points.
- How offhand equipment is represented (weapon names, `heldWeapons[]` vs
  `offHandIndex`, clip/stock ammo counts, `GetOffHand*Class`, current offhand)
  and the working calls to restore frag grenades/monkey bombs and selection.
- How perks are restored: `GetPerks()` round-trip through `SetPerk` at spawn,
  health with Juggernog, movement with Stamin-Up, reload with Speed Cola,
  Mule Kick + third primary order, Quick Revive (solo vs co-op) and whether
  any extra script state or HUD/model refresh is needed beyond `SetPerk`.
- Whether a GSC thread can capture the state at disconnect/death
  (`CodeCallback_PlayerDisconnect` / notify ordering) before client fields are
  cleared; if not, measure the polling interval needed for acceptable ammo and
  points accuracy.

### 2. Read-only snapshot builtin (engine)

Add a small read-only player GSC builtin in
`src/game_mp/g_client_script_cmd_mp.cpp` (prototype in the matching header,
register in the function table) that returns the player's held guns from
`client->ps.heldWeapons[]` plus ammo and offhand/equipment state:

- real guns: primary and secondary rows (all slots; up to three primaries with
  Mule Kick), excluding alternate modes, knife/melee and equipment; it is fine
  to return alternate-mode rows marked so ammo can be restored on them without
  re-giving them;
- per gun row: weapon name (`BG_WeaponName`), model, `options.i`, clip count,
  stock count (using the same clip-only / non-clip rules as the existing ammo
  builtins), and whether it is the current weapon;
- equipment/offhand rows: weapon name, clip/stock counts, the selected offhand
  (`offHandIndex` / current offhand name) and offhand class selection if GSC
  cannot get them cleanly from the existing builtins;
- verify `G_GivePlayerWeapon`/`G_InitializeAmmo` behavior when restoring
  upgraded names, alternate modes and offhand items.

If a pure-GSC implementation using existing builtins can read/give everything
reliably on every map, it is acceptable; document why in the write-up. The
builtin must compile in the single Windows target without new warnings.

### 3. Record the session state (kbcoop GSC)

In `mods/kbcoop/maps/kbcoop/_kbcoop.gsc`:

- Add session-only in-memory records in `level`, keyed by
  `kbcoop_player_key()` (same naming style as `kbcoop_saved_points` /
  `kbcoop_has_record`):
  - saved weapons/ammo/current gun;
  - saved perks from `GetPerks()`;
  - saved equipment/offhand and selected class;
  - points continue in the existing points record.
- Track while the player is `sessionstate == "playing"` and alive: weapon,
  perk and equipment changes (immediately or on a short poll) and ammo/points
  updated at a short interval (existing points is 1 s; the new restore poll
  should be ~0.25 s) so a kick loses at most the last fraction of a second.
  If the disconnect callback/notify snapshot proves reliable, use it as the
  final snapshot too; otherwise note the polling tolerance as a limitation.
- Clear the saved guns/perks/equipment when the player dies or enters
  dead/spectator state (use the death notify if verified, plus the state
  check), so normal zombie death loses gear and disconnecting while dead does
  not restore pre-death state. Do not clear the existing points record on
  death. Do not clear on a reconnect before the first playing spawn.
- Honor `bo1_reconnect_restore_profile` (default `1` = yes, restore after
  rejoin; `0` = no restore, start from scratch / capture+restore off for the
  new path). In `kbcoop_apply_join_points()`, when the dvar is `0`, do not use
  the saved session points record — fall through to the fresh-player initial
  grant path; keep `kbcoop_join_points_persist`/`kbcoop_join_points_disable`
  working. When the dvar is `1`, existing points restore behavior is kept.
- Leave the points hooks and `kbcoop_spawn_client` call path intact.

### 4. Restore on the reconnect's first real spawn

- In the connect path (`spawn_client`), start a restore thread that waits for
  `spawned_player` while `sessionstate == "playing"`; ignore spectator spawn
  notifies.
- On the first real spawn of the connection, if a saved record exists for the
  key, wait for stock starting-state assignment to finish (verify exact timing
  in the probe), then:
  - restore perks via `SetPerk` for each saved perk (probe whether before or
    after giving guns so Mule Kick's third primary is accepted; verify active
    effects and no stale/unwanted perks);
  - reconcile guns against the fresh spawn list: remove default guns not in
    the saved list (for example the starting M1911 when the saved set
    differs); give each saved gun that is not already held with
    `GiveWeapon(name, model, options)`; apply saved clip and stock ammo to
    each saved weapon, including alternate-mode ammo, clamping/using the stock
    engine setters; switch to the saved current weapon when held;
  - restore equipment/offhand items and counts, then the selected offhand
    class/current offhand (probe the working calls; avoid double-adding default
    equipment);
  - points have already been restored at connect by the existing
    `kbcoop_apply_join_points()` path (now gated by the dvar); confirm the
    final score matches the saved balance with no double grant;
  - consume the pending restore once per connection and log the result.
- Do not re-apply on normal respawns later in the same connection; the tracker
  owns the record from then on. Do not break spectator, Task 61 reveal,
  `bo1_late_join_mode` 0/1, Task 82/85 game-over reconnect state, or existing
  points behavior/dvars.
- Log `kbcoop_loadout` evidence lines (capture/clear/restore/disabled) and keep
  them concise.

## Scope

- Implement the feature in `mods/kbcoop/maps/kbcoop/_kbcoop.gsc`, the small
  engine builtin in `src/game_mp/g_client_script_cmd_mp.cpp` (+ header), and
  any comment/docs updates needed for the dvar.
- Do not touch `todos/` (reference only), `bugs/` (owner logs), multiplayer
  maps, or unrelated mods.
- Write `docs/task89-reconnect-loadout.md` with what happened, conditions,
  root cause/design, implementation, validation, evidence, and limitations.
- Fill the result section below, update the Task 89 row in
  `dev/tasks/README.md` to DONE, and update the top `Current state` block of
  `handoff.md`.
- Rebuild the single Windows target per `COMPILING.md` if engine code changes;
  commit only this task's files with the detailed AGENTS.md commit format. Do
  not push.

## Validation

Owner validation rules:

- Zombie maps only; no multiplayer maps.
- Use full `BO1Zombies.exe` natively on Windows (client and
  `+set dedicated 1` server) and, if needed, the same exe under Wine 10 on
  Debian 13 LXC `root@192.168.100.113`. Do NOT use WSL, native Linux ELF, or
  `bo1zombies_dedicated.exe`.
- Always prefix command lines sent to game/server with `/` (for example
  `/rcon ...`, `/disconnect`, `/kick`) because unprefixed lines become chat.
- Headed Windows clients for visual verification, with screenshots and logs
  under `%TEMP%\opencode\task89\`.
- The LXC has limited RAM; leave the production Wine server on UDP 29000
  untouched. Use own run directories/ports and stop only own test processes.
- Do not use `bo1_testclient*` or `bo1_clientCommands` on the playable headed
  host.

Test plan:

- **Baseline repro first:** host + client on a zombie map, client buys/gets
  guns (including a Pack-a-Punch upgrade and partial ammo), buys perks,
  obtains/spends equipment (frags, monkey bombs) and spends points; then
  `/disconnect` or `/kick`; reconnect with the same name and confirm the
  current code starts fresh (no saved guns/perks/equipment; points from the
  existing session record only).
- **After fix (full scenario each for `bo1_late_join_mode 0` and `1`):**
  - `/disconnect` (client console) and server `/kick` -> reconnect same name:
    all saved guns, PaP variants, camo/options, clip/stock ammo, alt-mode ammo
    and selected weapon restored on the next real spawn;
  - all bought perks restored and effective (for example Juggernog health,
    Speed Cola reload behavior, Mule Kick third primary accepted, Quick Revive
    present);
  - points balance restored exactly once (no double grant);
  - monkey bombs and frag grenades restored with counts and selected
    offhand/class;
  - `bo1_late_join_mode 0`: mid-round reconnect spectates, then respawns at
    the next round end with the restored state; `1`: immediate spawn with the
    restored state.
  - Timeout/abrupt drop (for example `sv_timeout` or closing a client) where
    practical; confirm the record survives and restores.
- **Negative checks:**
  - Brand-new joiner gets the normal starter state, no restore.
  - Normal death -> respawn: guns, perks and equipment lost as today; points
    kept; saved guns/perks/equipment cleared.
  - Die, disconnect while dead/spectating, reconnect: no pre-death guns/perks/
    equipment; normal starter state; points follow the existing session
    record.
  - `bo1_reconnect_restore_profile 0`: reconnect starts from scratch with the
    normal starter loadout, no saved perks/equipment, and the fresh-player
    initial points grant, not the saved session points.
  - Reconnect with a different player name does not restore.
  - `kbcoop_join_points_persist 0` / `kbcoop_join_points_disable 1` still work
    as before alongside the new dvar; no double points.
  - Reconnect during game over/intermission (Task 82/85) stays held with no
    live body and no restore interference; R restart behavior unchanged.
  - Two different named players do not restore each other's state; no
    duplicate weapons/perks/equipment and no ammo above engine limits.
- Check server and client logs for `kbcoop_loadout` evidence, no new GSC
  script errors, no `Com_ERROR`, no asserts. Record exact PASS/FAIL results;
  do not claim a run you did not observe.

## Acceptance

- A disconnected/kicked player reconnecting under the same name gets their
  saved guns/ammo/Pack-a-Punch state, perks, points and equipment back on
  their next real spawn, following `bo1_late_join_mode` timing, with
  `bo1_reconnect_restore_profile 1` (default).
- `bo1_reconnect_restore_profile 0` starts from scratch (no restore, fresh
  points); normal death still loses guns/perks/equipment while keeping points;
  dead/spectating disconnects and different names do not restore.
- `docs/task89-reconnect-loadout.md`, filled result section, DONE registry row,
  and `handoff.md` state update are present.
- Working tree contains no unrelated changes; `bugs/` stays untouched and
  untracked; `todos/` is not modified.

## Out of scope

- Disk/HWID/Steam persistence across server restarts or map changes.
- Kill/headshot/down stats, scoreboard stats, or other non-points stats.
- Multiplayer maps and non-zombie modes.
- Changing normal zombie death/points rules or existing rejoin timing beyond
  following `bo1_late_join_mode`.
- Task 82/85 game-over camera/state, Task 86 ammo HUD, Task 87 single-exe
  cleanup, Task 88 explosion FX, or parked/stopped tasks.

---

## Result / detailed summary

DONE 2026-12-20 on branch `task89-reconnect-loadout` (start commit `e7d2e1d`), commit subject `task89: restore reconnect loadout profile`. Full write-up: `docs/task89-reconnect-loadout.md`.

What happened: on branch HEAD, a disconnected/kicked player reconnecting with the same name got a fresh spawn (starter M1911/knife, no perks/equipment, new health) with only the existing Task 8 session points restored. Baseline `%TEMP%\opencode\task89\baseline3\` 16 PASS / 0 FAIL confirmed it.

Fix: new read-only engine GSC builtin `kbcoop_loadout_snapshot` in `src/game_mp/g_client_script_cmd_mp.cpp` (+ header declaration and function-table registration) returns flat 12-field held-slot rows (name, model, options, clip, stock, current, inventory type, offhand class/slot, weapon class, clip-only, alt-mode base owner) plus selected/current offhand/class/weapon trailer. `mods/kbcoop/maps/kbcoop/_kbcoop.gsc` adds session-only, `kbcoop_player_key()`-keyed capture every 0.25 s while playing/alive/not downed, clears on `player_downed`/`death` notify and state fallback (not points), and restores on the connect's first real playing spawn after stock gear assignment. Restore order: stock `give_perk` for saved perks first (Mule Kick before third primary; Juggernog health/HUD/Quick Revive script state), remove extra fresh primaries, give saved primaries/alt-mode rows, reconcile equipment/offhand items and script-side lethal/tactical/mine/equipment vars, set exact clip/stock on all saved rows, switch back to saved current weapon (switching through `altOwner` first for an alt mode because the client rejects direct alt selection), restore offhand/current offhand and offhand classes. `bo1_reconnect_restore_profile` (default 1) gates capture/restore; `0` logs `disabled`, skips loadout capture/restore, and makes `kbcoop_apply_join_points` use the fresh-player initial grant; `kbcoop_join_points_persist`/`kbcoop_join_points_disable` still apply. Spectator spawns and intermission/game-over reconnects do not consume the restore. `mods/README.md` documents the dvar/log.

Build: `build-dist\Release\BO1Zombies.exe` rebuilt per COMPILING.md (`%TEMP%\opencode\task89\build2.log`, exit 0, no warnings), 11,856,384 bytes, SHA-256 `24F118E57FF0B1D220E01FAF64364BB0603C2625368450A357B0C4AB629EDA5E`, banner `BO1 e7d2e1d-dirty 2026-12-20T05:07:21Z Release Win32`.

Validation (Windows native headed clients + dedicated `BO1Zombies.exe +set dedicated 1`, all slash-prefixed console commands, evidence under `%TEMP%\opencode\task89\`; all 14 runs had 0 server/client Com_ERROR, 0 script runtime/compile errors, 0 asserts):
- `baseline3` 16/16 PASS: HEAD baseline starts fresh after `/disconnect`+`/connect`, points 4321 restored only from existing record, no loadout restore log.
- `reconnect1-m1c` 21/21 PASS: mode 1 `/disconnect`: full `setup_a` profile restored exactly (PaP M1911 2/9, Ray Gun 7/13 options 5, Thompson 11/77, Monkey 1/1, frag 1/1, 4 perks, score 4321, 3 primaries, selected Ray Gun/Monkey, offhand vars/classes), intact after 4 s; `after-reconnect.png`.
- `reconnect1-kick-m1c` 20/20 PASS: server `/rcon kick Player1` then fresh same-name client, same full restore.
- `reconnect1-drop-m1b` 20/20 PASS: abrupt old client process kill + server `EXE_TIMEDOUT` drop, then same-name client, same full restore.
- `reconnect0-m0d` 27/27 PASS: `bo1_late_join_mode 0`: spectator has starter loadout/no perks, no restore before round end, restore appears after `endround` respawn, all saved state/perks/score restored (stock round-start award raised frag 1/1 to 2/2); `after-mode0-respawn.png`.
- `alttest4` 19/19 PASS: `zombie_theater` PaP M16 + alt-mode `gl_m16_upgraded_zm` (engine-clamped clip 1, stock 5), selected alt mode restored after base-primary step, `current=gl_m16_upgraded_zm`, alt owner/ammo exact; `after-alt-reconnect.png`.
- `neg-dvar0` 16/16 PASS: `bo1_reconnect_restore_profile 0`: no loadout capture/restore, starter loadout, no perks, initial 500 points (`source=initial`), stable after 4 s.
- `neg-persist0` 15/15 PASS: `kbcoop_join_points_persist 0`: loadout restored, points initial 500, no `source=restore`.
- `neg-pointsdisable` 14/14 PASS: `kbcoop_join_points_disable 1`: no points apply, loadout restored with score 0.
- `neg-differentname` 22/22 PASS: new joiner Player3 gets fresh starter/500/no restore; Player1 later reconnects and restores own full state; Player3 unaffected.
- `neg-death2` 18/18 PASS: down/bleedout clears loadout (`death_notify`), round respawn is fresh starter/no perks/no saved gear, no restore log; stock 5% downed penalty took 3456->3276 and points stayed (not reset); `after-normal-death-respawn.png`.
- `neg-diedisconnect` 19/19 PASS: death/spectator then `/disconnect`/reconnect starts fresh, no loadout restore, points 3276 restored from existing session record.
- `neg-gameover2` 15/15 PASS: forced game over + disconnect/reconnect stays `ss=intermission` (no playing spawn), loadout cleared on `state_intermission`, no loadout restore/capture after reconnect.
- `neg-twoplayer2` 30/30 PASS: two named players with distinct profiles restore only their own guns/perks/points, each restore once, no duplicates or cross-restore, intact after 4 s.
Quick Revive co-op restore is covered in the mode 1/0 and two-player runs; Quick Revive solo logic is guarded (counter preserved before stock `give_perk`) but a dedicated solo `/disconnect` latches Task 82/85 game over before reconnect, so that branch was not reachable in normal solo flow. `bo1_empty_reset` / map changes clear the session as specified. No `bugs/`, `todos/` or multiplayer changes; temporary probe mod stays untracked under `build-dist\Release\mods\task89probe\`.
