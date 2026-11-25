// task4shots (iteration 2, task 4, 2026-11-25): not part of the original game.
// 2-player visible screenshot run; the map policy (PLAN.md) uses Nacht der Untoten
// (zombie_cod5_prototype) for tasks 4-8. The same mod works on any zombie map.
//
// PROBE mode (task4_final 0 or unset): at each probe time it logs every player's name,
// entity number, origin, angles, health and alive flag, so a run can aim
// bo1_testclient_goto / _look at the other player.
//
// FINAL mode (task4_final 1 on the command line): the visible client (host's local
// client, p0) walks 200 units directly away from p1, turns 180 degrees onto the other
// player (p1, the headless client) and holds still for the engine-side bo1_shots
// screenshots. Walk target, anti-point and aim are computed from the players' live
// origins, so no per-map coordinates are baked in.
// The harness switches it drives (g_sp_client.cpp G_SP_HeadlessFightCommand):
//   bo1_testclient_passive 5000  - passive controls from level time 5 s (and god mode)
//   bo1_testclient_look "<x y z>" - face that point
//   bo1_testclient_goto "<x y z>" - walk toward that point ("" stops)
//
// All output goes through SetDvar: Dvar_Set logs "            dvar set <name> <value>"
// to console_mp.log (universal/dvar.cpp); SP's println writes to level.scriptPrintChannel
// (25), which is not in the log. The engine-side bo1_shots (win_main.cpp) takes the
// screenshots; SP GSC has no clientCommand builtin.
//
// Probe numbers measured 2026-11-25:
//   Nacht der Untoten (zombie_cod5_prototype, probe2, level 20-160 s):
//     p0 (visible host client) o=(0, 424, 1.125) a=(0, -180, 0) h=100 alive=1
//     p1 (headless client)     o=(72, 496, 1.125) a=(0, -180, 0) h=100 alive=1
//     distance 101.8 units, bearing p0->p1 45 deg; round starts ~28 s (first actor);
//     the first zombie is still ~800 units away at 107 s.
//   Five (zombie_pentagon, probe7, level 92-120 s), kept for reference:
//     p0 o=(-498.1, 2582.6, 16.125) a=(0, -171.8, 0); p1 o=(-931.8, 2342.9, 16.125)
//     a=(0, 16.2, 0); distance 495.5 units, bearing -151.07 deg; round at ~88 s.
//
// BO1 SP GSC notes (each cost a fatal compile error until fixed):
//   - no `local` keyword: variables are declared by assignment (`x = 1;`);
//   - no inline array literals ([ 1, 2, 3 ] is BO3+): use `a = [];` + index assignment;
//   - get_player_num() is MP-only: SP uses getplayers() (g_scr_sp_players.cpp builtin);
//   - SP has no level.time: use GetTime() (level time in ms), as retail scripts do;
//   - println is a global function, not a method (`p0 println(...)` is unknown);
//   - SetDvar is a global function (retail zombie_pentagon_teleporter.gsc uses it).
//
// NOTE: fs_mods must be set on the COMMAND LINE (+set fs_mods "kbcoop,task4shots"), not
// in a cfg - FS_Startup builds the mod search paths from Com_StartupVariable (command
// line only) before +exec runs, so a cfg-set fs_mods is never added to the path.
// mods/ is COPIED into build\Release\mods by the build (CMake copy_mods target): after
// editing this file, copy it there (or rebuild), or the old copy loads.
main_start()
{
	SetDvar( "task4_hook", "main_start t=" + GetTime() );
	task4_arm();
}

main_end()
{
	SetDvar( "task4_hook", "main_end t=" + GetTime() );
	task4_arm();
}

// One probe thread per level load, whichever hook fires first.
task4_arm()
{
	if ( IsDefined( level.task4_shots_started ) )
		return;
	level.task4_shots_started = true;
	level thread task4_shots();
}

// Round-start watcher (fast final): records the "start_of_round" level notify
// time, the earliest moment the harness may drive the player on Nacht. Runs as
// a separate thread so task4_shots can use a timeout.
task4_round_watch()
{
	level waittill( "start_of_round" );
	level.task4_round_seen = true;
	SetDvar( "task4_round", "start_of_round t=" + GetTime() );
}

task4_report()
{
	players = getplayers();
	line = "task4 t=" + GetTime() + " n=" + players.size;
	j = 0;
	while ( j < players.size )
	{
		entnum = players[j] GetEntityNumber();
		line = line + " | p" + j + " name=" + players[j].playername + " ent=" + entnum
			+ " o=" + players[j].origin + " a=" + players[j].angles
			+ " h=" + players[j].health + " alive=" + IsAlive( players[j] );
		j = j + 1;
	}
	SetDvar( "task4_probe", line );
}

task4_shots()
{
	SetDvar( "task4_probe", "armed t=" + GetTime() + " final=" + GetDvarInt( "task4_final" ) + " map=" + GetDvar( "mapname" ) );
	if ( GetDvarInt( "task4_final" ) != 0 )
	{
		// FINAL: no fixed round-time wait, but the harness only applies usercmds
		// while the player's sessionState is SESS_STATE_PLAYING, and on Nacht the
		// pre-round lobby (level 0-28 s) does NOT allow movement (tested: the
		// 19.6-22 s sequence with both players at health 100 left p0 at its spawn
		// and yaw -180, unchanged). The earliest usable moment is the round start,
		// so watch the script's own "start_of_round" level notify and move right
		// after it (fallback: 60 s in case a map never sends it).
		level thread task4_round_watch();
		while ( GetTime() < 60000 && !IsDefined( level.task4_round_seen ) )
			wait 0.1;
		wait 0.5;
		task4_report();          // readiness time + both spawn poses
		players = getplayers();
		if ( players.size >= 2 )
		{
			p0 = players[0];
			p1 = players[1];
			dx = p0.origin[0] - p1.origin[0];
			dy = p0.origin[1] - p1.origin[1];
			len = sqrt( dx * dx + dy * dy );
			lz = p0.origin[2] + 60;
			if ( len > 1 )
			{
				wx = p0.origin[0] + dx / len * 100;
				wy = p0.origin[1] + dy / len * 100;
				SetDvar( "bo1_testclient_look", "" + wx + " " + wy + " " + lz );
				SetDvar( "bo1_testclient_goto", "" + wx + " " + wy + " " + lz );
			}
			wait 2;                  // walk
			SetDvar( "bo1_testclient_goto", "" );
			players = getplayers();
			p0 = players[0];
			p1 = players[1];
			ax = p0.origin[0] * 2 - p1.origin[0];
			ay = p0.origin[1] * 2 - p1.origin[1];
			lz = p0.origin[2] + 60;
			SetDvar( "bo1_testclient_look", "" + ax + " " + ay + " " + lz );
			wait 0.15;
			task4_report();      // pre-turn yaw (pose exactly away from p1)
			SetDvar( "bo1_testclient_look", "" + p1.origin[0] + " " + p1.origin[1] + " " + ( p1.origin[2] + 60 ) );
			wait 0.15;
			task4_report();      // post-turn yaw
		}
		return;
	}
	// PROBE: both players stand still; log them at these level times.
	task4_times = [];
	task4_times[0] = 20000;
	task4_times[1] = 40000;
	task4_times[2] = 60000;
	task4_times[3] = 80000;
	task4_times[4] = 100000;
	task4_times[5] = 120000;
	task4_times[6] = 140000;
	task4_times[7] = 160000;
	i = 0;
	while ( i < task4_times.size )
	{
		while ( GetTime() < task4_times[i] )
			wait 0.05;
		task4_report();
		i = i + 1;
	}
}
