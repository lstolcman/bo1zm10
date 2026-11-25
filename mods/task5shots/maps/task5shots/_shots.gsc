// task5shots (iteration 2, task 5, 2026-11-25): not part of the original game.
// 4-player visible screenshot run on Nacht der Untoten (zombie_cod5_prototype).
//
// PROBE mode (task5_final 0 or unset): logs every player's name, entity number,
// origin, angles, health and alive flag at fixed level times, so the final run can
// aim at the live group of Players 2-4.
//
// FINAL mode (task5_final 1): at the script's "start_of_round" notify (the earliest
// moment the harness may drive the local player on Nacht), waits (max 20 s) until
// all four players are in getplayers(), settles 0.5 s, then walks the visible
// client (players[0]) to four candidate camera spots west of the group (the group
// spreads 256 units in y but only 72 in x, so the camera has to stand west of it;
// the room is open there - the Task 4 pose at (-77,350) is the proven spot).
// At every spot it faces exactly away from the group (pre-turn pose), turns 180
// degrees onto the group's angular middle (post-turn pose), reports the yaw and
// holds still for 2.6 s so the engine shot burst has several views to choose from.
//
// The aim point is the midpoint of the two angular-extreme players, computed with
// vectortoangles from the live origins, so no per-map constants are baked in
// (centroid of the group and all aims are live). The cfg sets bo1_mod_fov 95,
// because the 4-player group is 256 units wide and does not fit the default
// 65 degree FOV from ~100-200 units away.
//
// Debug dvars written by this mod: task5_ready (players present), task5_stop
// (camera pose per tour stop), task5_aimline (extreme players + relative yaw),
// task5_probe (all players, every report), task5_hook, task5_round.
//
// Harness switches (src/game_sp/g_sp_client.cpp, G_SP_HeadlessFightCommand):
//   bo1_testclient_passive 500   - passive controls from level 0.5 s (and god mode)
//   bo1_testclient_look "<x y z>" - face that point
//   bo1_testclient_goto "<x y z>" - walk toward that point ("" stops)
//
// Screenshots come from the engine (bo1_shots, win_main.cpp): SP GSC has no
// clientCommand builtin. Set task5_final on the command line / cfg; fs_mods MUST
// be on the command line (+set fs_mods kbcoop,task5shots).
//
// BO1 SP GSC gotchas (from Task 4, each was a fatal compile error):
//   - no `local` keyword, declare by assignment;
//   - no inline array literals: a = []; a[0] = ...;
//   - getplayers(), not get_player_num() (MP-only);
//   - no level.time: use GetTime() (ms);
//   - println is a global function and goes to the unlogged script channel 25,
//     use SetDvar for log evidence;
//   - reading a variable before its first assignment is a compile error.
main_start()
{
	SetDvar( "task5_hook", "main_start t=" + GetTime() );
	task5_arm();
}

main_end()
{
	SetDvar( "task5_hook", "main_end t=" + GetTime() );
	task5_arm();
}

task5_arm()
{
	if ( IsDefined( level.task5_shots_started ) )
		return;
	level.task5_shots_started = true;
	// First set of these dvars does not log (Dvar_Set logs only changes): seed
	// them here so the first tour stop's values are logged too.
	SetDvar( "task5_stop", "arm t=" + GetTime() );
	SetDvar( "task5_aimline", "arm t=" + GetTime() );
	level thread task5_shots();
}

task5_round_watch()
{
	level waittill( "start_of_round" );
	level.task5_round_seen = true;
	SetDvar( "task5_round", "start_of_round t=" + GetTime() );
}

task5_report()
{
	players = getplayers();
	line = "task5 t=" + GetTime() + " n=" + players.size;
	j = 0;
	while ( j < players.size )
	{
		entnum = players[j] GetEntityNumber();
		line = line + " | p" + j + " name=" + players[j].playername + " ent=" + entnum
			+ " o=" + players[j].origin + " a=" + players[j].angles
			+ " h=" + players[j].health + " alive=" + IsAlive( players[j] );
		j = j + 1;
	}
	SetDvar( "task5_probe", line );
}

