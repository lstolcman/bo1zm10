// task8shots (iteration 2, task 8, 2026-11-25): not part of the original game.
//
// TASK 8: 10-MINUTE CRASH-RESISTANCE SOAK on Nacht der Untoten
// (zombie_cod5_prototype) with 6, 8 or 10 players, INFINITE LIFE for every player,
// and ONE participant the human user's playable client ("User 1", real keyboard +
// mouse, NO bo1_testclient harness).
//
// What this mod does (every switch is a plain dvar, no bo1_testclient_* anywhere):
//
// 0) BODY MODEL FOR PLAYERS 5+ (bug fix, user report during the 6-player run,
//    2026-11-25): the retail maps\_loadout::give_model() (dump
//    zdump_patch\maps\_loadout.gsc:846) switches on GetEntityNumber() with cases
//    0..3 only, so entities 4+ fall through and have NO body model (invisible).
//    The retail _zombiemode_load::onPlayerSpawned already offers
//    level.zombiemode_give_player_model_override, and THE MAP normally owns it:
//    Nacht (maps\zombie_cod5_prototype.gsc:30) installs ::give_player_model_override
//    (theater Dempsey/Nikolai/Takeo/Richtofen) + its theater precache BEFORE
//    _zombiemode::main(). So the mod WRAPS the map's hook
//    (task8_give_model_wrap -> self [[ level.task8_map_give_model ]](entity_num % 4),
//    same characters, already precached; it also sets self.entity_num = e so the
//    map's player_set_viewmodel_override picks the right arms for players 5+).
//    Only maps WITHOUT their own hook get the mod's retail-copy table
//    (task8_give_model: zombietron / Five / Kino / default marine). The retail
//    _loadout.gsc is NOT shadowed. Every assignment logs
//    "task8_model t=... e=<entity> c=<0..3> m=<model>".
//
// 0b) ZOMBIE PRESSURE BUG FIX (live 6-player run, 2026-11-25): the round spawner
//    spawned exactly ONE zombie because maps\_utility::wait_network_frame() waits
//    for a level "snapacknowledged" notify that this port never raises (only the
//    scr_const exists). task8_snapnotify_watch() raises it every 50 ms, so
//    round_spawning() continues at the retail pace, and task8_zombies logs
//    level.zombie_total + get_enemy_count() every probe (round 1, 6 players = 13).
//    The headless walk keys now move each client ~0.6 s (~115 units) and release,
//    so they leave the stack but stay INSIDE the spawn room (the live run parked
//    them at the west wall, where the window zombies did not engage).
//
// 1) SPAWN OVERRIDE - the retail spawn function
//    (maps\_zombiemode::coop_player_spawn_placement) takes the four map
//    "initial_spawn_points" structs and does "players[i] setorigin( structs[i] )"
//    for EVERY player, so with more than four players the extra ones index out of
//    range and land at the map origin. This mod replaces that function through
//    level.Player_Spawn_func (installed from _zombiemode_ffotd::main_start, which
//    runs before init_function_overrides()), with a SAFE WRAP (i mod structs.size)
//    so no index can ever leave the array.
//
//    Layout (Task 54): BALANCED PURE ROUND-ROBIN - slot i -> struct i mod
//    nstruct. No name keying: the old layout (Player 1 alone on struct 0,
//    Players 2..N on structs 1,2,3) produced 1/3/3/3 at 10 players and left
//    struct 0 unused. Counts now: 4p 1/1/1/1, 5p 2/1/1/1, 8p 2/2/2/2,
//    9p 3/2/2/2, 10p 3/3/2/2. Player order is connect (entity) order, so which
//    player lands on which struct varies; the per-struct counts do not.
//    task8_wraponly still exists (it selects the same wrap) and task8_nospawnfix
//    still disables this override.
//
// 1a) NO BODY-TO-BODY SPAWN (Task 54): players sharing a struct are spread on a
//    small horizontal ring (radius 32, angle 2*pi*k/cnt + struct yaw) instead of
//    all standing on the same point at distance 0. Each offset point is grounded
//    with a temporary script_model + placeSpawnpoint() (the same idiom the map
//    structs get), so it cannot start in the floor; a point that lands in solid
//    / on another floor falls back to the struct origin and logs
//    "task8_spawnwarn ... fallback_in_solid". The written z is never below the
//    grounded struct origin. A single player on a struct keeps the exact struct
//    origin and yaw. task8_spawn logs the final per-player origin and angle;
//    task8_spawnchk reports, 6 s after the placement, any player below the
//    struct z (in-ground) and how many have not moved yet.
// 1b) A FAILED CLIENT MUST NOT DEADLOCK THE RUN (live 6-player run, 2026-11-25):
//    Player 5 hung in its map load, never reached CA_ACTIVE and was timed out
//    by the server ("Timing out client #4(Player 5), state was 4"). The retail
//    spawn function waits on "all_players_connected" with flag_wait(), so it
//    blocked forever; post_all_players_connected() and round_start() wait on
//    the same flag, so the whole lobby deadlocked: the survivors stayed
//    spectators and the host stayed on the black intro screen (only the cgame
//    scoreboard drew). task8_spawn now waits at most task8_connect_timeout_ms
//    (default 30 s, restarted whenever a new player joins) and then continues
//    with the connected players: it logs "task8_spawn_timeout" with the missing
//    Player N names, lowers bo1_roundminplayers to the connected count (the
//    retail all_players_connected() compares getnumconnectedplayers()), raises
//    "all_players_connected" itself and, if needed, "all_players_spawned" (the
//    introscreen fade-in gate) 15 s later. "task8_wait" logs the wait every 5 s.
//
// 1c) FIRST-JOIN FREEZE / JOIN WINDOW (Task 11b Part A, 2026-11-26): from the
//    FIRST player on an empty server, task8_spawn waits bo1_join_freeze_ms
//    (default 20000) for the rest of the group, then starts round 1 with the
//    connected players. Players already inside the window start round 1
//    together; a later joiner goes through kbcoop's late-join spectator path.
//    The retail all_players_connected flag ends the wait earlier: the port
//    answers getnumexpectedplayers() with the clients that are fully in, never
//    fewer than bo1_roundminplayers (g_scr_sp_players.cpp), so the stock exact
//    comparison is true as soon as the minimum is fully connected, even while
//    more clients are still joining (issue #2). bo1_roundminplayers 0 = no
//    minimum, and then the counts always agree. One player alone starts round 1
//    when the window expires (no deadlock).
//    "task8_join_window" logs open / expired / closed / legacy_timeout.
//    Explicit bo1_join_freeze_ms 0 restores the 1b timer behaviour; a larger
//    value (e.g. 120000) covers slow 10-client loads in Task 8/9-style runs.
//
// 1d) STRICT EXPECTED-PLAYER GATE (Task 55): bo1_strict_wait 1 replaces 1b/1c
//    with a real gate for a controlled group. There is no window and no
//    timeout: task8_spawn waits until getplayers().size reaches
//    bo1_roundminplayers or the retail all_players_connected flag is raised.
//    The mod does not lower bo1_roundminplayers and does not raise the flag in
//    this wait. Two admin escapes are polled every 50 ms: lowering
//    bo1_roundminplayers on the dedicated console to the connected count (the
//    loop re-reads the dvar every poll), or `set task8_strict_force 1`.
//    task8_strict_wait_ms > 0 bounds the gate; when it expires the 1b timeout
//    path runs (lower expected, raise the flag, start). "task8_strict_wait"
//    logs arm / wait / close / timeout / force with t=, n=, expected=, force=.
//    bo1_strict_wait 0 (default) keeps 1b/1c exactly as before.
//
// 1e) FAST-RESTART GATE (Task 62): after a game-over R restart (bo1_quickrestart ->
//    fast_restart) the server keeps every client connected and reconnects them to the
//    new level itself (ClientConnect/ClientBegin for each active slot). task8_spawn runs
//    inside G_InitGame before that pass, so the old "players at arm time" test cannot
//    tell a restart from a fresh server (measured: n=0 at arm on both, n=9 one 50 ms
//    poll later on the restart). G_InitGame publishes bo1_level_restart 1 for the fast
//    restart only; task8_spawn then waits for the reconnected batch, logs
//    "task8_join_window restart t=... n=.../... freeze_ms=... skipped=1" and raises
//    "all_players_connected" once for the level instead of opening the join window.
//    Without it the restarted level re-opens the join window, and the 120 s
//    bo1_join_freeze_ms parks every client in the pre-round spectator/black
//    state (owner: "server failed black screen"). The branch also raises the
//    flag after the batch, so difficulty_init sees every player. The normal
//    first-join window and bo1_roundminplayers are unchanged (bo1_level_restart 0).
//
// 2) DISTINCT WALK DIRECTIONS (Task 54) - players sharing a struct face outward
//    along their ring offset (2*pi*k/cnt + the struct's own yaw), so the
//    "+forward" walkers leave the spawn point in different directions and never
//    start at distance 0. A single player on a struct keeps the struct yaw
//    exactly (the human user aims with the mouse). No +left/+right: in this SP
//    build those turn the VIEW (Task 7 finding).
//
// 3) INFINITE LIFE FOR ALL PLAYERS - task8_guard_watch() re-applies the engine's
//    own player invulnerability (EnableInvulnerability -> client->ps.otherFlags
//    bit 1; G_DamageClient returns before any damage/knockback/script callback)
//    to every player every 50 ms for the WHOLE run. Re-applying matters because a
//    late ClientSpawn rebuilds ps and clears the flag. It also runs
//    FreezeControls(false) every 50 ms so a client whose spawn lands after the
//    round start can never stay frozen (ps.pm_flags 0x800 zeroes movement).
//    task8_invuln 0 disables it; task8_invuln_off_ms > 0 removes it at that level
//    time (0 = keep it until the process quits, which is what the soak uses).
//    This is server-side and applies to the host's local player AND every remote
//    pure client. It is NOT the harness: no bo1_testclient_god, no FL_GODMODE on
//    the entities (the retail `god` console command toggles that per-client bit;
//    the user does NOT need to type `god` - and typing it would only protect the
//    local player, not the headless ones). In addition, Task 8 installs
//    level.player_intersection_tracker_override (task8_no_intersection_kill), so
//    the retail anti-body-stacking kill cannot down a stacked pair in the one
//    frame between a ClientSpawn (which clears ps.otherFlags) and the next guard
//    tick - the engine push still separates the bodies. The same override is ON
//    for normal 5-10 player games: retail has four spawn points and the round-end
//    spectator_respawn puts several players on one player_respawn_point, so the
//    18-unit/1000-damage tracker would down the pile before the engine push can
//    separate it (the round-2 "wounded" report of 2026-11-29). Four or fewer
//    players keep the retail anti-stack behaviour.
//
// 4) UNFREEZE AT THE ROUND START - the retail game FreezeControls(true) on
//    connect and on the first spawn (ps.pm_flags 0x800 -> PM_PlayerMove zeroes
//    movement), and the only retail unfreeze (fade_in) only covers the players
//    present at that moment. Every start_of_round every player is unfrozen and
//    the event is logged (task8_round), as in mods/task7shots.
//
// 5) EVIDENCE PROBES - task8_probe every task8_probe_ms (default 10000 ms):
//    "task8_probe t=<GetTime> n=<players> rn=<round> | <name> e=<ent> o=<origin>
//    d=<distance from the spawn origin> m=<max distance seen> h=<health>
//    al=<IsAlive> ss=<sessionstate> | ...". d/m prove that every player moved.
//    A dvar string is capped at 1023 characters, so with more than five players
//    the table is split: task8_probe = players 0-4, task8_probe2 = players 5-9
//    (same t/n header). task8_zombies logs the round's spawn budget
//    (level.zombie_total) and the live actor count (get_enemy_count()) every
//    probe, so the zombie pressure can be checked against the retail formula
//    (round 1: int((24 + (N-1)*6) * 0.25) => 6 players 13, 8 -> 16, 10 -> 19).
//    task8_hurt logs any health drop or alive change (deaths / last stand);
//    task8_round logs every start_of_round; task8_spawn/task8_points/task8_slots
//    log the placement table; task8_guard logs its start/end.
//
// 6) SCREENSHOTS are the USER's job in a Task 8 run (console `screenshotJpeg
//    <name>` or a key bound to it) - SP GSC has no clientCommand builtin and the
//    engine's bo1_shots is headless/harness-only (win_main.cpp). Task 9 adds an
//    opt-in scheduler: with task9_final 1, task9_schedule_shots() sets
//    bo1_clientCommands at the first start_of_round and the HEADLESS host's local
//    client takes "task9_<mapname>.jpg" (10-row Tab scoreboard) plus a clean
//    "task9_<mapname>_play.jpg" 9.5 s into the round. Task 8 runs leave
//    task9_final 0 and still take their shots by hand.
//
// Debug dvars (Dvar_Set is what reaches the server log; println goes to the
// unlogged script channel 25): task8_hook, task8_spawnfix, task8_modelfix,
// task8_model, task8_points, task8_spawn, task8_spawn_timeout, task8_spawnwarn,
// task8_spawnchk, task8_wait, task8_slots, task8_guard, task8_killguard,
// task8_round, task8_probe, task8_probe2, task8_zombies, task8_snapnotify,
// task8_hurt, task8_strict_wait, task8_force_dogs, task8_force_monkeys,
// task8_monkeys_state, task8_monkeys_spawners, task9_shot.
//
// BO1 SP GSC gotchas (from Tasks 4-7, each was a fatal compile error):
//   - no `local` keyword, declare by assignment;
//   - no inline array literals: a = []; a[0] = ...;
//   - getplayers(), not get_player_num() (MP-only);
//   - no level.time: use GetTime() (ms);
//   - println is a global function and goes to the unlogged script channel 25,
//     use SetDvar for log evidence;
//   - reading a variable before its first assignment is a compile error (keep
//     both sides of an if inside the variable's first assignment).
//
// Includes: GSC functions are per-file (a "far function" must be declared in the
// file's include group). flag_wait()/get_players()/is_true() live in the retail
// utility scripts.
#include maps\_utility;
#include common_scripts\utility;
#include maps\_zombiemode_utility;

main_start()
{
	// Task 58: _gameskill::shouldShowCoverWarning() (line 2235) calls
	// maps\_load_common::map_is_early_in_the_game() (line 2201), which reads
	// level.early_level[level.script]. Only a dev block sets that array, so outside
	// mapkit the value is undefined and the last-stand health overlay throws
	// "cannot cast undefined to bool" once per downed player. This dev flag is the
	// one mods/mapkit/maps/mapkit/mapkit_main.gsc:14 uses to skip the warning path.
	level.enable_cover_warning = false;
	SetDvar( "task8_cover_warning", "off t=" + GetTime() );
	SetDvar( "task8_hook", "main_start t=" + GetTime() );
	// arm() first: it seeds the evidence dvars (the first SetDvar of a name does
	// not log), then install_spawn() sets the real values, which then do log.
	task8_arm();
	task8_install_spawn();
	task8_t79_watch_start();
}

main_end()
{
	SetDvar( "task8_hook", "main_end t=" + GetTime() );
	task8_arm();
	task8_install_spawn();
	task8_t79_watch_start();
}

// Task 79 test threads (all off by default): dog-spawn attempt, zone occupancy and
// the path-goal move. main_start and main_end both run depending on the map's hook
// set, so start them once from whichever ran first.
task8_t79_watch_start()
{
	if ( IsDefined( level.task8_t79_watch_started ) )
		return;
	level.task8_t79_watch_started = true;
	level thread task8_force_dogs_watch();
	level thread task8_force_monkeys_watch();
	level thread task8_zone_watch();
	level thread task8_pathmove_watch();
	level thread task8_pairplayers_watch();
	level thread task8_windowplayer_watch();
	// Task 79: the script find_flesh guard is opt-in. The engine breach lock
	// (bo1_breachlock) now holds favoriteenemy in the breach, so the default run
	// tests the engine alone. task8_fleshguard 0 (default) = off; set it to 1 on
	// the server command line (or before the level starts) for the old A/B.
	level thread task8_windowfindflesh_guard();
	level thread task8_zdist_watch();
}

