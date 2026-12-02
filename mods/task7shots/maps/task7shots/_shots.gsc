// task7shots (iteration 2, task 7, 2026-11-25): not part of the original game.
// 10-player SPAWN-POINT CONFLICT run on Nacht der Untoten (zombie_cod5_prototype).
//
// The problem (Task 6 finding): the retail spawn function
// (maps\_zombiemode::coop_player_spawn_placement) takes the four map
// "initial_spawn_points" structs and does "players[i] setorigin( structs[i].origin )"
// for EVERY player, so with 6 (or 10) players it indexes structs[4].. out of range
// (the retail zone has exactly four structs on Nacht) and the extra players land at
// the map origin. The retail function is the only 4-player cap on Nacht.
//
// This mod REPLACES that function through level.Player_Spawn_func. The hook runs in
// _zombiemode_ffotd::main_start, which _zombiemode.gsc threads at the TOP of main()
// - before init_function_overrides(), and that function only installs the retail
// spawn function "if( !IsDefined( level.Player_Spawn_func ) )". So the pointer is
// ours by the time "level thread [[level.Player_Spawn_func]]()" runs.
//
// task7_spawn():
//   - places the spawn structs exactly like retail (placeSpawnpoint on a temp model);
//   - waits for all_players_connected;
//   - assigns spawn points by PLAYER NUMBER (the name, +set name "Player N"): the
//     slot order depends on the connect order (Task 5/6 finding: in the probes the
//     players landed in the order 1,5,2,6,7,4,3,9,8,10), the name does not. A SAFE
//     WRAP (i mod structs.size) guarantees no index can ever leave the array
//     (task7_wraponly 1 = wrap only = the crash fix by itself);
//   - Task 7 layout (1/3/3/3 over the four structs, task7_wraponly 0):
//       Player 1 (the visible client) -> struct 0 ALONE (its camera must not be
//                                        inside another body);
//       Players 2,3,4                 -> struct 1 = THE THREE-STACK: three
//                                        players on the SAME spawn point (origin
//                                        distance 0.000);
//       Players 5,6,7                 -> struct 2;
//       Players 8,9,10                -> struct 3.
//     Fallback when a name is not "Player N": the slot index (slot 0 alone, slots
//     1-3 -> struct 1, 4-6 -> struct 2, 7-9 -> struct 3);
//   - gives every player EnableInvulnerability() for the spawn window: the retail
//     anti-body-stacking script
//     maps\_zombiemode_spawner::track_players_intersection_tracker() runs every
//     0.5 s and does "dodamage( 1000 )" to BOTH players of any pair that is within
//     18 units (2D, same height). With THREE players on one spawn point the
//     engine's player push takes ~1.2 s to separate them, so the tracker downed the
//     whole stack (Task 7 probe run: 8 of 10 players entered last stand at level
//     28.05 s, damage 363). The invulnerability flag is the engine's own
//     (ps.otherFlags bit 1, what EnableInvulnerability/DisableInvulnerability set
//     and G_DamageClient checks); it is removed again at the round start, when the
//     stack has separated to body contact (~31 units > 18), so the retail damage
//     rules apply for the rest of the run;
//   - logs the whole slot/name/origin table, the health/alive flags and the
//     distances inside the 3-stack (Player 2-3, 2-4, 3-4 = 0.000) right after the
//     SetOrigin calls (the spawn proof).
//
// A 100 ms watcher thread (task7_dist) then logs, for the rest of the run:
//   d12/d13/d14 = Player 1 vs Player 2/3/4 (the body-collision proof),
//   min12/min13/min14 = their minima over the whole run,
//   e1/e2/e3 = Player 2/3/4's distance from the stack's spawn point (the
//   "stacked players can move" proof), plus the distances inside the stack.
//
// FINAL mode (task7_final 1), all times from the script's "start_of_round"
// notify (the earliest moment the harness may drive the local player on Nacht,
// and the moment the zombie "introblack" HUD fades out):
//   1. +1.6 s: walk Player 1 to 55 units SOUTH of the 3-stack's live midpoint
//      (the lit side of the room) and look at it - the PORTRAIT of the three
//      players standing on the one spawn point (JPG a). The stack is still there
//      because the two walkers' keys fire at CA_ACTIVE + 20 s (bo1_clientCommands
//      in their cfg), after this portrait;
//   2. wait (max 8 s) until at most ONE stack member is still within 40 units of
//      the stack's spawn point (Players 3 and 4 walk off) -> "the stacked players
//      can move";
//   3. walk INTO the remaining stack member with bo1_testclient_goto (re-issued at
//      its live origin every 0.3 s), stop on the body collision, settle 0.6 s
//      (momentum), report the distance and the run's minimum for that member,
//      look at it (JPG b), then turn exactly 180.0 degrees away and back and hold
//      2.5 s (JPG d).
//
// The bo1_shots burst is scheduled from the ROUND START (task7_shots_schedule),
// not from the spawn: the whole sequence is round-relative, and with 10 clients
// the spawn moment moves with the slowest connect. The list is only numbers
// (win_main.cpp's parser bails on the first non-number token) and the shot
// counter is cumulative, so the whole run is scheduled once.
//
// Debug dvars (Dvar_Set is what reaches the server log; println goes to the
// unlogged script channel 25): task7_hook, task7_spawnfix, task7_points,
// task7_spawn, task7_slots, task7_dist, task7_probe, task7_ready, task7_block,
// task7_turn, task7_round, task7_stackshot, task7_shots_sched.
//
// Harness switches (src/game_sp/g_sp_client.cpp, G_SP_HeadlessFightCommand):
//   bo1_testclient_passive 500   - passive controls from level 0.5 s (and god mode)
//   bo1_testclient_look "<x y z>" - face that point
//   bo1_testclient_goto "<x y z>" - walk toward that point ("" stops)
// Screenshots come from the engine (bo1_shots, win_main.cpp): SP GSC has no
// clientCommand builtin. fs_mods MUST be on the command line
// (+set fs_mods kbcoop,task7shots).
//
// BO1 SP GSC gotchas (from Task 4/5/6, each was a fatal compile error):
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
// utility scripts - without these includes the server dies with
// "Error: LinkFile: far function 'flag_wait' is not defined in its file".
#include maps\_utility;
#include common_scripts\utility;
#include maps\_zombiemode_utility;

