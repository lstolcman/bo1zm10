#include maps\_utility;
#include common_scripts\utility;
#include maps\_zombiemode_utility;

// Joining a game in progress (bo1z co-op). Retail zombies never let anyone in after the start (the lobby locked), so a
// late joiner went through the normal first spawn: spawned where they stood, the map's origin (0,0,0), outside the
// playable area, "playing" and stuck there; and the round-end respawn only takes spectators. Here a player who connects
// once round 1 has begun spectates the team, as a dead player does, and respawns beside the team when the round ends.
//
// Task 56: bo1_late_join_mode (server dvar, +set on the .exe command line, default 0) picks that behavior:
//   0 = wait     - the Task 11b path above: spawnSpectator() now, spawn at the next end_of_round.
//   1 = immediate - level.spawnPlayer right away (the same call respawn_between_rounds uses), placed on the
//                   initial_spawn_points struct farthest from the players already in the game, with a short
//                   spawn-window invulnerability so the retail 18-unit anti-body-stack tracker cannot down the joiner.
// Every connect logs kbcoop_join_mode t= n= mode= path=normal|spectator|immediate.
//
// Task 61: no spawn path runs until the client has reached CS_ACTIVE (ClientBegin, "begin") and finished the
// 500 ms + 750 ms fade the client starts at its first snapshot, so a connecting player has no body, is not
// damageable and is not a zombie target while it still loads (kbcoop_join_wait/begin/spawn, bo1_join_reveal_ms).
//
// POINTS FOR LATE JOINERS (Task 18 hook): the retail initial grant is
// maps\_zombiemode::difficulty_init(), which waits for "all_players_connected" and then does
//   points = set_zombie_var( "zombie_score_start_<N>p", 3000, false, column );  // mp/zombiemode.csv, column 2
//   players[p].score = points; players[p].score_total = points; players[p].old_score = points;
// A player who connects after that flag never runs the loop, so a late joiner spawned with score 0 (the 10-player
// run: Player 3 rejoined at 114 s, respawned after round 1 and still had 0). This file captures the value the game
// actually granted (3200 in the 10-player run) and gives it to a FIRST actual spawn only:
//   - a brand-new late joiner gets the captured initial value;
//   - a player who already has a record from this session (same key, points tracked while connected) gets the saved
//     value back, never a fresh grant;
//   - a normal player keeps the value difficulty_init gave them (the apply thread sees score > 0 and does nothing);
//   - a normal death / round respawn runs no connect path at all, so it cannot reset or refarm points.
// The session key is the display name until Task 18 adds a real GUID accessor to the engine (see
// kbcoop_player_key). The record is in level (one game), not on disk; Task 18 owns cross-session persistence.
main_end()
{
	level thread watch_start();
	level thread wrap_spawn_client();
	level thread respawn_late_joiners();
	level thread kbcoop_points_init();
	level thread kbcoop_loadout_init();
	// Task 56: arm the late-join mode evidence dvars. The first SetDvar of a new
	// name is not logged, so without this the first connect's path would be
	// invisible in the server log.
	SetDvar( "kbcoop_join_mode", "arm t=" + GetTime() );
	SetDvar( "kbcoop_join", "arm t=" + GetTime() );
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

// Task 61: true when the engine already made this client CON_CONNECTED, i.e. ClientBegin ran (CS_ACTIVE). getplayers()
// is exactly that set (G_f_getplayers skips anything below CON_CONNECTED), so a client that is still in
// CS_CONNECTED/CS_CLIENTLOADING is not in it. Used to skip the "begin" wait on the replay path where ClientBegin
// already ran before the connect callback thread starts; the notify is not queued, so a bare waittill could hang.
kbcoop_client_active( player )
{
	players = getplayers();
	e = player GetEntityNumber();
	for ( i = 0; i < players.size; i++ )
	{
		if ( players[i] GetEntityNumber() == e )
			return true;
	}
	return false;
}

// Task 61: how long the body is held after "begin" so the joining client can finish the fade it starts at its first
// snapshot: CL_FirstSnapshot calls CG_SP_ScreenFadeIn(500, 750), i.e. 500 ms of black plus a 750 ms fade-in. The
// client sends its first usercmd (which makes the server call SV_ClientEnterWorld -> ClientBegin) at the start of that
// hold, so ~1.25 s of the reveal is still to come when the server first sees CS_ACTIVE. bo1_join_reveal_ms (server
// dvar, +set on the command line) overrides the 1500 ms default; 0 = old timing (spawn immediately after begin).
kbcoop_join_reveal_ms()
{
	v = GetDvar( "bo1_join_reveal_ms" );
	if ( !IsDefined( v ) || v == "" )
		return 1500;
	ms = GetDvarInt( "bo1_join_reveal_ms" );
	if ( ms < 0 )
		ms = 0;
	if ( ms > 5000 )
		ms = 5000;
	return ms;
}

spawn_client()
{
	// Runs on every connect, before the normal/late branch. It waits for the initial grant and applies either the
	// captured initial value (new player) or this session's saved value (returning player).
	self thread kbcoop_apply_join_points();
	self thread kbcoop_track_points();
	self thread kbcoop_loadout_connect();

	// Task 61: a connecting client must not exist as a playable body. The retail Callback_PlayerConnect defers this
	// function to the first script frame after ClientBegin (CS_ACTIVE; measured: the wait line below logs active=1), but
	// that is still inside the joining client's 500 ms black hold + 750 ms fade-in (CL_FirstSnapshot ->
	// CG_SP_ScreenFadeIn), so a spawn started here would be visible, damageable and a zombie target while the client
	// still shows MENU_INTEL LOADING. If the thread ever starts before ClientBegin, wait for the begin notify; when the
	// client is already CON_CONNECTED (the measured replay/after-begin path) skip that wait, because the notify is not
	// queued. Then hold every spawn path until the reveal has finished.
	self endon( "disconnect" );
	entnum = self GetEntityNumber();
	pname = "";
	if ( IsDefined( self.playername ) )
		pname = self.playername;
	active = 0;
	if ( kbcoop_client_active( self ) )
		active = 1;
	SetDvar( "kbcoop_join_wait", "t=" + GetTime() + " player=" + pname + " e=" + entnum
		+ " active=" + active );
	if ( !active )
		self waittill( "begin" );
	SetDvar( "kbcoop_join_begin", "t=" + GetTime() + " player=" + pname + " e=" + entnum );
	reveal_ms = kbcoop_join_reveal_ms();
	if ( reveal_ms > 0 )
		wait ( reveal_ms / 1000.0 );
	SetDvar( "kbcoop_join_spawn", "t=" + GetTime() + " player=" + pname + " e=" + entnum
		+ " reveal_ms=" + reveal_ms );

	// Task 56: bo1_late_join_mode (server dvar, +set on the .exe command line) selects what a mid-round joiner
	// does. 0 (default) = the Task 11b spectator; 1 = spawn playing at once. The normal first spawn (the round has
	// not started yet) is the same in both modes.
	mode = GetDvarInt( "bo1_late_join_mode" );
	if ( !is_true( level.kbcoop_started ) )
	{
		SetDvar( "kbcoop_join_mode", "t=" + GetTime() + " n=" + get_players().size + " mode=" + mode
			+ " path=normal" );
		self [[ level.kbcoop_spawn_client ]]();
		return;
	}
	if ( mode == 1 )
	{
		SetDvar( "kbcoop_join_mode", "t=" + GetTime() + " n=" + get_players().size + " mode=1"
			+ " path=immediate" );
		self thread kbcoop_spawn_immediate();
		return;
	}
	SetDvar( "kbcoop_join_mode", "t=" + GetTime() + " n=" + get_players().size + " mode=" + mode
		+ " path=spectator" );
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

// ---------------------------------------------------------------------------------------------------------------
// Task 56: immediate late join (bo1_late_join_mode 1). A mid-round joiner is spawned playing right away through the
// same level.spawnPlayer call respawn_between_rounds uses (custom_spawnPlayer = maps\_zombiemode::spectator_respawn),
// placed on the initial_spawn_points struct farthest from every player already in the game (ring-offset on a free
// spot when every struct origin is occupied). self.spectator_respawn carries the chosen point for this spawn and is
// restored to the map struct afterwards, so the retail round-end respawn keeps the Task 11b behavior. The retail
// anti-body-stack tracker (_zombiemode_spawner::track_players_intersection_tracker, 18 units, dodamage(1000)) would
// otherwise be able to down a joiner who lands near a body; task8shots turns it off for >4 players, and for 2-4
// players this file holds the engine's own invulnerability for a short window after the spawn (ClientSpawn clears
// ps.otherFlags, so it cannot be set before the spawn) and removes it again, so normal play is not god mode.
// ---------------------------------------------------------------------------------------------------------------
kbcoop_spawn_immediate()
{
	self endon( "disconnect" );
	players = get_players();
	selfnum = self GetEntityNumber();
	structs = getstructarray( "initial_spawn_points", "targetname" );
	pointstr = "none";
	gap = -1;
	if ( structs.size > 0 )
	{
		idx = kbcoop_farthest_join_struct( structs, players, selfnum );
		spot = kbcoop_join_point( structs[idx], players, selfnum );
		// maps\_zombiemode::spectator_respawn spawns the player on self.spectator_respawn.origin (the round-end path
		// uses the map struct); a temporary script_model carries the ring-offset point, so the body does not start
		// on an occupied struct. It is replaced by the real struct after the spawn (see the cleanup thread).
		marker = Spawn( "script_model", spot );
		marker.origin = spot;
		marker.angles = structs[idx].angles;
		self.spectator_respawn = marker;
		self SetOrigin( spot );
		self SetPlayerAngles( ( 0, structs[idx].angles[1], 0 ) );
		gap = kbcoop_min_player_dist( players, spot, selfnum );
		pointstr = "" + spot;
		self thread kbcoop_join_spot_cleanup( marker, structs[idx] );
	}
	self.kbcoop_late = true;
	self thread unfreeze_after_spawn();
	self thread kbcoop_join_invuln();
	self thread kbcoop_join_state_watch();
	if ( !IsDefined( level.custom_spawnPlayer ) )
		level.custom_spawnPlayer = maps\_zombiemode::spectator_respawn;
	SetDvar( "kbcoop_join", "immediate t=" + GetTime() + " player=" + self.playername
		+ " n=" + players.size + " point=" + pointstr + " gap=" + gap
		+ " tracker_guard=" + kbcoop_tracker_guard_on() );
	self thread [[ level.spawnPlayer ]]();
}

// The marker entity is only needed until this spawn has read it. Put the map struct back so the next round-end
// respawn uses the normal point, then free the model (a script_model is not solid and not drawn).
kbcoop_join_spot_cleanup( marker, struct )
{
	self endon( "disconnect" );
	self waittill( "spawned_player" );
	wait 1;
	self.spectator_respawn = struct;
	marker Delete();
}

// Horizontal distance (the anti-body-stack tracker compares 2D distance).
kbcoop_hdist( va, vb )
{
	dx = va[0] - vb[0];
	dy = va[1] - vb[1];
	return sqrt( dx * dx + dy * dy );
}

// Smallest horizontal distance from origin to any player except skipnum.
kbcoop_min_player_dist( players, origin, skipnum )
{
	best = 100000;
	i = 0;
	while ( i < players.size )
	{
		if ( players[i] GetEntityNumber() != skipnum )
		{
			d = kbcoop_hdist( players[i].origin, origin );
			if ( d < best )
				best = d;
		}
		i = i + 1;
	}
	return best;
}

// The initial_spawn_points struct farthest (2D) from every other player, so the joiner does not start on the
// occupied point. The caller guarantees structs.size > 0. Returns an index.
kbcoop_farthest_join_struct( structs, players, skipnum )
{
	best = 0;
	bestd = -100000;
	i = 0;
	while ( i < structs.size )
	{
		d = kbcoop_min_player_dist( players, structs[i].origin, skipnum );
		if ( d > bestd )
		{
			bestd = d;
			best = i;
		}
		i = i + 1;
	}
	return best;
}

// The origin to spawn the joiner on. The struct origin is used when no body stands within 48 units of it
// (1 player per struct keeps the exact map point). Otherwise the eight directions on a 40-unit ring are
// grounded with a temporary script_model + placeSpawnpoint (the Task 54 idiom) and the one farthest from
// the other players wins; a ring point in solid falls back to the struct origin. This keeps an immediate
// joiner out of an occupied struct point (the round-start 1/1/1/1 case has every struct origin taken).
kbcoop_join_point( spot, players, skipnum )
{
	base = spot.origin;
	best = base;
	bestd = kbcoop_min_player_dist( players, base, skipnum );
	if ( bestd >= 48 )
		return best;
	k = 0;
	while ( k < 8 )
	{
		ang = 45.0 * k;
		off = ( base[0] + sin( ang ) * 40, base[1] + cos( ang ) * 40, base[2] + 8 );
		q = kbcoop_ground_point( off, base );
		d = kbcoop_min_player_dist( players, q, skipnum );
		if ( d > bestd )
		{
			bestd = d;
			best = q;
		}
		k = k + 1;
	}
	return best;
}

// Ground one candidate point with a temporary script_model (placeSpawnpoint). A trace that misses, a
// floor on a wildly different level, or a point that lands far from the struct falls back to base.
kbcoop_ground_point( p, base )
{
	t = BulletTrace( ( p[0], p[1], base[2] + 96 ), ( p[0], p[1], base[2] - 96 ), false, undefined );
	floorz = t["position"][2];
	if ( t["fraction"] >= 1.0 || floorz > base[2] + 24.0 || floorz < base[2] - 24.0 )
		return base;
	m = Spawn( "script_model", p );
	m.origin = p;
	m placeSpawnpoint();
	q = m.origin;
	m Delete();
	if ( q[2] < base[2] - 1.0 )
		q = ( q[0], q[1], base[2] );
	if ( kbcoop_hdist( q, base ) > 56.0 || q[2] > base[2] + 40.0 )
		return base;
	return q;
}

// True when task8shots' task8_no_intersection_kill also covers this join (test evidence only: the guard below works
// with or without it).
kbcoop_tracker_guard_on()
{
	if ( get_players().size > 4 )
		return true;
	return false;
}

// Hold the engine's invulnerability for the first seconds after the immediate spawn, then remove it. Waiting for
// "spawned_player" is required: the ClientSpawn rebuilds ps and clears ps.otherFlags, so enabling it earlier is lost.
kbcoop_join_invuln()
{
	self endon( "disconnect" );
	self waittill( "spawned_player" );
	self EnableInvulnerability();
	start = GetTime();
	while ( GetTime() - start < 3000 )
		wait 0.25;
	self DisableInvulnerability();
	SetDvar( "kbcoop_join", "invuln_off t=" + GetTime() + " player=" + self.playername
		+ " held_ms=" + ( GetTime() - start ) );
}

// Evidence: the joiner's sessionstate after an immediate spawn (spectator/playing) and the final origin, so the
// server log proves the client really left the spectator path.
kbcoop_join_state_watch()
{
	self endon( "disconnect" );
	start = GetTime();
	last = "none";
	while ( GetTime() - start < 15000 )
	{
		ss = "none";
		if ( IsDefined( self.sessionstate ) )
			ss = self.sessionstate;
		health = 0;
		if ( IsDefined( self.health ) )
			health = self.health;
		if ( ss != last )
		{
			SetDvar( "kbcoop_join", "state t=" + GetTime() + " player=" + self.playername + " ss=" + ss
				+ " h=" + health + " al=" + IsAlive( self ) + " o=" + self.origin );
			last = ss;
		}
		if ( ss == "playing" )
		{
			wait 1;
			score = 0;
			if ( IsDefined( self.score ) )
				score = self.score;
			SetDvar( "kbcoop_join", "playing t=" + GetTime() + " player=" + self.playername
				+ " ss=" + ss + " h=" + health + " al=" + IsAlive( self ) + " o=" + self.origin
				+ " score=" + score );
			return;
		}
		wait 0.1;
	}
	SetDvar( "kbcoop_join", "timeout t=" + GetTime() + " player=" + self.playername + " ss=" + last );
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
//                                    value overrides it. Never grants 0. GUID/HWID restore stays Task 18.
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
	level.kbcoop_saved_points = [];
	level.kbcoop_has_record = [];
	SetDvar( "kbcoop_points", "init t=" + GetTime() + " persist=" + level.kbcoop_join_points_persist
		+ " initial_override=" + level.kbcoop_join_points_initial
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

// Stable key for this session. Task 18 hook: the engine does not expose the XUID/GUID to GSC yet (the client field
// table has playername only; the server keeps gclient.sess.cs.xuid but no script accessor). When Task 18 adds one,
// replace the name fallback here and in the persistence store; the grant/restore logic does not change.
kbcoop_player_key()
{
	if ( IsDefined( self.guid ) && self.guid != "" )
		return self.guid;
	if ( IsDefined( self.playername ) )
		return self.playername;
	return "" + ( self GetEntityNumber() );
}

kbcoop_set_score( value )
{
	self.score = 0;
	self.score_total = 0;
	self.old_score = 0;
	self maps\_zombiemode_score::add_to_player_score( value );
}

// Runs once per connect. The 0.5 s wait is for difficulty_init's player loop; a normal player then has score > 0
// and is left alone. Only a player still at 0 (a late joiner, or a connect between the flag and the loop) gets a
// value: the session record when one exists, otherwise the captured initial grant.
kbcoop_apply_join_points()
{
	self endon( "disconnect" );
	if ( !is_true( level.kbcoop_points_enabled ) )
		return;
	while ( !IsDefined( level.kbcoop_points_ready ) )
		wait 0.1;
	wait 0.5;
	if ( IsDefined( self.score ) && self.score > 0 )
	{
		self.kbcoop_points_ready = true;
		return;
	}
	key = kbcoop_player_key();
	value = level.kbcoop_initial_points;
	source = "initial";
	if ( is_true( level.kbcoop_join_points_persist ) && kbcoop_reconnect_restore_on()
		&& IsDefined( level.kbcoop_has_record[ key ] )
		&& is_true( level.kbcoop_has_record[ key ] ) )
	{
		value = level.kbcoop_saved_points[ key ];
		source = "restore";
	}
	else
	{
		// Task 11b Part A: no saved record (no GUID yet - Task 18). A positive
		// bo1_late_join_initial_score overrides the captured grant; 0/-1/unset
		// keeps the value difficulty_init actually gave the round-1 players.
		override = GetDvarInt( "bo1_late_join_initial_score" );
		if ( override > 0 )
		{
			value = override;
			source = "initial-cvar";
		}
	}
	if ( source != "restore" && ( !IsDefined( value ) || value <= 0 ) )
	{
		// Never leave a late joiner at 0: the capture normally runs before any
		// join, but fall back to the game's own score table for this player count.
		// A saved session record is authoritative even when it is 0 (Task 8/18).
		fallback_key = "zombie_score_start_" + get_players().size + "p";
		if ( IsDefined( level.zombie_vars ) && IsDefined( level.zombie_vars[ fallback_key ] ) )
			value = level.zombie_vars[ fallback_key ];
	}
	if ( !IsDefined( value ) || value < 0 || ( value <= 0 && source != "restore" ) )
	{
		SetDvar( "kbcoop_points", "no_grant t=" + GetTime() + " player=" + self.playername
			+ " key=" + key + " source=" + source + " value=" + value );
		return;
	}
	self kbcoop_set_score( value );
	self.kbcoop_points_ready = true;
	if ( GetDvarInt( "kbcoop_points_quiet" ) == 0 )
		SetDvar( "kbcoop_points", "apply t=" + GetTime() + " player=" + self.playername + " key=" + key
			+ " source=" + source + " points=" + value
			+ " cvar=" + GetDvarInt( "bo1_late_join_initial_score" ) );
}

// One-second heartbeat: keeps the session record current so an abrupt disconnect loses at most one second. It runs
// only after the player has a value (so a new player is not recorded as 0 before the grant) and never resets score.
kbcoop_track_points()
{
	self endon( "disconnect" );
	if ( !is_true( level.kbcoop_points_enabled ) )
		return;
	while ( !IsDefined( self.kbcoop_points_ready ) )
		wait 0.25;
	for ( ;; )
	{
		if ( IsDefined( self.score ) && IsDefined( self.playername ) && kbcoop_reconnect_restore_on() )
		{
			key = kbcoop_player_key();
			level.kbcoop_saved_points[ key ] = self.score;
			level.kbcoop_has_record[ key ] = true;
		}
		wait 1;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Task 89: reconnect loadout profile (session-only, in memory in level, keyed like the points record).
// Server dvar bo1_reconnect_restore_profile (default 1): 1 = capture while playing+alive and restore guns/ammo/Pack-a-
// Punch/perks/equipment on the reconnect's first real playing spawn; 0 = no capture/restore for this path (points fall
// through to the fresh-player grant). Normal death/down/spectator clears the saved loadout (not points). The read-only
// engine snapshot builtin kbcoop_loadout_snapshot returns flat 12-field rows: name, model, options.i, clip, stock,
// isCurrent, inventoryType, offhandClass, offhandSlot, weapClass, clipOnly, altOwner (base primary for an altmode row,
// else "none"), then a 5-field trailer: current offhand name, offhandPrimary, offhandSecondary, current weapon name,
// user-cmd weapon name. Inventory types: 0 primary, 1 offhand, 2 item, 3 altmode, 4 melee. Offhand slots: 1 lethal,
// 2 tactical, 3 equipment.
// ---------------------------------------------------------------------------------------------------------------
kbcoop_reconnect_restore_on()
{
	v = GetDvar( "bo1_reconnect_restore_profile" );
	if ( !IsDefined( v ) || v == "" )
		return true;
	return ( GetDvarInt( "bo1_reconnect_restore_profile" ) != 0 );
}

kbcoop_loadout_init()
{
	level.kbcoop_loadout_has = [];
	level.kbcoop_loadout_weapons = [];
	level.kbcoop_loadout_perks = [];
	level.kbcoop_loadout_sig = [];
	SetDvar( "kbcoop_loadout", "arm t=" + GetTime() );
}

kbcoop_loadout_log( msg )
{
	SetDvar( "kbcoop_loadout", "t=" + GetTime() + " " + msg );
}

kbcoop_loadout_join( arr, sep )
{
	s = "";
	i = 0;
	while ( i < arr.size )
	{
		if ( i > 0 )
			s = s + sep;
		s = s + arr[i];
		i = i + 1;
	}
	return s;
}

kbcoop_snap_find_inv( snap, name, inv )
{
	if ( !IsDefined( snap ) || snap.size < 5 )
		return -1;
	rows = ( snap.size - 5 ) / 12;
	i = 0;
	while ( i < rows )
	{
		base = i * 12;
		if ( snap[base + 0] == name && snap[base + 6] == inv )
			return i;
		i = i + 1;
	}
	return -1;
}

kbcoop_snap_find_offc( snap, offc )
{
	if ( !IsDefined( snap ) || snap.size < 5 )
		return "";
	rows = ( snap.size - 5 ) / 12;
	i = 0;
	while ( i < rows )
	{
		base = i * 12;
		if ( snap[base + 6] == 1 && snap[base + 7] == offc )
			return snap[base + 0];
		i = i + 1;
	}
	return "";
}

kbcoop_loadout_summary( snap, perks )
{
	rows = ( snap.size - 5 ) / 12;
	s = "guns=[";
	i = 0;
	while ( i < rows )
	{
		base = i * 12;
		inv = snap[base + 6];
		if ( inv == 0 || inv == 1 || inv == 3 )
		{
			if ( s != "guns=[" )
				s = s + ",";
			s = s + snap[base + 0] + "(" + snap[base + 3] + "/" + snap[base + 4] + ")";
			if ( snap[base + 2] != 0 )
				s = s + "o" + snap[base + 2];
		}
		i = i + 1;
	}
	s = s + "] perks=[" + kbcoop_loadout_join( perks, "," ) + "] off=" + snap[snap.size - 5]
		+ " pc=" + snap[snap.size - 4] + " sc=" + snap[snap.size - 3]
		+ " cur=" + snap[snap.size - 2];
	if ( IsDefined( self.score ) )
		s = s + " pts=" + self.score;
	return s;
}

kbcoop_loadout_sig( snap, perks )
{
	rows = ( snap.size - 5 ) / 12;
	s = "";
	i = 0;
	while ( i < rows )
	{
		base = i * 12;
		inv = snap[base + 6];
		if ( inv != 4 )
		{
			s = s + snap[base + 0] + "/" + snap[base + 1] + "/" + snap[base + 2] + "/" + inv;
			// equipment item counts matter; primary clip/stock intentionally do not log every shot
			if ( inv == 1 )
				s = s + "/" + snap[base + 3];
			s = s + ",";
		}
		i = i + 1;
	}
	s = s + "p=" + kbcoop_loadout_join( perks, "," );
	s = s + "|off=" + snap[snap.size - 5] + "|pc=" + snap[snap.size - 4] + "|sc=" + snap[snap.size - 3];
	return s;
}

kbcoop_loadout_capture( key )
{
	snap = self kbcoop_loadout_snapshot();
	perks = self GetPerks();
	level.kbcoop_loadout_weapons[ key ] = snap;
	level.kbcoop_loadout_perks[ key ] = perks;
	level.kbcoop_loadout_has[ key ] = true;
	sig = kbcoop_loadout_sig( snap, perks );
	old = "";
	if ( IsDefined( level.kbcoop_loadout_sig[ key ] ) )
		old = level.kbcoop_loadout_sig[ key ];
	if ( old != sig )
	{
		level.kbcoop_loadout_sig[ key ] = sig;
		kbcoop_loadout_log( "capture player=" + self.playername + " key=" + key + " "
			+ kbcoop_loadout_summary( snap, perks ) );
	}
}

kbcoop_loadout_clear( key, reason )
{
	if ( !IsDefined( level.kbcoop_loadout_has[ key ] ) || !is_true( level.kbcoop_loadout_has[ key ] ) )
		return;
	level.kbcoop_loadout_has[ key ] = false;
	level.kbcoop_loadout_weapons[ key ] = [];
	level.kbcoop_loadout_perks[ key ] = [];
	level.kbcoop_loadout_sig[ key ] = "";
	kbcoop_loadout_log( "clear player=" + self.playername + " key=" + key + " reason=" + reason );
}

kbcoop_loadout_death_watch( key )
{
	self endon( "disconnect" );
	for ( ;; )
	{
		self waittill_any( "player_downed", "death" );
		kbcoop_loadout_clear( key, "death_notify" );
	}
}

kbcoop_loadout_connect()
{
	self endon( "disconnect" );
	// Wait for the first real playing spawn on this connection. A late-join spectator spawn (bo1_late_join_mode 0)
	// must not consume the pending restore; intermission/game-over reconnect clients stay held and never spawn here.
	for ( ;; )
	{
		self waittill( "spawned_player" );
		// _zombiemode_load::onPlayerSpawned gives the starting m1911/knife after spawned_player; wait for it plus
		// _zombiemode::onPlayerSpawned's offhand init and round-start assignment before touching the loadout.
		wait 0.3;
		ss = "";
		if ( IsDefined( self.sessionstate ) )
			ss = self.sessionstate;
		alive = IsAlive( self );
		h = 0;
		if ( IsDefined( self.health ) )
			h = self.health;
		if ( ss == "playing" && alive == 1 && h > 0 && !IsDefined( self.revivetrigger ) )
			break;
	}
	key = kbcoop_player_key();
	self.kbcoop_loadout_key = key;
	self thread kbcoop_loadout_death_watch( key );
	if ( !kbcoop_reconnect_restore_on() )
	{
		kbcoop_loadout_log( "disabled player=" + self.playername + " key=" + key + " dvar=0" );
	}
	else if ( IsDefined( level.kbcoop_loadout_has[ key ] ) && is_true( level.kbcoop_loadout_has[ key ] ) )
	{
		kbcoop_loadout_restore( key );
	}
	valid_prev = true;
	for ( ;; )
	{
		ss = "";
		if ( IsDefined( self.sessionstate ) )
			ss = self.sessionstate;
		alive = IsAlive( self );
		h = 0;
		if ( IsDefined( self.health ) )
			h = self.health;
		downed = IsDefined( self.revivetrigger );
		valid = ( ss == "playing" && alive == 1 && h > 0 && !downed );
		if ( valid )
		{
			if ( kbcoop_reconnect_restore_on() )
			{
				kbcoop_loadout_capture( key );
				// Keep the existing session points record fresh at the same short interval as ammo/equipment.
				if ( is_true( level.kbcoop_points_enabled ) && IsDefined( self.kbcoop_points_ready )
					&& is_true( self.kbcoop_points_ready ) && IsDefined( self.score ) )
				{
					level.kbcoop_saved_points[ key ] = self.score;
					level.kbcoop_has_record[ key ] = true;
				}
			}
			valid_prev = true;
		}
		else if ( valid_prev )
		{
			kbcoop_loadout_clear( key, "state_" + ss );
			valid_prev = false;
		}
		wait 0.25;
	}
}

kbcoop_loadout_restore( key )
{
	snap = level.kbcoop_loadout_weapons[ key ];
	saved_perks = level.kbcoop_loadout_perks[ key ];
	rows = ( snap.size - 5 ) / 12;

	// 1. Perks first: Mule Kick must be active before the third primary is restored, and the stock give_perk path
	// updates the SP perk storage, HUD, Juggernog maxhealth (level.zombie_vars), Deadshot flag and Quick Revive lives.
	fresh_perks = self GetPerks();
	i = 0;
	while ( i < fresh_perks.size )
	{
		found = false;
		j = 0;
		while ( j < saved_perks.size )
		{
			if ( saved_perks[j] == fresh_perks[i] )
				found = true;
			j = j + 1;
		}
		if ( !found )
			self UnsetPerk( fresh_perks[i] );
		i = i + 1;
	}
	self.num_perks = 0;
	i = 0;
	while ( i < saved_perks.size )
	{
		if ( !self HasPerk( saved_perks[i] ) )
		{
			// Solo Quick Revive: the stock give_perk increments level.solo_lives_given and sets self.lives = 1.
			// The disconnected purchase already counted in level (session state), so restore the counter first:
			// the stock call then brings it back to the pre-disconnect value instead of granting an extra life.
			if ( saved_perks[i] == "specialty_quickrevive" && getplayers().size == 1
				&& IsDefined( level.solo_lives_given ) && level.solo_lives_given > 0 )
			{
				level.solo_lives_given = level.solo_lives_given - 1;
			}
			self maps\_zombiemode_perks::give_perk( saved_perks[i] );
		}
		i = i + 1;
	}

	// 2. Reconcile held guns against the fresh spawn. Remove extra fresh primaries first so the 2/3-primary limit in
	// _zombiemode::player_too_many_weapons_monitor is never exceeded while the saved list is added.
	fresh = self kbcoop_loadout_snapshot();
	frows = ( fresh.size - 5 ) / 12;
	i = 0;
	while ( i < frows )
	{
		base = i * 12;
		fname = fresh[base + 0];
		finv = fresh[base + 6];
		if ( finv == 0 && kbcoop_snap_find_inv( snap, fname, 0 ) < 0 )
			self TakeWeapon( fname );
		i = i + 1;
	}
	i = 0;
	while ( i < rows )
	{
		base = i * 12;
		name = snap[base + 0];
		inv = snap[base + 6];
		if ( inv == 0 || inv == 3 )
		{
			if ( !self HasWeapon( name ) )
				self GiveWeapon( name, snap[base + 1], snap[base + 2] );
		}
		i = i + 1;
	}

	// 3. Equipment/offhand: drop fresh offhand items not in the saved set, give saved ones and set the script-side
	// lethal/tactical/placeable/equipment identity plus exact clip/stock counts.
	i = 0;
	while ( i < frows )
	{
		base = i * 12;
		fname = fresh[base + 0];
		finv = fresh[base + 6];
		if ( finv == 1 && kbcoop_snap_find_inv( snap, fname, 1 ) < 0 )
			self TakeWeapon( fname );
		i = i + 1;
	}
	i = 0;
	while ( i < rows )
	{
		base = i * 12;
		name = snap[base + 0];
		inv = snap[base + 6];
		if ( inv == 1 )
		{
			if ( name == "zombie_cymbal_monkey" )
			{
				if ( !self HasWeapon( name ) )
					self maps\_zombiemode_weap_cymbal_monkey::player_give_cymbal_monkey();
				else
					self maps\_zombiemode_utility::set_player_tactical_grenade( name );
			}
			else
			{
				if ( !self HasWeapon( name ) )
					self GiveWeapon( name, snap[base + 1], snap[base + 2] );
				offs = snap[base + 8];
				if ( offs == 1 )
					self maps\_zombiemode_utility::set_player_lethal_grenade( name );
				else if ( offs == 2 )
					self maps\_zombiemode_utility::set_player_tactical_grenade( name );
				else if ( offs == 3 )
				{
					if ( maps\_zombiemode_utility::is_placeable_mine( name ) )
						self maps\_zombiemode_utility::set_player_placeable_mine( name );
					else if ( maps\_zombiemode_utility::is_equipment( name ) )
						self maps\_zombiemode_utility::set_player_equipment( name );
				}
			}
			if ( self HasWeapon( name ) )
			{
				self SetWeaponAmmoClip( name, snap[base + 3] );
				self SetWeaponAmmoStock( name, snap[base + 4] );
			}
		}
		i = i + 1;
	}

	// 4. Exact ammo (clip + reserve/alt-mode) on every restored primary/alt-mode row.
	i = 0;
	while ( i < rows )
	{
		base = i * 12;
		name = snap[base + 0];
		inv = snap[base + 6];
		if ( inv == 0 || inv == 3 )
		{
			if ( self HasWeapon( name ) )
			{
				self SetWeaponAmmoClip( name, snap[base + 3] );
				self SetWeaponAmmoStock( name, snap[base + 4] );
			}
		}
		i = i + 1;
	}

	// 5. Selected gun and selected offhand/class (offhand selection is a client usercmd round-trip).
	// Selecting an altmode directly is rejected by the client unless the base primary was just selected first
	// (cg_weapons.cpp CG_UpdateLastWeaponForAlt), so switch through altOwner from the snapshot row.
	saved_cur = snap[snap.size - 2];
	if ( saved_cur != "none" && self HasWeapon( saved_cur ) )
	{
		cur_inv = -1;
		cur_owner = "none";
		i = 0;
		while ( i < rows )
		{
			base = i * 12;
			if ( snap[base + 0] == saved_cur )
			{
				cur_inv = snap[base + 6];
				cur_owner = snap[base + 11];
			}
			i = i + 1;
		}
		if ( cur_inv == 3 && cur_owner != "none" && self HasWeapon( cur_owner ) )
		{
			self SwitchToWeapon( cur_owner );
			wait 0.3;
		}
		self SwitchToWeapon( saved_cur );
		wait 0.25;
	}
	saved_off = snap[snap.size - 5];
	if ( saved_off != "none" && self HasWeapon( saved_off ) )
		self SwitchToOffhand( saved_off );
	pc = snap[snap.size - 4];
	sc = snap[snap.size - 3];
	if ( pc == 0 )
	{
		w = kbcoop_snap_find_offc( snap, 1 );
		if ( w != "" && self HasWeapon( w ) )
			self SetOffHandPrimaryClass( w );
	}
	else if ( pc == 1 )
	{
		w = kbcoop_snap_find_offc( snap, 4 );
		if ( w != "" && self HasWeapon( w ) )
			self SetOffHandPrimaryClass( w );
	}
	if ( sc == 1 )
	{
		w = kbcoop_snap_find_offc( snap, 3 );
		if ( w != "" && self HasWeapon( w ) )
			self SetOffHandSecondaryClass( w );
	}
	else
	{
		w = kbcoop_snap_find_offc( snap, 2 );
		if ( w != "" && self HasWeapon( w ) )
			self SetOffHandSecondaryClass( w );
	}
	wait 0.3;
	kbcoop_loadout_log( "restore player=" + self.playername + " key=" + key + " "
		+ kbcoop_loadout_summary( snap, saved_perks ) );
}
