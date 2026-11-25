// task6shots (iteration 2, task 6, 2026-11-25): not part of the original game.
// 6-player SPAWN-POINT CONFLICT run on Nacht der Untoten (zombie_cod5_prototype).
//
// The problem: the retail spawn function (maps\_zombiemode::coop_player_spawn_placement)
// takes the four map "initial_spawn_points" structs and does
// "players[i] setorigin( structs[i].origin )" for EVERY player, so with 6 (or 10)
// players it indexes structs[4] / structs[5] out of range (the retail zone has
// exactly four structs on Nacht) and the extra players land at the map origin.
//
// This mod REPLACES that function through level.Player_Spawn_func. The hook runs in
// _zombiemode_ffotd::main_start, which _zombiemode.gsc threads at the TOP of main()
// - before init_function_overrides(), and that function only installs the retail
// spawn function "if( !IsDefined( level.Player_Spawn_func ) )". So the pointer is
// ours by the time "level thread [[level.Player_Spawn_func]]()" runs.
//
// task6_spawn():
//   - places the spawn structs exactly like retail (placeSpawnpoint on a temp model);
//   - waits for all_players_connected;
//   - assigns spawn points by player index with a SAFE WRAP (i mod structs.size),
//     so no index can ever leave the array (task6_wraponly 1 = wrap only = the
//     crash fix by itself);
//   - default layout (task6_wraponly 0) puts Player 2 (slot 1) and Player 3 (slot 2)
//     on THE SAME spawn point (struct 1), Player 4/5 on structs 2/3 and Player 6 on
//     struct 2 (second stacked pair); Player 1 is turned to look at the stacked pair;
//   - logs the whole slot/name/origin table plus the P1-P2 / P2-P3 / P1-P3 distances
//     right after the SetOrigin calls (the spawn proof).
//
// A 100 ms watcher thread (task6_dist) then logs the P1-P2 and P2-P3 distances for
// the rest of the run: it proves (a) the stacked pair starts at distance 0 and
// (b) the minimum P1-P2 distance during the walk-into-Player-2 phase (~30+ units,
// never 0) - players cannot enter each other's bodies after spawning.
//
// FINAL mode (task6_final 1), all times from the script's "start_of_round"
// notify (the earliest moment the harness may drive the local player on Nacht,
// and the moment the zombie "introblack" HUD fades out):
//   1. +1.6 s: walk Player 1 to 55 units SOUTH of the shared spawn point (the lit
//      side of the room) and look at it - the PORTRAIT of both players standing on
//      the one spawn point (JPG a). The pair is still there because the walkers'
//      keys fire at CA_ACTIVE + 17 s (bo1_clientCommands in the client's cfg);
//   2. wait (max 10 s) until one pair member has walked >60 units off the spawn
//      point -> "the stacked player can move";
//   3. walk INTO the other (standing) pair member with bo1_testclient_goto
//      (re-issued at its live origin every 0.3 s), stop on the body collision,
//      settle 0.6 s (momentum), report the distance and the run's minimum, look at
//      it (JPG b), then turn exactly 180.0 degrees away and back and hold 2.5 s.
//
// NOTE the screenshots: the frames before the round start are BLACK (the zombie
// introblack HUD), so the whole shot schedule starts after the spawn and reaches
// into the round (task6_shots_schedule). Keys cannot be pressed from the process
// command line at all (Com_ParseCommandLine strips the '+'); they come from
// bo1_clientCommands in the client's cfg.
//
// Debug dvars (Dvar_Set is what reaches the server log; println goes to the
// unlogged script channel 25): task6_hook, task6_spawnfix, task6_points,
// task6_spawn, task6_slots, task6_dist, task6_probe, task6_ready, task6_block,
// task6_turn, task6_round.
//
// Harness switches (src/game_sp/g_sp_client.cpp, G_SP_HeadlessFightCommand):
//   bo1_testclient_passive 500   - passive controls from level 0.5 s (and god mode)
//   bo1_testclient_look "<x y z>" - face that point
//   bo1_testclient_goto "<x y z>" - walk toward that point ("" stops)
// Screenshots come from the engine (bo1_shots, win_main.cpp): SP GSC has no
// clientCommand builtin. fs_mods MUST be on the command line
// (+set fs_mods kbcoop,task6shots).
//
// BO1 SP GSC gotchas (from Task 4/5, each was a fatal compile error):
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
// "Error: LinkFile: far function 'flag_wait' is not defined in its file" and
// "Server script compile error unknown function" (first Task 6 probe run).
#include maps\_utility;
#include common_scripts\utility;
#include maps\_zombiemode_utility;