// Replace the retail spawn function (see the header). Runs before
// init_function_overrides(), which keeps a pointer that is already defined.
task8_install_spawn()
{
	// Task 8 bug fix (user report during the 6-player run): players 5+ had NO
	// body model. maps\_loadout::give_model() switches on GetEntityNumber() with
	// cases 0..3 only, so entities 4+ fall through and stay invisible.
	//
	// REGRESSION FIX (user report during the 6b rerun): the MAP already owns this
	// hook. Nacht (maps\zombie_cod5_prototype.gsc:30) sets
	//   level.zombiemode_precache_player_model_override = ::precache_player_model_override;
	//   level.zombiemode_give_player_model_override    = ::give_player_model_override;
	// (theater Dempsey/Nikolai/Takeo/Richtofen) BEFORE _zombiemode::main(), and our
	// hook ran after that and replaced it with the MARINE table, whose model is not
	// in Nacht's theater precache list -> "model ... not precached" -> every body
	// invisible. So: keep the map's function and wrap it with the modulo; use our
	// own table only on maps that do not define the hook.
	if ( GetDvarInt( "task8_nomodelfix" ) != 0 )
	{
		SetDvar( "task8_modelfix", "disabled t=" + GetTime() );
	}
	else if ( IsDefined( level.task8_modelfix_done ) )
	{
		// main_end calls install_spawn a second time at t=0. Installing again would
		// save OUR wrapper as the "map" function and recurse (script stack
		// overflow), so install exactly once per level.
	}
	else if ( IsDefined( level.zombiemode_give_player_model_override ) )
	{
		level.task8_map_give_model = level.zombiemode_give_player_model_override;
		level.zombiemode_give_player_model_override = maps\task8shots\_shots::task8_give_model_wrap;
		level.task8_modelfix_done = true;
		SetDvar( "task8_modelfix", "map override wrapped t=" + GetTime() + " map=" + GetDvar( "mapname" ) );
	}
	else
	{
		level.zombiemode_give_player_model_override = maps\task8shots\_shots::task8_give_model;
		level.task8_modelfix_done = true;
		SetDvar( "task8_modelfix", "table installed (no map override) t=" + GetTime() + " map=" + GetDvar( "mapname" ) );
	}
	// Task 8 infinite-life hardening (validated after the deadlock fix): the
	// retail anti-body-stacking tracker
	// (_zombiemode_spawner::track_players_intersection_tracker) does
	// dodamage(1000,(0,0,0)) to BOTH players of any pair within 18 units. The
	// 50 ms EnableInvulnerability guard normally stops it, but a ClientSpawn
	// rebuilds ps (clearing ps.otherFlags) and a tracker tick in the same frame
	// can still down the pair - observed at the forced late spawn of the
	// deadlock fix: Players 3+6 entered last stand at t=47050. The tracker has
	// an official override hook (it calls [[level.player_intersection_tracker_override]]
	// for every pair and skips the pair when it returns true), so the hook is
	// always installed. It returns true while Task 8 infinite life is on AND for
	// a normal game with more than 4 players: retail's four spawn points cannot
	// hold a 5-10 player group, and the round-end spectator respawn puts several
	// players on one player_respawn_point (see task8_no_intersection_kill). The
	// engine's own player push still separates the bodies; nobody is downed.
	if ( !IsDefined( level.task8_killguard_installed ) )
	{
		level.player_intersection_tracker_override = maps\task8shots\_shots::task8_no_intersection_kill;
		level.task8_killguard_installed = true;
		SetDvar( "task8_killguard", "installed t=" + GetTime() + " map=" + GetDvar( "mapname" ) );
	}
	if ( GetDvarInt( "task8_nospawnfix" ) != 0 )
	{
		SetDvar( "task8_spawnfix", "disabled t=" + GetTime() );
		return;
	}
	level.Player_Spawn_func = maps\task8shots\_shots::task8_spawn;
	SetDvar( "task8_spawnfix", "installed t=" + GetTime() );
}

// Thin wrapper around the MAP's own give_player_model_override (Nacht and every
// other map that defines one). Called from _zombiemode_load::onPlayerSpawned as
// "self [[ level.zombiemode_give_player_model_override ]]( self GetEntityNumber() )",
// so self is the player. The map's switch has cases 0..3 only; e = entity_num % 4
// reuses its four characters for players 5+ (the map's precache already loaded
// them, so no "not precached" error).
task8_give_model_wrap( entity_num )
{
	e = int( entity_num ) % 4;
	self [[ level.task8_map_give_model ]]( e );
	// player_set_viewmodel()'s map override switches on self.entity_num (not on
	// its argument) and has cases 0..3 only. Setting entity_num to the mapped
	// character makes the retail call right after this pick the right arms for
	// players 5+ too (Nacht: pow / rus_prisoner / vtn_nva_standard / usa_hazmat).
	self.entity_num = e;
	// self.model is a readable server field in retail but reads EMPTY on a player
	// in this port (the gentity only keeps the model index), so the log names the
	// source instead: "map-override" = the map's own function ran (no error, its
	// characters were precached by the map's precache override).
	model = "map-override";
	if ( IsDefined( self.model ) && self.model != "" )
		model = self.model;
	SetDvar( "task8_model", "t=" + GetTime() + " e=" + entity_num + " c=" + e + " m=" + model );
}

// Fallback for maps WITHOUT their own give_player_model_override: a copy of the
// retail maps\_loadout::give_model() table (dump zdump_patch\maps\_loadout.gsc:846).
// With e = entity_num % 4 players 5+ reuse the same four stock models.
task8_give_model( entity_num )
{
	e = int( entity_num ) % 4;
	model = "none";
	// Retail branch 1: campaign maps get no third-person model.
	if ( IsDefined( level.campaign ) && level.campaign == "none" )
	{
		SetDvar( "task8_model", "t=" + GetTime() + " e=" + entity_num + " c=" + e
			+ " m=none campaign=none" );
		return;
	}
	if ( GetDvar( "zombietron" ) == "1" )
	{
		// Dead Ops Arcade (zombietron) cast; retail cases 0..3.
		if ( e == 0 )
		{
			character\c_usa_sog2_zt::main();
			model = "c_usa_sog2_zt";
		}
		else if ( e == 1 )
		{
			character\c_zom_blue_guy_zt::main();
			model = "c_zom_blue_guy_zt";
		}
		else if ( e == 2 )
		{
			character\c_zom_red_guy_zt::main();
			model = "c_zom_red_guy_zt";
		}
		else
		{
			character\c_zom_yellow_guy_zt::main();
			model = "c_zom_yellow_guy_zt";
		}
	}
	else if ( GetDvar( "zombiemode" ) == "1" || IsSubStr( level.script, "nazi_zombie_" ) || IsSubStr( level.script, "zombie_" ) )
	{
		if ( IsSubStr( level.script, "zombie_pentagon" ) )
		{
			// Five: JFK / McNamara / Nixon / Castro; solo runs randomize the
			// character through self.zm_random_char (retail give_model).
			if ( IsDefined( self.zm_random_char ) )
				e = int( self.zm_random_char ) % 4;
			if ( e == 0 )
			{
				character\c_usa_jfk_zt::main();
				model = "c_usa_jfk_zt";
			}
			else if ( e == 1 )
			{
				character\c_usa_mcnamara_zt::main();
				model = "c_usa_mcnamara_zt";
			}
			else if ( e == 2 )
			{
				character\c_usa_nixon_zt::main();
				model = "c_usa_nixon_zt";
			}
			else
			{
				character\c_cub_castro_zt::main();
				model = "c_cub_castro_zt";
			}
			// player_set_viewmodel() has cases 0..3 only for Five; give the
			// mapped character's arms here (all four are the POW arms in retail).
			self SetViewModel( "viewmodel_usa_pow_arms" );
		}
		else if ( IsSubStr( level.script, "zombie_theater" ) )
		{
			// Kino der Toten: Dempsey / Nikolai / Takeo / Richtofen.
			if ( IsDefined( self.zm_random_char ) )
				e = int( self.zm_random_char ) % 4;
			if ( e == 0 )
			{
				character\c_usa_dempsey_zt::main();
				model = "c_usa_dempsey_zt";
				self SetViewModel( "viewmodel_usa_pow_arms" );
			}
			else if ( e == 1 )
			{
				character\c_rus_nikolai_zt::main();
				model = "c_rus_nikolai_zt";
				self SetViewModel( "viewmodel_rus_prisoner_arms" );
			}
			else if ( e == 2 )
			{
				character\c_jap_takeo_zt::main();
				model = "c_jap_takeo_zt";
				self SetViewModel( "viewmodel_vtn_nva_standard_arms" );
			}
			else
			{
				character\c_ger_richtofen_zt::main();
				model = "c_ger_richtofen_zt";
				self SetViewModel( "viewmodel_usa_hazmat_arms" );
			}
		}
		else
		{
			// Nacht der Untoten and every other zombie map: the retail default
			// model is the same marine for all four slots, so the duplication is
			// trivial.
			character\c_usa_marine_michael_carter_player_zm::main();
			model = "c_usa_marine_michael_carter_player_zm";
		}
	}
	// Retail give_model also applies the level viewmodel override.
	if ( IsDefined( level.player_viewmodel ) )
		self SetViewModel( level.player_viewmodel );
	SetDvar( "task8_model", "t=" + GetTime() + " e=" + entity_num + " c=" + e + " m=" + model );
}

task8_arm()
{
	if ( IsDefined( level.task8_started ) )
		return;
	level.task8_started = true;
	// First set of a new dvar name does not log (Dvar_Set logs only changes):
	// seed every evidence dvar so its first real value is a change and reaches
	// the server log.
	SetDvar( "task8_probe", "arm t=" + GetTime() );
	SetDvar( "task8_probe2", "arm t=" + GetTime() );
	SetDvar( "task8_modelfix", "arm t=" + GetTime() );
	SetDvar( "task8_model", "arm t=" + GetTime() );
	SetDvar( "task8_zombies", "arm t=" + GetTime() );
	SetDvar( "task8_snapnotify", "arm t=" + GetTime() );
	SetDvar( "task8_round", "arm t=" + GetTime() );
	SetDvar( "task8_spawn", "arm t=" + GetTime() );
	SetDvar( "task8_spawn_timeout", "arm t=" + GetTime() );
	SetDvar( "task8_spawnwarn", "arm t=" + GetTime() );
	SetDvar( "task8_spawnlate", "arm t=" + GetTime() );
	SetDvar( "task8_spawnchk", "arm t=" + GetTime() );
	SetDvar( "task8_spawnent", "arm t=" + GetTime() );
	SetDvar( "task8_spawnent2", "arm t=" + GetTime() );
	SetDvar( "task8_spawnsettle", "arm t=" + GetTime() );
	SetDvar( "task8_wait", "arm t=" + GetTime() );
	SetDvar( "task8_join_window", "arm t=" + GetTime() );
	SetDvar( "task8_strict_wait", "arm t=" + GetTime() );
	SetDvar( "task8_points", "arm t=" + GetTime() );
	SetDvar( "task8_slots", "arm t=" + GetTime() );
	SetDvar( "task8_guard", "arm t=" + GetTime() );
	SetDvar( "task8_killguard", "arm t=" + GetTime() );
	SetDvar( "task8_hurt", "arm t=" + GetTime() );
	SetDvar( "task8_headshots", "arm t=" + GetTime() );
	SetDvar( "task9_shot", "arm t=" + GetTime() );
	// The spawn-origin table is indexed by ENTITY NUMBER (players are 0..N-1),
	// pre-filled so no undefined element is ever read.
	level.task8_spawn_o = [];
	level.task8_maxd = [];
	level.task8_spawn_placed = [];
	level.task8_ground_fallback = 0;
	i = 0;
	while ( i < 32 )
	{
		level.task8_spawn_o[i] = (0,0,-100000);
		level.task8_maxd[i] = 0;
		level.task8_spawn_placed[i] = 0;
		i = i + 1;
	}
	level thread task8_round_watch();
	level thread task8_probe_watch();
	level thread task8_hurt_watch();
	level thread task8_snapnotify_watch();
	level thread task8_headshot_watch();
	if ( GetDvarInt( "task8_final" ) != 0 )
		level thread task8_guard_watch();
	else
		SetDvar( "task8_guard", "not armed (task8_final 0) t=" + GetTime() );
}

task8_vdist( va, vb )
{
	dx = va[0] - vb[0];
	dy = va[1] - vb[1];
	dz = va[2] - vb[2];
	return sqrt( dx * dx + dy * dy + dz * dz );
}

// SAFE WRAP: subtract the array size until the index is inside. nstruct is the
// number of map spawn structs (4 on Nacht).
task8_wrap( idx, nstruct )
{
	if ( nstruct <= 0 )
		return 0;
	while ( idx >= nstruct )
		idx = idx - nstruct;
	return idx;
}

// Balanced round-robin: slot i -> struct (i mod nstruct). This is the whole
// placement rule since Task 54; the old name-keyed ring (Player 1 alone on
// struct 0, Players 2..N on 1+((N-2) mod 3)) produced 1/3/3/3 at 10 players and
// left struct 0 unused. The name is kept in the signature so callers and the
// Task 6/7-style table logs do not change, and a malformed nstruct still falls
// back to the safe wrap. task8_wraponly now selects exactly this same layout.
task8_pick_struct( name, i, nstruct, wraponly )
{
	return task8_wrap( i, nstruct );
}

// Horizontal distance between two origins (Task 54 spread check).
task8_hdist( va, vb )
{
	dx = va[0] - vb[0];
	dy = va[1] - vb[1];
	return sqrt( dx * dx + dy * dy );
}

// Ground one offset spawn point with a temporary script_model (the same
// placeSpawnpoint idiom the map spawn structs get in task8_spawn).
//   p    = requested offset point (z is a little above the struct origin)
//   base = the already-grounded struct origin for this point
// Returns p snapped to the floor. A point that comes back far away, on a wildly
// different floor (inside a wall / through a doorway) or below the struct origin
// falls back to base, and the caller logs it. Never returns a z below base z.
task8_ground_point( p, base )
{
	// Floor probe under the offset x/y (the same downward BulletTrace mapkit
	// uses). A point inside a wall, over a hole or on another floor far from the
	// struct's own level is not usable: the trace misses, starts in solid or
	// lands far from base z. Falling back to the struct origin keeps the bodies
	// on the grounded point (the engine push separates them).
	t = BulletTrace( ( p[0], p[1], base[2] + 96 ), ( p[0], p[1], base[2] - 96 ), false, undefined );
	floorz = t["position"][2];
	if ( t["fraction"] >= 1.0 || floorz > base[2] + 24.0 || floorz < base[2] - 24.0 )
	{
		level.task8_ground_fallback = level.task8_ground_fallback + 1;
		SetDvar( "task8_spawnwarn", "t=" + GetTime() + " fallback_in_solid off=( "
			+ p[0] + ", " + p[1] + ", " + p[2] + " ) trace=( " + t["position"][0] + ", "
			+ t["position"][1] + ", " + floorz + " ) fraction=" + t["fraction"]
			+ " base=( " + base[0] + ", " + base[1] + ", " + base[2] + " ) fallbacks="
			+ level.task8_ground_fallback );
		return base;
	}
	m = Spawn( "script_model", p );
	m.origin = p;
	m placeSpawnpoint();
	q = m.origin;
	m Delete();
	if ( q[2] < base[2] - 1.0 )
		q = ( q[0], q[1], base[2] );
	// Task 79 cosmodrome: placeSpawnpoint prints "Spawn point entity N is in
	// solid" and leaves the model on the REQUESTED point when its player capsule
	// starts inside another body. The requested ring point is base+8, so the old
	// bounds check accepted it and the extra players on a struct started 8 units
	// above the floor and dropped. A point that did not settle above the grounded
	// struct origin is invalid; fall back to the struct origin (the engine push
	// still separates the bodies).
	settled = task8_vdist( q, p ) > 0.5;
	if ( !settled && p[2] > base[2] + 1.0 )
	{
		level.task8_ground_fallback = level.task8_ground_fallback + 1;
		SetDvar( "task8_spawnwarn", "t=" + GetTime() + " fallback_unsettled off=( "
			+ p[0] + ", " + p[1] + ", " + p[2] + " ) got=( " + q[0] + ", " + q[1] + ", " + q[2]
			+ " ) base=( " + base[0] + ", " + base[1] + ", " + base[2] + " ) fallbacks="
			+ level.task8_ground_fallback );
		return base;
	}
	dz = q[2] - base[2];
	if ( task8_hdist( q, base ) > 56.0 || dz > 40.0 || dz < -1.0 )
	{
		level.task8_ground_fallback = level.task8_ground_fallback + 1;
		SetDvar( "task8_spawnwarn", "t=" + GetTime() + " fallback_in_solid off=( "
			+ p[0] + ", " + p[1] + ", " + p[2] + " ) got=( " + q[0] + ", " + q[1] + ", " + q[2]
			+ " ) base=( " + base[0] + ", " + base[1] + ", " + base[2] + " ) fallbacks="
			+ level.task8_ground_fallback );
		return base;
	}
	return q;
}

