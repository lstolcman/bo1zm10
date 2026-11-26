# Task 12 — retail zombie GSC: 4-player assumptions and 10-player risks

**Status: DONE (2026-11-26, head `2f63f1e`).** The retail zombie GSC in the install's
fastfiles was dumped and audited for 4-player assumptions and 10-player failure modes,
and the live values were logged in a 10-player dedicated run. **No new engine or GSC
fix was required:** every clear break found here was already fixed by Task 8
(`mods/task8shots`), Task 10 (`bo1_lobbylist`) or Task 11b (empty reset / join window).
The remaining items are gameplay scaling/balance decisions owned by Task 13 and the
cosmetic voice-index gap; they are listed as **OPEN** or **PART 13** below.

Evidence JPG: `docs/shots/task12-risks-10p.jpg` — **800x600, 128,341 bytes**, from the
`t12-audit-1` run below: the 10-row Tab scoreboard (`Player 1`..`Player 10`, 3000
points each), the Nacht spawn room and a zombie, HUD/ammo (`8 / 24`). Working copy:
`%TEMP%\opencode\task12-risks-10p.jpg`.

## Scope and method

- The install's GSC lives in the fastfiles, not in this repo. It was dumped read-only
  with **OpenAssetTools `Unlinker.exe`** (T5): GSC rawfiles come out as **source text**,
  the CSV comes out as text.
  - `common_zombie.ff` → `%TEMP%\opencode\gsc_common_zombie\` (base zone)
  - `common_zombie_patch.ff` → `%TEMP%\opencode\gsc_common_zombie_patch\` (**loaded
    override**; the game loads the base zone and then the patch zone, so line numbers
    in this doc use the patch copy unless stated)
  - `mp/zombiemode.csv` → `%TEMP%\opencode\zdump2\mp\zombiemode.csv`
  - map patches → `%TEMP%\opencode\t12_zombie_cod5_prototype_patch\`,
    `t12_zombie_theater_patch\`, `t12_pentagon_patch\`, `t12_zombie_cosmodrome_patch\`
  - `_load_common.gsc` / `_introscreen.gsc` (code_post_gfx) →
    `%TEMP%\opencode\t10dump\cpg_raw\maps\`
- **`gsctool` was not needed.** The lunar-sh tool is an in-game dumper that wants the
  retail offsets/injection; `Unlinker.exe` already extracts the T5 rawfiles as text.
  Both tools are user-granted full-access repos; nothing in them was modified.
- The audit is **script-side**. Task 13 owns the full snapshot/bandwidth/zombie-scaling
  measurement and the 6/8/10 scoreboard-layout test; Task 12 does not duplicate it.
  The one live run here exists to put the script constants next to the 10-player game
  state (and to take the JPG), not to measure bandwidth or scaling.
- The audit mod `mods/task12audit` is test-only: it reads `level.zombie_vars`,
  `get_players()`, `getnumexpectedplayers()`, `level.zombie_total`, `get_enemy_count()`
  and the spawn-struct array at `start_of_round` (+10 s) and writes one `task12_audit`
  dvar line. It changes no gameplay value and is not loaded in normal play.

## Evidence run `t12-audit-1`

`tools\headless.ps1` dedicated server + 10 pure clients on `zombie_cod5_prototype`,
`fs_mods kbcoop,task8shots,task12audit`, `sv_maxclients 10`, `com_maxclients 10`,
`bo1_expectedplayers 10`, `task9_final 1` (Task 9 scoreboard scheduler), Player 1 at
800x600 and the other nine at 640x480/10 fps. Host log:
`%TEMP%\opencode\t12-audit-1-host.log`; client logs `%TEMP%\opencode\t12-audit-1-c1..c10.log`.

Exact lines (host log):

```
dvar set task8_spawn task8_spawn t=43450 n=10 structs=4 wraponly=0 counts=1/3/3/3 | s0=Player 1 ... | s9=Player 10 ...
dvar set kbcoop_points initial captured t=43950 points=3000 players=10
dvar set task8_round start_of_round t=53700 rn=1 n=10 unfrozen=10
dvar set task12_audit task12_audit t=54700 event=start_of_round n=10 expected=10 connected=10 score_key=zombie_score_start_10p score_start=3000 max_ai=24 ai_per_player=6 ai_limit=24 zombie_total=18 ec=1 structs=4 | Player 1 e=0 s=3000 ss=playing | Player 2 e=1 s=3000 ss=playing | Player 3 e=2 s=3000 ss=playing | Player 4 e=3 s=3000 ss=playing | Player 5 e=0 s=3000 ss=playing | Player 6 e=1 s=3000 ss=playing | Player 8 e=2 s=3000 ss=playing | Player 7 e=3 s=3000 ss=playing | Player 9 e=0 s=3000 ss=playing | Player 10 e=1 s=3000 ss=playing
dvar set task12_audit task12_audit t=64700 event=round+10s n=10 expected=10 connected=10 score_key=zombie_score_start_10p score_start=3000 max_ai=24 ai_per_player=6 ai_limit=24 zombie_total=13 ec=6 structs=4 | ... (same ten players, all s=3000 ss=playing)
dvar set task8_zombies task8_zombies t=55050 rn=1 zt=18 ec=1 n=10
dvar set task8_zombies task8_zombies t=75050 rn=1 zt=8 ec=11 n=10
dvar set task8_zombies task8_zombies t=95050 rn=1 zt=0 ec=19 n=10
```

The audit line proves, in the live game: 10/10 connected and playing, the
`zombie_score_start_10p` key exists with value **3000**, `zombie_max_ai=24`,
`zombie_ai_per_player=6`, `zombie_ai_limit=24`, four map spawn structs, and the
`task8shots` body-model mapping (`Player 5 e=0`, `Player 6 e=1`, `Player 8 e=2`,
`Player 7 e=3`, `Player 9 e=0`, `Player 10 e=1`). `level.zombie_total` is the
**remaining** spawn count, not the total: `18 + 1 live = 19`, `13 + 6 = 19`, and at
`t=95050` `zt=0 ec=19` — the full 10-player round-1 budget. The `task8_spawn` line
also records that Player 8 was still `h=0 alive=0` at the spawn sweep and joined
`ss=playing` by the audit; the JPG's slot order shows Player 8 before Player 7
(connect order), but all ten rows are present.

Run result: host exit 0; Players 1-9 exit 0; Player 10 was stopped by the launcher
at the host's autoquit (its own 135 s client autoquit had not fired yet), not a game
error. Zero `Timing out client`, zero `BO1_HEADLESS ASSERT`, zero `Com_ERROR:`.
10 non-fatal script runtime errors: 6 x `maps/_gameskill.gsc:573/578` and
4 x `animscripts/zombie_utility.gsc:492/519` (`undefined is not a field object` from
`zombie_melee`), both pre-existing Task 8/9 classes; no crash.

## Risk table

`FIXED` = a real break was found and is fixed (the fix is named); `PASS` = checked, no
10-player break; `OPEN` = a real gap that is not fixed here; `PART 13` = Task 13 owns
the measurement/decision. Line numbers are from the dumped source unless the row says
otherwise.

### Known risks bullets

| # | Known-risk bullet | Source proof | 10-player state / evidence | Status |
|---|---|---|---|---|
| K1 | Retail `_zombiemode.gsc` assumptions (spawn points, expected players, HUD dvars) are in the install's zones | `_zombiemode.gsc:5414-5439` (spawn 1:1), `_zombiemode.gsc:1409-1436` (`difficulty_init`), `_zombiemode_load.gsc:917-928` (models), `_load_common.gsc:2597-2644` (connect/spawn flags) | The clear breaks are R1/R2/R3/R5; all ten reach `ss=playing`; audit + JPG | **FIXED / PASS** for R1-R5; R11/R13/R14/R15/R17 OPEN/PART 13 (see rows) |
| K2 | Snapshot/bandwidth at 10: `g_entsInSnapshot` is 1024 (`sv_init_mp.cpp:403`); actor cap 32 (`bo1_mod_maxactors` raises it) | `sv_init_mp.cpp:402-403` sets the **debug dvar**; the client snapshot struct holds 1024 (`cg_local_mp.h:43`) and `sv_snapshot_mp.cpp:2375-2447` trims with priority; `sv_init_mp.cpp:864-899` sizes the rings by `maxClients`; `actor_mp.h:10-11` retail 32 / cap 1024; `g_main_mp.cpp:754-761` `bo1_mod_maxactors` 32..1024 | 10 players + 19 live zombies at round 1 (24 cap) ran with no snapshot error; no `BO1_SNAPFULL`/assert in the evidence log | **PASS (no break observed)** / **PART 13** (numbers) |
| K3 | Actor cap 32; `bo1_mod_maxactors` raises it | `actor_mp.h:10-11`, `g_main_mp.cpp:754-761`, `g_scr_sp_entity.cpp:447-454` (`SetAILimit` 0..`MAX_ACTORS`) | Script itself caps at 24 (`setailimit 24`), below 32; no actor-pool failure at 10 players | **PASS / covered** |
| K4 | SP front-end lobby menu caps at 4 — bypass with `devmap` + `connect` | `bo1_lobbylist` repoints the stock `menu_players/players_list` at feeder 7, `maxRows 10` (`win_main.cpp:1899-1945`); `bo1_lobbystart` uses `SV_MapRestart` (`sv_ccmds_mp.cpp:432-449`) | Task 10 JPG: 10 lobby rows; dedicated path needs no menu | **FIXED (Task 10)**; Steam/Xbox party remains unported by design |
| K5 | Zombie scaling at 10 players | `_zombiemode.gsc:3075-3101`, `:3141-3175` (budget), `:82-87`/`:3196` (live cap) | 10p round 1 budget 19 at full 10 (Task 11 `ec=19`); 6/8/10 observed 13/16/19; audit `max_ai=24`, `ai_limit=24` | **PASS (formula)** / **PART 13** (later rounds, live cap) |

### Detailed checks

| # | Risk / check | Source proof (GSC snippet) | In-game state that exercises it | Status |
|---|---|---|---|---|
| R1 | **Spawn structs are 1:1** — `players[i] setorigin(structs[i])`; Nacht has 4 `initial_spawn_points`, so players 5-10 index out of range | `_zombiemode.gsc:5414-5439`: `structs = getstructarray("initial_spawn_points"); ... for(i=0;i<players.size;i++){ players[i] setorigin(structs[i].origin); ... }`. Nacht ents: 4x `"targetname" "initial_spawn_points"` (`zombie_cod5_prototype.d3dbsp.ents:2202-2220`, dump). Asylum has 8 (Task 9). | Fixed by `mods/task8shots`: `level.Player_Spawn_func = ...task8_spawn` (`_shots.gsc:237`), `idx = ... % nstruct` (`:1010-1024`). Log: `task8_spawn t=43450 n=10 structs=4 counts=1/3/3/3`, ten players at `e=0..9`; all ten `ss=playing` in the audit. | **FIXED** (Task 8) |
| R2 | **Body models only for cases 0..3** — `_loadout::give_model` switch and the map `give_player_model_override` switches have four cases; players 5+ fall through with no model | `_loadout.gsc:846-899` (Five) and `:901-...` (Kino), `zombie_cod5_prototype.gsc:89-131` (`give_player_model_override`, cases 0..3); `_zombiemode_load.gsc:917-928` calls the override | Fixed by `mods/task8shots`: `task8_give_model_wrap` maps `entity_num % 4` (`_shots.gsc:241-264`), fallback table `task8_give_model` (`:266-379`); installed at `:201-212`. Audit shows `Player 5 e=0 ... Player 10 e=1`; Task 9 `task8_model` lines on every map. | **FIXED** (Task 8) |
| R3 | **First-person viewmodel switch only 0..3** — players 5+ on Five/Kino get no arms from the retail switch | `_zombiemode_load.gsc:1003-1050`: `switch(self.entity_num){ case 0..3: SetViewModel(...) }` | Fixed by the same model wrapper: it sets `self.entity_num = entity_num % 4` (`_shots.gsc:251-255`) so the retail switch hits a case; the fallback sets the arms explicitly (`:332-363`). | **FIXED** (Task 8) |
| R4 | **Expected-player gate** — the round starts only when `getnumconnectedplayers() == getnumexpectedplayers()`; the port's `getnumexpectedplayers` reads `bo1_expectedplayers`, whose default is the retail 4 | `_load_common.gsc:2597-2615`; engine `g_scr_sp_players.cpp:137-162`; dvar default 4 `common.cpp:2324` | With `bo1_expectedplayers 10`: `expected=10 connected=10`, `start_of_round ... n=10`. A 10-player server must set it (Task 11/11b do); a 5+ group with the default 4 starts at 4 and later joiners spectate via kbcoop. | **PASS (config)** — documented, not a script break |
| R5 | **All-players-spawned gate** — waits until every player is `sessionstate == "playing"`; a hung client deadlocks the lobby | `_load_common.gsc:2617-2644` | Task 8's `task8_spawn_timeout` lowers `bo1_expectedplayers`, raises the flags and starts with the connected players (`_shots.gsc:54-67`, `:846-964`); Task 8/9 logs `task8_spawn_timeout ... missing= Player N`, no deadlock. In this run: no timeout, all ten playing. | **FIXED** (Task 8) |
| R6 | **Starting score table has only 1p-4p rows** — `zombie_score_start_<players.size>p`; 5p+ has no CSV row, so the `set_zombie_var` fallback 3000 applies | `_zombiemode.gsc:1421`: `points = set_zombie_var(("zombie_score_start_"+players.size+"p"), 3000, false, column);`; `mp/zombiemode.csv:17-20`: `score_start_1p..4p = 1000,500,14000,30000` (MEDIUM column = 500) | Audit: `score_key=zombie_score_start_10p score_start=3000`, every player `s=3000`; `kbcoop_points initial captured ... points=3000 players=10`. 1-4p uses the CSV 500. The old Task 8 "3200" is not reproduced; the game reports 3000 at 5+. | **PASS / by design** (fallback) |
| R7 | **Kill points use the 4-player value for 5+** — `if 1/2/3 else 4player` | `_zombiemode_score.gsc:155-174`: `... else points = zombie_score_kill_4player` (50) | 10p kill = 50; the value is the same 50 for every player count, so no break. | **PASS / by design** |
| R8 | **Team score pool** — `num_pools = 1` in co-op; `player.team_num = 0`; `team_pool[who.team_num]` never indexes 4+ | `_zombiemode_score.gsc:622-660`; `_zombiemode.gsc:1523` `player.team_num = 0` | 10p still has one pool (team points disabled in co-op); no out-of-range. | **PASS** |
| R9 | **Zombie budget formula** — `max = zombie_max_ai + (players-1)*zombie_ai_per_player*multiplier`; round 1 takes 25% | `_zombiemode.gsc:3075-3101` (`default_max_zombie_func`), `:3141-3175` (`max = 24`; `max += (player_num-1)*6*mult`); CSV `zombie_max_ai=24`, `zombie_ai_per_player=6` | 6p: 24+30=54 → 13; 8p: 24+42=66 → 16; 10p: 24+54=78 → 19. Task 8/11 logged exactly 13/16/19; this run's audit `max_ai=24 ai_per_player=6`. | **PASS** |
| R10 | **`level.zombie_total` is a countdown, not the total** — `round_spawning` sets it once and decrements it as each zombie spawns; `zt + get_enemy_count()` is the round budget | `_zombiemode.gsc:3173-3175` sets `level.zombie_total = max_zombie_func(max)`; the spawn loop decrements it; `task8_zombies` logs `zt` and `ec` | Audit `zt=18 ec=1` (19), `zt=13 ec=6` (19), `zt=0 ec=19` at t=95 s = the 10-player round-1 budget of 19. No sampling bug: the budget is complete once the last zombie spawns. | **PASS** |
| R11 | **Live-zombie cap 24** — the patch zone calls `SetAILimit(24)` and `round_spawning` waits while `get_enemy_count() >= level.zombie_ai_limit`; later-round budgets (78 at 10p) exceed it | `_zombiemode.gsc:82-87`: `level.zombie_ai_limit = 24; SetAILimit(level.zombie_ai_limit);`; `:3196`: `while(get_enemy_count() >= level.zombie_ai_limit ...)` | Audit: `ai_limit=24`; Task 11 round 1 had 19 live, below it. At round 6+ the total is larger than 24, so only 24 stay alive (4p also reaches 24). | **OPEN / PART 13** — deliberate retail network cap; raise only after Task 13 measures bandwidth (`level.zombie_ai_limit` before `_zombiemode::main` + `bo1_mod_maxactors > 32`) |
| R12 | **Door kill-counter <4 branch** — fewer than 4 players reduce the kill goal; 4+ keeps the full counter | `_zombiemode_blockers.gsc:498-505`: `if(players.size < 4){ counter -= int(counter*0.2)*(4-players.size); }` | 10p takes the `else` (full 4p counter), which is the intended "4 or more" case. | **PASS / by design** |
| R13 | **Ascension monkey boss only gets the 4-player buff at exactly 4** — `players.size == 4` for airstrike damage and +50% health | `_zombiemode_ai_ape.gsc:280-293` (`if(players.size == 4) maxAirstrikeDamage=125; else 100`), `:842-848` (`if(players.size==4){ health += 50% }`) | 5-10p falls to the weaker `else` (100 damage, no health bonus), so the 10-player boss is easier than the 4-player boss. | **OPEN (balance)** — Task 13 scaling; not fixed to avoid changing measured balance |
| R14 | **Five thief endgame health only handles 1-4** — 4 = full, 3 = 75%, 2 = 50%, **else = 25% (the 1-player value)** | `zombie_pentagon_patch.ff` → `_zombiemode_ai_thief.gsc:1237-1259`: `if(players.size==4) health=endgame; else if 3 ... else health=int(endgame*.25)` | 10p falls into the final `else`, so the thief's chase health is the solo value (25%), weaker than 4p. `thief_scale_health` (`:599-613`) also only lowers for 1/2/3, so 4+ keeps full start health. | **OPEN (balance)** — same owner/decision as R13; not fixed |
| R15 | **Powerup drop score key is re-read from the current player count** — `zombie_score_start_<players.size>p` at `begin_spawning`; the key is created by `difficulty_init` for the round-start size | `_zombiemode_powerups.gsc:523-528`: `score_to_drop = (players.size * level.zombie_vars["zombie_score_start_"+players.size+"p"]) + increment` | If a player leaves between `difficulty_init` and `begin_spawning`, the new key may be undefined; no error was observed in this run or Task 11/11b. Late joins after `begin_spawning` do not recompute the line. | **OPEN (low)** — edge case only; no observed break |
| R16 | **`script_wait` co-op scalar only handles 2/3/4 players** — 5+ falls back to `1.0` (slower than 4p) | `_utility.gsc:4597-4623`: `coop_scalar=1; if 2→0.7, 3→0.4, 4→0.1` | Searched all 291 dumped zombie/map GSC files: there are **no call sites** of `script_wait`; the function is dead in this install, so no 10-player effect. | **PASS (no effect)** — note for future maps |
| R17 | **Voice index is the raw entity number** — `"zmb_vox_plr_" + index + "_"`; the model wrapper maps 5+ to 0..3 only on maps with a model hook; the fallback table (Five/Kino) does not set `entity_num` | `_zombiemode_weapons.gsc:3030-3043` returns `player.entity_num`; `_zombiemode_audio.gsc:675-682`; `_shots.gsc:247-264` (wrap sets it) vs `:266-379` (fallback does not) | On Nacht the audit shows `Player 5 e=0 ... Player 10 e=1`, so voices use the stock 0..3 aliases. On Five/Kino, players 5+ would look for `plr_4..9` aliases that are not in the install; `create_and_play_dialog` returns when no variants exist, so it is silent, not fatal. | **OPEN (cosmetic)** — one-line candidate `self.entity_num = e;` in `task8_give_model`; not changed without a Five/Kino voice test |
| R18 | **Leaderboard player-count bucket only 1-4** — `playersRank` 4/3/2/1; 10p uses bucket 1 | `_zombiemode.gsc:5712-5725` | Leaderboards are unavailable in this install (`isZombieLeaderboardAvailable` returns 0), so `nazizombies_upload_highscore` returns before using the bucket. No 10p effect. | **PASS / by design** |
| R19 | **All `players.size` / `get_players()` loops** — 169 sites in the zombie GSC; the only fixed-size 4 collections are non-player (powerup HUD icons, 4 attractor rings, 4 weapon slots) | grep of the dump; e.g. `_zombiemode.gsc:222, 1228, 2543`, `_zombiemode_powerups.gsc:160-188`, `_zombiemode_utility.gsc:407,653` | 10 players are iterated by all score/spawn/round/HUD paths; no hidden `i<4` player loop was found. | **PASS** |
| R20 | **HUD / scoreboard rows** — cgame draws `cgameGlob->numScores` rows from `com_maxclients` clientinfo; the four row colours repeat every 4 clients | `cgame_mp/cg_snapshot_mp.cpp` score data, `cgame/cg_sp_hud.cpp` `CG_ScoreBarZombieColor` (Task 3 extended clientNum>=4); 10-row JPG | The JPG shows all 10 rows, 3000 points, names `Player 1`..`Player 10`, the expected 4-colour repeat; no clipped/blank row at 800x600. | **PASS / PART 13** (Task 13 owns the 6/8 layout; Task 17 owns colour identity) |
| R21 | **`zombietron` is a 4-player arcade mode** — Dead Ops scripts check `GetPlayers().size == 4` and use the arcade HUD | `_zombietron_main.gsc:270`: `if(GetPlayers().size == 4) ...`; Task 9 JPG | 10 clients load and play DOA, but there is no normal zombie scoreboard / `start_of_round`. This is the game mode, not a 10p zombie-script break. | **by design / out of scope** (Task 9 recorded) |
| R22 | **Kino quad count scales with players** — `4 * players.size` | `zombie_theater.gsc:404` | 10p = 40 quads (dogs/teleporter quads), scaling with the group; the live AI cap still applies. | **PASS / PART 13** (count vs cap) |
| R23 | **Dog budget scales with players** — `players.size * 6` / `* 8` | `_zombiemode_ai_dogs.gsc:143/147` | 10p = 60/80 dog budget, subject to the same 24 live-AI cap. | **PART 13** |
| R24 | **`RandomIntRange(0, players.size)`** — looks like an inclusive upper bound, which would index `players[size]` | `_zombiemode.gsc:3705`, `:6361`; `_zombiemode_powerups.gsc:1150`; map scripts | Engine `G_irand(min,max)` returns `[min,max)` (`g_utils_mp.cpp:2451-2454`), so the index is always valid at 10 players. | **PASS** |
| R25 | **`g_entsInSnapshot = 1024`** — the Known-risks bullet treats it as the 10p snapshot limit; it is only the value of a **debug dvar** set at server start and printed by `CG_DrawDebug` | `sv_init_mp.cpp:402-403`; `cg_draw_debug.cpp:492`; the actual client snapshot array holds 1024 entities (`cg_local_mp.h:43`) and the server trims to 1024 with `SV_BO1TrimSnapshot` + priority (`sv_snapshot_mp.cpp:2375-2447`); server rings scale with `maxClients` (`sv_init_mp.cpp:864-899`) | The 10p run has no snapshot error/assert. Task 13 must measure `g_maxEntsInSnapshot`, `g_bo1SnapDropped`/`g_bo1SnapOrphans` and `BO1_SNAPFULL` at high rounds. | **PASS (misattributed)** / **PART 13** (numbers) |
| R26 | **Actor cap 32** — `bo1_mod_maxactors` raises it; the engine pools and sentients scale with it | `actor_mp.h:10-11` (retail 32, cap 1024); `g_main_mp.cpp:754-761` (dvar 32..1024, `g_maxSentients`, `g_entNumBits`, `g_scrEntNumLimit`); `g_scr_sp_entity.cpp:447-454` (`SetAILimit` 0..MAX_ACTORS) | The script caps live AI at 24, so the default 32 is not reached; the 10p run had 19 live at round 1 (up to the 24 cap). Raising the cap above 32 requires `bo1_mod_maxactors` (and `bo1_mod_netents` for entity numbers 1537+) after Task 13. | **PASS / covered** |
| R27 | **SP front-end lobby 4-cap** — the stock `menu_players/players_list` listbox was sized for the Xbox met-player list; the port repoints it at feeder 7 with 10 rows | `win_main.cpp:1899-1945` (`bo1_lobbylist`: `list->special=7`, `maxRows=10`, names column, `LOBBY` title); `bo1_lobbystart` (`sv_ccmds_mp.cpp:432-449`) | Task 10 JPG: Player 1-10 in the lobby; Task 10 transition run moved all ten to `zombie_cod5_prototype`. This task's 10p run uses the dedicated path, no front end. | **FIXED (Task 10)**; Steam/Xbox party not ported (by design) |
| R28 | **Dedicated / late-join path** — retail expects a party and a full `all_players_connected` group; a running game has no mid-round spawn | `_zombiemode.gsc:1211` / `_load_common.gsc:2597` (gate); `mods/kbcoop` spectator + next-round respawn; `sv_main_mp.cpp:1510-1572` empty reset; `sv_ccmds_mp.cpp:432-449` `bo1_lobbystart` | Task 11: 9+1 late join, `late_join ... ss=spectator`, `late_spawn ... score=3000`, round 2 n=10. Task 11b: empty reset, join window, money cvar. Part B (GUID restore) pending Task 18. | **PASS (Task 11/11b Part A)**; Part B after Task 18 |

## What was actually broken and what fixed it

The audit separated **real retail breaks** from **fallback/balance behavior**:

1. **Real break: spawn index out of range (R1).** Retail assumes four
   `initial_spawn_points` for four players. With ten, `structs[i]` is undefined for
   i=4..9. `mods/task8shots` replaces `level.Player_Spawn_func` with a `% nstruct`
   wrap. This is a **GSC mod fix**, no engine change.
2. **Real break: body model / viewmodel only for 0..3 (R2/R3).** Retail's
   `_loadout::give_model` and the map `give_player_model_override` switches have four
   cases. `mods/task8shots` wraps the map hook with `% 4` (same characters, already
   precached) and maps `self.entity_num` so the retail viewmodel switch hits a case.
   No engine change.
3. **Real break: a hung client deadlocks the `all_players_spawned` gate (R5).**
   Fixed in Task 8 by the bounded spawn wait and forced flags; the server starts with
   the connected players and logs `task8_spawn_timeout`.
4. **Not a script break: score table (R6/R7).** The CSV has 1p-4p rows; 5+ uses the
   `set_zombie_var` fallback 3000. That is the game's own fallback, and the live audit
   confirms 3000. No hardcode to change.
5. **Not a script break: the 24 live-AI cap (R11).** It is a deliberate retail
   network cap, below the 32 actor pool. It only limits how many of a large later-round
   budget are alive at once. Task 13 must measure whether raising it is safe; Task 12
   does not change scaling.
6. **Balance-only 4-player branches (R13/R14).** The Ascension monkey and the Five
   thief get their "full" 4-player health/damage only at exactly four players; 5-10
   get the weaker branch (the thief's `else` is the solo 25%). This is a real
   10-player difference but not a crash; left to Task 13's scaling decision.
7. **Cosmetic gap (R17).** On maps without a model hook the fallback table does not
   remap `entity_num`, so players 5+ look for `plr_4..9` voice aliases. On Nacht (and
   every map with a hook) the audit shows the 0..3 mapping works; no fatal error.

**No new engine build was made for Task 12.** The only new file is the test-only
`mods/task12audit` (read-only logging), plus this doc and the JPG.

## Hand-off

- **Task 13** (snapshot/bandwidth/scaling, 6/8/10 scoreboard layout):
  - measure `zombie_total`/`get_enemy_count()` through the later rounds and decide
    whether `level.zombie_ai_limit` (24) should be raised; if so, also raise
    `bo1_mod_maxactors` (>32) and check `bo1_mod_netents` / the 1024 snapshot trim.
  - verify the 6/8-row Tab layout (Task 7/9/11 already show 10 rows);
    the four-colour repeat is expected (Task 17 is the colour identity work).
  - measure `g_maxEntsInSnapshot`, `g_bo1SnapDropped`, `g_bo1SnapOrphans` and the
    `BO1_SNAPFULL` lines; the 1024 in `sv_init_mp.cpp:403` is a debug dvar, not the
    limit.
  - the live run reached the full 10-player round-1 budget (`zt=0 ec=19`); use the
    later rounds to check the `zombie_ai_limit 24` live cap and the higher-round
    budgets (R11).
- **Task 17** (colour identity): the GSC side already uses `clientNum % 4` colours;
  no script change expected.
- **Task 18 / 11b Part B** (GUID/HWID restore): `kbcoop_player_key` is still the
  display name; the retail `zombie_score_start_<N>p` fallback is unchanged. Do not
  claim Part B passed.
- **Task 13 update (2026-11-26):** Task 13 ran the later rounds. The 10p round-6
  budget is **88**, not 78: GSC `/` is float, so round 6 uses multiplier 1.2;
  78 is the round-5 value. The 24-live cap was held at 10p round 6 with `zt=64`,
  and a 20 s kill drain took `zt 64->52` while 24 stayed live (throttle, not
  starvation). `snap_ents` peaked at 258 of 1024 and the compressed snapshot at
  541-1,238 B per client; no `BO1_SNAPFULL`/overflow/timeout/assert. Decision:
  **keep `zombie_ai_limit 24`**. 6/8/10 Tab rows verified. Full tables:
  `docs/task13-scaling.md`.
- No Task 20/21 work was done; both remain ON HOLD.

## Evidence paths

- JPG: `docs/shots/task12-risks-10p.jpg` (800x600, 128,341 B); working copy
  `%TEMP%\opencode\task12-risks-10p.jpg`.
- Host log: `%TEMP%\opencode\t12-audit-1-host.log`; client logs
  `%TEMP%\opencode\t12-audit-1-c1..c10.log`; live log
  `build\run\t12-t12-audit-1-host\main\console_mp.log`.
- GSC dumps (temp, not committed): `%TEMP%\opencode\gsc_common_zombie_patch\maps\`,
  `%TEMP%\opencode\gsc_common_zombie\maps\`, `%TEMP%\opencode\zdump2\mp\zombiemode.csv`,
  `%TEMP%\opencode\t12_zombie_cod5_prototype_patch\maps\`,
  `%TEMP%\opencode\t12_zombie_theater_patch\maps\`,
  `%TEMP%\opencode\t12_pentagon_patch\maps\`,
  `%TEMP%\opencode\t12_zombie_cosmodrome_patch\maps\`.
- Test-only audit mod: `mods/task12audit/maps/task12audit/_hooks.gsc`,
  `_task12audit.gsc`; runner `%TEMP%\opencode\task12-run.ps1` (temp-only, not committed).