main_start()
{
	SetDvar( "task6_hook", "main_start t=" + GetTime() );
	task6_install_spawn();
	task6_arm();
}

main_end()
{
	SetDvar( "task6_hook", "main_end t=" + GetTime() );
	task6_install_spawn();
	task6_arm();
}

// Replace the retail spawn function (see the header). Runs before
// init_function_overrides(), which keeps a pointer that is already defined.
task6_install_spawn()
{
	if ( GetDvarInt( "task6_nospawnfix" ) != 0 )
	{
		SetDvar( "task6_spawnfix", "disabled t=" + GetTime() );
		return;
	}
	level.Player_Spawn_func = maps\task6shots\_shots::task6_spawn;
	SetDvar( "task6_spawnfix", "installed t=" + GetTime() );
}

task6_arm()
{
	if ( IsDefined( level.task6_shots_started ) )
		return;
	level.task6_shots_started = true;
	// First set of these dvars does not log (Dvar_Set logs only changes): seed
	// them here so the first real values are logged too. The min trackers must
	// exist before any report reads them (compile rule + runtime safety).
	level.task6_min12 = 1000000;
	level.task6_min23 = 1000000;
	SetDvar( "task6_probe", "arm t=" + GetTime() );
	SetDvar( "task6_dist", "arm t=" + GetTime() );
	SetDvar( "task6_ready", "arm t=" + GetTime() );
	SetDvar( "task6_block", "arm t=" + GetTime() );
	SetDvar( "task6_turn", "arm t=" + GetTime() );
	// Seed the single-shot dvars: the FIRST SetDvar of a new name does not log
	// (Dvar_Set logs only changes), so a dvar written exactly once would leave no
	// log line at all.
	SetDvar( "task6_round", "arm t=" + GetTime() );
	SetDvar( "task6_points", "arm t=" + GetTime() );
	SetDvar( "task6_slots", "arm t=" + GetTime() );
	SetDvar( "task6_shots_sched", "arm t=" + GetTime() );
	// Always watch the round notify: it is the earliest moment the harness may
	// drive a player on Nacht, and the probe run needs its time too.
	level thread task6_round_watch();
	level thread task6_shots();
}

task6_round_watch()
{
	level waittill( "start_of_round" );
	level.task6_round_seen = true;
	// FINDING: a remote client stays FROZEN after it spawns with the retail spawn
	// function. client->flags & 4 (FreezeControls) is mirrored into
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
	SetDvar( "task6_round", "start_of_round t=" + GetTime() + " unfrozen=" + players.size );
}

// Distance between two vectors / two entities (3D), used for every spawn/overlap
// number.
task6_vdist( va, vb )
{
	dx = va[0] - vb[0];
	dy = va[1] - vb[1];
	dz = va[2] - vb[2];
	return sqrt( dx * dx + dy * dy + dz * dz );
}

task6_dist( a, b )
{
	return task6_vdist( a.origin, b.origin );
}

task6_report()
{
	players = getplayers();
	line = "task6 t=" + GetTime() + " n=" + players.size;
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
	if ( players.size >= 3 )
	{
		line = line + " | d12=" + task6_dist( players[0], players[1] )
			+ " d23=" + task6_dist( players[1], players[2] )
			+ " min12=" + level.task6_min12 + " min23=" + level.task6_min23;
	}
	if ( players.size >= 1 )
	{
		line = line + " | rn=" + level.round_number;
	}
	SetDvar( "task6_probe", line );
}

// 100 ms distance timeline from the spawn placement to the end of the run.
// d23 = the stacked pair (starts at 0), d12 = the walking player vs the stander.
task6_dist_watch()
{
	SetDvar( "task6_dist", "watch t=" + GetTime() );
	i = 0;
	while ( i < 900 )
	{
		players = getplayers();
		if ( players.size >= 3 )
		{
			d12 = task6_dist( players[0], players[1] );
			d23 = task6_dist( players[1], players[2] );
			if ( d12 < level.task6_min12 )
				level.task6_min12 = d12;
			if ( d23 < level.task6_min23 )
				level.task6_min23 = d23;
			SetDvar( "task6_dist", "t=" + GetTime() + " n=" + players.size
				+ " d12=" + d12 + " d23=" + d23
				+ " min12=" + level.task6_min12 + " min23=" + level.task6_min23
				+ " p3=" + players[2].origin + " z1=" + players[0].origin[2]
				+ " ss0=" + players[0].sessionstate + " rn=" + level.round_number );
		}
		else
		{
			SetDvar( "task6_dist", "t=" + GetTime() + " n=" + players.size );
		}
		wait 0.1;
		i = i + 1;
	}
}