// Place one player on struct idx with the Task 54 layout state. cnt[idx] is the
// total number of players assigned to that struct, k the ring slot of this
// player (0..cnt-1). The caller owns both arrays so a later pre-round joiner can
// extend the same layout without renumbering the players already placed.
//
// Task 79: k is passed as a NUMBER, not read from an array parameter. The GSC VM
// copies an array argument, so `used[idx] = used[idx] + 1` inside this function
// never reached the caller: every player on a struct got k=0, the same base+8
// ring point (in solid after the first body), and the first body plus 2-3 more
// at distance 0. That also made the ring face angle collapse to the struct yaw.
// The caller now reads used[idx], passes it, and increments used[idx] itself.
task8_place_on_struct( p, structs, idx, cnt, k )
{
	base = structs[idx].origin;
	spawno = base;
	yaw = structs[idx].angles[1];
	// Balanced round-robin puts 2-3 players on one struct. Never leave two
	// bodies at distance 0: spread them on a small horizontal ring, each
	// facing away from the struct point. The ring is grounded with the same
	// placeSpawnpoint idiom as the struct itself (task8_ground_point), so a
	// spread point can never sit in the floor; a point in a wall falls back
	// to the struct origin (the engine push still separates the bodies).
	// A single player stays exactly on the struct point and keeps its yaw
	// (this is also what "User 1" wants: the human aims with the mouse).
	if ( cnt[idx] > 1 )
	{
		ang = 360.0 * k / cnt[idx] + structs[idx].angles[1];
		off = ( base[0] + sin( ang ) * 32, base[1] + cos( ang ) * 32, base[2] + 8 );
		spawno = task8_ground_point( off, base );
		// Hard rule: never write a z below the grounded struct origin.
		if ( spawno[2] < base[2] )
			spawno = ( spawno[0], spawno[1], base[2] );
		yaw = ang;
	}
	p setorigin( spawno );
	p setplayerangles( ( 0, yaw, 0 ) );
	p.spectator_respawn = structs[idx];
	// Spawn-window only: task8_round_watch disables this at start_of_round.
	p EnableInvulnerability();
	e = p GetEntityNumber();
	level.task8_spawn_o[e] = spawno;
	level.task8_maxd[e] = 0;
	level.task8_spawn_placed[e] = 1;
	return spawno;
}

// Task 79 cosmodrome spawn diagnosis (read-only): the map's own start array put
// the first four players in a 56x56 box at z=753. Log the spawn-point classes
// the engine/map can use, one dvar line per class (the heavy combined probe
// overflowed the 1 KB va() buffer on Nacht), so a future spawn failure names its
// source instead of only the final origin.
task8_spawn_ent_dump()
{
	names = [];
	names[0] = "mp_dm_spawn";
	names[1] = "mp_uspawn_point";
	names[2] = "mp_wager_spawn";
	names[3] = "mp_tdm_spawn";
	names[4] = "info_player_start";
	names[5] = "info_player_deathmatch";
	names[6] = "player_respawn_point";
	names[7] = "zombie_spawner";
	names[8] = "actor_spawner";
	k = 0;
	while ( k < names.size )
	{
		arr = getentarray( names[k], "classname" );
		n = 0;
		s = "";
		if ( IsDefined( arr ) )
		{
			n = arr.size;
			i = 0;
			while ( i < n && i < 12 )
			{
				if ( IsDefined( arr[i] ) && IsDefined( arr[i].origin ) )
				{
					tname = "none";
					if ( IsDefined( arr[i].targetname ) )
						tname = arr[i].targetname;
					s = s + " | o=" + arr[i].origin + " t=" + tname;
				}
				i = i + 1;
			}
		}
		SetDvar( "task8_spawnent", "t=" + GetTime() + " c=" + names[k] + " n=" + n + s );
		k = k + 1;
	}
}

// Task 79 cosmodrome: the four-player box is not one of the standard spawn
// entity classes (the dump above is all zero, info_player_start is elsewhere).
// Dump script structs/origins that look like spawn data or sit high up (the box
// is at z=753), so the actual map array is named in the evidence.
task8_spawn_struct_dump()
{
	names = [];
	names[0] = "script_struct";
	names[1] = "script_origin";
	names[2] = "script_model";
	k = 0;
	while ( k < names.size )
	{
		arr = getentarray( names[k], "classname" );
		n = 0;
		hits = 0;
		s = "";
		if ( IsDefined( arr ) )
		{
			n = arr.size;
			i = 0;
			while ( i < n && hits < 16 )
			{
				if ( IsDefined( arr[i] ) && IsDefined( arr[i].origin ) )
				{
					tname = "";
					if ( IsDefined( arr[i].targetname ) )
						tname = arr[i].targetname;
					interesting = false;
					if ( arr[i].origin[2] > 600.0 )
						interesting = true;
					else if ( tname != "" && ( IsSubStr( tname, "spawn" ) || IsSubStr( tname, "respawn" ) ) )
						interesting = true;
					if ( interesting )
					{
						hits = hits + 1;
						s = s + " | o=" + arr[i].origin + " t=" + tname;
					}
				}
				i = i + 1;
			}
		}
		SetDvar( "task8_spawnent2", "t=" + GetTime() + " c=" + names[k] + " n=" + n
			+ " hits=" + hits + s );
		k = k + 1;
	}
}

// Task 79 cosmodrome: the map's own four-player start array moves Players 1-4
// into a 56x56 box at z=753 after task8_spawn placed them (the retail start of
// a four-player co-op party), holds them ~1.7 s and drops them to a floor at
// z=-478.875, so only 6/10 keep the separate-area spawn. The mod cannot change
// that map script, so it re-asserts the recorded task8 origin afterwards.
// Ground the recorded origin at the SAME x/y; no grouping, no zone filtering
// and no change to the balanced struct assignment.
task8_ground_origin( so )
{
	t = BulletTrace( ( so[0], so[1], so[2] + 64 ), ( so[0], so[1], so[2] - 192 ), false, undefined );
	if ( task8_trace_ok( t ) && t["fraction"] < 1.0 && IsDefined( t["position"] ) )
	{
		fz = t["position"][2];
		// Same floor band as task8_ground_point: a ledge/steps of up to 24 units
		// is the struct's own floor; anything farther is another floor and the
		// recorded point is kept.
		if ( fz <= so[2] + 24.0 && fz >= so[2] - 24.0 )
			return ( so[0], so[1], fz );
	}
	return so;
}

// Put every player that task8_spawn placed back on its own recorded struct
// origin. force=1 settles all of them once (after the map's first-spawn
// sequence); force=0 only corrects a player that drifted far from its point
// (the intro box is ~1250 units away), so the engine push and a few units of
// physics settle are not fought. Each player gets its own origin: the four
// separate areas and the per-player assignment are unchanged.
task8_settle_players( force )
{
	players = getplayers();
	n = 0;
	i = 0;
	while ( i < players.size )
	{
		if ( IsDefined( players[i] ) && IsDefined( players[i].origin ) )
		{
			e = players[i] GetEntityNumber();
			if ( IsDefined( level.task8_spawn_placed[e] ) && level.task8_spawn_placed[e] != 0 )
			{
				so = level.task8_spawn_o[e];
				if ( so[2] > -90000 )
				{
					cur = players[i].origin;
					drift = task8_hdist( cur, so ) > 64.0 || cur[2] > so[2] + 16.0
						|| cur[2] < so[2] - 64.0;
					if ( force || drift )
					{
						dest = task8_ground_origin( so );
						// Task 79 cosmodrome: the map's pf21_auto265 start
						// platform keeps Players 1-4 linked to its four seats and
						// re-applies the seat origin every frame, so a plain
						// SetOrigin is overwritten until the ride ends (~9.5 s,
						// past the 6 s spawn check). Unlink drops the script/
						// vehicle link first; if the map script re-links them the
						// next 250 ms tick repeats this. Harmless for the six
						// players that were never linked.
						players[i] Unlink();
						players[i] SetOrigin( dest );
						n = n + 1;
						SetDvar( "task8_spawnsettle", "t=" + GetTime() + " player="
							+ players[i].playername + " e=" + e + " from=" + cur + " to=" + dest
							+ " force=" + force + " d=" + task8_vdist( cur, so ) );
					}
				}
			}
		}
		i = i + 1;
	}
	return n;
}

// Runs from the placement until start_of_round. The first settle is delayed
// task8_spawn_settle_ms (default 2500 ms) so the map's intro/first-spawn
// sequence has finished moving the four retail players; later ticks repair any
// further teleport. On maps without an intro this is a no-op teleport to the
// same grounded struct origin.
task8_settle_watch()
{
	level endon( "end_game" );
	level endon( "start_of_round" );
	if ( !IsDefined( level.task8_spawn_t ) )
		return;
	ms = GetDvarInt( "task8_spawn_settle_ms" );
	if ( ms <= 0 )
		ms = 2500;
	SetDvar( "task8_spawnsettle", "armed t=" + GetTime() + " settle_ms=" + ms );
	first = false;
	while ( true )
	{
		if ( GetTime() - level.task8_spawn_t >= ms )
		{
			if ( !first )
			{
				first = true;
				task8_settle_players( 1 );
			}
			else
				task8_settle_players( 0 );
		}
		wait 0.25;
	}
}

// EVERY start_of_round: unfreeze all players (the Task 6/7 finding), end the
// placement spawn-window invulnerability (see task8_spawn) in normal play and
// log it.
task8_round_watch()
{
	while ( true )
	{
		level waittill( "start_of_round" );
		players = getplayers();
		// Task 79 cosmodrome: round 1 only. If a map's intro/start sequence
		// teleports the placed players after the settle watcher ended, restore
		// each one on its own recorded struct point exactly at the round start.
		// Round 2+ keeps the retail respawn path unchanged.
		if ( level.round_number <= 1 && !IsDefined( level.task8_round_settle_done ) )
		{
			level.task8_round_settle_done = true;
			task8_settle_players( 1 );
		}
		// The Task 8 soak owns the flag: task8_guard_watch re-applies it every
		// 50 ms, so disabling it here would open a 50 ms window a tracker tick
		// could hit. Only normal play removes the placement flag.
		keep_invuln = false;
		if ( GetDvarInt( "task8_final" ) != 0 && GetDvarInt( "task8_invuln" ) != 0 )
			keep_invuln = true;
		noff = 0;
		i = 0;
		while ( i < players.size )
		{
			players[i] FreezeControls( false );
			// task8_spawn calls EnableInvulnerability as a spawn window only.
			// Without this disable, normal (task8_final 0) play would keep every
			// round-1 player invulnerable until the next ClientSpawn, which is
			// not the advertised "no god mode".
			if ( !keep_invuln )
			{
				players[i] DisableInvulnerability();
				noff = noff + 1;
			}
			i = i + 1;
		}
		SetDvar( "task8_round", "start_of_round t=" + GetTime() + " rn=" + level.round_number
			+ " n=" + players.size + " unfrozen=" + players.size
			+ " invuln_off=" + noff );
		if ( GetDvarInt( "task9_final" ) != 0 )
			task9_schedule_shots();
	}
}

// Task 9 (all zombie maps, 10 players): schedule the per-map 10-player JPG from
// the round start, not from boot. The headless host's local client is told to
// hold Tab and take two back-buffer screenshots through bo1_clientCommands
// (win_main.cpp). Its clock starts at CA_ACTIVE and the dvar is first seen on the
// first frame after start_of_round, so the offsets below are measured from the
// round start. The first shot is the 10-row zombie scoreboard over the world, the
// second a clean HUD/gameplay shot as a fallback. Once per level.
//
// task9_dedicated 1: the host is a dedicated server, so SetDvar would not reach
// the remote screenshot client. The server GSC pushes the same command string to
// the player named by task9_client (default "Player 1") with SetClientDvar; the
// retail _zombiemode already uses SetClientDvars on player entities this way.
task9_schedule_shots()
{
	if ( IsDefined( level.task9_shots_scheduled ) )
		return;
	level.task9_shots_scheduled = true;
	zone = GetDvar( "mapname" );
	cmd = "2500:+scores;4500:screenshotJpeg task9_" + zone + ";7000:-scores;9500:screenshotJpeg task9_" + zone + "_play;12000:+forward;12600:-forward";
	if ( GetDvarInt( "task9_dedicated" ) != 0 )
	{
		want = GetDvar( "task9_client" );
		if ( want == "" )
			want = "Player 1";
		players = getplayers();
		i = 0;
		found = false;
		while ( i < players.size )
		{
			if ( players[i].playername == want )
			{
				players[i] SetClientDvar( "bo1_clientCommands", cmd );
				found = true;
			}
			i = i + 1;
		}
		SetDvar( "task9_shot", "scheduled t=" + GetTime() + " zone=" + zone + " client=" + want + " found=" + found + " cmd=" + cmd );
	}
	else
	{
		SetDvar( "bo1_clientCommands", cmd );
		SetDvar( "task9_shot", "scheduled t=" + GetTime() + " zone=" + zone + " cmd=" + cmd );
	}
}

// Infinite life: the engine's own player invulnerability for EVERY player, every
// 50 ms, for the whole run (see the header). Also the late-spawn unfreeze.
task8_guard_watch()
{
	if ( GetDvarInt( "task8_invuln" ) == 0 )
	{
		SetDvar( "task8_guard", "disabled (task8_invuln 0) t=" + GetTime() );
		return;
	}
	offms = GetDvarInt( "task8_invuln_off_ms" );
	SetDvar( "task8_guard", "start t=" + GetTime() + " interval=50ms off_ms=" + offms );
	ticks = 0;
	while ( true )
	{
		if ( offms > 0 && GetTime() >= offms )
		{
			players = getplayers();
			i = 0;
			while ( i < players.size )
			{
				players[i] DisableInvulnerability();
				i = i + 1;
			}
			SetDvar( "task8_guard", "off t=" + GetTime() + " players=" + players.size
				+ " ticks=" + ticks );
			return;
		}
		players = getplayers();
		i = 0;
		while ( i < players.size )
		{
			players[i] EnableInvulnerability();
			players[i] FreezeControls( false );
			i = i + 1;
		}
		ticks = ticks + 1;
		wait 0.05;
	}
}

