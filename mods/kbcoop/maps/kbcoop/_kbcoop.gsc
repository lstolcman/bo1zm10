#include maps\_utility;
#include common_scripts\utility;
#include maps\_zombiemode_utility;

// Joining a game in progress (bo1z co-op). Retail zombies never let anyone in after the start (the lobby locked), so a
// late joiner went through the normal first spawn: spawned where they stood, the map's origin (0,0,0), outside the
// playable area, "playing" and stuck there; and the round-end respawn only takes spectators. Here a player who connects
// once round 1 has begun spectates the team, as a dead player does, and respawns beside the team when the round ends.
//
// POINTS FOR LATE JOINERS (Task 18 hook): the retail initial grant is
// maps\_zombiemode::difficulty_init(), which waits for "all_players_connected" and then does
//   points = set_zombie_var( "zombie_score_start_<N>p", 3000, false, column );  // mp/zombiemode.csv, column 2
//   players[p].score = points; players[p].score_total = points; players[p].old_score = points;
// A player who connects after that flag never runs the loop, so a late joiner spawned with score 0 (the 10-player
// run: Player 3 rejoined at 114 s, respawned after round 1 and still had 0). This file captures the value the game
// actually granted and gives it to a FIRST actual spawn only:
//   - a brand-new late joiner gets bo1_persist_new_points (default 3200) or, when that is 0, the captured initial;
//   - a returning identity (Task 18 disk store; session record when the store is off) gets the saved value back,
//     never a fresh grant;
//   - a normal player keeps the value difficulty_init gave them (and seeds the store with it);
//   - a normal death / round respawn runs no connect path at all, so it cannot reset or refarm points.
// Task 18: the key comes from the engine (Steam/XUID/GUID, then the validated bo1_hwid connect userinfo, then the
// cleaned name); the points file lives in the server's fs_homepath and is written by sv_persist.cpp.
main_end()
{
	level thread watch_start();
	level thread wrap_spawn_client();
	level thread respawn_late_joiners();
	level thread kbcoop_points_init();
}

watch_start()
{
	level waittill( "start_of_round" );
	level.kbcoop_started = true;
}

// maps\_callbackglobal sets level.spawnClient (Callback_PlayerConnect calls it once a player has connected)
wrap_spawn_client()
{
	while ( !IsDefined( level.spawnClient ) )
	{
		wait 0.05;
	}
	level.kbcoop_spawn_client = level.spawnClient;
	level.spawnClient = ::spawn_client;
}

spawn_client()
{
	// Runs on every connect, before the normal/late branch. It waits for the initial grant and applies either the
	// captured initial value (new player) or this session's saved value (returning player).
	self thread kbcoop_apply_join_points();
	self thread kbcoop_track_points();

	if ( !is_true( level.kbcoop_started ) )
	{
		self [[ level.kbcoop_spawn_client ]]();
		return;
	}
	self endon( "disconnect" );
	// the round-end respawn puts them here when no spot near the team is free (maps\_zombiemode::spectator_respawn)
	structs = getstructarray( "initial_spawn_points", "targetname" );
	if ( structs.size > 0 )
	{
		spot = structs[ self GetEntityNumber() % structs.size ];
		self.spectator_respawn = spot;
		self SetOrigin( spot.origin );
		self SetPlayerAngles( spot.angles );
	}
	self.kbcoop_late = true;
	self thread unfreeze_after_spawn();
	self maps\_zombiemode::spawnSpectator();
}

// maps\_zombiemode::onPlayerConnect froze them on connect and its "spawned_player" handler unfreezes, but on this
// respawn the freeze came back right after (they respawned unable to move); unfreeze once more a moment later
unfreeze_after_spawn()
{
	self endon( "disconnect" );
	self waittill( "spawned_player" );
	wait 0.5;
	self FreezeControls( false );
}