// The replacement for maps\_zombiemode::coop_player_spawn_placement().
task6_spawn()
{
	structs = getstructarray( "initial_spawn_points", "targetname" );
	nstruct = structs.size;
	SetDvar( "task6_spawn", "begin t=" + GetTime() + " structs=" + nstruct + " func=task6_spawn" );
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
	SetDvar( "task6_points", line );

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
	wraponly = GetDvarInt( "task6_wraponly" );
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
		// Task 6 layout: Player 2 (slot 1) + Player 3 (slot 2) share spawn point 1;
		// Player 4 -> 2, Player 5 -> 3, Player 6 -> 2 (second pair).
		if ( nstruct >= 4 && wraponly == 0 && i <= 5 )
		{
			if ( i == 1 || i == 2 )
				idx = 1;
			if ( i == 3 )
				idx = 2;
			if ( i == 4 )
				idx = 3;
			if ( i == 5 )
				idx = 2;
		}
		if ( nstruct > 0 )
		{
			players[i] setorigin( structs[idx].origin );
			players[i] setplayerangles( structs[idx].angles );
			players[i].spectator_respawn = structs[idx];
		}
		i = i + 1;
	}
	// Player 1 (the visible client) faces the stacked pair for the spawn shot.
	if ( players.size >= 2 && nstruct >= 2 )
	{
		v = structs[1].origin - structs[0].origin;
		a = vectortoangles( v );
		players[0] setplayerangles( ( 0, a[1], 0 ) );
	}
	if ( nstruct >= 2 )
		level.task6_pair_origin = structs[1].origin;

	level.task6_spawn_t = GetTime();
	players = getplayers();
	line = "task6_spawn t=" + GetTime() + " n=" + players.size + " structs=" + nstruct
		+ " wraponly=" + wraponly;
	j = 0;
	while ( j < players.size )
	{
		entnum = players[j] GetEntityNumber();
		line = line + " | s" + j + "=" + players[j].playername + " ent=" + entnum
			+ " o=" + players[j].origin + " a=" + players[j].angles
			+ " h=" + players[j].health + " alive=" + IsAlive( players[j] );
		j = j + 1;
	}
	if ( players.size >= 3 )
	{
		line = line + " | d12=" + task6_dist( players[0], players[1] )
			+ " d23=" + task6_dist( players[1], players[2] )
			+ " d13=" + task6_dist( players[0], players[2] );
	}
	SetDvar( "task6_spawn", line );
	// Slot -> name table on its own line (the naming rule evidence).
	line = "slots t=" + GetTime();
	j = 0;
	while ( j < players.size )
	{
		entnum = players[j] GetEntityNumber();
		line = line + " | slot" + j + "=" + players[j].playername + " ent=" + entnum;
		j = j + 1;
	}
	SetDvar( "task6_slots", line );
	task6_shots_schedule();
	level thread task6_dist_watch();
}

// Screenshots come from the ENGINE (SP GSC has no clientCommand builtin):
// bo1_shots is a string dvar that win_main.cpp's Sys_HeadlessShotsFrame re-reads
// every frame and turns into "screenshotJpeg bo1_<ms>" (ms after init, one shot
// per frame in list order). Two reasons this is scheduled from the spawn and not
// from the cfg:
//   - the shot counter is cumulative (a later SetDvar cannot restart the list);
//   - the frames before the round start are BLACK (the zombie "introblack" HUD).
// The list is 97 tokens, spawn + 9 s .. spawn + 37.8 s every 300 ms: the round
// starts ~10 s after the 6th client connects on Nacht, and the portrait (JPG a),
// the walk into the standing pair member (JPG b) and the 180 degree turn all fall
// inside it. "ms after init" = level time + ~1000-1400 ms, which only shifts the
// burst; the windows are wide enough.
task6_shots_schedule()
{
	if ( GetDvarInt( "task6_final" ) == 0 )
		return;
	if ( GetDvarInt( "task6_noshots" ) != 0 )
		return;
	t = GetTime();
	// ONLY numbers: win_main.cpp's parser reads the string with strtol and bails
	// out on the first non-number token, so a text prefix would drop the schedule.
	line = "";
	i = 0;
	while ( i < 97 )
	{
		v = t + 9000 + i * 300;
		line = line + " " + v;
		i = i + 1;
	}
	SetDvar( "bo1_shots", line );
	SetDvar( "task6_shots_sched", "t=" + t + " tokens=97 first=" + ( t + 9000 ) + " last=" + ( t + 9000 + 96 * 300 ) );
}