task8_report()
{
	players = getplayers();
	rn = -1;
	if ( IsDefined( level.round_number ) )
		rn = level.round_number;
	// A dvar string is capped at 1023 characters (Dvar_SetStringFromSource:
	// char stringCopy[1024]), and one player entry costs ~100 characters with the
	// long live origins. With more than five players the table is split:
	// task8_probe = players 0-4, task8_probe2 = players 5-9 (same t/n header).
	line = "task8_probe t=" + GetTime() + " n=" + players.size + " rn=" + rn;
	line2 = "task8_probe2 t=" + GetTime() + " n=" + players.size + " rn=" + rn;
	i = 0;
	while ( i < players.size )
	{
		e = players[i] GetEntityNumber();
		d = 0;
		so = level.task8_spawn_o[e];
		// A late joiner that bypasses the task8 spawn wrapper (kbcoop
		// respawn_between_rounds -> level.spawnPlayer) has no recorded spawn
		// origin, so anchor on the first observation instead of leaving d/m at
		// 0 forever. The first report is d=0 by design; later probes grow if the
		// player moves. Normal spawns keep their recorded origin.
		if ( so[2] <= -90000 )
		{
			level.task8_spawn_o[e] = players[i].origin;
			level.task8_maxd[e] = 0;
			so = level.task8_spawn_o[e];
		}
		d = task8_vdist( players[i].origin, so );
		if ( d > level.task8_maxd[e] )
			level.task8_maxd[e] = d;
		entry = " | " + players[i].playername + " e=" + e
			+ " o=" + players[i].origin
			+ " d=" + d + " m=" + level.task8_maxd[e]
			+ " h=" + players[i].health
			+ " al=" + IsAlive( players[i] )
			+ " ss=" + players[i].sessionstate;
		if ( i < 5 )
			line = line + entry;
		else
			line2 = line2 + entry;
		i = i + 1;
	}
	SetDvar( "task8_probe", line );
	if ( players.size > 5 )
		SetDvar( "task8_probe2", line2 );
	// Zombie pressure evidence: level.zombie_total = the round's remaining spawn
	// budget (set by round_spawning from default_max_zombie_func), get_enemy_count()
	// = the live axis actors. Round 1 with N players should start at
	// int((24 + (N-1)*6) * 0.25): 6 -> 13, 8 -> 16, 10 -> 19.
	zt = -1;
	if ( IsDefined( level.zombie_total ) )
		zt = level.zombie_total;
	SetDvar( "task8_zombies", "task8_zombies t=" + GetTime() + " rn=" + rn
		+ " zt=" + zt + " ec=" + get_enemy_count() + " n=" + players.size );

	// Task 54 diagnostic (log only, no behaviour change): the first probe at
	// least 6 s after the placement checks the final origin of every placed
	// player. "below_z" = the body origin is under the struct's grounded z (feet
	// in the floor); "unmoved" = d is still 0 (a frozen/blocked body; with no key
	// held every player is expected to stay put, so it is only a count). The
	// round-start FreezeControls(false) path is unchanged; ps.pm_flags is not
	// exposed to GSC, so movement is the observable freeze signal.
	if ( IsDefined( level.task8_spawn_t ) && !IsDefined( level.task8_spawnchk_done ) )
	{
		if ( GetTime() - level.task8_spawn_t >= 6000 )
		{
			level.task8_spawnchk_done = true;
			below = "";
			above = "";
			clear = "";
			unmoved = 0;
			i = 0;
			while ( i < players.size )
			{
				e = players[i] GetEntityNumber();
				so = level.task8_spawn_o[e];
				if ( so[2] > -90000 )
				{
					if ( players[i].origin[2] < so[2] - 1.0 )
						below = below + " " + players[i].playername + " z=" + players[i].origin[2]
							+ " spawn_z=" + so[2];
					// Task 79: the dedicated water-height stub returned 0, so a dry
					// room read as deep water and the players rose ~480 units. The
					// old check only looked downward and missed it. A grounded
					// player stays within ~1 unit of the spawn floor; >4 is a drift.
					if ( players[i].origin[2] > so[2] + 4.0 && IsAlive( players[i] ) )
						above = above + " " + players[i].playername + " z=" + players[i].origin[2]
							+ " spawn_z=" + so[2];
					if ( task8_vdist( players[i].origin, so ) < 1.0 && IsAlive( players[i] ) )
						unmoved = unmoved + 1;
					// Task 79 geometry validation (the owner's window/barricade
					// report): the spawn column must not start inside a brush and
					// must have a full 72-unit player height clear. Ignore the
					// player itself so the test sees only world/barricade brushes.
					up = BulletTrace( ( so[0], so[1], so[2] + 4 ), ( so[0], so[1], so[2] + 72 ), false, players[i] );
					// The trace result does not always carry startsolid/allsolid
					// (observed on the 2-player Shi No Numa spawn check, 2026-12-07):
					// an undefined field made this diagnostic throw every probe.
					solidstart = false;
					solidall = false;
					if ( IsDefined( up["startsolid"] ) )
						solidstart = up["startsolid"];
					if ( IsDefined( up["allsolid"] ) )
						solidall = up["allsolid"];
					if ( solidstart || solidall )
						clear = clear + " " + players[i].playername + " in_brush z=" + so[2];
					else if ( up["fraction"] < 1.0 )
						clear = clear + " " + players[i].playername + " low_ceil hit_z="
							+ up["position"][2];
				}
				i = i + 1;
			}
			if ( below == "" )
				below = "none";
			if ( above == "" )
				above = "none";
			if ( clear == "" )
				clear = "none";
			SetDvar( "task8_spawnchk", "t=" + GetTime() + " after_ms="
				+ ( GetTime() - level.task8_spawn_t ) + " below_z=" + below
				+ " above_z=" + above + " clear=" + clear
				+ " unmoved=" + unmoved + "/" + players.size );
		}
	}
}

// Zombie-pressure bug fix (live 6-player run, 2026-11-25): the round spawner
// (_zombiemode::round_spawning) spawns one zombie, waits the spawn delay and then
// calls maps\_utility::wait_network_frame(). That function waits for the level
// notify "snapacknowledged" whenever NumRemoteClients() is true (it is in a
// multi-player game: the port reports the party in the level), and THIS PORT NEVER RAISES THAT NOTIFY
// (scr_const.snapacknowledged is declared in scr_const.cpp, no Scr_Notify calls
// it). Result: exactly ONE zombie per round in every multi-player run (measured:
// task8_zombies zt=12 ec=1 for 50+ s). Raising the notify every 50 ms makes the
// retail loop re-check snapshotacknowledged(), which also has its own
// level.time + 1000 ms deadline, so the spawner continues at the retail pace.
// Harmless in solo (wait_network_frame takes its wait(0.1) branch there).
task8_snapnotify_watch()
{
	SetDvar( "task8_snapnotify", "start t=" + GetTime() );
	while ( true )
	{
		level notify( "snapacknowledged" );
		wait 0.05;
	}
}

task8_probe_watch()
{
	ms = GetDvarInt( "task8_probe_ms" );
	// 50 ms is the floor the Task 8 jump check samples at (task8_probe_ms 250);
	// an unset/zero value keeps the normal 10 s cadence.
	if ( ms < 50 )
		ms = 10000;
	while ( true )
	{
		task8_report();
		wait ms / 1000.0;
	}
}

// Task 79 test switch (off by default): task8_force_dogs N.
//
// Verruckt (zombie_cod5_asylum) sets level.dogs_enabled = false in its own main()
// and never calls maps\_zombiemode_ai_dogs::init(), so its retail dog round
// tracker never starts. This watchdog lets a soak (a) run that init and (b) call
// the retail mixed-round entry point special_dog_spawn( undefined, N ), then logs
// in task8_dogs_state what the map actually provides (dog spawner entities, dog
// locations). It writes nothing unless task8_force_dogs > 0 and does not change
// round spawning. The retail dog-round path itself is not started here.
task8_force_dogs_watch()
{
	level endon( "end_game" );
	SetDvar( "task8_dogs_watch", "start t=0" );
	SetDvar( "task8_dogs_watch", "start t=" + GetTime() );
	polls = 0;
	while ( !IsDefined( level.task8_force_dogs ) )
	{
		wait 0.5;
		polls++;
		if ( polls % 20 == 0 )
			SetDvar( "task8_dogs_watch", "poll force=" + GetDvarInt( "task8_force_dogs" ) + " t=" + GetTime() );
		if ( GetDvarInt( "task8_force_dogs" ) <= 0 )
			continue;
		level.task8_force_dogs = GetDvarInt( "task8_force_dogs" );
	}
	SetDvar( "task8_dogs_state", "requested " + level.task8_force_dogs + " t=" + GetTime() );
	SetDvar( "task8_dogs_watch", "flag wait t=" + GetTime() );
	// Same waits as the shared mods\_stack dog module: the retail flag is set at
	// spawn and the zone manager fills the dog location list after zone init.
	while ( !IsDefined( level.flag ) || !IsDefined( level.flag["all_players_connected"] ) )
		wait 0.05;
	flag_wait( "all_players_connected" );
	SetDvar( "task8_dogs_watch", "flag ready t=" + GetTime() );
	SetDvar( "task8_dogs_state", "players_ready t=" + GetTime() );
	dogs_on = 0;
	rounds_on = 0;
	if ( IsDefined( level.dogs_enabled ) )
		dogs_on = level.dogs_enabled;
	if ( IsDefined( level.dog_rounds_enabled ) )
		rounds_on = level.dog_rounds_enabled;
	SetDvar( "task8_dogs_state", "before init dogs_enabled=" + dogs_on + " dog_rounds_enabled=" + rounds_on + " t=" + GetTime() );
	maps\_zombiemode_ai_dogs::init();
	// dog_spawner_init returns before enemy_dog_spawns is set when the map has no
	// zombie_dog_spawner entity; special_dog_spawn would then index an empty array.
	if ( !IsDefined( level.enemy_dog_spawns ) )
	{
		SetDvar( "task8_dogs_state", "init done, enemy_dog_spawns undefined t=" + GetTime() );
		return;
	}
	if ( level.enemy_dog_spawns.size <= 0 )
	{
		locs = 0;
		if ( IsDefined( level.enemy_dog_locations ) )
			locs = level.enemy_dog_locations.size;
		SetDvar( "task8_dogs_state", "init done, no zombie_spawner_dog_init entity, enemy_dog_spawns empty, dog_locations=" + locs + " t=" + GetTime() );
		return;
	}
	if ( !IsDefined( level.enemy_dog_locations ) )
	{
		SetDvar( "task8_dogs_state", "init done, spawns=" + level.enemy_dog_spawns.size + " enemy_dog_locations undefined t=" + GetTime() );
		return;
	}
	SetDvar( "task8_dogs_state", "init done, spawns=" + level.enemy_dog_spawns.size
		+ " locations=" + level.enemy_dog_locations.size + " t=" + GetTime() );
	maps\_zombiemode_ai_dogs::special_dog_spawn( undefined, level.task8_force_dogs );
	SetDvar( "task8_dogs_state", "special_dog_spawn " + level.task8_force_dogs
		+ " dog(s) requested, spawns=" + level.enemy_dog_spawns.size
		+ " locations=" + level.enemy_dog_locations.size + " t=" + GetTime() );
}