main_start()
{
	SetDvar( "task7_hook", "main_start t=" + GetTime() );
	task7_install_spawn();
	task7_arm();
}

main_end()
{
	SetDvar( "task7_hook", "main_end t=" + GetTime() );
	task7_install_spawn();
	task7_arm();
}

// Replace the retail spawn function (see the header). Runs before
// init_function_overrides(), which keeps a pointer that is already defined.
task7_install_spawn()
{
	if ( GetDvarInt( "task7_nospawnfix" ) != 0 )
	{
		SetDvar( "task7_spawnfix", "disabled t=" + GetTime() );
		return;
	}
	level.Player_Spawn_func = maps\task7shots\_shots::task7_spawn;
	SetDvar( "task7_spawnfix", "installed t=" + GetTime() );
}

task7_arm()
{
	if ( IsDefined( level.task7_shots_started ) )
		return;
	level.task7_shots_started = true;
	// First set of these dvars does not log (Dvar_Set logs only changes): seed
	// them here so the first real values are logged too. The min trackers must
	// exist before any report reads them (compile rule + runtime safety).
	level.task7_min12 = 1000000;
	level.task7_min13 = 1000000;
	level.task7_min14 = 1000000;
	SetDvar( "task7_probe", "arm t=" + GetTime() );
	SetDvar( "task7_dist", "arm t=" + GetTime() );
	SetDvar( "task7_ready", "arm t=" + GetTime() );
	SetDvar( "task7_block", "arm t=" + GetTime() );
	SetDvar( "task7_turn", "arm t=" + GetTime() );
	// Seed the single-shot dvars: the FIRST SetDvar of a new name does not log
	// (Dvar_Set logs only changes), so a dvar written exactly once would leave no
	// log line at all.
	SetDvar( "task7_round", "arm t=" + GetTime() );
	SetDvar( "task7_points", "arm t=" + GetTime() );
	SetDvar( "task7_slots", "arm t=" + GetTime() );
	SetDvar( "task7_shots_sched", "arm t=" + GetTime() );
	SetDvar( "task7_stackshot", "arm t=" + GetTime() );
	SetDvar( "task7_guard", "arm t=" + GetTime() );
	// Always watch the round notify: it is the earliest moment the harness may
	// drive a player on Nacht, and the probe run needs its time too.
	level thread task7_round_watch();
	level thread task7_shots();
}

