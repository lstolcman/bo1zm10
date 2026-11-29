# 10-player zombies: the three mods

Three GSC mod folders make 10-player zombies work in this port. Each is a
completed task. None of them are part of the original game. They are loaded
with `+set fs_mods ...`; the engine auto-adds `mods/_stack`, which installs
each mod's hooks into the retail scripts.

Typical combined launch:

```
+set fs_mods "kbcoop task8shots task10lobby"
```

`task10lobby` handles the front-end lobby, `task8shots` makes the in-game
10-player session playable, and `kbcoop` handles players who join after the
game has started. They are independent: you can load any subset, but the
full 10-player flow uses all three.

## `kbcoop` — late-join co-op

- **Files:** `mods/kbcoop/maps/kbcoop/_kbcoop.gsc`, `_hooks.gsc`
- **Origin:** copied from `C:\dev\projects\github\bo1z-mp\mp\mods\kbcoop`
  (the web co-op patch set); see `PLAN.md` and `handoff.md`.

Retail zombies locks the lobby once round 1 starts. A player who connects
later used to spawn at the map origin `(0,0,0)`, outside the playable area,
stuck there and with score 0. `kbcoop` hooks
`_zombiemode_ffotd::main_end` and:

- wraps `level.spawnClient` so a post-start joiner **spectates** the team
  instead of spawning in the wrong place, then **respawns beside the team at
  the end of the round**;
- captures the initial point grant from `difficulty_init()` and gives it to a
  late joiner's first real spawn (the "Task 18 hook" in the file comments —
  3200 points in the 10-player run). Normal deaths and round respawns never
  run the connect path, so they cannot reset or refarm points.

The session key is currently the display name (there is no GUID accessor in
the engine yet). Cross-session persistence is parked Task 18.

## `task8shots` — in-game 10-player playability

- **Files:** `mods/task8shots/maps/task8shots/_shots.gsc`, `_hooks.gsc`
- **Task:** Task 8 — 10-minute crash-resistance soak on Nacht der Untoten
  (`zombie_cod5_prototype`) with 6, 8 or 10 players and one real keyboard +
  mouse client ("User 1").
- **Hooks:** `zombie_pentagon_ffotd::main_start/main_end` and
  `_zombiemode_ffotd::main_start/main_end`.

What it fixes:

- **Spawn out of range.** Retail `coop_player_spawn_placement` maps the four
  `initial_spawn_points` structs 1:1 to players, so players 5+ index past the
  array and land at the world origin. The mod installs a safe modulo wrapper
  through `level.Player_Spawn_func`; "User 1" gets struct 0 alone so the
  human camera never sits inside another body.
- **Invisible players 5+.** Retail `_loadout::give_model` only handles entity
  numbers 0–3. The mod wraps the map's model hook with `% 4` (same
  characters, already precached).
- **Zombie pressure.** Raises the `snapacknowledged` notify this port never
  fires, so `wait_network_frame()` does not stall round spawning at one
  zombie.
- **No deadlock from a failed client.** Connect timeout, lowered
  `bo1_expectedplayers`, first-join window, and related gates keep a hung
  client from freezing the whole lobby.
- Later tasks added round-relative shots, invulnerability, headshot logging
  and other soak/verification features. Most subsequent 10-player work runs
  with `fs_mods kbcoop,task8shots`.

## `task10lobby` — SP front-end lobby

- **Files:** `mods/task10lobby/task10lobby.iwd` (distributable; contains
  `maps/frontend.gsc`) and `mods/task10lobby/maps/frontend.gsc` (source).
- **Task:** Task 10 — SP front-end lobby with 10 players. Full write-up:
  `docs/task10-lobby.md`.

It makes the otherwise black SP front end work as a LAN lobby:

- a local `task10_wait_for_first_player()` replaces the missing retail
  builtin, and `frontend_player_connect` opens `main` once the server gate
  allows it;
- the stock camera/vision/`Start3DCinematic` path is kept — an earlier
  stripped version caused the "stuck in the room with the chair" bug after
  quitting a game (`docs/bug-quit-main-menu.md`);
- `task10_lobby_watch()` writes the connected player names into the
  `task10_players` dvar.

Patched-engine commands go with it: `bo1_lobbylist` repoints the stock
`menu_players` listbox (feeder 7, 10 rows, retitled `LOBBY`) at the connected
clients, and `bo1_lobbystart <map>` uses `SV_MapRestart` so all clients
reconnect into the zombie map instead of being dropped. `POOLSIZE_FONT` was
raised from 16 to 32 for 10 front-end clients.

The lobby is a connected-client list, not the retail Steam/Xbox Live party
UI; clients join with `+connect <host>:3074`.

## Reference

- `PLAN.md` — co-op port notes and mod table
- `handoff.md` — chronological task logs (search for `task8shots`, `kbcoop`,
  `task10lobby`)
- `docs/task10-lobby.md`, `docs/bug-quit-main-menu.md`, `docs/task12-risks.md`
- `dev/tasks/README.md` — authoritative task registry