task6_shots()
{
	SetDvar( "task6_probe", "armed t=" + GetTime() + " final=" + GetDvarInt( "task6_final" )
		+ " spawnfix=" + GetDvar( "task6_spawnfix" ) + " map=" + GetDvar( "mapname" ) );
	if ( GetDvarInt( "task6_final" ) != 0 )
	{
		// The earliest moment the harness may drive the local player: the round
		// start (pre-round usercmds are ignored - Task 4 finding). The watch is
		// started in task6_arm(), so the probe mode logs the round time too.
		while ( GetTime() < 60000 && !IsDefined( level.task6_round_seen ) )
			wait 0.1;
		players = getplayers();
		while ( players.size < 6 && GetTime() < 60000 )
		{
			wait 0.25;
			players = getplayers();
		}
		SetDvar( "task6_ready", "t=" + GetTime() + " n=" + players.size
			+ " round=" + IsDefined( level.task6_round_seen )
			+ " spawn_t=" + GetDvar( "task6_spawnfix" ) );
		if ( !IsDefined( level.task6_spawn_t ) )
		{
			// The spawn function never ran (a client hung before
			// all_players_connected). Do not read an undefined level field into a
			// string - that is a script runtime error that kills this thread.
			SetDvar( "task6_probe", "ABORT t=" + GetTime() + " n=" + players.size
				+ " reason=no_spawn spawnfix=" + GetDvar( "task6_spawnfix" ) );
			return;
		}
		task6_report();          // readiness poses (both pair members still on the spawn point)
		// 1) PORTRAIT of the shared spawn point. The pair stands in the dark north
		// corner of the spawn room, so stand 55 units SOUTH of it (the lit side) and
		// look at the midpoint: both bodies and both name tags in one frame.
		wait 1.6;                // the intro black screen fades out at the round start
		players = getplayers();
		midx = ( players[1].origin[0] + players[2].origin[0] ) / 2;
		midy = ( players[1].origin[1] + players[2].origin[1] ) / 2;
		midz = ( players[1].origin[2] + players[2].origin[2] ) / 2;
		sx = midx;
		sy = midy - 55;
		dx = sx - players[0].origin[0];
		dy = sy - players[0].origin[1];
		SetDvar( "task6_pairshot", "walk t=" + GetTime() + " mid=" + midx + " " + midy
			+ " spot=" + sx + " " + sy + " p1=" + players[0].origin );
		SetDvar( "bo1_testclient_look", "" + midx + " " + midy + " " + ( midz + 55 ) );
		SetDvar( "bo1_testclient_goto", "" + sx + " " + sy + " " + ( midz + 30 ) );
		wait sqrt( dx * dx + dy * dy ) / 50 + 1.2;
		SetDvar( "bo1_testclient_goto", "" );
		wait 0.6;                // momentum settle (Task 5 finding)
		players = getplayers();
		midx = ( players[1].origin[0] + players[2].origin[0] ) / 2;
		midy = ( players[1].origin[1] + players[2].origin[1] ) / 2;
		SetDvar( "bo1_testclient_look", "" + midx + " " + midy + " " + ( midz + 55 ) );
		wait 0.5;
		players = getplayers();
		SetDvar( "task6_pairshot", "shot t=" + GetTime() + " p1=" + players[0].origin
			+ " yaw=" + players[0].angles[1]
			+ " d12=" + task6_dist( players[0], players[1] )
			+ " d23=" + task6_dist( players[1], players[2] ) );
		task6_report();
		wait 1.6;                // hold for the shot burst (JPG a)

		// 2) Wait until one of the two stacked players has walked off the shared
		// spawn point (its keys are pressed at CA_ACTIVE + 13 s by the engine's
		// bo1_clientCommands schedule, i.e. after this portrait). Then the other one
		// is the standing body to walk into.
		i = 0;
		while ( i < 40 && !IsDefined( level.task6_sep ) )
		{
			players = getplayers();
			if ( IsDefined( level.task6_pair_origin ) )
			{
				d1 = task6_vdist( players[1].origin, level.task6_pair_origin );
				d2 = task6_vdist( players[2].origin, level.task6_pair_origin );
				if ( d1 > 60 || d2 > 60 )
				{
					level.task6_sep = true;
					SetDvar( "task6_pairshot", "sep t=" + GetTime() + " d1=" + d1 + " d2=" + d2
						+ " s1=" + players[1].origin + " s2=" + players[2].origin );
				}
			}
			wait 0.25;
			i = i + 1;
		}
		task6_report();

		// 3) WALK INTO the standing pair member (the one nearest to the shared spawn
		// point; the walker has left it by now) and stop on the body collision.
		players = getplayers();
		if ( players.size >= 3 )
		{
			// The stacked pair is slots 1 and 2 (by player index, not by name). One
			// of them walked out of the stack; the other still stands on the spawn
			// point. Pick the one nearest to the pair's spawn point as the body to
			// walk into.
			tgt = 1;
			if ( IsDefined( level.task6_pair_origin ) )
			{
				dp1 = task6_vdist( players[1].origin, level.task6_pair_origin );
				dp2 = task6_vdist( players[2].origin, level.task6_pair_origin );
				if ( dp2 < dp1 )
					tgt = 2;
				SetDvar( "task6_block", "target t=" + GetTime() + " slot=" + tgt
					+ " dp1=" + dp1 + " dp2=" + dp2
					+ " s1=" + players[1].playername + " s2=" + players[2].playername );
			}
			p0 = players[0];
			p1 = players[tgt];
			task6_tgt = tgt;
			p1name = p1.playername;
			dx = p1.origin[0] - p0.origin[0];
			dy = p1.origin[1] - p0.origin[1];
			d = sqrt( dx * dx + dy * dy );
			SetDvar( "task6_block", "begin t=" + GetTime() + " target_slot=" + tgt + " target=" + p1name
				+ " p1=" + p0.origin + " p2=" + p1.origin + " d=" + d + " min12=" + level.task6_min12 );
			// Walk straight into the target body. The harness walks the actor path
			// graph and stops 12 units from its goal, but the body collision stops
			// the player ~30 units out; re-issue the goto at the target's LIVE origin
			// every 0.3 s so a target that still walks is followed (and pressed
			// against) instead of being missed.
			i = 0;
			while ( i < 20 )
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
			d12 = task6_dist( p0, p1 );
			SetDvar( "task6_block", "end t=" + GetTime() + " target_slot=" + tgt + " target=" + p1name
				+ " p1=" + p0.origin + " p2=" + p1.origin
				+ " d12=" + d12 + " min12=" + level.task6_min12 + " p1yaw=" + p0.angles[1] );
			task6_report();
			// Look at the target body from body distance (the no-overlap screenshot).
			SetDvar( "bo1_testclient_look", "" + p1.origin[0] + " " + p1.origin[1] + " " + ( p1.origin[2] + 60 ) );
			wait 0.5;
			task6_report();
			wait 1.5;
			// Exact 180.0 degree turn: pre-turn look point = 2*p1 - p2 (exactly away,
			// same z, so the yaw difference is exactly 180), post-turn = the target.
			players = getplayers();
			p0 = players[0];
			p1 = players[tgt];
			ax = p0.origin[0] * 2 - p1.origin[0];
			ay = p0.origin[1] * 2 - p1.origin[1];
			SetDvar( "bo1_testclient_look", "" + ax + " " + ay + " " + ( p0.origin[2] + 60 ) );
			wait 0.5;
			players = getplayers();
			p0 = players[0];
			SetDvar( "task6_turn", "pre t=" + GetTime() + " yaw=" + p0.angles[1] + " o=" + p0.origin );
			task6_report();
			SetDvar( "bo1_testclient_look", "" + p1.origin[0] + " " + p1.origin[1] + " " + ( p1.origin[2] + 60 ) );
			wait 0.5;
			players = getplayers();
			p0 = players[0];
			p1 = players[tgt];
			SetDvar( "task6_turn", "post t=" + GetTime() + " yaw=" + p0.angles[1] + " o=" + p0.origin
				+ " d12=" + task6_dist( p0, p1 ) + " min12=" + level.task6_min12 );
			task6_report();
			wait 2.5;            // hold the turned view for the shot burst
			players = getplayers();
			p0 = players[0];
			p1 = players[tgt];
			SetDvar( "task6_turn", "hold t=" + GetTime() + " yaw=" + p0.angles[1]
				+ " o=" + p0.origin + " d12=" + task6_dist( p0, p1 )
				+ " min12=" + level.task6_min12 );
			task6_report();
		}
		return;
	}
	// PROBE: players stand still (except the +forward client at round start);
	// log the whole table at these level times.
	task6_times = [];
	task6_times[0] = 10000;
	task6_times[1] = 15000;
	task6_times[2] = 20000;
	task6_times[3] = 25000;
	task6_times[4] = 30000;
	task6_times[5] = 33000;
	task6_times[6] = 36000;
	task6_times[7] = 40000;
	task6_times[8] = 45000;
	task6_times[9] = 50000;
	task6_times[10] = 60000;
	i = 0;
	while ( i < task6_times.size )
	{
		while ( GetTime() < task6_times[i] )
			wait 0.05;
		task6_report();
		i = i + 1;
	}
}