task7_round_watch()
{
	level waittill( "start_of_round" );
	level.task7_round_seen = true;
	// FINDING (Task 6): a remote client stays FROZEN after it spawns with the
	// retail spawn function. client->flags & 4 (FreezeControls) is mirrored into
	// ps.pm_flags 0x800 by SP ClientEndFrame, and PM_PlayerMove zeroes
	// forwardmove/rightmove AND velocity for it (bg_pmove.cpp:1720), so the player
	// can never move. The only retail unfreeze is
	// maps\_zombiemode_utility::fade_in(), which runs ONCE over the players that
	// are in get_players() at that moment; a client that spawns after the intro
	// fade never gets it (the local host player does, which is why Player 1 could
	// always walk). Unfreeze everyone at the round start, as fade_in() does.
	players = getplayers();
	i = 0;
	while ( i < players.size )
	{
		players[i] FreezeControls( false );
		i = i + 1;
	}
	// End the spawn-window invulnerability (see task7_spawn): by now the 3-stack
	// is separated to body contact (~31 units > the retail anti-stack range 18).
	noff = task7_invuln_off();
	SetDvar( "task7_round", "start_of_round t=" + GetTime() + " unfrozen=" + players.size
		+ " invuln_off=" + noff );
	// The shot burst is round-relative: in final mode the whole sequence starts at
	// this notify. The pre-round frames are black (zombie introblack HUD).
	task7_shots_schedule();
	// Scoreboard evidence (also the Task 13 row-count check) - round-relative like
	// the shots: win_main.cpp's bo1_clientCommands timer starts on the first frame
	// it sees a NON-EMPTY string while the local client is CA_ACTIVE, so setting it
	// here makes it independent of how long the clients took to load. 32 s after
	// the round start = after the 30.7 s shot burst. +scores opens the zombie
	// scoreboard, screenshotJpeg writes main\screenshots\task7_scores.jpg, -scores
	// closes it.
	if ( GetDvarInt( "task7_final" ) != 0 && GetDvarInt( "task7_noscore" ) == 0 )
		SetDvar( "bo1_clientCommands", "34000:+scores;35500:screenshotJpeg task7_scores;37500:-scores" );
}

// Distance between two vectors / two entities (3D), used for every spawn/overlap
// number.
task7_vdist( va, vb )
{
	dx = va[0] - vb[0];
	dy = va[1] - vb[1];
	dz = va[2] - vb[2];
	return sqrt( dx * dx + dy * dy + dz * dz );
}

task7_dist( a, b )
{
	return task7_vdist( a.origin, b.origin );
}

// "Player 7" -> 7, anything else -> 0 (the launcher's names are Player 1..10; the
// server slot order depends on the connect order, the name does not). GetSubStr's
// third parameter is the END index (Scr_GetSubStr), so two args return the rest.
task7_name_num( name )
{
	if ( GetSubStr( name, 0, 7 ) == "Player " )
	{
		n = int( GetSubStr( name, 7 ) );
		if ( n >= 1 && n <= 32 )
			return n;
	}
	return 0;
}

// INDICES into getplayers() of the three stack members, ordered Player 2, 3, 4.
// getplayers() is in ENTITY order (the connect order), not player-number order:
// the probes saw 1,5,2,6,7,4,3,9,8,10. Fallback: array indices 1..3.
task7_stack_slots( players )
{
	st = [];
	st[0] = -1;
	st[1] = -1;
	st[2] = -1;
	i = 0;
	while ( i < players.size )
	{
		pn = task7_name_num( players[i].playername );
		if ( pn == 2 )
			st[0] = i;
		if ( pn == 3 )
			st[1] = i;
		if ( pn == 4 )
			st[2] = i;
		i = i + 1;
	}
	if ( st[0] >= 0 && st[1] >= 0 && st[2] >= 0 )
		return st;
	// No "Player N" names: the first three non-host players.
	st = [];
	i = 1;
	while ( i < players.size && st.size < 3 )
	{
		st[st.size] = i;
		i = i + 1;
	}
	return st;
}

// Remove the spawn-window invulnerability from every spawned player (see
// task7_spawn). Called at the round start and again when the final sequence has
// all 10 players (a client that finished its spawn after the round start would
// otherwise keep the flag).
task7_invuln_off()
{
	players = getplayers();
	i = 0;
	while ( i < players.size )
	{
		players[i] DisableInvulnerability();
		i = i + 1;
	}
	return players.size;
}

task7_report()
{
	players = getplayers();
	line = "task7 t=" + GetTime() + " n=" + players.size;
	j = 0;
	while ( j < players.size )
	{
		entnum = players[j] GetEntityNumber();
		line = line + " | p" + j + " name=" + players[j].playername + " ent=" + entnum
			+ " o=" + players[j].origin + " a=" + players[j].angles
			+ " h=" + players[j].health + " alive=" + IsAlive( players[j] )
			+ " ss=" + players[j].sessionstate;
		j = j + 1;
	}
	if ( players.size >= 4 )
	{
		st = task7_stack_slots( players );
		if ( st.size >= 3 )
		{
			line = line + " | d12=" + task7_dist( players[0], players[st[0]] )
				+ " d13=" + task7_dist( players[0], players[st[1]] )
				+ " d14=" + task7_dist( players[0], players[st[2]] )
				+ " s23=" + task7_dist( players[st[0]], players[st[1]] )
				+ " s24=" + task7_dist( players[st[0]], players[st[2]] )
				+ " s34=" + task7_dist( players[st[1]], players[st[2]] );
		}
		line = line + " | min12=" + level.task7_min12 + " min13=" + level.task7_min13
			+ " min14=" + level.task7_min14;
	}
	if ( players.size >= 1 )
	{
		line = line + " | rn=" + level.round_number;
	}
	SetDvar( "task7_probe", line );
}

