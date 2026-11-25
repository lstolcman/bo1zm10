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
//    Layout for Task 8 (keyed by PLAYER NAME, the slot order is connect order):
//      "User 1"        -> struct 0 ALONE (the user's camera is never inside
//                         another body at spawn);
//      "Player N" N>=2 -> struct 1 + ((N-2) mod 3), i.e. the three remaining
//                         points get 2/2/1 at 6 players, 3/2/2 at 8, 3/3/3 at 10.
//    Fallback (no "User 1", names not "Player N"): slot 0 -> struct 0, the rest
//    1 + ((i-1) mod 3).
//
// 2) DISTINCT WALK DIRECTIONS - players sharing a spawn point get a yaw fan
//    (-40/0/+40 deg around the struct's own yaw, -20/+20 for a pair), so the
//    headless "+forward" walkers leave the stack in different directions. No
//    +left/+right: in this SP build those turn the VIEW (Task 7 finding).
//    "User 1" keeps the struct yaw exactly (the human drives the mouse).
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
//    local player, not the headless ones).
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
// 6) SCREENSHOTS are the USER's job (console `screenshotJpeg <name>` or a key
//    bound to it) - SP GSC has no clientCommand builtin and the engine's
//    bo1_shots is headless/harness-only (win_main.cpp). Nothing here takes a
//    screenshot.
//
// Debug dvars (Dvar_Set is what reaches the server log; println goes to the
// unlogged script channel 25): task8_hook, task8_spawnfix, task8_modelfix,
// task8_model, task8_points, task8_spawn, task8_slots, task8_guard, task8_round,
// task8_probe, task8_probe2, task8_zombies, task8_snapnotify, task8_hurt.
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
	SetDvar( "task8_hook", "main_start t=" + GetTime() );
	// arm() first: it seeds the evidence dvars (the first SetDvar of a name does
	// not log), then install_spawn() sets the real values, which then do log.
	task8_arm();
	task8_install_spawn();
}

main_end()
{
	SetDvar( "task8_hook", "main_end t=" + GetTime() );
	task8_arm();
	task8_install_spawn();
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
	SetDvar( "task8_points", "arm t=" + GetTime() );
	SetDvar( "task8_slots", "arm t=" + GetTime() );
	SetDvar( "task8_guard", "arm t=" + GetTime() );
	SetDvar( "task8_hurt", "arm t=" + GetTime() );
	// The spawn-origin table is indexed by ENTITY NUMBER (players are 0..N-1),
	// pre-filled so no undefined element is ever read.
	level.task8_spawn_o = [];
	level.task8_maxd = [];
	i = 0;
	while ( i < 32 )
	{
		level.task8_spawn_o[i] = (0,0,-100000);
		level.task8_maxd[i] = 0;
		i = i + 1;
	}
	level thread task8_round_watch();
	level thread task8_probe_watch();
	level thread task8_hurt_watch();
	level thread task8_snapnotify_watch();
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

// "Player 7" -> 7, anything else -> 0. GetSubStr's third parameter is the END
// index (Scr_GetSubStr), so two args return the rest of the string.
task8_name_num( name )
{
	if ( GetSubStr( name, 0, 7 ) == "Player " )
	{
		n = int( GetSubStr( name, 7 ) );
		if ( n >= 1 && n <= 32 )
			return n;
	}
	return 0;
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

// Player number N (2..N) -> 1,2,3,1,2,3...
task8_ring3( n )
{
	k = n - 2;
	while ( k >= 3 )
		k = k - 3;
	return 1 + k;
}

// Which spawn struct a player gets (see the header). Never returns >= nstruct.
task8_pick_struct( name, i, nstruct, wraponly )
{
	if ( nstruct <= 0 )
		return 0;
	if ( wraponly != 0 || nstruct < 4 )
		return task8_wrap( i, nstruct );
	if ( name == "User 1" )
		return 0;
	pn = task8_name_num( name );
	if ( pn >= 2 )
		return task8_ring3( pn );
	if ( i == 0 )
		return 0;
	return task8_ring3( i + 1 );
}

// EVERY start_of_round: unfreeze all players (the Task 6/7 finding) and log it.
task8_round_watch()
{
	while ( true )
	{
		level waittill( "start_of_round" );
		players = getplayers();
		i = 0;
		while ( i < players.size )
		{
			players[i] FreezeControls( false );
			i = i + 1;
		}
		SetDvar( "task8_round", "start_of_round t=" + GetTime() + " rn=" + level.round_number
			+ " n=" + players.size + " unfrozen=" + players.size );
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
		if ( so[2] > -90000 )
		{
			d = task8_vdist( players[i].origin, so );
			if ( d > level.task8_maxd[e] )
				level.task8_maxd[e] = d;
		}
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
}

// Zombie-pressure bug fix (live 6-player run, 2026-11-25): the round spawner
// (_zombiemode::round_spawning) spawns one zombie, waits the spawn delay and then
// calls maps\_utility::wait_network_frame(). That function waits for the level
// notify "snapacknowledged" whenever NumRemoteClients() is true (it is: the party
// size from bo1_expectedplayers), and THIS PORT NEVER RAISES THAT NOTIFY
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
	if ( ms < 1000 )
		ms = 10000;
	while ( true )
	{
		task8_report();
		wait ms / 1000.0;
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

// The replacement for maps\_zombiemode::coop_player_spawn_placement().
task8_spawn()
{
	structs = getstructarray( "initial_spawn_points", "targetname" );
	nstruct = structs.size;
	SetDvar( "task8_spawn", "begin t=" + GetTime() + " structs=" + nstruct + " func=task8_spawn" );
	if ( nstruct > 0 )
	{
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

	flag_wait( "all_players_connected" );

	players = getplayers();
	want = GetDvarInt( "bo1_expectedplayers" );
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
	i = 0;
	while ( i < players.size )
	{
		idx = idxarr[i];
		if ( nstruct > 0 )
		{
			idx = task8_wrap( idx, nstruct );
			players[i] setorigin( structs[idx].origin );
			yaw = structs[idx].angles[1];
			// Distinct directions for the headless walkers; the user keeps the
			// struct yaw exactly (the human aims with the mouse).
			if ( nstruct >= 4 && wraponly == 0 && players[i].playername != "User 1" && cnt[idx] > 0 )
			{
				k = used[idx];
				yaw = yaw + ( k - ( cnt[idx] - 1 ) / 2 ) * 40;
			}
			used[idx] = used[idx] + 1;
			players[i] setplayerangles( ( 0, yaw, 0 ) );
			players[i].spectator_respawn = structs[idx];
			players[i] EnableInvulnerability();
			e = players[i] GetEntityNumber();
			level.task8_spawn_o[e] = structs[idx].origin;
			level.task8_maxd[e] = 0;
		}
		i = i + 1;
	}
	level.task8_spawn_t = GetTime();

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
		+ " wraponly=" + wraponly + " counts=" + countstr;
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
