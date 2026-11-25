// task4shots (iteration 2, task 4, 2026-11-25): not part of the original game.
// 2-player visible screenshot run on Five (zombie_pentagon).
//
// PROBE mode (task4_final 0 or unset): at each probe time it logs every player's origin,
// angles, health and alive flag, so a run can aim bo1_testclient_goto / _look at the
// other player.
//
// FINAL mode (task4_final 1 on the command line): the visible client (host's local
// client, p0) walks ~150 units, turns 180 degrees onto the other player (p1, the
// headless client) and holds still for the engine-side bo1_shots screenshots.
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
// Probe numbers measured 2026-11-25 (probe7, level time 92-110 s, both players alive):
//   p0 (visible host client) o=(-498.1, 2582.6, 16.125) a=(0, -171.8, 0)
//   p1 (headless client)     o=(-931.807, 2342.86, 16.125) a=(0, 16.2, 0)
//   bearing p0->p1 = atan2(-239.74, -433.707) = -151.07 deg; distance 495.5 units
//   away-from-p1 bearing = 28.93 deg; walk point = p0 + 150 * (cos, sin) = (-366.83, 2655.15)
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
		// FINAL: spawn pose, turn away from p1, walk ~80-150 units, turn 180 onto p1.
		// The probes show p1 alive at h=100 from 92 s to 120 s, but a zombie can reach its
		// podium around 100-105 s, so the screenshot burst starts right after the turn
		// (level time 97.2-102.2 s; a burst token "A-B/S" is one shot every S ms).
		while ( GetTime() < 92000 )
			wait 0.05;
		task4_report();
		while ( GetTime() < 92500 )
			wait 0.05;
		SetDvar( "bo1_testclient_look", "-366.83 2655.15 76" );
		while ( GetTime() < 93000 )
			wait 0.05;
		SetDvar( "bo1_testclient_goto", "-366.83 2655.15 76" );
		while ( GetTime() < 96000 )
			wait 0.05;
		SetDvar( "bo1_testclient_goto", "" );
		// Settle, then compute the pre-turn pose from the players' CURRENT positions:
		// the point 2*p0 - p1 is exactly opposite p1 as seen from p0, so the turn at
		// 96.5 s is exactly 180.0 degrees (a fixed world point would not be, once p0
		// has walked; the reported pair is 0.05 s before / 0.10 s after the turn).
		// The whole two-step sequence sits inside the players check: a GSC variable
		// read before its first assignment is a compile error ("uninitialised variable").
		players = getplayers();
		if ( players.size >= 2 )
		{
			p0 = players[0];
			p1 = players[1];
			ax = p0.origin[0] * 2 - p1.origin[0];
			ay = p0.origin[1] * 2 - p1.origin[1];
			SetDvar( "bo1_testclient_look", "" + ax + " " + ay + " 76" );
			while ( GetTime() < 96500 )
				wait 0.05;
			task4_report();
			while ( GetTime() < 96550 )
				wait 0.05;
			SetDvar( "bo1_testclient_look", "" + p1.origin[0] + " " + p1.origin[1] + " 76" );
		}
		while ( GetTime() < 96650 )
			wait 0.05;
		task4_report();
		return;
	}
	// PROBE: both players stand still; log them at these level times.
	task4_times = [];
	task4_times[0] = 92000;
	task4_times[1] = 96000;
	task4_times[2] = 100000;
	task4_times[3] = 105000;
	task4_times[4] = 110000;
	task4_times[5] = 115000;
	task4_times[6] = 120000;
	i = 0;
	while ( i < task4_times.size )
	{
		while ( GetTime() < task4_times[i] )
			wait 0.05;
		task4_report();
		i = i + 1;
	}
}
