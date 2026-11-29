# Spectator shows the observed player's ping instead of its own (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records a bug finding for a future owner decision. It is **not** a task
> and is not scheduled by the project task list (`PLAN.md`, `PROGRESS.md`,
> `handoff.md`, `dev/tasks/README.md`). Skip `todos/` during a task set. Do not
> change code, configs, mods or runner defaults because of this file.
>
> Promote it into a real task only after an explicit user decision.

Date: 2026-11-30

## Owner report

In spectator mode, the spectator's scoreboard/HUD shows the **observed player's
ping**, not the spectator's own ping.

Expected: the spectator sees their own connection ping (or a distinct spectator
row with it); the observed player's row keeps that player's ping. The two must
not be mixed.

## Conditions

- Zombie game with a spectator: a dead player, a late joiner on the kbcoop
  spectator path, or a player waiting for the next round.
- The spectator is watching another player (`ps.clientNum` / spectated client
  is the other player, not the spectator's own slot).
- Normal HUD/scoreboard (Tab) and the ping column added in Task 19.

## Likely mechanism / where to look later

- The ping column is drawn per client row from `clientInfo_t::score.ping`
  (`src/cgame/cg_sp_hud.cpp`, `CG_SP_DrawClientScore` case `3`, Task 19).
- The server fills `score.ping` from `SV_GetClientPing(clientNum)` /
  `svs.clients[clientNum].ping` (`src/server_mp/sv_main_mp.cpp:954`,
  `src/game_mp/g_active_mp.cpp`; see `docs/task19-ping.md`).
- In spectator mode `cg.snap->ps.clientNum` points at the **spectated** player.
  Any code that resolves "the local player's row" or "my ping" through
  `ps.clientNum` will show the observed player's ping. Check the scoreboard's
  local/highlighted row, the "you" indicator, and any HUD ping readout.
- Check whether the spectator's own `clientinfo` is `infoValid` and included in
  the rows (`CG_SP_DrawTeamOfClientScore` fills `s_scoreBarRows` from
  `bgs.clientinfo[i].infoValid`), or whether it is omitted while spectating, so
  the only ping visible is the observed player's.
- `bo1_waitnames` / the connecting-player state
  (`todos/bugs/connecting-player-visible-before-load.md`) is a related but
  separate status issue.

## Expected behavior

- Spectator's own row (or a dedicated spectator row) shows the spectator's own
  ping.
- The observed player's row shows that player's ping.
- Watching a different player must not change the spectator's own ping value.

## Reproduction plan (future task, not this note)

1. Dedicated server on `zombie_cod5_prototype` (or a listen host), 2+ players,
   headed 640×480, ultra-low settings.
2. Put one player into spectator mode (die, or join late mid-round with
   `bo1_late_join_mode 0`), then switch the observed player.
3. On the spectator's screen, open the scoreboard and record:
   - the spectator's own row ping (if any),
   - the observed player's row ping,
   - the server's `SV_CalcPings` / `clientState.score.ping` values for both slots.
4. Repeat 2-3 times, watching a different player each time; also compare with a
   non-spectating client's own ping.
5. Capture client JPGs and logs; the client log has the `clientState`/ping path.

## References

- `docs/task19-ping.md` (ping column implementation and the
  `SV_GetClientPing` -> `clientState.score.ping` -> cgame path).
- `docs/task11b-late-join.md` (kbcoop spectator late join).
- `todos/bugs/connecting-player-visible-before-load.md` (connecting-player
  status/ping).
- `src/cgame/cg_sp_hud.cpp` (`CG_SP_GetScoreboardInfo`, `CG_SP_DrawClientScore`),
  `src/server_mp/sv_main_mp.cpp:954`.