// Centroid of every player except players[0], written to the level so both the
// final pose code and the report can read it (GSC has no out parameters).
task5_centroid()
{
	players = getplayers();
	level.task5_cx = 0;
	level.task5_cy = 0;
	level.task5_cz = 0;
	if ( players.size < 2 )
		return;
	n = players.size - 1;
	j = 1;
	while ( j < players.size )
	{
		level.task5_cx = level.task5_cx + players[j].origin[0];
		level.task5_cy = level.task5_cy + players[j].origin[1];
		level.task5_cz = level.task5_cz + players[j].origin[2];
		j = j + 1;
	}
	level.task5_cx = level.task5_cx / n;
	level.task5_cy = level.task5_cy / n;
	level.task5_cz = level.task5_cz / n;
}

// Aim point: the angular middle of Players 2-4 as seen from (px,py), written as
// level.task5_ax/ay. The extreme players are found by yaw relative to the
// direction to the group centroid (vectortoangles returns pitch,yaw,roll; the
// yaw is 0..360, so the relative angle is wrapped into -180..180), then the aim
// is the midpoint of the two extreme players - this centres the whole group in
// the frame instead of the (possibly off-centre) centroid.
task5_aim( px, py )
{
	players = getplayers();
	if ( players.size < 2 )
	{
		level.task5_ax = level.task5_cx;
		level.task5_ay = level.task5_cy;
		return;
	}
	v0 = ( level.task5_cx - px, level.task5_cy - py, 0 );
	a0 = vectortoangles( v0 );
	yaw0 = a0[1];
	v1 = ( players[1].origin[0] - px, players[1].origin[1] - py, 0 );
	a1 = vectortoangles( v1 );
	rel = a1[1] - yaw0;
	while ( rel > 180 )
		rel = rel - 360;
	while ( rel < -180 )
		rel = rel + 360;
	minrel = rel;
	maxrel = rel;
	imin = 1;
	imax = 1;
	j = 2;
	while ( j < players.size )
	{
		vj = ( players[j].origin[0] - px, players[j].origin[1] - py, 0 );
		aj = vectortoangles( vj );
		rel = aj[1] - yaw0;
		while ( rel > 180 )
			rel = rel - 360;
		while ( rel < -180 )
			rel = rel + 360;
		if ( rel < minrel )
		{
			minrel = rel;
			imin = j;
		}
		if ( rel > maxrel )
		{
			maxrel = rel;
			imax = j;
		}
		j = j + 1;
	}
	level.task5_ax = ( players[imin].origin[0] + players[imax].origin[0] ) / 2;
	level.task5_ay = ( players[imin].origin[1] + players[imax].origin[1] ) / 2;
	// The position midpoint is not the angular midpoint when the two extremes are
	// at different distances: aim along the normalized sum of the two unit
	// directions instead (the true angular bisector of the group).
	v1 = ( players[imin].origin[0] - px, players[imin].origin[1] - py, 0 );
	v2 = ( players[imax].origin[0] - px, players[imax].origin[1] - py, 0 );
	v1 = vectornormalize( v1 );
	v2 = vectornormalize( v2 );
	vm = vectornormalize( v1 + v2 );
	level.task5_ax = px + vm[0] * 300;
	level.task5_ay = py + vm[1] * 300;
	SetDvar( "task5_aimline", "t=" + GetTime() + " imin=" + imin + " imax=" + imax + " rel=" + minrel + " " + maxrel );
}