// Task 79 test switch (off by default): task8_force_monkeys N.
//
// Cosmodrome (zombie_cosmodrome) is the Ascension map. Its retail monkey round is
// maps\_zombiemode_ai_monkey::monkey_round_tracker(): it waits for power_on and
// perk_bought, then monkey_round_start() -> level.round_spawn_func =
// monkey_round_spawning(), which spawns level.monkey_pack_max packs of
// level.monkeys_per_pack (3) monkeys through monkey_pack_spawn().
// A 3-minute /god round 1 never turns the power on or buys a perk, so the retail
// tracker cannot start a monkey round in a soak cell.
//
// This probe bypasses only the tracker: after all_players_connected it calls the
// retail monkey_round_start() (health, enabled spawners, pack/perk setup) and then
// one retail monkey_pack_spawn() with level.monkeys_per_pack set to N. If round 1
// has no monkey spawner in an enabled zone, it enables exactly the zones that own
// a monkey_zombie_spawner, logs that fallback, and rebuilds the spawner list with
// the retail monkey_setup_spawners(). No normal run is affected (dvar default 0).
// State: task8_monkeys_state (summary/live), task8_monkeys_spawners (zone map).
task8_force_monkeys_watch()
{
	level endon( "end_game" );
	SetDvar( "task8_monkeys_watch", "start t=0" );
	SetDvar( "task8_monkeys_state", "init 0" );
	SetDvar( "task8_monkeys_spawners", "init 0" );
	SetDvar( "task8_monkeys_zonefix", "init 0" );
	SetDvar( "task8_monkeys_watch", "start t=" + GetTime() );
	polls = 0;
	while ( !IsDefined( level.task8_force_monkeys ) )
	{
		wait 0.5;
		polls++;
		if ( polls % 20 == 0 )
			SetDvar( "task8_monkeys_watch", "poll force=" + GetDvarInt( "task8_force_monkeys" ) + " t=" + GetTime() );
		if ( GetDvarInt( "task8_force_monkeys" ) <= 0 )
			continue;
		level.task8_force_monkeys = GetDvarInt( "task8_force_monkeys" );
	}
	// One pack is enough for the live animation evidence; 9 keeps every state
	// dvar under the 1023-character SetDvar limit even with one origin per monkey.
	if ( level.task8_force_monkeys > 9 )
		level.task8_force_monkeys = 9;
	SetDvar( "task8_monkeys_state", "requested " + level.task8_force_monkeys + " t=" + GetTime() );
	SetDvar( "task8_monkeys_watch", "flag wait t=" + GetTime() );
	while ( !IsDefined( level.flag ) || !IsDefined( level.flag["all_players_connected"] ) )
		wait 0.05;
	flag_wait( "all_players_connected" );
	// The harness sets task8_force_monkeys before the strict round gate opens, so
	// all_players_connected fires while the clients are still spectators. Wait for
	// one in-world player before the pack chooses an enemy.
	live = 0;
	live_tries = 0;
	while ( live_tries < 300 && live <= 0 )
	{
		players = getplayers();
		for ( i = 0; i < players.size; i++ )
		{
			if ( players[i].sessionstate != "spectator" && IsAlive( players[i] ) )
				live++;
		}
		if ( live <= 0 )
		{
			wait 0.5;
			live_tries++;
		}
	}
	SetDvar( "task8_monkeys_watch", "flag ready live=" + live + " t=" + GetTime() );
	if ( live <= 0 )
	{
		SetDvar( "task8_monkeys_state", "no live player after " + live_tries + " polls t=" + GetTime() );
		return;
	}
	// monkey_setup_health() multiplies level.zombie_health, which the round spawner
	// has not set yet when the force runs at the first spawn tick (the observed
	// "pair 'undefined' and '0.25'" script errors killed two monkey think threads).
	// Seed the retail round-1 base health only under the forced path.
	if ( !IsDefined( level.zombie_health ) )
	{
		level.zombie_health = 150;
		SetDvar( "task8_monkeys_state", "seeded zombie_health=150 t=" + GetTime() );
	}
	init_done = 0;
	if ( IsDefined( level.num_monkey_zombies ) )
		init_done = 1;
	spawners = 0;
	if ( IsDefined( level.monkey_zombie_spawners ) )
		spawners = level.monkey_zombie_spawners.size;
	SetDvar( "task8_monkeys_state", "players_ready spawners=" + spawners + " init=" + init_done + " t=" + GetTime() );
	if ( spawners <= 0 )
	{
		SetDvar( "task8_monkeys_state", "no monkey_zombie_spawner on the map t=" + GetTime() );
		return;
	}
	if ( !IsDefined( level.monkey_pack ) || !IsDefined( level.monkey_zombie_spawners ) )
	{
		SetDvar( "task8_monkeys_state", "monkey module not initialized t=" + GetTime() );
		return;
	}
	// Spawner -> zone map (zone names come from the map's actor_zombie_monkey_01
	// script_noteworthy fields). Truncated after eight spawners so the dvar fits.
	line = "spawners=" + spawners;
	shown = 0;
	for ( i = 0; i < level.monkey_zombie_spawners.size; i++ )
	{
		if ( shown >= 8 )
		{
			line = line + " +" + ( level.monkey_zombie_spawners.size - shown );
			break;
		}
		s = level.monkey_zombie_spawners[i];
		zone_on = 0;
		zone_name = "none";
		if ( IsDefined( s.script_noteworthy ) )
		{
			zone_name = s.script_noteworthy;
			if ( IsDefined( level.zones ) && IsDefined( level.zones[ zone_name ] ) && level.zones[ zone_name ].is_enabled )
				zone_on = 1;
		}
		line = line + " " + zone_name + "=" + zone_on + "@" + s.origin[0] + "," + s.origin[1] + "," + s.origin[2];
		shown++;
	}
	SetDvar( "task8_monkeys_spawners", line );

	// Retail round setup (cosmodrome's monkey_round_tracker would call this after
	// power_on + perk_bought). monkey_pack_spawn is called separately so the pack
	// size is the probe's N instead of the retail 3.
	maps\_zombiemode_ai_monkey::monkey_round_start();
	enabled = 0;
	if ( IsDefined( level.current_monkey_spawners ) )
		enabled = level.current_monkey_spawners.size;
	SetDvar( "task8_monkeys_state", "round_start spawners=" + spawners + " enabled=" + enabled
		+ " pack_max=" + level.monkey_pack_max + " t=" + GetTime() );
	if ( enabled <= 0 )
	{
		// Test-only fallback, logged: round 1 has only the starting zone enabled.
		fixed = "";
		for ( i = 0; i < level.monkey_zombie_spawners.size; i++ )
		{
			if ( !IsDefined( level.monkey_zombie_spawners[i].script_noteworthy ) )
				continue;
			zone = level.monkey_zombie_spawners[i].script_noteworthy;
			if ( !IsDefined( level.zones ) || !IsDefined( level.zones[ zone ] ) )
				continue;
			if ( level.zones[ zone ].is_enabled )
				continue;
			maps\_zombiemode_zone_manager::enable_zone( zone );
			fixed = fixed + zone + ",";
		}
		SetDvar( "task8_monkeys_zonefix", "enabled " + fixed + " t=" + GetTime() );
		maps\_zombiemode_ai_monkey::monkey_setup_spawners();
		enabled = 0;
		if ( IsDefined( level.current_monkey_spawners ) )
			enabled = level.current_monkey_spawners.size;
		SetDvar( "task8_monkeys_state", "zone_fallback enabled=" + enabled + "/" + spawners + " t=" + GetTime() );
		if ( enabled <= 0 )
		{
			SetDvar( "task8_monkeys_state", "no_enabled_spawner abort t=" + GetTime() );
			return;
		}
	}
	level.monkeys_per_pack = level.task8_force_monkeys;
	SetDvar( "task8_monkeys_state", "spawning requested=" + level.monkeys_per_pack
		+ " enabled=" + enabled + " t=" + GetTime() );
	level maps\_zombiemode_ai_monkey::monkey_pack_spawn();

	// monkey_pack_think waits 2.2-4.4 s between monkey spawns and then sets
	// spawning_done on the newest pack.
	tries = 0;
	while ( tries < 45 )
	{
		wait 1;
		tries++;
		if ( IsDefined( level.monkey_pack ) && level.monkey_pack.size > 0 )
		{
			pack = level.monkey_pack[ level.monkey_pack.size - 1 ];
			if ( IsDefined( pack.spawning_done ) && pack.spawning_done )
				break;
		}
		if ( tries % 5 == 0 )
			SetDvar( "task8_monkeys_state", "spawning tries=" + tries
				+ " spawned=" + level.num_monkey_zombies + " t=" + GetTime() );
	}
	line = "spawned=" + level.num_monkey_zombies + "/" + level.task8_force_monkeys
		+ " packs=" + level.monkey_pack.size + " tries=" + tries;
	for ( i = 0; i < level.monkey_pack.size; i++ )
	{
		pack = level.monkey_pack[i];
		if ( !IsDefined( pack.monkeys ) )
			continue;
		for ( j = 0; j < pack.monkeys.size; j++ )
		{
			m = pack.monkeys[j];
			if ( !IsDefined( m ) )
				continue;
			alive = 0;
			if ( IsAlive( m ) )
				alive = 1;
			line = line + " e" + m GetEntityNumber() + " a" + alive + "@" + m.origin[0] + "," + m.origin[1] + "," + m.origin[2];
		}
	}
	SetDvar( "task8_monkeys_state", line );
	// One live follow-up: same entity list, so the engine actorsnap/animcmd lines
	// can be matched to the forced pack.
	wait 30;
	line = "live30 spawned=" + level.num_monkey_zombies + " t=" + GetTime();
	for ( i = 0; i < level.monkey_pack.size; i++ )
	{
		pack = level.monkey_pack[i];
		if ( !IsDefined( pack.monkeys ) )
			continue;
		for ( j = 0; j < pack.monkeys.size; j++ )
		{
			m = pack.monkeys[j];
			if ( !IsDefined( m ) )
				continue;
			alive = 0;
			if ( IsAlive( m ) )
				alive = 1;
			line = line + " e" + m GetEntityNumber() + " a" + alive + "@" + m.origin[0] + "," + m.origin[1] + "," + m.origin[2];
		}
	}
	SetDvar( "task8_monkeys_state", line );
}

// Task 79 distribution probe: task8_zdist S logs every S seconds how many live
// zombies target each player (actor.favoriteenemy), plus each zombie's own target and
// origin. Proves the path fallback keeps the per-player spread (the fallback never
// changes favoriteenemy). Off by default.
task8_zdist_watch()
{
	level endon( "end_game" );
	wait 2;
	while ( true )
	{
		secs = GetDvarInt( "task8_zdist" );
		if ( secs <= 0 )
		{
			wait 2;
			continue;
		}
		players = get_players();
		zombies = GetAISpeciesArray( "axis", "all" );
		line = "t=" + GetTime() + " zombies=" + zombies.size + " players=" + players.size;
		targets = "";
		none = 0;
		for ( i = 0; i < players.size; i++ )
		{
			n = 0;
			for ( j = 0; j < zombies.size; j++ )
			{
				z = zombies[j];
				if ( !IsDefined( z ) || !IsAlive( z ) || !IsDefined( z.favoriteenemy ) )
					continue;
				if ( z.favoriteenemy == players[i] )
					n++;
			}
			line = line + " p" + (i+1) + "=" + n;
		}
		for ( j = 0; j < zombies.size; j++ )
		{
			z = zombies[j];
			if ( !IsDefined( z ) || !IsAlive( z ) )
				continue;
			if ( IsDefined( z.favoriteenemy ) )
				targets = targets + " e" + z GetEntityNumber() + ">p" + (z.favoriteenemy GetEntityNumber() + 1)
					+ "@" + z.origin[0] + "," + z.origin[1];
			else
			{
				none++;
				targets = targets + " n" + z GetEntityNumber() + "@" + z.origin[0] + "," + z.origin[1];
			}
		}
		SetDvar( "task8_zdist_line", line + " none=" + none + targets );
		wait secs;
	}
}

// Task 79 test switch (off by default): task8_zones > 0 logs, every 10 s, how many
// players are inside each enabled zone volume. The Verruckt soak spread ten players
// over eight spawn structs; if those structs fall in different zones that are only
// connected through a closed purchase door, a zombie on one side cannot path to a
// player on the other. This line is the occupancy evidence for that split.
task8_zone_watch()
{
	level endon( "end_game" );
	SetDvar( "task8_zone_watch_state", "start 0" );
	SetDvar( "task8_zone_watch_state", "start zones_dvar=" + GetDvarInt( "task8_zones" ) + " t=" + GetTime() );
	while ( GetDvarInt( "task8_zones" ) <= 0 )
		wait 2;
	while ( !IsDefined( level.flag ) || !IsDefined( level.flag["all_players_connected"] ) )
		wait 0.2;
	flag_wait( "all_players_connected" );
	while ( true )
	{
		players = get_players();
		zkeys = GetArrayKeys( level.zones );
		line = "t=" + GetTime() + " players=" + players.size + " power_on=" + flag( "power_on" );
		for ( i = 0; i < zkeys.size; i++ )
		{
			zone = level.zones[ zkeys[i] ];
			if ( !IsDefined( zone ) || !IsDefined( zone.is_enabled ) || !zone.is_enabled )
				continue;
			n = 0;
			for ( j = 0; j < players.size; j++ )
			{
				if ( players[j].sessionstate == "spectator" )
					continue;
				for ( k = 0; k < zone.volumes.size; k++ )
				{
					if ( players[j] IsTouching( zone.volumes[k] ) )
					{
						n++;
						break;
					}
				}
			}
			if ( n > 0 )
				line = line + " | " + zkeys[i] + "=" + n;
		}
		SetDvar( "task8_zones", line );
		wait 10;
	}
}

// Task 79 test switch (off by default): task8_pathmove N teleports headed player N
// (1-based) next to the live zombie farthest from that player, once, and logs it.
// Verruckt's path failures were all "valid start node + valid goal node + no path";
// moving the goal to the zombie's side tests whether the goal (a player across a
// closed door) or the map graph is at fault. No round/game behaviour change.
task8_pathmove_watch()
{
	level endon( "end_game" );
	SetDvar( "task8_pathmove_state", "start 0" );
	SetDvar( "task8_pathmove_state", "start move_dvar=" + GetDvarInt( "task8_pathmove" ) + " t=" + GetTime() );
	while ( GetDvarInt( "task8_pathmove" ) <= 0 )
		wait 0.5;
	while ( !IsDefined( level.flag ) || !IsDefined( level.flag["all_players_connected"] ) )
		wait 0.05;
	flag_wait( "all_players_connected" );
	// let the first zombie wave emerge before moving a player next to it
	wait 45;
	idx = GetDvarInt( "task8_pathmove" );
	level.task8_pathmove_done = true;
	players = get_players();
	SetDvar( "task8_pathmove_result", "request player=" + idx + " players=" + players.size + " t=" + GetTime() );
	if ( idx > players.size )
		return;
	p = players[ idx - 1 ];
	if ( !IsDefined( p ) || !IsDefined( p.origin ) )
		return;
	zombies = GetAISpeciesArray( "axis", "all" );
	far = undefined;
	farD = -1;
	for ( i = 0; i < zombies.size; i++ )
	{
		z = zombies[ i ];
		if ( !IsDefined( z ) || !IsDefined( z.animname ) || !IsAlive( z ) )
			continue;
		d = DistanceSquared( p.origin, z.origin );
		if ( d > farD )
		{
			farD = d;
			far = z;
		}
	}
	if ( !IsDefined( far ) )
	{
		SetDvar( "task8_pathmove_result", "no live zombie t=" + GetTime() );
		return;
	}
	old = p.origin;
	dir = far.origin - p.origin;
	dir = VectorNormalize( dir );
	dest = far.origin - vector_scale( dir, 48 );
	p SetOrigin( dest );
	SetDvar( "task8_pathmove_result", "moved player=" + idx + " zombie=" + far GetEntityNumber()
		+ " old=" + old + " zombie_origin=" + far.origin + " dest=" + dest + " t=" + GetTime() );
}

// Task 79 test switch (off by default): task8_pairplayers 1 teleports Player2 to 40 units
// from Player1 (after the ten spawns, before the forced dog wave) so the Hellhound
// attack-spot/physics path can be tested with two players deliberately standing close.
// Player spawn placement is not changed: this is a one-shot post-spawn test move.
task8_pairplayers_watch()
{
	level endon( "end_game" );
	SetDvar( "task8_pairplayers_state", "start 0" );
	while ( GetDvarInt( "task8_pairplayers" ) <= 0 )
		wait 0.5;
	while ( !IsDefined( level.flag ) || !IsDefined( level.flag["all_players_connected"] ) )
		wait 0.05;
	flag_wait( "all_players_connected" );
	wait 20;
	players = get_players();
	if ( players.size < 2 )
	{
		SetDvar( "task8_pairplayers_state", "players=" + players.size + " t=" + GetTime() );
		return;
	}
	p1 = players[0];
	p2 = players[1];
	if ( !IsDefined( p1 ) || !IsDefined( p2 ) || !IsDefined( p1.origin ) || !IsDefined( p2.origin ) )
		return;
	base = p1.origin;
	dir = p2.origin - base;
	dir = ( dir[0], dir[1], 0 );
	dir = VectorNormalize( dir );
	dest = base + vector_scale( dir, 40 );
	p2 SetOrigin( dest );
	SetDvar( "task8_pairplayers_state", "p1=" + base + " p2=" + dest + " t=" + GetTime() );
}

// Task 79: a BulletTrace can return undefined (start in solid) or a struct without
// the usual keys at a map edge. Never index it before this check: a bare
// c["startsolid"] on undefined throws a script runtime error and the probe then
// accepts points without its clearance checks.
task8_trace_ok( t )
{
	if ( !IsDefined( t ) )
		return false;
	if ( !IsDefined( t["fraction"] ) )
		return false;
	return true;
}

// Task 79: floor reference z for a window node. A window origin is normally its
// world position near the trigger (Nacht/SNN dz~0, Verruckt ~1.4). Factory carries
// origin.z=-9909 while its trigger is at z=87 and the players at z~93, so there the
// node z is a map sentinel, not a world height. Trust the node z only when it is
// near its own trigger; otherwise use the trigger z (boards / player level).
task8_window_zbase( node )
{
	if ( !IsDefined( node ) || !IsDefined( node.origin ) )
		return 0;
	z = node.origin[2];
	if ( IsDefined( node.trigger_location ) && IsDefined( node.trigger_location.origin ) )
	{
		trigz = node.trigger_location.origin[2];
		if ( abs( z - trigz ) > 64.0 )
			return trigz;
	}
	return z;
}