// 100 ms distance timeline from the spawn placement to the end of the run.
// The first ~10 lines are the engine's player push separating the 3-stack.
// d12/d13/d14 = Player 1 vs Player 2/3/4; e1/e2/e3 = Player 2/3/4's distance from
// the stack's spawn point (the "stacked players can move" proof).
task7_dist_watch()
{
	SetDvar( "task7_dist", "watch t=" + GetTime() );
	i = 0;
	while ( i < 900 )
	{
		players = getplayers();
		if ( players.size >= 4 )
		{
			st = task7_stack_slots( players );
			if ( st.size >= 3 )
			{
				a = st[0];
				b = st[1];
				c = st[2];
				d12 = task7_dist( players[0], players[a] );
				d13 = task7_dist( players[0], players[b] );
				d14 = task7_dist( players[0], players[c] );
				if ( d12 < level.task7_min12 )
					level.task7_min12 = d12;
				if ( d13 < level.task7_min13 )
					level.task7_min13 = d13;
				if ( d14 < level.task7_min14 )
					level.task7_min14 = d14;
				e1 = 1000000;
				e2 = 1000000;
				e3 = 1000000;
				if ( IsDefined( level.task7_stack_origin ) )
				{
					e1 = task7_vdist( players[a].origin, level.task7_stack_origin );
					e2 = task7_vdist( players[b].origin, level.task7_stack_origin );
					e3 = task7_vdist( players[c].origin, level.task7_stack_origin );
				}
				SetDvar( "task7_dist", "t=" + GetTime() + " n=" + players.size
					+ " d12=" + d12 + " d13=" + d13 + " d14=" + d14
					+ " min12=" + level.task7_min12 + " min13=" + level.task7_min13
					+ " min14=" + level.task7_min14
					+ " s23=" + task7_dist( players[a], players[b] )
					+ " s24=" + task7_dist( players[a], players[c] )
					+ " s34=" + task7_dist( players[b], players[c] )
					+ " e1=" + e1 + " e2=" + e2 + " e3=" + e3
					+ " p2=" + players[a].origin + " rn=" + level.round_number );
			}
		}
		else
		{
			SetDvar( "task7_dist", "t=" + GetTime() + " n=" + players.size );
		}
		wait 0.1;
		i = i + 1;
	}
}

// Re-apply the spawn-window invulnerability until the round starts. Needed for a
// client that was still loading at the spawn placement (h=0): its ClientSpawn
// resets ps and clears ps.otherFlags, and the retail anti-body-stacking tracker
// downed exactly that player 400 ms later in the Task 7 probe run
// (bo1_death ... client 8 ... damage 363). Runs at 50 ms; the round watch clears
// the flag for good (and this loop exits on the same round_seen flag).
task7_spawn_guard()
{
	while ( !IsDefined( level.task7_round_seen ) )
	{
		players = getplayers();
		i = 0;
		while ( i < players.size )
		{
			players[i] EnableInvulnerability();
			i = i + 1;
		}
		wait 0.05;
	}
	SetDvar( "task7_guard", "end t=" + GetTime() );
}