task5_shots()
{
	SetDvar( "task5_probe", "armed t=" + GetTime() + " final=" + GetDvarInt( "task5_final" ) + " map=" + GetDvar( "mapname" ) );
	if ( GetDvarInt( "task5_final" ) != 0 )
	{
		// The earliest moment the harness may drive the local player: the round
		// start (pre-round usercmds are ignored - Task 4 finding).
		level thread task5_round_watch();
		while ( GetTime() < 60000 && !IsDefined( level.task5_round_seen ) )
			wait 0.1;
		// All four players must be in getplayers() before the group pose is
		// computed; the clients join during the lobby, but allow 20 s of slack.
		players = getplayers();
		while ( players.size < 4 && GetTime() < 60000 )
		{
			wait 0.25;
			players = getplayers();
		}
		SetDvar( "task5_ready", "t=" + GetTime() + " n=" + players.size );
		wait 0.5;
		task5_report();          // readiness time + all four spawn poses
		// Camera tour: the group spreads 256 units in y and 72 in x on Nacht, so
		// the camera has to stand west of it (the room is open there: the Task 4
		// pose at (-77,350) is the proven spot) and every stop gets its own
		// pre-turn / 180 degree turn / hold, so the shot burst has several views.
		// Candidate offsets from the group centroid.
		coffx = [];
		coffy = [];
		coffx[0] = -150;
		coffy[0] = 0;
		coffx[1] = -90;
		coffy[1] = 0;
		coffx[2] = -110;
		coffy[2] = 60;
		coffx[3] = -110;
		coffy[3] = -60;
		k = 0;
		while ( k < coffx.size )
		{
			players = getplayers();
			if ( players.size < 2 )
				break;
			p0 = players[0];
			task5_centroid();
			wx = level.task5_cx + coffx[k];
			wy = level.task5_cy + coffy[k];
			lz = p0.origin[2] + 60;
			dx = wx - p0.origin[0];
			dy = wy - p0.origin[1];
			walktime = sqrt( dx * dx + dy * dy ) / 50 + 0.3;
			SetDvar( "bo1_testclient_look", "" + wx + " " + wy + " " + lz );
			SetDvar( "bo1_testclient_goto", "" + wx + " " + wy + " " + lz );
			wait walktime;
			SetDvar( "bo1_testclient_goto", "" );
			// Momentum keeps the player sliding for a moment after goto is
			// cleared; settle first, then take the pose from the live origin so
			// the pre-turn and post-turn yaws differ by exactly 180.0 degrees.
			wait 0.6;
			players = getplayers();
			p0 = players[0];
			task5_centroid();
			task5_aim( p0.origin[0], p0.origin[1] );
			SetDvar( "task5_stop", "k=" + k + " t=" + GetTime() + " pos=" + p0.origin
				+ " aim=" + level.task5_ax + " " + level.task5_ay + " off=" + coffx[k] + "," + coffy[k] );
			task5_report();
			// pre-turn: exactly away from the aim point (same z, so the yaw is +180)
			ax = p0.origin[0] * 2 - level.task5_ax;
			ay = p0.origin[1] * 2 - level.task5_ay;
			SetDvar( "bo1_testclient_look", "" + ax + " " + ay + " " + ( p0.origin[2] + 60 ) );
			wait 0.3;
			task5_report();      // pre-turn yaw
			SetDvar( "bo1_testclient_look", "" + level.task5_ax + " " + level.task5_ay + " " + ( level.task5_cz + 60 ) );
			wait 0.3;
			task5_report();      // post-turn yaw
			wait 2.6;            // hold still for the shot burst
			k = k + 1;
		}
		return;
	}
	// PROBE: the players stand still; log them at these level times.
	task5_times = [];
	task5_times[0] = 10000;
	task5_times[1] = 15000;
	task5_times[2] = 20000;
	task5_times[3] = 25000;
	task5_times[4] = 30000;
	task5_times[5] = 35000;
	task5_times[6] = 40000;
	task5_times[7] = 45000;
	task5_times[8] = 50000;
	task5_times[9] = 60000;
	i = 0;
	while ( i < task5_times.size )
	{
		while ( GetTime() < task5_times[i] )
			wait 0.05;
		task5_report();
		i = i + 1;
	}
}
