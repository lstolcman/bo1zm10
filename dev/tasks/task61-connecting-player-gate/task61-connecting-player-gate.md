# Task 61 — a connecting player must not be a playable body / zombie target, and must show CONN

**Status: DONE 2026-11-30**

Source note (reference only, do not edit): `todos/bugs/connecting-player-visible-before-load.md`.

## Goal

While a client is connecting / loading, a zombie server must:

1. **No body until the reveal.** Not replicate or render that client as a playable body
   before it has reached `CS_ACTIVE` (`SV_ClientEnterWorld` → `ClientBegin`, the `begin`
   notify) **and** finished the client-side black hold + fade-in that starts at its first
   snapshot (`CL_FirstSnapshot` → `CG_SP_ScreenFadeIn(500, 750)`). The body must appear at
   the normal fade-from-black point, not while the joining client still sees the loading
   screen.
2. **Scoreboard CONN, not 999.** A `CS_CONNECTED` / `CS_CLIENTLOADING` client keeps its
   scoreboard row, but the ping cell shows `CONN` instead of `999`. Once `CS_ACTIVE` the
   row shows the real ping. The Task 19 ping-column layout is unchanged.
3. **Not a zombie target.** Before the reveal the client must not be damageable or
   targetable (no `task8_hurt`, no `bo1_death`, no down). Once the reveal has happened it
   behaves normally.

## What the baseline actually does (measured before the fix)

On HEAD `cd70545` (Task 60 release exe, SHA256 `E4C46F6D...60A9BE`), a dedicated
`zombie_cod5_prototype` server with one in-world observer and a `bo1_late_join_mode 1`
joiner shows:

- `spawn_client` (`mods/kbcoop/.../_kbcoop.gsc`) is **not** called at `SV_DirectConnect`.
  The retail `Callback_PlayerConnect` defers it to the first script frame after
  `ClientBegin`: the `kbcoop_join_mode` line has `n` counting the joining client itself and
  lands on the same server tick as `Going from CS_CLIENTLOADING to CS_ACTIVE`.
- At `CS_ACTIVE` the joiner's client is still on the `MENU_INTEL LOADING...` screen
  (`CL_FirstSnapshot` arms 500 ms black + 750 ms fade), while `kbcoop_spawn_immediate`
  already spawns it (`kbcoop_join state ... ss=playing h=100` 100 ms later) and
  `bo1_slots`/`SV_DirectConnect` show the row. So the *body exists during the client's
  loading/fade screen*, which is the owner's report; before `CS_ACTIVE` there is no
  `ClientSpawn`, hence no linked/damageable body in the baseline.
- The scoreboard row exists from `CS_CONNECTED` on and shows `999`: `SV_CalcPings` sets
  `client_t.ping = 999` for every non-`CS_ACTIVE` client and `G_UpdateClientInfo` copies
  it into `sess.cs.score.ping`. The row is in the snapshot from
  `sv_snapshot_mp.cpp:2281` (`header.state >= CS_CONNECTED`).

Task 61 therefore has two independent changes: hold the spawn until the reveal has
finished, and mark the not-yet-active client's snapshot row with a CONN sentinel.

## Fix design

- `mods/kbcoop/maps/kbcoop/_kbcoop.gsc` `spawn_client`: after the points threads,
  `self endon("disconnect")`; if the client is not yet in `getplayers()` (i.e. not
  `CON_CONNECTED`, `ClientBegin` not run), log `kbcoop_join_wait t=...` and
  `self waittill("begin")`; log `kbcoop_join_begin t=...`; then wait the reveal delay
  (`bo1_join_reveal_ms`, default 1500 ms = the 500+750 ms client fade plus margin) and
  log `kbcoop_join_spawn t=...` before the existing normal / spectator / immediate branch
  runs. No `ClientSpawn` can therefore happen before `CS_ACTIVE`, and none happens while
  the joining client is still black; the entity stays unlinked (`takedamage = 0`,
  no snapshot body, not a zombie target) until then.
- `src/server_mp/sv_snapshot_mp.cpp` clientState loop: for `header.state < CS_ACTIVE`
  clients only, set the snapshot row's `score.ping` to the `PING_BITS` sentinel `1023`
  (the field is 10 bits; `-1` would be truncated to 1023 on the wire anyway) and
  `attachedVehEntNum = 1023`, so the row is safe before the first `ClientEndFrame` (item 9
  `cg_snapshot_mp.cpp:1210 attachedVehEntNum != 0`). The general `ClientConnect` root
  cause stays with item 65.