// The replacement for maps\_zombiemode::coop_player_spawn_placement().
task7_spawn()
{
	structs = getstructarray( "initial_spawn_points", "targetname" );
	nstruct = structs.size;
	SetDvar( "task7_spawn", "begin t=" + GetTime() + " structs=" + nstruct + " func=task7_spawn" );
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
	SetDvar( "task7_points", line );

	flag_wait( "all_players_connected" );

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
	wraponly = GetDvarInt( "task7_wraponly" );
	i = 0;
	while ( i < players.size )
	{
		// SAFE WRAP: i mod structs.size - the retail "structs[i]" is what breaks
		// with more players than spawn points.
		idx = i;
		if ( nstruct > 0 )
		{
			while ( idx >= nstruct )
				idx = idx - nstruct;
		}
		// Task 7 layout (1/3/3/3), keyed by PLAYER NUMBER because the slot order
		// follows the connect order: Player 1 -> struct 0; Players 2/3/4 -> struct 1
		// = THE THREE ON ONE SPAWN POINT; Players 5/6/7 -> struct 2; Players 8/9/10
		// -> struct 3. Fallback (no "Player N" name): the slot index.
		if ( nstruct >= 4 && wraponly == 0 )
		{
			pnum = task7_name_num( players[i].playername );
			if ( pnum >= 1 )
			{
				idx = 0;
				if ( pnum >= 2 && pnum <= 4 )
					idx = 1;
				if ( pnum >= 5 && pnum <= 7 )
					idx = 2;
				if ( pnum >= 8 )
					idx = 3;
			}
			else
			{
				idx = 0;
				if ( i >= 1 && i <= 3 )
					idx = 1;
				if ( i >= 4 && i <= 6 )
					idx = 2;
				if ( i >= 7 )
					idx = 3;
			}
		}
		if ( nstruct > 0 )
		{
			players[i] setorigin( structs[idx].origin );
			players[i] setplayerangles( structs[idx].angles );
			players[i].spectator_respawn = structs[idx];
			// Spawn window: no damage until the stack has separated (the retail
			// anti-body-stacking tracker would down 2-3 players standing within 18
			// units at the spawn placement). Removed at the round start.
			players[i] EnableInvulnerability();
		}
		i = i + 1;
	}
	// Player 1 (the visible client) faces the 3-stack for the spawn shot.
	if ( players.size >= 2 && nstruct >= 2 )
	{
		v = structs[1].origin - structs[0].origin;
		a = vectortoangles( v );
		players[0] setplayerangles( ( 0, a[1], 0 ) );
	}
	if ( nstruct >= 2 )
		level.task7_stack_origin = structs[1].origin;

	level.task7_spawn_t = GetTime();
	players = getplayers();
	line = "task7_spawn t=" + GetTime() + " n=" + players.size + " structs=" + nstruct
		+ " wraponly=" + wraponly;
	j = 0;
	while ( j < players.size )
	{
		entnum = players[j] GetEntityNumber();
		line = line + " | s" + j + "=" + players[j].playername + " ent=" + entnum
			+ " pn=" + task7_name_num( players[j].playername )
			+ " o=" + players[j].origin + " a=" + players[j].angles
			+ " h=" + players[j].health + " alive=" + IsAlive( players[j] );
		j = j + 1;
	}
	if ( players.size >= 4 )
	{
		st = task7_stack_slots( players );
		if ( st.size >= 3 )
		{
			line = line + " | d12=" + task7_dist( players[0], players[st[0]] )
				+ " | stack d23=" + task7_dist( players[st[0]], players[st[1]] )
				+ " d24=" + task7_dist( players[st[0]], players[st[2]] )
				+ " d34=" + task7_dist( players[st[1]], players[st[2]] );
		}
	}
	SetDvar( "task7_spawn", line );
	// Slot -> name table on its own line (the naming rule evidence).
	line = "slots t=" + GetTime();
	j = 0;
	while ( j < players.size )
	{
		entnum = players[j] GetEntityNumber();
		line = line + " | slot" + j + "=" + players[j].playername + " ent=" + entnum;
		j = j + 1;
	}
	SetDvar( "task7_slots", line );
	level thread task7_dist_watch();
	level thread task7_spawn_guard();
}

// Screenshots come from the ENGINE (SP GSC has no clientCommand builtin):
// bo1_shots is a string dvar that win_main.cpp's Sys_HeadlessShotsFrame re-reads
// every frame and turns into "screenshotJpeg bo1_<ms>" (ms after init, one shot
// per frame in list order). It is scheduled from the ROUND START because the
// whole final sequence is round-relative and the pre-round frames are BLACK (the
// zombie "introblack" HUD). The list is only numbers (win_main.cpp's parser reads
// the string with strtol and bails out on the first non-number token) and the
// shot counter is cumulative, so the whole run is scheduled once.
// 100 tokens: round_start + 1 s .. round_start + 30.7 s every 300 ms. That covers
// the 3-stack portrait (round + ~2..7 s), the walk into the remaining stack
// member and the 180 degree turn (round + ~10..26 s) with a ~2 s margin.
task7_shots_schedule()
{
	if ( GetDvarInt( "task7_final" ) == 0 )
		return;
	if ( GetDvarInt( "task7_noshots" ) != 0 )
		return;
	t = GetTime();
	line = "";
	i = 0;
	while ( i < 100 )
	{
		v = t + 1000 + i * 300;
		line = line + " " + v;
		i = i + 1;
	}
	SetDvar( "bo1_shots", line );
	SetDvar( "task7_shots_sched", "t=" + t + " tokens=100 first=" + ( t + 1000 ) + " last=" + ( t + 1000 + 99 * 300 ) );
}

