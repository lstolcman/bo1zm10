# zcap - zombie live cap scaled by player count (NOT part of the original game)

A mod folder, kept apart from the base game, like `mods/spawnrate`. On every zombie map the number of zombies
allowed alive at once grows with the number of connected players:

| players | 1-4 | 5 | 6 | 7 | 8 | 9 | 10 |
|---|---|---|---|---|---|---|---|
| live cap | 24 | 30 | 36 | 42 | 48 | 54 | 60 |

`zcap` (0/1, default 1 when loaded) turns it off: `zcap 0` uses the retail cap of 24. The player count is read
with `getplayers().size` every 0.5 s on the server, so the cap follows late joins and disconnects, and the change
takes effect within half a second. Above 24 the mod also turns off retail's 30 s stuck-zombie failsafe
(`level.zombie_vars["zombie_use_failsafe"]`), as `mods/horde` does.

The engine holds 84 AI by default (retail was 32). `bo1_mod_maxactors` changes that and must be on the command
line (it is read when the map loads): use `+set bo1_mod_maxactors 84` (the launchers' value). In player-scaled mode
the limit is capped to `bo1_mod_maxactors - 8` (floored at 24) to leave 8 actor slots for specials, mirroring
retail's 24 of 32. With 84 that cap is 76, so 10 players (60) fits; with the old retail 32 the cap stays at 24.
Changing `bo1_mod_maxactors` later needs a map restart.

Start with `+set fs_mods zcap +set bo1_mod_maxactors 84` (or `+set fs_game mods/zcap`). Do **not** stack it with
`mods/horde`: both write `level.zombie_ai_limit` and would overwrite each other's limit.

Script: `maps/zcap/_zcap.gsc` (`level.zombie_ai_limit = limit; SetAILimit( limit );`), started by
`maps/zcap/_hooks.gsc` on Five (`zombie_pentagon_ffotd::main_end`) and the shared `_zombiemode_ffotd::main_end`.
Each limit change logs one line to `games_mp.log`:
`zcap: players <n> limit <limit> (engine actors <m>) t <ms>`.