- `src/cgame_mp/cg_snapshot_mp.cpp` `CG_CopyScoreFromClientState`: map the wire sentinel
  `1023` to `-1` (CONN) before the `cg_ScoresPing_Interval` multiply.
- `src/cgame/cg_sp_hud.cpp` `CG_SP_DrawClientScore` case 3 (zombies Tab board) and
  `src/cgame_mp/cg_scoreboard_mp.cpp` `LCT_PING` (MP board): draw `CONN` when
  `score->ping < 0`, otherwise the number. No layout change.
- `src/cgame_mp/cg_snapshot_mp.cpp` `CG_UpdateClientSnapshot`: skip `CG_UpdatePlayerDObj`
  for a snapshot client whose wire ping is the CONN sentinel (belt and braces: no DObj is
  built for a connecting slot even if an entity delta ever arrives).

## Runs

Mode A (dedicated, 640x480, `zombie_cod5_prototype`, `bo1_late_join_mode 1`):

- control on the Task 60 exe: observer in a live round (round started with
  `bo1_expectedplayers 1`), one late joiner. JPGs/Tab during the joiner's
  `CS_CLIENTLOADING` (row 999) and at `CS_ACTIVE`/fade (body spawned while the joiner's own
  window is still `MENU_INTEL LOADING...`), joiner log (`CL_InitCGame`), host
  `kbcoop_join` / `SV_DirectConnect` / `bo1_slots` lines.
- fixed exe: same shape; during the load and the joiner's black/fade no body and the row
  shows `CONN`; after the reveal the body exists and the row shows the real ping.
- 10-player round: dedicated + 10 joiners launched together, `task8_probe2 n=10`, all
  `ss=playing`, no `Com_ERROR`.

Mode B (headed listen host, CREATE MATCH → Start Match, 640x480): host in a live round
plus a headed joiner (direct `+connect`, not the HTA join path that hits the known
`EXE_CONFIGSTRINGMISMATCH`); host JPGs/Tab of the joining row/body before and after the
reveal.

Item 9 repro after the fix: headed listen host + 9 joiners launched together; report
whether `cg_snapshot_mp.cpp(1210)` still fires.

## Acceptance

- control: joining row `999` while `CS_CLIENTLOADING`; body already spawned at
  `CS_ACTIVE` while the joiner's own window is still `MENU_INTEL LOADING...`;
- fixed: no body and `CONN` during the load/fade; body appears at the reveal; real ping in
  the same row afterwards; no `task8_hurt` / `bo1_death` for the connecting player before
  the reveal;
- late-join mode 1 still spawns and mode 0 still spectates;
- a 10-player round still starts (`task8_probe2 n=10`, all `ss=playing`);
- no new `Com_ERROR`/assert/crash folder except the known item 9 assert if reproducible;
- one commit, `docs/task61-connecting-player-gate.md`, tracked JPGs,
  `dev/tasks/README.md`, `handoff.md`, `PROGRESS.md`.

---

## Result / detailed summary

DONE 2026-11-30. Full write-up: `docs/task61-connecting-player-gate.md`.

- **What the control actually shows.** The baseline task-60 exe (`E4C46F6D...60A9BE`,
  old `mods/` at `cd70545`) has no body before `CS_ACTIVE`: the retail
  `Callback_PlayerConnect` already defers `spawn_client` to the first script frame after
  `ClientBegin` (the wrapper entry logs `active=1`, and the `kbcoop_join_mode` line lands
  on the same server tick as `Going from CS_CLIENTLOADING to CS_ACTIVE`). The bug window
  is the client's **post-snapshot reveal**: `CL_FirstSnapshot` sets `CA_ACTIVE` (the client
  starts sending the usercmds that make the server call `SV_ClientEnterWorld`) and then
  calls `CG_SP_ScreenFadeIn(500, 750)`, so for ~1.25 s the joining client still shows
  `MENU_INTEL LOADING...` while the server has already spawned a linked, damageable body.
  Measured control (`t61-probe2b`, late mode 1): `kbcoop_join_mode t=46650 path=immediate`,
  `kbcoop_join state t=46750 ss=playing h=100`, joiner screenshot at CS_ACTIVE+0.4 s still
  on the loading screen. The scoreboard row existed from `CS_CONNECTED` and showed `999`
  (`SV_CalcPings` forces it), JPG `task61-control-999.jpg`.