// Task 79: pick a player point INSIDE the hut behind a barricaded window, not the
// trigger_location itself (that sits at the boards and put Player1 inside the
// barricade). The attacking spot is outside; step away from it in 16-unit increments
// from the trigger, ground the point, and require a clear player-height column and
// 40 units of clearance from every barrier chunk. Returns a struct { pos, floor, dist }
// or undefined when no clear point is found (the caller then tries the next window).
task8_window_inside_point( node, minDist, roomCenter )
{
	level.task8_wintrace_last = "";
	if ( !IsDefined( node ) || !IsDefined( node.origin ) || !IsDefined( node.trigger_location ) || !IsDefined( node.trigger_location.origin ) )
		return undefined;
	trig = node.trigger_location.origin;
	// Corrected floor reference: trigger z when the node origin z is a sentinel.
	zbase = task8_window_zbase( node );
	// roomCenter is the average of the ten task-54 spawn origins (the starting-room
	// centre). Stepping only away from the attacking spot stayed on the window
	// sill/ledge at y=317 (the engine pushed the player 19 units up); the room
	// centre moves the point toward the middle of the hut.
	if ( !IsDefined( roomCenter ) )
		roomCenter = ( trig[0], trig[1], zbase );
	dir = roomCenter - trig;
	// Build a new horizontal vector instead of writing dir[2]: a vector returned
	// by subtraction is const in this VM and dir[2]=0 throws "vector components
	// cannot be individually changed" (seen on factory). That exception skipped
	// the checks below and accepted an unverified point.
	dir = ( dir[0], dir[1], 0 );
	if ( task8_hdist( roomCenter, trig ) < 1.0 )
	{
		dir = ( 0, 1, 0 );
		if ( IsDefined( node.attacking_spot ) )
		{
			atk = node.attacking_spot;
			d2 = trig - atk;
			d2 = ( d2[0], d2[1], 0 );
			if ( task8_hdist( trig, atk ) > 1.0 )
				dir = VectorNormalize( d2 );
		}
	}
	else
		dir = VectorNormalize( dir );
	// Task 79: per-node rejection counters for the skip log. A map whose nearest
	// window has no usable inside point must say why (no floor hit, solid, low
	// ceiling, barrier chunks) instead of only "no clear point".
	missfloor = 0;
	misssolid = 0;
	missceil = 0;
	misschunk = 0;
	for ( dist = minDist; dist <= 208; dist = dist + 16 )
	{
		cand = trig + vector_scale( dir, dist );
		// Ground the point. Start below the roof, above the trigger, and trace down.
		// zbase is the corrected z: the factory node z (-9909) would trace into the
		// void and lose every candidate.
		t = BulletTrace( ( cand[0], cand[1], zbase + 48 ), ( cand[0], cand[1], zbase - 160 ), false, undefined );
		if ( !task8_trace_ok( t ) )
		{
			missfloor = missfloor + 1;
			continue;
		}
		if ( t["fraction"] >= 1.0 || !IsDefined( t["position"] ) )
		{
			missfloor = missfloor + 1;
			continue;
		}
		floorz = t["position"][2];
		cand = ( cand[0], cand[1], floorz + 1.0 );
		// Not inside a brush: a short vertical trace must not start solid.
		c = BulletTrace( ( cand[0], cand[1], cand[2] + 8 ), ( cand[0], cand[1], cand[2] - 8 ), false, undefined );
		if ( !task8_trace_ok( c ) )
		{
			misssolid = misssolid + 1;
			continue;
		}
		if ( ( IsDefined( c["startsolid"] ) && c["startsolid"] )
			|| ( IsDefined( c["allsolid"] ) && c["allsolid"] )
			|| c["fraction"] < 0.2 )
		{
			misssolid = misssolid + 1;
			continue;
		}
		// A full player-height column, not a low ceiling/brush.
		ceil = BulletTrace( ( cand[0], cand[1], cand[2] + 8 ), ( cand[0], cand[1], cand[2] + 72 ), false, undefined );
		if ( !task8_trace_ok( ceil ) || ceil["fraction"] < 1.0 )
		{
			missceil = missceil + 1;
			continue;
		}
		// Keep clear of the actual barrier planks/brush entities.
		bad = false;
		if ( IsDefined( node.barrier_chunks ) )
		{
			for ( j = 0; j < node.barrier_chunks.size; j++ )
			{
				chunk = node.barrier_chunks[j];
				if ( IsDefined( chunk ) && IsDefined( chunk.origin ) && task8_hdist( cand, chunk.origin ) < 40.0 )
				{
					bad = true;
					break;
				}
			}
		}
		if ( bad )
		{
			misschunk = misschunk + 1;
			continue;
		}
		result = SpawnStruct();
		result.pos = cand;
		result.floor = floorz;
		result.dist = dist;
		return result;
	}
	level.task8_wintrace_last = "f_miss=" + missfloor + " solid=" + misssolid
		+ " ceil=" + missceil + " chunk=" + misschunk;
	return undefined;
}

// Task 79: windows that retail zombies have actually taken. The exterior-goal
// node has no attacking_spot on factory; the zombie carries it. first_node is the
// window node the zombie picked, and ai.attacking_spot is its board/attack spot,
// so (first_node + attacking_spot) is the live "this window is in use" marker.
// Returns a list of SpawnStruct { node, spot, ai }.
task8_window_used_list()
{
	list = [];
	ais = GetAIArray();
	if ( !IsDefined( ais ) )
		return list;
	for ( i = 0; i < ais.size; i++ )
	{
		ai = ais[i];
		if ( !IsDefined( ai ) || !IsDefined( ai.first_node ) || !IsDefined( ai.first_node.origin ) )
			continue;
		if ( !IsDefined( ai.attacking_spot ) )
			continue;
		u = SpawnStruct();
		u.node = ai.first_node;
		u.spot = ai.attacking_spot;
		u.ai = ai;
		list[list.size] = u;
	}
	return list;
}

// Index of node in a task8_window_used_list() result, or -1. Reference identity
// is tried first; a small horizontal origin match covers a copied struct.
task8_window_used_index( node, list )
{
	if ( !IsDefined( node ) || !IsDefined( node.origin ) || !IsDefined( list ) )
		return -1;
	for ( i = 0; i < list.size; i++ )
	{
		u = list[i];
		if ( !IsDefined( u ) || !IsDefined( u.node ) )
			continue;
		if ( u.node == node )
			return i;
		if ( IsDefined( u.node.origin ) && task8_hdist( u.node.origin, node.origin ) < 8.0 )
			return i;
	}
	return -1;
}

// Task 79 test switch (off by default): task8_windowplayer 1 moves Player1 to a clear
// point inside the hut behind the closest barricaded exterior goal after the ten
// spawns. The window script then has a live target behind the boards, so the
// boardtear/window_attack sequence can be exercised without the owner moving a client.
// It also logs favoriteenemy flips of nearby zombies with their
// first_node/attacking_spot, which is the window-loop evidence. Player spawn placement
// is not changed: this is a one-shot post-spawn test move.
task8_windowplayer_watch()
{
	level endon( "end_game" );
	SetDvar( "task8_windowplayer_state", "start 0" );
	// Register the diagnostic dvar up front so the later SetDvar is logged.
	SetDvar( "task8_windowplayer_scan", "start 0" );
	while ( GetDvarInt( "task8_windowplayer" ) <= 0 )
		wait 0.5;
	while ( !IsDefined( level.flag ) || !IsDefined( level.flag["all_players_connected"] ) )
		wait 0.05;
	flag_wait( "all_players_connected" );
	wait 20;
	players = get_players();
	if ( players.size < 1 )
	{
		SetDvar( "task8_windowplayer_state", "players=" + players.size + " t=" + GetTime() );
		return;
	}
	p = players[0];
	if ( !IsDefined( p ) || !IsDefined( p.origin ) )
		return;
	t0 = GetTime();
	while ( GetTime() - t0 < 10000 && !IsDefined( level.exterior_goals ) )
		wait 0.25;
	if ( !IsDefined( level.exterior_goals ) )
	{
		SetDvar( "task8_windowplayer_state", "no exterior_goals t=" + GetTime() );
		return;
	}
	nodes = level.exterior_goals;
	// Task 79: wait for a window that retail zombies have actually taken. The first
	// factory boardtear starts ~20 s after the first spawn; without this wait the
	// scan sees no used window and the probe falls back to a window the game ignores.
	used = [];
	uwait = GetTime();
	while ( GetTime() - uwait < 30000 )
	{
		used = task8_window_used_list();
		if ( used.size > 0 )
			break;
		wait 1;
	}
	usedwait = GetTime() - uwait;
	// Task 79: diagnostic scan of every usable window node. The node origin z can
	// be a sentinel on factory; a=1 means the window is in use (node attack spot or
	// a zombie whose first_node is this node and which has an attacking_spot).
	scan = "t=" + GetTime() + " n=" + nodes.size;
	entries = "";
	ns = 0;
	na = 0;
	for ( i = 0; i < nodes.size; i++ )
	{
		node = nodes[i];
		if ( !IsDefined( node ) || !IsDefined( node.origin ) || !IsDefined( node.trigger_location ) || !IsDefined( node.trigger_location.origin ) )
			continue;
		if ( !IsDefined( node.barrier_chunks ) )
			continue;
		astr = "0";
		if ( IsDefined( node.attacking_spot ) || task8_window_used_index( node, used ) >= 0 )
		{
			astr = "1";
			na = na + 1;
		}
		entries = entries + " | o=" + node.origin + " a=" + astr;
		ns = ns + 1;
	}
	SetDvar( "task8_windowplayer_scan", scan + " used=" + used.size + " usedwait=" + usedwait
		+ " na=" + na + entries );
	if ( ns <= 0 )
	{
		SetDvar( "task8_windowplayer_state", "no window node t=" + GetTime() );
		return;
	}
	// Task 79: retail zombies pick windows they are near, so a window with a live
	// attacking_spot is the one the game actually uses. Require such a node when at
	// least one exists (up to 8 nearest attack windows); fall back to the old
	// nearest-any-node order only when no node has an attack spot yet.
	attackpick = 0;
	if ( na > 0 )
		attackpick = 1;
	maxpick = 4;
	if ( attackpick > 0 )
		maxpick = 8;
	orig = p.origin;
	attackstr = "none";
	yawstr = "none";
	chosen = undefined;
	picked = 0;
	tried = [];
	skipped = "";
	ok = false;
	// GSC needs every variable initialised before the outer loop: the compiler
	// does not assume the loop body runs, and these are read in the failure path.
	inside = undefined;
	dest = orig;
	actual = orig;
	dz = 0;
	zbase = 0;
	bestd = 0;
	roomCenter = orig;
	failreason = "";
	tracewhy = "";
	// Nearest attack window first, then the next-nearest attack window (up to 8).
	// When no node has an attack spot, the old nearest-any-node order (up to 4) is
	// used. A rejected node is restored and the next one tried; the reason is
	// logged in skipped[].
	for ( pick = 0; pick < maxpick; pick++ )
	{
		best = undefined;
		bestd = 100000000.0;
		for ( i = 0; i < nodes.size; i++ )
		{
			node = nodes[i];
			if ( !IsDefined( node ) || !IsDefined( node.origin ) || !IsDefined( node.trigger_location ) || !IsDefined( node.trigger_location.origin ) )
				continue;
			if ( !IsDefined( node.barrier_chunks ) )
				continue;
			if ( attackpick > 0 && !IsDefined( node.attacking_spot ) && task8_window_used_index( node, used ) < 0 )
				continue;
			if ( !IsDefined( p ) || !IsDefined( p.origin ) )
				return;
			already = false;
			for ( j = 0; j < tried.size; j++ )
			{
				if ( tried[j] == node )
				{
					already = true;
					break;
				}
			}
			if ( already )
				continue;
			d = DistanceSquared( p.origin, node.trigger_location.origin );
			if ( d < bestd )
			{
				bestd = d;
				best = node;
			}
		}
		if ( !IsDefined( best ) )
			break;
		tried[tried.size] = best;
		chosen = best;
		picked = pick + 1;
		attackstr = "none";
		uidx = task8_window_used_index( best, used );
		if ( IsDefined( best.attacking_spot ) )
			attackstr = "" + best.attacking_spot;
		else if ( uidx >= 0 )
			attackstr = "" + used[uidx].spot;
		// Task 79 acceptance: the window node yaw goes in the state line so the audit can
		// compare the engine's bo1_yaw desired yaw with the node the player was placed at.
		yawstr = "none";
		if ( IsDefined( best.angles ) )
			yawstr = "" + best.angles[1];
		// Starting-room centre: average of the ten task-54 spawn origins. The helper
		// steps from the window trigger toward this point (not just away from the
		// attacking spot), which avoids the window sill/ledge at y=317. The z is the
		// window's corrected floor reference, not a sentinel node z (factory -9909).
		zbase = task8_window_zbase( best );
		roomCenter = best.trigger_location.origin;
		cx = 0;
		cy = 0;
		cn = 0;
		for ( i = 0; i < players.size; i++ )
		{
			if ( IsDefined( players[i] ) && IsDefined( players[i].origin ) )
			{
				cx = cx + players[i].origin[0];
				cy = cy + players[i].origin[1];
				cn = cn + 1;
			}
		}
		if ( cn > 0 )
			roomCenter = ( cx / cn, cy / cn, zbase );
		startdist = 48;
		inside = undefined;
		dest = orig;
		actual = orig;
		dz = 0;
		ok = false;
		failreason = "";
		for ( try = 0; try < 6; try++ )
		{
			inside = task8_window_inside_point( best, startdist, roomCenter );
			if ( !IsDefined( inside ) || !IsDefined( inside.pos ) )
			{
				tracewhy = "";
				if ( IsDefined( level.task8_wintrace_last ) )
					tracewhy = level.task8_wintrace_last;
				failreason = "nopoint[" + tracewhy + "]";
				break;
			}
			dest = inside.pos;
			p SetOrigin( dest );
			wait 0.1;
			// Task 79: a dropped player must not produce "undefined is not a field
			// object" while the placement loop is running.
			if ( !IsDefined( p ) || !IsDefined( p.origin ) )
			{
				failreason = "left";
				break;
			}
			actual = p.origin;
			dz = actual[2] - inside.floor;
			// A 16-unit step/ledge behind the boards is still inside the hut and
			// clear of the barricade; only a push back onto the sill/boards or a
			// larger lift is rejected. The log keeps the wanted floor and the
			// engine-settled z so the step height is visible.
			if ( dz >= -4.0 && dz <= 4.0 )
			{
				ok = true;
				break;
			}
			failreason = "stepz=" + dz;
			startdist = inside.dist + 32;
		}
		if ( ok )
			break;
		// This node had no usable inside point. Restore the original spot and try
		// the next-nearest window instead of reverting the whole probe.
		skipped = skipped + " | o=" + best.origin + " t=" + best.trigger_location.origin
			+ " " + failreason;
		if ( !IsDefined( p ) || !IsDefined( p.origin ) )
			return;
		p SetOrigin( orig );
		wait 0.1;
	}
	if ( !ok )
	{
		lastfloor = -999;
		if ( IsDefined( inside ) && IsDefined( inside.floor ) )
			lastfloor = inside.floor;
		if ( IsDefined( p ) && IsDefined( p.origin ) )
			p SetOrigin( orig );
		SetDvar( "task8_windowplayer_state", "no_clear_inside t=" + GetTime()
			+ " node=" + chosen.origin + " trigger=" + chosen.trigger_location.origin
			+ " attack=" + attackstr + " room=" + roomCenter + " yaw=" + yawstr
			+ " last=" + dest + " floor=" + lastfloor + " actual=" + actual
			+ " dz=" + dz + " reverted tried=" + tried.size + " picked=" + picked
			+ " attackpick=" + attackpick + " na=" + na + " skipped=" + skipped );
		return;
	}
	if ( !IsDefined( p ) || !IsDefined( p.origin ) )
	{
		SetDvar( "task8_windowplayer_state", "player_left t=" + GetTime() + " yaw=" + yawstr );
		return;
	}
	if ( IsDefined( chosen.angles ) )
		p SetPlayerAngles( chosen.angles );
	SetDvar( "task8_windowplayer_state", "t=" + GetTime() + " node=" + chosen.origin
		+ " trigger=" + chosen.trigger_location.origin + " attack=" + attackstr
		+ " room=" + roomCenter + " yaw=" + yawstr + " point=" + dest + " floor=" + inside.floor
		+ " step=" + inside.dist + " actual=" + actual + " dz=" + dz
		+ " dist=" + sqrt( bestd ) + " picked=" + picked + " attackpick=" + attackpick
		+ " na=" + na + " skipped=[" + skipped + "]" );
	level thread task8_windowwatch( p, chosen );
}

