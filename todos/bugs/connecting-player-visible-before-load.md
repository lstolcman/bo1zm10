# Connecting player appears in the world before it has loaded (ping 999, killable, cannot play) (reference)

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

While a player is connecting, its **model already appears in the game** even
though the player is still loading and the scoreboard shows **ping 999**. The
player can be killed by zombies, but is not loaded yet and cannot play.

Two requirements, recorded here together because they are the same "connecting
player" state:

1. **No body until loaded.** The player should "appear" only once the map and
   assets have loaded and the game is about to fade from black (the same moment
   a starting player is revealed after loading).
2. **Scoreboard status.** While trying to connect, the loading scoreboard should
   show **CONN** instead of **999** ping.

## Conditions

- Zombie dedicated server (`build-koledzy\Release`, 2026-11-29/30 build),
  normal play, several players connecting at once (10-player runs).
- Headed 640×480 clients, ultra-low settings.
- Observed during the connect/load window, before the joining client reaches
  the world; the server already has a player entity/model for that slot.

## Current behavior / why it can happen

- The server sends a `clientState` for every slot from `CS_CONNECTED` onward:
  `src/server_mp/sv_snapshot_mp.cpp:2281` (`if ( clients->header.state >=
  CS_CONNECTED )`), so a joiner is on the wire before it is `CS_ACTIVE`.
- `SV_DirectConnect` calls the game `ClientConnect` and then sets `CS_CONNECTED`
  (`src/client_mp/sv_client_mp.cpp:1098`, `:1113`); the game-side spawn/model
  path can therefore run before the client has finished loading its map/assets.
- The scoreboard's ping column has no real ping for a client that has not
  completed the handshake/load; it shows `999`.
- The loading panel (`bo1_waitnames`, Task 14b) already names loading players,
  but that is a separate HUD element from the in-world body and the scoreboard
  ping/status.

Related evidence in `todos/bugs/listen-host-attachedvehentnum-assert.md`
(lines 104-115): the snapshot includes every client from `CS_CONNECTED` on and
copies the game client state verbatim, so a client can appear before
`ClientSpawn`/`G_UpdateClientInfo` has run.

## Expected

- A joining client is not replicated as a playable body until it has loaded and
  reached the reveal/fade-from-black point.
- Until then the scoreboard shows **CONN** (or an equivalent connecting state),
  not `999`, and the player is not a valid zombie target.
- Once loaded, the player appears through the normal fade-from-black and can
  play.

## What to look at later

- The snapshot gate: `>= CS_CONNECTED` vs `>= CS_ACTIVE` for the player/model
  state (or suppressing the entity/model until the client is `CS_ACTIVE`).
- `ClientSpawn` / `G_SpawnPlayer` timing versus `SV_SendClientGameState` and the
  client's `CA_LOADING` -> `CA_ACTIVE` transition.
- Why zombies can target the not-yet-loaded body: the server-side player entity
  exists and is damageable; check the damage/target filters for
  `sessionstate`/connection state.
- Scoreboard status/ping code (`cg_scoreboard` / `CG_Scoreboard`), and whether
  `CONN` can be shown for `CS_CONNECTED`/`CS_CLIENTLOADING` clients.
- `bo1_waitnames` (Task 14b) and the `bo1_waitnames: N names (N loading)` lines.
- `docs/task11b-late-join.md` and `mods/kbcoop` for the late-join/spectator path.

## Reproduction plan (future task, not this note)

1. Dedicated server on `zombie_cod5_prototype` (or any zombie map), 10 expected
   players; `bo1_expectedplayers`/`bo1_strict_wait` so the group is controlled.
2. Ten headed 640×480 clients, ultra-low settings, from `build-koledzy\Release`
   (the `dist` runners / `%TEMP%\opencode\t54-headed10p.ps1` harness; per-client
   run folders keep the logs).
3. During the connect/load window:
   - watch the scoreboard on an already-loaded client: does the joiner show
     `999`, `CONN`, or a blank status?
   - watch the joining player's body in the world: is it visible, and can a
     zombie damage/kill it before the joiner fades in?
   - capture the joining client's log (`CS_*`, `CA_*`, `bo1_waitnames`) and the
     host's `sv_snapshot`/`SV_DirectConnect`/`ClientSpawn` lines.
4. Repeat 2-3 times; the window is short, so a slow client (or 10 clients on one
   machine) makes it easier to observe.

## References

- Owner report, 2026-11-30.
- `todos/bugs/listen-host-attachedvehentnum-assert.md` (snapshot includes
  `CS_CONNECTED` clients).
- `docs/task14b-waiting-list.md` (`bo1_waitnames` loading panel).
- `docs/task11b-late-join.md`, `mods/kbcoop/maps/kbcoop/_kbcoop.gsc`.
- `src/server_mp/sv_snapshot_mp.cpp:2281`,
  `src/client_mp/sv_client_mp.cpp:1098-1113`.