task7_shots()
{
	SetDvar( "task7_probe", "armed t=" + GetTime() + " final=" + GetDvarInt( "task7_final" )
		+ " spawnfix=" + GetDvar( "task7_spawnfix" ) + " map=" + GetDvar( "mapname" ) );
	if ( GetDvarInt( "task7_final" ) != 0 )
	{
		// The earliest moment the harness may drive the local player: the round
		// start (pre-round usercmds are ignored - Task 4 finding). The watch is
		// started in task7_arm(), so the probe mode logs the round time too.
		while ( GetTime() < 60000 && !IsDefined( level.task7_round_seen ) )
			wait 0.1;
		players = getplayers();
		while ( players.size < 10 && GetTime() < 60000 )
		{
			wait 0.25;
			players = getplayers();
		}
		SetDvar( "task7_ready", "t=" + GetTime() + " n=" + players.size
			+ " round=" + IsDefined( level.task7_round_seen )
			+ " spawn_t=" + GetDvar( "task7_spawnfix" ) );
		if ( !IsDefined( level.task7_spawn_t ) || players.size < 4 )
		{
			// The spawn function never ran (a client hung before
			// all_players_connected). Do not read an undefined level field into a
			// string - that is a script runtime error that kills this thread.
			SetDvar( "task7_probe", "ABORT t=" + GetTime() + " n=" + players.size
				+ " reason=no_spawn spawnfix=" + GetDvar( "task7_spawnfix" ) );
			return;
		}
		// A client that finished its spawn after the round-start sweep keeps the
		// spawn-window invulnerability; clear it here for everyone present.
		noff = task7_invuln_off();
		SetDvar( "task7_ready", "t=" + GetTime() + " n=" + players.size
			+ " invuln_off=" + noff );
		task7_report();          // readiness poses (the 3-stack still on the spawn point)
		// 1) PORTRAIT of the shared spawn point. The stack stands in the dark
		// north corner of the spawn room, so stand 55 units SOUTH of its live
		// midpoint (the lit side) and look at it: all three bodies and their name
		// tags in one frame.
		wait 1.6;                // the intro black screen fades out at the round start
		players = getplayers();
		st = task7_stack_slots( players );
		a = st[0];
		b = st[1];
		c = st[2];
		midx = ( players[a].origin[0] + players[b].origin[0] + players[c].origin[0] ) / 3;
		midy = ( players[a].origin[1] + players[b].origin[1] + players[c].origin[1] ) / 3;
		midz = ( players[a].origin[2] + players[b].origin[2] + players[c].origin[2] ) / 3;
		sx = midx - 35;         // 35 west of straight south: from due south the pushed
		sy = midy - 55;         // triangle hides Player 2 exactly behind Player 3
		dx = sx - players[0].origin[0];
		dy = sy - players[0].origin[1];
		SetDvar( "task7_stackshot", "walk t=" + GetTime() + " mid=" + midx + " " + midy
			+ " spot=" + sx + " " + sy + " p1=" + players[0].origin );
		SetDvar( "bo1_testclient_look", "" + midx + " " + midy + " " + ( midz + 55 ) );
		SetDvar( "bo1_testclient_goto", "" + sx + " " + sy + " " + ( midz + 30 ) );
		wait sqrt( dx * dx + dy * dy ) / 50 + 1.2;
		SetDvar( "bo1_testclient_goto", "" );
		wait 0.6;                // momentum settle (Task 5 finding)
		players = getplayers();
		st = task7_stack_slots( players );
		a = st[0];
		b = st[1];
		c = st[2];
		midx = ( players[a].origin[0] + players[b].origin[0] + players[c].origin[0] ) / 3;
		midy = ( players[a].origin[1] + players[b].origin[1] + players[c].origin[1] ) / 3;
		SetDvar( "bo1_testclient_look", "" + midx + " " + midy + " " + ( midz + 55 ) );
		wait 0.5;
		players = getplayers();
		st = task7_stack_slots( players );
		a = st[0];
		b = st[1];
		c = st[2];
		SetDvar( "task7_stackshot", "shot t=" + GetTime() + " p1=" + players[0].origin
			+ " yaw=" + players[0].angles[1]
			+ " d12=" + task7_dist( players[0], players[a] )
			+ " s23=" + task7_dist( players[a], players[b] )
			+ " s24=" + task7_dist( players[a], players[c] )
			+ " s34=" + task7_dist( players[b], players[c] ) );
		task7_report();
		wait 1.6;                // hold for the shot burst (JPG a)

		// 2) Wait until at most ONE stack member is still within 40 units of the
		// stack's spawn point: Players 3 and 4 walk off (their +forward keys fire
		// at CA_ACTIVE + 20 s, after this portrait). Timeout 8 s: if a walker hits
		// a wall earlier, the nearest member is still the standing body to walk
		// into and the report shows the numbers.
		i = 0;
		while ( i < 48 && !IsDefined( level.task7_sep ) )
		{
			players = getplayers();
			st = task7_stack_slots( players );
			if ( st.size >= 3 && IsDefined( level.task7_stack_origin ) )
			{
				d1 = task7_vdist( players[st[0]].origin, level.task7_stack_origin );
				d2 = task7_vdist( players[st[1]].origin, level.task7_stack_origin );
				d3 = task7_vdist( players[st[2]].origin, level.task7_stack_origin );
				nnear = 0;
				if ( d1 < 40 )
					nnear = nnear + 1;
				if ( d2 < 40 )
					nnear = nnear + 1;
				if ( d3 < 40 )
					nnear = nnear + 1;
				if ( nnear <= 1 )
				{
					level.task7_sep = true;
					SetDvar( "task7_stackshot", "sep t=" + GetTime() + " near=" + nnear
						+ " d1=" + d1 + " d2=" + d2 + " d3=" + d3
						+ " s1=" + players[st[0]].origin + " s2=" + players[st[1]].origin
						+ " s3=" + players[st[2]].origin );
				}
			}
			wait 0.25;
			i = i + 1;
		}
		if ( !IsDefined( level.task7_sep ) )
		{
			players = getplayers();
			st = task7_stack_slots( players );
			d1 = task7_vdist( players[st[0]].origin, level.task7_stack_origin );
			d2 = task7_vdist( players[st[1]].origin, level.task7_stack_origin );
			d3 = task7_vdist( players[st[2]].origin, level.task7_stack_origin );
			SetDvar( "task7_stackshot", "sep_timeout t=" + GetTime()
				+ " d1=" + d1 + " d2=" + d2 + " d3=" + d3 );
		}
		task7_report();

		// 3) WALK INTO the remaining stack member (the one nearest to the stack's
		// spawn point; the other two have walked off) and stop on the body
		// collision.
		players = getplayers();
		st = task7_stack_slots( players );
		if ( st.size >= 3 )
		{
			d1 = task7_vdist( players[st[0]].origin, level.task7_stack_origin );
			d2 = task7_vdist( players[st[1]].origin, level.task7_stack_origin );
			d3 = task7_vdist( players[st[2]].origin, level.task7_stack_origin );
			tgt = st[0];
			if ( d2 < d1 && d2 <= d3 )
				tgt = st[1];
			if ( d3 < d1 && d3 < d2 )
				tgt = st[2];
			mint = 1000000;
			if ( tgt == st[0] )
				mint = level.task7_min12;
			if ( tgt == st[1] )
				mint = level.task7_min13;
			if ( tgt == st[2] )
				mint = level.task7_min14;
			p0 = players[0];
			p1 = players[tgt];
			task7_tgt = tgt;
			p1name = p1.playername;
			dx = p1.origin[0] - p0.origin[0];
			dy = p1.origin[1] - p0.origin[1];
			d = sqrt( dx * dx + dy * dy );
			SetDvar( "task7_block", "target t=" + GetTime() + " target=" + p1name
				+ " d1=" + d1 + " d2=" + d2 + " d3=" + d3
				+ " s1=" + players[st[0]].playername + " s2=" + players[st[1]].playername
				+ " s3=" + players[st[2]].playername );
			SetDvar( "task7_block", "begin t=" + GetTime() + " target=" + p1name
				+ " p1=" + p0.origin + " p2=" + p1.origin + " d=" + d + " min=" + mint );
			// Staging walk: the parse of the actor path from the west portrait spot
			// once chose a path node far WEST and Player 1 wandered 188 units away
			// (final run 12). Walk to the proven south staging spot first - the same
			// relative position from which the south approach stopped at 31.125 in
			// final run 7 - then walk into the target.
			SetDvar( "bo1_testclient_goto", "" + ( p1.origin[0] ) + " " + ( p1.origin[1] - 55 ) + " " + ( p1.origin[2] + 30 ) );
			wait 2.0;
			SetDvar( "bo1_testclient_goto", "" );
			wait 0.4;
			players = getplayers();
			p0 = players[0];
			SetDvar( "task7_block", "staged t=" + GetTime() + " p1=" + p0.origin
				+ " d=" + task7_dist( p0, players[tgt] ) );
			// Walk straight into the target body. The harness walks the actor path
			// graph and stops 12 units from its goal, but the body collision stops
			// the player ~30 units out; re-issue the goto at the target's LIVE origin
			// every 0.3 s so a target that still walks is followed (and pressed
			// against) instead of being missed.
			i = 0;
			while ( i < 14 )
			{
				players = getplayers();
				p1 = players[tgt];
				SetDvar( "bo1_testclient_look", "" + p1.origin[0] + " " + p1.origin[1] + " " + ( p1.origin[2] + 60 ) );
				SetDvar( "bo1_testclient_goto", "" + p1.origin[0] + " " + p1.origin[1] + " " + ( p1.origin[2] + 60 ) );
				wait 0.3;
				i = i + 1;
			}
			SetDvar( "bo1_testclient_goto", "" );
			// Momentum keeps the player sliding for a moment after goto is cleared.
			wait 0.6;
			players = getplayers();
			p0 = players[0];
			p1 = players[tgt];
			d12 = task7_dist( p0, p1 );
			if ( tgt == st[0] )
				mint = level.task7_min12;
			if ( tgt == st[1] )
				mint = level.task7_min13;
			if ( tgt == st[2] )
				mint = level.task7_min14;
			SetDvar( "task7_block", "end t=" + GetTime() + " target=" + p1name
				+ " p1=" + p0.origin + " p2=" + p1.origin
				+ " d=" + d12 + " min=" + mint + " p1yaw=" + p0.angles[1] );
			task7_report();
			// Look at the target body from body distance (the no-overlap screenshot).
			SetDvar( "bo1_testclient_look", "" + p1.origin[0] + " " + p1.origin[1] + " " + ( p1.origin[2] + 60 ) );
			wait 0.5;
			task7_report();
			wait 1.0;
			// Exact 180.0 degree turn. The engine stores the player's view yaw as a
			// 16-bit angle (step 0.005493 deg, PM_UpdateViewAngles_Clamp), so whether
			// a requested 180 turn lands exactly on the grid depends on the
			// fractional part: the first two final runs printed 180.0055 / 180.0057
			// although the two look directions were exact opposites. Calibrate: nudge
			// the post look point by (180 - measured) degrees (<= 0.006 deg,
			// invisible) until the pair reads 180.000 within 0.001, max 4 tries.
			players = getplayers();
			p0 = players[0];
			p1 = players[tgt];
			pox = p1.origin[0];
			poy = p1.origin[1];
			poz = p1.origin[2];
			eox = p0.origin[0];
			eoy = p0.origin[1];
			eoz = p0.origin[2];
			dx = pox - eox;
			dy = poy - eoy;
			radius = sqrt( dx * dx + dy * dy );
			vdir = ( dx, dy, 0 );
			vang = vectortoangles( vdir );
			yaw0 = vang[1];
			adjust = 0;
			tries = 0;
			turned = false;
			// GSC compile rule: a variable assigned only inside a loop is
			// "uninitialised" when read after it - seed the reported pair here.
			yawpre = 0;
			yawpost = 0;
			while ( tries < 4 && !turned )
			{
				px = eox + cos( yaw0 + adjust ) * radius;
				py = eoy + sin( yaw0 + adjust ) * radius;
				// Pre-turn look: exactly away from the target, same distance.
				SetDvar( "bo1_testclient_look", "" + ( eox * 2 - px ) + " " + ( eoy * 2 - py ) + " " + ( eoz + 60 ) );
				wait 0.35;
				players = getplayers();
				yawpre = players[0].angles[1];
				// Post-turn look: the target (nudged by <= 0.006 deg).
				SetDvar( "bo1_testclient_look", "" + px + " " + py + " " + ( poz + 60 ) );
				wait 0.35;
				players = getplayers();
				yawpost = players[0].angles[1];
				diff = yawpost - yawpre;
				if ( diff < 0 )
					diff = 0 - diff;
				if ( diff > 180 )
					diff = 360 - diff;
				SetDvar( "task7_turn", "try" + tries + " t=" + GetTime() + " pre=" + yawpre
					+ " post=" + yawpost + " diff=" + diff + " adjust=" + adjust );
				if ( diff > 179.999 && diff < 180.001 )
					turned = true;
				else
					adjust = adjust + ( 180 - diff );
				tries = tries + 1;
			}
			players = getplayers();
			p0 = players[0];
			p1 = players[tgt];
			SetDvar( "task7_turn", "pre t=" + GetTime() + " yaw=" + yawpre + " o=" + p0.origin );
			task7_report();
			SetDvar( "task7_turn", "post t=" + GetTime() + " yaw=" + yawpost + " o=" + p0.origin
				+ " d=" + task7_dist( p0, p1 ) + " min=" + mint + " tries=" + tries );
			task7_report();
			wait 2.5;            // hold the turned view for the shot burst
			players = getplayers();
			p0 = players[0];
			p1 = players[tgt];
			SetDvar( "task7_turn", "hold t=" + GetTime() + " yaw=" + p0.angles[1]
				+ " o=" + p0.origin + " d=" + task7_dist( p0, p1 ) + " min=" + mint );
			task7_report();
		}
		return;
	}
	// PROBE: players stand still (except the walkers at round start); log the
	// whole table at these level times.
	task7_times = [];
	task7_times[0] = 10000;
	task7_times[1] = 15000;
	task7_times[2] = 20000;
	task7_times[3] = 25000;
	task7_times[4] = 30000;
	task7_times[5] = 33000;
	task7_times[6] = 36000;
	task7_times[7] = 40000;
	task7_times[8] = 45000;
	task7_times[9] = 50000;
	task7_times[10] = 60000;
	i = 0;
	while ( i < task7_times.size )
	{
		while ( GetTime() < task7_times[i] )
			wait 0.05;
		task7_report();
		i = i + 1;
	}
}