// Task 79: retail find_flesh re-acquires the closest player every 1-3 s. A window
// zombie that is tearing/traversing can flip favoriteenemy from the player inside to a
// reachable player outside (the owner's 0/3 loop), because the window script and
// find_flesh both own the actor's goal. Stop the re-acquisition loop for the window
// state; keep the current favorite/goal so the script's traversal can finish. Restart
// find_flesh after the zombie has left the window, or after a 6 s safety timeout.
// This is the script-side half of the window guard; Actor_FindPathToSpreadReachableEnemy
// is the engine half (skip for script goals/scripted anims).
task8_windowfindflesh_guard()
{
	level endon( "end_game" );
	// Task 79: opt-in only. The engine breach lock (bo1_breachlock) now holds the
	// favoriteenemy through the tear/traverse, so the default run must exercise the
	// engine alone. task8_fleshguard 1 re-enables the old script-side guard for A/B.
	while ( GetDvarInt( "task8_fleshguard" ) <= 0 )
		wait 0.5;
	while ( 1 )
	{
		ais = GetAIArray();
		if ( IsDefined( ais ) )
		{
			for ( i = 0; i < ais.size; i++ )
			{
				ai = ais[i];
				if ( !IsDefined( ai ) || !IsDefined( ai.origin ) )
					continue;
				windowstate = IsDefined( ai.first_node ) && IsDefined( ai.first_node.origin ) && IsDefined( ai.attacking_spot );
				if ( windowstate && !IsDefined( ai.task8_findflesh_stopped ) )
				{
					// Let the first find_flesh pass set favoriteenemy/goal, then stop
					// the re-acquisition loop. The zombie_pathing child keeps the
					// current target and drives the traversal.
					wait 0.5;
					if ( !IsDefined( ai ) || !IsDefined( ai.origin ) )
						continue;
					ai notify( "stop_find_flesh" );
					ai.task8_findflesh_stopped = GetTime();
					SetDvar( "task8_windowguard", "t=" + GetTime() + " e=" + ai GetEntityNumber()
						+ " stop_find_flesh first=" + ai.first_node.origin
						+ " spot=" + ai.attacking_spot + " origin=" + ai.origin );
				}
				else if ( IsDefined( ai.task8_findflesh_stopped ) )
				{
					away = true;
					if ( IsDefined( ai.first_node ) && IsDefined( ai.first_node.origin ) )
						away = task8_hdist( ai.origin, ai.first_node.origin ) > 200.0;
					if ( away || GetTime() - ai.task8_findflesh_stopped > 6000 )
					{
						if ( !IsDefined( ai ) || !IsDefined( ai.origin ) )
							continue;
						ai thread maps\_zombiemode_spawner::find_flesh();
						ai.task8_findflesh_stopped = undefined;
						SetDvar( "task8_windowguard", "t=" + GetTime() + " e=" + ai GetEntityNumber()
							+ " restart_find_flesh origin=" + ai.origin );
					}
				}
			}
		}
		wait 0.25;
	}
}

task8_windowwatch( p, node )
{
	if ( !IsDefined( node ) || !IsDefined( node.origin ) )
	{
		SetDvar( "task8_windowwatch", "no node t=" + GetTime() );
		return;
	}
	SetDvar( "task8_windowwatch", "start node=" + node.origin + " t=" + GetTime() );
	// Corrected reference z: a sentinel node z (factory -9909) would put every
	// actor outside the 400-unit watch radius and hide the favourite changes.
	nref = ( node.origin[0], node.origin[1], task8_window_zbase( node ) );
	while ( 1 )
	{
		ais = GetAIArray();
		if ( IsDefined( ais ) )
		{
			for ( i = 0; i < ais.size; i++ )
			{
				ai = ais[i];
				if ( !IsDefined( ai ) || !IsDefined( ai.origin ) )
					continue;
				if ( !IsDefined( node ) || !IsDefined( node.origin ) )
					return;
				if ( DistanceSquared( ai.origin, nref ) > 400 * 400 )
					continue;
				fav = ai.favoriteenemy;
				if ( !IsDefined( fav ) || !IsDefined( fav.origin ) )
					continue;
				if ( !IsDefined( ai.task8_lastfav ) || ai.task8_lastfav != fav )
				{
					ai.task8_lastfav = fav;
					firsto = "none";
					if ( IsDefined( ai.first_node ) && IsDefined( ai.first_node.origin ) )
						firsto = "" + ai.first_node.origin;
					spoto = "none";
					if ( IsDefined( ai.attacking_spot ) )
						spoto = "" + ai.attacking_spot;
					ignore = "none";
					if ( IsDefined( ai.ignore_player ) )
					{
						ignore = "";
						for ( j = 0; j < ai.ignore_player.size; j++ )
						{
							if ( IsDefined( ai.ignore_player[j] ) )
								ignore = ignore + " " + ai.ignore_player[j] GetEntityNumber();
						}
					}
					SetDvar( "task8_windowwatch", "t=" + GetTime()
						+ " e=" + ai GetEntityNumber() + " fav=" + fav GetEntityNumber()
						+ " fav_o=" + fav.origin + " ai_o=" + ai.origin
						+ " first=" + firsto + " spot=" + spoto + " ignore=" + ignore );
				}
			}
		}
		wait 0.25;
	}
}

// Headshot evidence (Task 8, 10-player run 2026-11-25): the scoreboard showed 0 for every player,
// including User 1 with 18 kills. The server field path is
//   maps\_gameskill::auto_adjust_enemy_died -> attacker.headshots++ (head/helmet hit location)
//   -> ClientScr_SetHeadshots -> ClientScr_SetColumnValue(SB_TYPE_HEADSHOTS)
//   -> scoreboardColumns[i] where scoreboardColumnTypes[i] == SB_TYPE_HEADSHOTS.
// The cgame reads that value back through CG_SP_ScoreColumn (cg_sp_hud.cpp:802). This probe prints the
// script field (what the engine will send) next to kills and score so a run can tell "no headshot kills"
// (hs=0 here) from "sent but not drawn" (hs>0 here, 0 on screen). One line per 5 s.
task8_headshot_watch()
{
	while ( true )
	{
		players = getplayers();
		line = "task8_headshots t=" + GetTime() + " n=" + players.size;
		i = 0;
		while ( i < players.size )
		{
			k = 0;
			hs = 0;
			s = 0;
			if ( IsDefined( players[i].kills ) )
				k = players[i].kills;
			if ( IsDefined( players[i].headshots ) )
				hs = players[i].headshots;
			if ( IsDefined( players[i].score ) )
				s = players[i].score;
			line = line + " | " + players[i].playername + " k=" + k + " hs=" + hs + " s=" + s;
			i = i + 1;
		}
		SetDvar( "task8_headshots", line );
		wait 5;
	}
}

// Health drops / alive changes / last stand: one line per event. The mod keeps
// every player invulnerable, so on a clean soak these lines do not appear (the
// engine's own bo1_death lines are the cross-check).
task8_hurt_watch()
{
	level.task8_lastH = [];
	level.task8_lastA = [];
	i = 0;
	while ( i < 32 )
	{
		level.task8_lastH[i] = -1;
		level.task8_lastA[i] = 0;
		i = i + 1;
	}
	while ( true )
	{
		players = getplayers();
		i = 0;
		while ( i < players.size )
		{
			e = players[i] GetEntityNumber();
			h = players[i].health;
			al = IsAlive( players[i] );
			if ( level.task8_lastH[e] >= 0 )
			{
				if ( h < level.task8_lastH[e] )
					SetDvar( "task8_hurt", "t=" + GetTime() + " hurt " + players[i].playername
						+ " e=" + e + " h " + level.task8_lastH[e] + " -> " + h
						+ " alive=" + al + " ss=" + players[i].sessionstate );
				if ( level.task8_lastA[e] != al )
					SetDvar( "task8_hurt", "t=" + GetTime() + " alive " + players[i].playername
						+ " e=" + e + " " + level.task8_lastA[e] + " -> " + al
						+ " h=" + h + " ss=" + players[i].sessionstate );
			}
			level.task8_lastH[e] = h;
			level.task8_lastA[e] = al;
			i = i + 1;
		}
		wait 0.25;
	}
}

// Hook for _zombiemode_spawner::track_players_intersection_tracker (see the
// install in task8_install_spawn): true = skip the anti-body-stacking kill for
// this pair. True while Task 8 infinite life is on, and for any normal game with
// more than 4 players. Retail has four spawn points and the round-end
// spectator_respawn (maps\_zombiemode::check_for_valid_spawn_near_team) gives
// several players the same player_respawn_point; with 5-10 players the pile is
// necessarily inside the tracker's 18-unit range, so the 1000-damage kill would
// down them as soon as their ClientSpawn clears the spawn-window invulnerability
// (observed 2026-11-29: round 2 respawn, players enter last stand together).
// The engine's own player push still separates the bodies. Four or fewer players
// keep the retail anti-stack behaviour because their spawn placement is 1:1.
task8_no_intersection_kill( other )
{
	if ( GetDvarInt( "task8_invuln" ) != 0 )
		return true;
	if ( getplayers().size > 4 )
		return true;
	return false;
}

// true when the level flag exists AND is set (level.flag may not exist yet).
task8_flag_on( name )
{
	if ( !IsDefined( level.flag ) )
		return false;
	if ( !IsDefined( level.flag[name] ) )
		return false;
	return level.flag[name] == true;
}

// The introscreen fade-in (maps\_zombiemode_load::custom_zombie_introscreen)
// waits for "all_players_spawned". The retail setter counts the party with
// getnumconnectedplayers(); after task8_spawn had to force the party down to the
// connected players, the lost client can still keep that gate shut. This watcher
// is started ONLY on the timeout path: it gives retail 15 s and then raises the
// flag itself, so the black intro screen always hands over to the world.
task8_spawned_watch()
{
	t0 = GetTime();
	while ( GetTime() - t0 < 15000 )
	{
		if ( task8_flag_on( "all_players_spawned" ) )
			return;
		wait 0.25;
	}
	if ( !task8_flag_on( "all_players_spawned" ) )
	{
		flag_set( "all_players_spawned" );
		SetDvar( "task8_spawn_timeout", "forced all_players_spawned t=" + GetTime()
			+ " n=" + getplayers().size );
	}
}

// The replacement for maps\_zombiemode::coop_player_spawn_placement().