// The retail round-end respawn (maps\_zombiemode::spectators_respawn) only runs when the round began with more than one
// player, so a joiner of a game started alone would wait a round more: respawn late joiners here too, the same way.
respawn_late_joiners()
{
	for ( ;; )
	{
		level waittill( "end_of_round" );
		level thread respawn_between_rounds();
	}
}

respawn_between_rounds()
{
	level endon( "between_round_over" );
	wait 1.5;  // the retail respawn goes first when it runs
	for ( ;; )
	{
		players = get_players();
		for ( i = 0; i < players.size; i++ )
		{
			if ( is_true( players[i].kbcoop_late ) && players[i].sessionstate == "spectator" )
			{
				players[i].kbcoop_late = undefined;
				if ( !IsDefined( level.custom_spawnPlayer ) )
				{
					level.custom_spawnPlayer = maps\_zombiemode::spectator_respawn;
				}
				players[i] thread [[ level.spawnPlayer ]]();
			}
		}
		wait 1;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Late-join points (see the header). Dvars:
//   kbcoop_join_points_disable 1  -> turn the whole grant/restore off (default 0 = on)
//   kbcoop_join_points_initial N  -> override the captured value (default 0 = capture from the game)
//   kbcoop_join_points_persist 0  -> do not restore a session record; always use the initial value (default 1 = on)
//   bo1_late_join_initial_score N -> late-join initial money override (Task 11b Part A). Unset/0/-1 = the
//                                    captured difficulty_init grant for the current player count; a positive
//                                    value overrides it. Never grants 0.
//   bo1_persist_points 1          -> Task 18 disk store by identity (0 = exactly the pre-Task-18 behaviour:
//                                    session-only records, no collection and no file writes)
//   bo1_persist_new_points 3200   -> first-ever points for a late joiner with no record; 0 = captured initial
//   kbcoop_points_debug 0         -> do not write the kbcoop_points evidence dvar (default 1 = log)
// ---------------------------------------------------------------------------------------------------------------
kbcoop_points_init()
{
	if ( GetDvarInt( "kbcoop_join_points_disable" ) != 0 )
	{
		level.kbcoop_points_enabled = false;
		SetDvar( "kbcoop_points", "disabled t=" + GetTime() );
		return;
	}
	level.kbcoop_points_enabled = true;
	level.kbcoop_join_points_persist = true;
	persist_dvar = GetDvar( "kbcoop_join_points_persist" );
	if ( persist_dvar != "" )
		level.kbcoop_join_points_persist = ( GetDvarInt( "kbcoop_join_points_persist" ) != 0 );
	level.kbcoop_join_points_initial = GetDvarInt( "kbcoop_join_points_initial" );
	// Task 18: the engine store (bo1_persist_* builtins + sv_persist.cpp).
	level.kbcoop_persist_enabled = true;
	store_dvar = GetDvar( "bo1_persist_points" );
	if ( store_dvar != "" )
		level.kbcoop_persist_enabled = ( GetDvarInt( "bo1_persist_points" ) != 0 );
	level.kbcoop_persist_api = ( GetDvar( "bo1_persist_new_points" ) != "" );
	level.kbcoop_saved_points = [];
	level.kbcoop_has_record = [];
	SetDvar( "kbcoop_points", "init t=" + GetTime() + " persist=" + level.kbcoop_join_points_persist
		+ " store=" + level.kbcoop_persist_enabled
		+ " initial_override=" + level.kbcoop_join_points_initial
		+ " new_points=" + GetDvarInt( "bo1_persist_new_points" )
		+ " late_join_initial_score=" + GetDvarInt( "bo1_late_join_initial_score" ) );
	level thread kbcoop_capture_initial_points();
}

// difficulty_init() runs when "all_players_connected" fires; wait until at least one player has the grant, then
// remember the LOWEST positive score (all initial players get the same value in the same frame). A late joiner with
// 0 is ignored. The extra 0.5 s lets the difficulty_init loop reach every player before we publish the value.
kbcoop_capture_initial_points()
{
	lowest = 0;
	for ( ;; )
	{
		players = get_players();
		lowest = 0;
		for ( i = 0; i < players.size; i++ )
		{
			if ( IsDefined( players[i].score ) && players[i].score > 0 )
			{
				if ( lowest == 0 || players[i].score < lowest )
					lowest = players[i].score;
			}
		}
		if ( lowest > 0 )
			break;
		wait 0.1;
	}
	wait 0.5;
	// Re-read: a player who spent points in the same frame would make the lowest wrong; the values are equal at the
	// first round start, so use the highest instead of the lowest now that every player has had the grant.
	players = get_players();
	highest = lowest;
	for ( i = 0; i < players.size; i++ )
	{
		if ( IsDefined( players[i].score ) && players[i].score > highest )
			highest = players[i].score;
	}
	level.kbcoop_initial_points = highest;
	if ( level.kbcoop_join_points_initial > 0 )
		level.kbcoop_initial_points = level.kbcoop_join_points_initial;
	level.kbcoop_points_ready = true;
	SetDvar( "kbcoop_points", "initial captured t=" + GetTime() + " points=" + level.kbcoop_initial_points
		+ " players=" + players.size );
}

// Stable key for this player. Task 18: the engine owns the identity (Steam/XUID/
// GUID when present, then the validated bo1_hwid connect userinfo, then the cleaned
// name). The old name-only fallback stays for a client that sends no identity.
kbcoop_player_key()
{
	if ( is_true( level.kbcoop_persist_api ) )
	{
		engine_key = self bo1_persist_key();
		if ( IsDefined( engine_key ) && engine_key != "" )
			return engine_key;
	}
	if ( IsDefined( self.guid ) && self.guid != "" )
		return self.guid;
	if ( IsDefined( self.playername ) )
		return self.playername;
	return "" + ( self GetEntityNumber() );
}

// Log-safe form of the key: a computed HWID shows only its hash8, an override its
// name, the other keys are returned unchanged (see sv_persist.cpp).
kbcoop_persist_label()
{
	if ( is_true( level.kbcoop_persist_api ) )
	{
		label = self bo1_persist_label();
		if ( IsDefined( label ) && label != "" )
			return label;
	}
	return kbcoop_player_key();
}

kbcoop_set_score( value )
{
	self.score = 0;
	self.score_total = 0;
	self.old_score = 0;
	self maps\_zombiemode_score::add_to_player_score( value );
}

// Runs once per connect. The 0.5 s wait is for difficulty_init's player loop; a normal
// round-1 player then has score > 0 and is left alone (and seeded into the store).
// A returning identity (Task 18 disk store, or the session-only record when the
// store is off) always wins, even when difficulty_init has just granted the
// round-1 amount again after a map reload/server restart. A player with no record
// gets the captured initial grant, or, for a brand-new late joiner, the configured
// bo1_persist_new_points default (3200).
kbcoop_apply_join_points()
{
	self endon( "disconnect" );
	if ( !is_true( level.kbcoop_points_enabled ) )
		return;
	while ( !IsDefined( level.kbcoop_points_ready ) )
		wait 0.1;
	wait 0.5;
	key = kbcoop_player_key();
	label = kbcoop_persist_label();
	use_store = ( is_true( level.kbcoop_persist_enabled ) && is_true( level.kbcoop_persist_api ) );

	// 1. A record from the disk store is authoritative for this identity.
	saved = -1;
	if ( use_store )
		saved = bo1_persist_get( key );
	if ( saved >= 0 )
	{
		self kbcoop_set_score( saved );
		self.kbcoop_points_ready = true;
		if ( use_store )
			bo1_persist_set( key, saved );
		SetDvar( "kbcoop_points", "apply t=" + GetTime() + " player=" + self.playername + " key=" + label
			+ " source=restore-store points=" + saved
			+ " cvar=" + GetDvarInt( "bo1_late_join_initial_score" ) );
		return;
	}

	// 2. The previous session-only record (Task 8/11b) still works when the disk
	//    store is off, so bo1_persist_points 0 is exactly the old behaviour.
	if ( is_true( level.kbcoop_join_points_persist ) && IsDefined( level.kbcoop_has_record[ key ] )
		&& is_true( level.kbcoop_has_record[ key ] ) )
	{
		value = level.kbcoop_saved_points[ key ];
		self kbcoop_set_score( value );
		self.kbcoop_points_ready = true;
		SetDvar( "kbcoop_points", "apply t=" + GetTime() + " player=" + self.playername + " key=" + label
			+ " source=restore points=" + value
			+ " cvar=" + GetDvarInt( "bo1_late_join_initial_score" ) );
		return;
	}

	// 3. No record. difficulty_init gave an initial round-1 player the captured
	//    value (500 at 1-4p, 3000 at 5p+); keep it and start the record there.
	if ( IsDefined( self.score ) && self.score > 0 )
	{
		if ( use_store )
			bo1_persist_set( key, self.score );
		self.kbcoop_points_ready = true;
		SetDvar( "kbcoop_points", "apply t=" + GetTime() + " player=" + self.playername + " key=" + label
			+ " source=initial-captured points=" + self.score
			+ " cvar=" + GetDvarInt( "bo1_late_join_initial_score" ) );
		return;
	}

	// 4. A brand-new joiner with no record and no difficulty_init grant. Priority:
	//    the Task 11b Part A cvar, then the Task 18 new-player default, then the
	//    captured difficulty_init value, then the retail score table.
	value = level.kbcoop_initial_points;
	source = "initial";
	override = GetDvarInt( "bo1_late_join_initial_score" );
	new_points = GetDvarInt( "bo1_persist_new_points" );
	if ( override > 0 )
	{
		value = override;
		source = "initial-cvar";
	}
	else if ( use_store && new_points > 0 )
	{
		value = new_points;
		source = "new-persist";
	}
	if ( !IsDefined( value ) || value <= 0 )
	{
		// Never leave a late joiner at 0: the game's own table for this player count.
		fallback_key = "zombie_score_start_" + get_players().size + "p";
		if ( IsDefined( level.zombie_vars ) && IsDefined( level.zombie_vars[ fallback_key ] ) )
			value = level.zombie_vars[ fallback_key ];
	}
	if ( !IsDefined( value ) || value <= 0 )
	{
		SetDvar( "kbcoop_points", "no_grant t=" + GetTime() + " player=" + self.playername
			+ " key=" + label + " source=" + source + " value=" + value );
		return;
	}
	self kbcoop_set_score( value );
	self.kbcoop_points_ready = true;
	if ( use_store )
		bo1_persist_set( key, value );
	SetDvar( "kbcoop_points", "apply t=" + GetTime() + " player=" + self.playername + " key=" + label
		+ " source=" + source + " points=" + value
		+ " cvar=" + GetDvarInt( "bo1_late_join_initial_score" ) );
}

// One-second heartbeat: keeps the session record and (Task 18) the engine store
// current so an abrupt disconnect loses at most one second. It runs only after the
// player has a value (so a new player is not recorded as 0 before the grant) and
// never resets score.
kbcoop_track_points()
{
	self endon( "disconnect" );
	if ( !is_true( level.kbcoop_points_enabled ) )
		return;
	while ( !IsDefined( self.kbcoop_points_ready ) )
		wait 0.25;
	use_store = ( is_true( level.kbcoop_persist_enabled ) && is_true( level.kbcoop_persist_api ) );
	for ( ;; )
	{
		if ( IsDefined( self.score ) && IsDefined( self.playername ) )
		{
			key = kbcoop_player_key();
			level.kbcoop_saved_points[ key ] = self.score;
			level.kbcoop_has_record[ key ] = true;
			if ( use_store )
				bo1_persist_set( key, self.score );
		}
		wait 1;
	}
}