- **Root cause.** `spawn_client` (and both late-join branches) spawned as soon as
  `ClientBegin` had run, without waiting for the client-side reveal that starts at the
  first snapshot. The snapshot also sent the `CS_CONNECTED`/`CS_CLIENTLOADING` row
  verbatim: ping 999 and, before the first `ClientEndFrame`, `attachedVehEntNum 0`
  (the item 9 cgame assert).
- **Fix.** `mods/kbcoop/.../_kbcoop.gsc`: `spawn_client` logs `kbcoop_join_wait`,
  waits for `begin` when the client is not already `CON_CONNECTED`, logs
  `kbcoop_join_begin`, then holds every path for `bo1_join_reveal_ms`
  (default 1500 ms = the 500+750 ms fade plus margin; `0` restores the old timing) and
  logs `kbcoop_join_spawn` before the normal/spectator/immediate branch. The client
  therefore has no `ClientSpawn` (no linked body, `takedamage = 0`, no sentient body to
  hit) during load or the black/fade. `sv_snapshot_mp.cpp` marks only rows below
  `CS_ACTIVE` with the 10-bit `PING_BITS` sentinel 1023 and `attachedVehEntNum 1023`;
  `cg_snapshot_mp.cpp` maps 1023 to `-1` and skips the player DObj for such rows;
  `cg_sp_hud.cpp` (zombies Tab board) and `cg_scoreboard_mp.cpp` draw `CONN` for
  `ping < 0`. No layout change and no row removal.
- **Validation.** Final Release `dist\game` exe SHA256
  `DDEF4AB6AAB6153358C46F6DC01AD9609308B3C1A26B6F8882B4CDC3C2B7E1F1`,
  `version.txt` `cd70545...-dirty` (Mode A `t61-fix1` ran on the earlier incremental
  `49730CC0...` with the same C++/GSC, before the `active=` log; the final exe was used
  for `t61-mode0`, `t61-10p` and all Mode B runs). Mode A (`t61-fix1`, `t61-mode0`): the
  joiner's `kbcoop_join_spawn` is exactly 1500 ms after `kbcoop_join_begin`;
  `ss=spectator h=0` until then, `ss=playing` 100 ms later; board `CONN` during load and a
  real ping (21-26) afterwards (`task61-fixed-conn.jpg`, `task61-fixed-ping.jpg`). Mode 0
  still logs `path=spectator` and `ss=spectator`. Ten-player dedicated (`t61-10p`):
  `start_of_round t=73800 n=10 unfrozen=10 invuln_off=10`, `task8_probe t=70050 n=10`
  all ten `h=100 ss=playing`, every joiner spawn 1500 ms after its begin. Mode B
  (`t61-mb-obs4`, CREATE MATCH + Start Match, host invulnerable): host board `CONN` then
  26 (`task61-modeb-conn.jpg`, `task61-modeb-ping.jpg`). Item 9 repro (`t61-mb-repro`,
  listen host + 9 joiners launched together): no `cg_snapshot_mp`/`attachedVehEntNum`
  assert in any client log. HTA host/join smoke: host `Server: zombie_cod5_prototype`,
  client `CS_CONNECTED -> CS_CLIENTLOADING`, `CL_InitCGame 6.51 s`, then the known
  never-`CS_ACTIVE` client-load stall (unchanged, later item). No `Com_ERROR`, no crash
  folder; the only deaths were normal zombie downs after the tests.
- **Limitations.** The joining body itself is not in the observing client's field of view
  in the captured control/fixed frames (the immediate spawn picks the farthest
  `initial_spawn_points` struct, 191-198 units away behind the start-room geometry), so
  the body evidence is the server `ss`/`h` timeline plus the joining client's own
  `MENU_INTEL LOADING...` frame, not a body JPG. The 1500 ms reveal is a constant from
  `CL_FirstSnapshot`'s 500+750 ms fade; `bo1_join_reveal_ms` overrides it. The general
  `ClientConnect`/`sess.cs` zeroing root cause is untouched (item 65); the item 9 assert
  did not fire because connecting rows are sanitized, not because the root cause is gone.