task8_spawn()
{
	structs = getstructarray( "initial_spawn_points", "targetname" );
	nstruct = structs.size;
	SetDvar( "task8_spawn", "begin t=" + GetTime() + " structs=" + nstruct + " func=task8_spawn" );
	task8_spawn_ent_dump();
	task8_spawn_struct_dump();
	if ( nstruct > 0 )
	{
		// Raw map origins BEFORE the placeSpawnpoint snap (Task 79 Shi No Numa).
		// The map's own sumpf_player_spawn_placement() uses these directly; on
		// Shi No Numa the snap can move a dry dock point down to the swamp floor.
		rawline = "rawpoints t=" + GetTime() + " n=" + nstruct;
		i = 0;
		while ( i < nstruct )
		{
			rawline = rawline + " | s" + i + " o=" + structs[i].origin + " a=" + structs[i].angles;
			i = i + 1;
		}
		SetDvar( "task8_rawpoints", rawline );

		// Vertical solid profile at each struct x/y (Task 79 spawn diagnosis).
		// BulletTrace up in 64-unit steps; log every solid surface. The top floor
		// of the central building is the dry spawn candidate if the struct itself
		// is below the swamp water surface.
		//
		// Task 79 (2026-12-08): the full profile plus the info_player_* dump is
		// data-dependent and exceeded the engine's 1024-byte va() buffer on Nacht
		// ("Com_ERROR: Attempted to overrun string in call to va()", ERR_DROP at
		// t=0). Keep the compact origin/water summary always; the heavy dump is
		// opt-in with "+set task8_spawnprobe_detail 1" on the server command line.
		probe = "spawnprobe t=" + GetTime() + " n=" + nstruct;
		i = 0;
		while ( i < nstruct )
		{
			o = structs[i].origin;
			probe = probe + " | s" + i + " o=" + o
				+ " wh=" + GetWaterHeight( o )
				+ " whf=" + GetWaterHeight( ( o[0], o[1], -528.875 ) );
			i = i + 1;
		}
		if ( GetDvarInt( "task8_spawnprobe_detail" ) != 0 )
		{
			i = 0;
			while ( i < nstruct )
			{
				o = structs[i].origin;
				z = -700;
				k = 0;
				while ( k < 24 )
				{
					t = BulletTrace( ( o[0], o[1], z ), ( o[0], o[1], z + 64 ), false, undefined );
					if ( t["fraction"] < 1.0 )
					{
						hitent = t["entity"];
						hitname = "?";
						if ( IsDefined( hitent ) )
							hitname = hitent.classname + "/" + hitent.targetname;
						probe = probe + " s" + i + "h" + k + "=" + t["position"][2] + "(" + hitname + ")";
						z = t["position"][2] + 1;
					}
					else
					{
						z = z + 64;
					}
					k = k + 1;
				}
				i = i + 1;
			}
			ips = getentarray( "info_player_start", "classname" );
			if ( IsDefined( ips ) )
			{
				probe = probe + " | ips=" + ips.size;
				i = 0;
				while ( i < ips.size )
				{
					probe = probe + " ip" + i + "=" + ips[i].origin;
					i = i + 1;
				}
			}
			ipd = getentarray( "info_player_deathmatch", "classname" );
			if ( IsDefined( ipd ) )
			{
				probe = probe + " | ipd=" + ipd.size;
				i = 0;
				while ( i < ipd.size )
				{
					probe = probe + " ipd" + i + "=" + ipd[i].origin;
					i = i + 1;
				}
			}
			prp = getentarray( "player_respawn_point", "targetname" );
			if ( IsDefined( prp ) )
			{
				probe = probe + " | prp=" + prp.size;
				i = 0;
				while ( i < prp.size )
				{
					probe = probe + " r" + i + "=" + prp[i].origin + " t=" + prp[i].target;
					i = i + 1;
				}
			}
		}
		SetDvar( "task8_spawnprobe", probe );
		temp_ent = Spawn( "script_model", (0,0,0) );
		i = 0;
		while ( i < nstruct )
		{
			temp_ent.origin = structs[i].origin;
			temp_ent placeSpawnpoint();
			structs[i].origin = temp_ent.origin;
			i = i + 1;
		}
		temp_ent Delete();
	}
	line = "points t=" + GetTime() + " n=" + nstruct;
	i = 0;
	while ( i < nstruct )
	{
		line = line + " | s" + i + " o=" + structs[i].origin + " a=" + structs[i].angles;
		i = i + 1;
	}
	SetDvar( "task8_points", line );

	// BOUNDED WAIT (Task 8, live 6-player run 2026-11-25): one client can hang
	// forever in its map load (CL_InitCGame asset preload; the c5 log of run
	// task8-6c stops in the graphics preload) and never reaches CA_ACTIVE. The
	// retail flag_wait below then never returns, and every other retail waiter
	// deadlocks with it: post_all_players_connected() (the same flag) never runs
	// round_start, all_players_spawned never fires, the introscreen fade never
	// lifts -> the host stays on the black intro screen with only the cgame
	// scoreboard (Tab) drawing. The live run ended with Player 5 EXE_TIMEDOUT
	// and the survivors parked as spectators forever.
	//
	// So: wait a bounded time, then start the round with the players that ARE
	// connected. The timer restarts whenever a new player joins, so a slow but
	// progressing 6/8/10-player load is never cut short; only a stall (no new
	// player for task8_connect_timeout_ms, default 30 s) trips it. On the stall:
	//   - log task8_spawn_timeout with the expected/connected counts and the
	//     missing Player N names,
	//   - lower bo1_roundminplayers to the connected count, because retail
	//     _load_common::all_players_connected() compares getnumconnectedplayers()
	//     (CA_ACTIVE clients only) with getnumexpectedplayers(),
	//   - flag_set( "all_players_connected" ) so the retail waiters continue
	//     immediately (the lowered party size would set it on their next poll),
	//   - a bounded watcher forces all_players_spawned (the introscreen fade-in
	//     gate) if the retail function is still confused by the lost client.
	// A client that reconnects later can still late-join through kbcoop.
	// FIRST-JOIN FREEZE / JOIN WINDOW (Task 11b Part A): once the first player has joined an empty
	// server, give a group bo1_join_freeze_ms (default 20000) to connect together, then start round 1
	// with whoever is in. The retail all_players_connected flag opens the gate as soon as at
	// least bo1_roundminplayers players are fully in, even when more clients are still joining
	// (issue #2: the port answers getnumexpectedplayers() with the party in the level). With
	// explicit
	// bo1_join_freeze_ms 0 the old task8_connect_timeout_ms behaviour is kept (timer restarts on
	// every new join). A player that joins after the window expired is a kbcoop late joiner and
	// spectates until the next round; one player alone can therefore never deadlock the lobby.
	// Raw value: 0 is the documented "no minimum" and must stay 0 here, or the timeout path
	// would restore 1 after lowering the party for a group that never filled.
	expected = GetDvarInt( "bo1_roundminplayers" );
	configured_expected = expected;
	tmo = GetDvarInt( "task8_connect_timeout_ms" );
	if ( tmo <= 0 )
		tmo = 30000;
	freeze = GetDvarInt( "bo1_join_freeze_ms" );
	if ( GetDvar( "bo1_join_freeze_ms" ) == "" )
		freeze = 20000;
	if ( freeze < 0 )
		freeze = 0;
	// STRICT EXPECTED-PLAYER GATE (Task 55, header 1d). bo1_strict_wait 1 replaces
	// the window/timer above with a real gate: wait for getplayers().size >= the
	// live bo1_roundminplayers or the retail all_players_connected flag. Nothing
	// is lowered and the flag is not raised during this wait. The two admin
	// escapes are polled every 50 ms: the console lowering bo1_roundminplayers to
	// the connected count, or `set task8_strict_force 1`. task8_strict_wait_ms > 0
	// bounds the gate and then uses the timeout path below. Bo1_strict_wait 0
	// keeps 1b/1c byte-for-byte.
	strict = GetDvarInt( "bo1_strict_wait" );
	strict_ms = GetDvarInt( "task8_strict_wait_ms" );
	if ( strict_ms < 0 )
		strict_ms = 0;
	strict_reason = "none";
	players = getplayers();
	nlast = players.size;
	tprog = GetTime();
	window_start = -1;
	lastlog = GetTime() - 100000;
	// FAST-RESTART GATE (Task 62): a game-over R restart is a fast_restart that keeps every
	// client connected (SV_MapRestart keeps the slot state and SV_ReconnectClients runs
	// ClientConnect/ClientBegin for each active slot right after G_InitGame). This function
	// runs inside G_InitGame, before that pass, so getplayers() is 0 here on a fresh server
	// AND on a restart (measured: t=201800 n=0, first 50 ms poll t=201900 n=9). The engine
	// publishes bo1_level_restart=1 only for the fast restart, so no timer/player count can
	// mistake a genuine first join for a restart. Without this, the restarted level re-opens
	// the join window: no client reconnects from the network, so the window parks every client
	// in the pre-round spectator state for the 120 s bo1_join_freeze_ms - the owner's "server
	// failed black screen". Wait for the reconnected batch, raise the retail gate once for this
	// level, and start the round with the clients that are already in.
	restart = GetDvarInt( "bo1_level_restart" );
	restart_n = 0;
	if ( restart != 0 )
	{
		t0 = GetTime();
		players = getplayers();
		while ( players.size <= 0 && GetTime() - t0 < 5000 )
		{
			wait 0.05;
			players = getplayers();
		}
		if ( players.size > 0 )
		{
			// One more poll so the whole SV_ReconnectClients batch is visible before the
			// flag wakes difficulty_init (it grants the starting points per player).
			wait 0.1;
			players = getplayers();
			restart_n = players.size;
			SetDvar( "task8_join_window", "restart t=" + GetTime() + " n=" + players.size
				+ "/" + expected + " freeze_ms=" + freeze + " expected_kept=" + configured_expected
				+ " skipped=1" );
			flag_set( "all_players_connected" );
		}
		else
			SetDvar( "task8_join_window", "restart_empty t=" + GetTime() + " expected="
				+ expected + " freeze_ms=" + freeze + " waited_ms=" + ( GetTime() - t0 ) );
	}
	if ( restart_n != 0 )
	{
		// The restarted level's group is already in; the gate above is the whole wait.
		SetDvar( "task8_wait", "restart t=" + GetTime() + " n=" + restart_n + "/" + expected
			+ " flag=1 window=-1 freeze_ms=" + freeze + " skipped=1" );
	}
	else if ( strict != 0 )
	{
		tstrict = GetTime();
		laststrict = GetTime() - 100000;
		SetDvar( "task8_strict_wait", "arm t=" + tstrict + " n=" + players.size + "/" + expected
			+ " expected=" + expected + " force=" + GetDvarInt( "task8_strict_force" )
			+ " strict_ms=" + strict_ms );
		while ( true )
		{
			players = getplayers();
			if ( players.size > nlast )
			{
				nlast = players.size;
				tprog = GetTime();
			}
			// The dedicated console can lower the party at any time: read the dvar
			// on every poll, not the value captured at arm time.
			expnow = GetDvarInt( "bo1_roundminplayers" );
			if ( expnow < 1 )
				expnow = 1;
			if ( task8_flag_on( "all_players_connected" ) )
			{
				strict_reason = "flag";
				break;
			}
			if ( players.size >= expnow )
			{
				if ( expnow < expected )
					strict_reason = "lowered";
				else
					strict_reason = "full";
				break;
			}
			if ( GetDvarInt( "task8_strict_force" ) != 0 )
			{
				strict_reason = "force";
				break;
			}
			if ( strict_ms > 0 && GetTime() - tstrict >= strict_ms )
			{
				strict_reason = "timeout";
				break;
			}
			if ( GetTime() - laststrict >= 5000 )
			{
				SetDvar( "task8_strict_wait", "wait t=" + GetTime() + " n=" + players.size
					+ "/" + expnow + " expected=" + expected
					+ " force=" + GetDvarInt( "task8_strict_force" )
					+ " strict_ms=" + strict_ms + " waited_ms=" + ( GetTime() - tstrict ) );
				laststrict = GetTime();
			}
			wait 0.05;
		}
		players = getplayers();
		waitedms = GetTime() - tstrict;
		if ( strict_reason == "timeout" )
			SetDvar( "task8_strict_wait", "timeout t=" + GetTime() + " n=" + players.size
				+ "/" + expected + " expected=" + expected + " force=0"
				+ " strict_ms=" + strict_ms + " waited_ms=" + waitedms );
		else if ( strict_reason == "force" )
			SetDvar( "task8_strict_wait", "force t=" + GetTime() + " n=" + players.size
				+ "/" + expected + " expected=" + expected + " force=1"
				+ " strict_ms=" + strict_ms + " waited_ms=" + waitedms );
		else
			SetDvar( "task8_strict_wait", "close t=" + GetTime() + " reason=" + strict_reason
				+ " n=" + players.size + "/" + expected + " expected=" + expected
				+ " force=" + GetDvarInt( "task8_strict_force" )
				+ " strict_ms=" + strict_ms + " waited_ms=" + waitedms );
		// A full configured group still needs the retail flag. Retail raises it
		// from its own connect path; give that 2 s before the forced path below
		// takes over, so a slow flag can never hang the lobby.
		if ( strict_reason == "full" )
		{
			tflag = GetTime();
			while ( !task8_flag_on( "all_players_connected" ) && GetTime() - tflag < 2000 )
				wait 0.05;
			if ( task8_flag_on( "all_players_connected" ) )
				strict_reason = "flag";
		}
	}
	else
	{
		while ( true )
		{
			if ( task8_flag_on( "all_players_connected" ) )
				break;
			players = getplayers();
			if ( freeze > 0 )
			{
				if ( window_start < 0 && players.size > 0 )
				{
					window_start = GetTime();
					SetDvar( "task8_join_window", "open t=" + window_start + " n=" + players.size
						+ "/" + expected + " freeze_ms=" + freeze );
				}
				if ( window_start >= 0 && GetTime() - window_start >= freeze )
				{
					SetDvar( "task8_join_window", "expired t=" + GetTime() + " opened=" + window_start
						+ " n=" + players.size + "/" + expected + " freeze_ms=" + freeze + " flag=0" );
					break;
				}
			}
			else if ( GetTime() - tprog >= tmo )
			{
				SetDvar( "task8_join_window", "legacy_timeout t=" + GetTime() + " n=" + players.size
					+ "/" + expected + " timeout_ms=" + tmo );
				break;
			}
			if ( GetTime() - lastlog >= 5000 )
			{
				SetDvar( "task8_wait", "t=" + GetTime() + " n=" + players.size + "/" + expected
					+ " flag=0 window=" + window_start + " freeze_ms=" + freeze );
				lastlog = GetTime();
			}
			wait 0.05;
			players = getplayers();
			if ( players.size > nlast )
			{
				nlast = players.size;
				tprog = GetTime();
			}
		}
	}
	players = getplayers();
	if ( strict == 0 && task8_flag_on( "all_players_connected" ) && freeze > 0 && window_start >= 0 )
		SetDvar( "task8_join_window", "closed t=" + GetTime() + " opened=" + window_start
			+ " n=" + players.size + "/" + expected + " freeze_ms=" + freeze + " flag=1" );
	if ( !task8_flag_on( "all_players_connected" ) )
	{
		missingstr = "none";
		if ( expected > players.size )
		{
			missingstr = "";
			pn = 2;
			while ( pn <= expected )
			{
				wanted = "Player " + pn;
				found = false;
				i = 0;
				while ( i < players.size )
				{
					if ( players[i].playername == wanted )
						found = true;
					i = i + 1;
				}
				if ( !found )
					missingstr = missingstr + " " + wanted;
				pn = pn + 1;
			}
		}
		SetDvar( "task8_spawn_timeout", "t=" + GetTime() + " expected=" + expected
			+ " n=" + players.size + " missing=" + missingstr
			+ " timeout_ms=" + tmo + " nojoin_ms=" + ( GetTime() - tprog )
			+ " window_start=" + window_start + " freeze_ms=" + freeze
			+ " restore_expected=" + configured_expected );
		if ( players.size > 0 )
			SetDvar( "bo1_roundminplayers", "" + players.size );
		flag_set( "all_players_connected" );
		// The lowered party size is only needed for the current gate. Restore the configured
		// group size at once, or the next game (after the empty-server map restart) would start
		// as soon as ONE client connects and every other player would be a late joiner.
		// Exception (Task 55 strict): when the admin lowered bo1_roundminplayers on the server
		// console to break the strict gate, that value is deliberate and stays.
		restore_ok = true;
		if ( strict != 0 && strict_reason == "lowered" )
			restore_ok = false;
		if ( configured_expected > players.size && restore_ok )
		{
			SetDvar( "bo1_roundminplayers", "" + configured_expected );
			SetDvar( "task8_spawn_timeout", "restored_expected t=" + GetTime()
				+ " value=" + configured_expected + " n=" + players.size );
		}
		level thread task8_spawned_watch();
	}

	players = getplayers();
	want = GetDvarInt( "bo1_roundminplayers" );
	if ( want < 1 )
		want = players.size;
	t0 = GetTime();
	while ( players.size < want && GetTime() - t0 < 8000 )
	{
		wait 0.1;
		players = getplayers();
	}
	wraponly = GetDvarInt( "task8_wraponly" );

	// Pass 1: pick each player's struct, count the players per struct (the yaw
	// fan is centred on each struct's own count).
	idxarr = [];
	cnt = [];
	used = [];
	i = 0;
	while ( i < nstruct )
	{
		cnt[i] = 0;
		used[i] = 0;
		i = i + 1;
	}
	i = 0;
	while ( i < players.size )
	{
		idx = task8_pick_struct( players[i].playername, i, nstruct, wraponly );
		idxarr[i] = idx;
		if ( idx >= 0 && idx < nstruct )
			cnt[idx] = cnt[idx] + 1;
		i = i + 1;
	}

	// Pass 2: place + face. The safe wrap is already inside the pick; apply it
	// once more so even a bad nstruct can never index out of range.
	level.task8_ground_fallback = 0;
	SetDvar( "task8_spawnwarn", "t=" + GetTime() + " none fallbacks=0" );
	i = 0;
	while ( i < players.size )
	{
		idx = idxarr[i];
		if ( nstruct > 0 )
		{
			idx = task8_wrap( idx, nstruct );
			task8_place_on_struct( players[i], structs, idx, cnt, used[idx] );
			used[idx] = used[idx] + 1;
		}
		i = i + 1;
	}
	level.task8_spawn_t = GetTime();
	// The placement above is a snapshot: a client can reach CS_ACTIVE after it
	// but still before start_of_round. Its normal first spawn would then have no
	// placed origin and put the body at the map origin (live Shi No Numa run
	// 2026-12-07: Player 2 at (0,0,-5512), falling to z=-135k). Keep the layout
	// state and place every such pre-round joiner with the same rule.
	level.task8_spawn_structs = structs;
	level.task8_spawn_cnt = cnt;
	level.task8_spawn_used = used;
	level.task8_spawn_nstruct = nstruct;
	level thread task8_pre_round_place_watch();
	if ( !IsDefined( level.task8_settle_started ) )
	{
		level.task8_settle_started = true;
		level thread task8_settle_watch();
	}

	// Full placement table (the Task 8 spawn evidence).
	players = getplayers();
	countstr = "none";
	if ( nstruct > 0 )
	{
		countstr = "" + cnt[0];
		i = 1;
		while ( i < nstruct )
		{
			countstr = countstr + "/" + cnt[i];
			i = i + 1;
		}
	}
	line = "task8_spawn t=" + GetTime() + " n=" + players.size + " structs=" + nstruct
		+ " wraponly=" + wraponly + " counts=" + countstr
		+ " fallbacks=" + level.task8_ground_fallback;
	j = 0;
	while ( j < players.size )
	{
		e = players[j] GetEntityNumber();
		line = line + " | s" + j + "=" + players[j].playername + " e=" + e
			+ " g=" + idxarr[j] + " o=" + players[j].origin + " a=" + players[j].angles
			+ " h=" + players[j].health + " alive=" + IsAlive( players[j] );
		j = j + 1;
	}
	SetDvar( "task8_spawn", line );

	// Slot -> name table on its own line (the naming-rule evidence).
	line = "slots t=" + GetTime();
	j = 0;
	while ( j < players.size )
	{
		line = line + " | slot" + j + "=" + players[j].playername + " ent=" + players[j] GetEntityNumber();
		j = j + 1;
	}
	SetDvar( "task8_slots", line );
}

// A client can reach CS_ACTIVE after task8_spawn's placement pass (that pass
// uses a getplayers() snapshot) but still before start_of_round. Its normal
// first spawn then has no placed origin and puts the body at the map origin; on
// Shi No Numa the 2026-12-07 live run showed Player 2 at (0,0,-5512) and falling
// to z=-135k. Place every such pre-round joiner with the same balanced struct
// and ring rule as the main pass. The thread ends at start_of_round; kbcoop owns
// post-start late joiners. task8_spawn_placed is separate from the origin table
// because task8_report anchors an unplaced late joiner to its first observed
// origin (which can be the out-of-map fall) and would otherwise hide it.
task8_pre_round_place_watch()
{
	level endon( "end_game" );
	level endon( "start_of_round" );
	if ( level.task8_spawn_nstruct <= 0 )
		return;
	while ( true )
	{
		players = getplayers();
		i = 0;
		while ( i < players.size )
		{
			e = players[i] GetEntityNumber();
			if ( level.task8_spawn_placed[e] == 0 )
			{
				// The player's slot in getplayers() continues the round-robin, so
				// the ninth client gets the same struct the restart placement gives
				// it; cnt is extended for the ring fan.
				idx = task8_wrap( i, level.task8_spawn_nstruct );
				level.task8_spawn_cnt[idx] = level.task8_spawn_cnt[idx] + 1;
				spawno = task8_place_on_struct( players[i], level.task8_spawn_structs, idx,
					level.task8_spawn_cnt, level.task8_spawn_used[idx] );
				level.task8_spawn_used[idx] = level.task8_spawn_used[idx] + 1;
				SetDvar( "task8_spawnlate", "t=" + GetTime() + " player=" + players[i].playername
					+ " e=" + e + " g=" + idx + " o=" + spawno + " n=" + players.size );
			}
			i = i + 1;
		}
		wait 0.05;
	}
}
