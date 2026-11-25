// task4shots (iteration 2, task 4, 2026-11-25): not part of the original game.
// 2-player visible screenshot run. GetTime() is level time in ms from the level load (the zombie
// lobby); the round starts ~88 s in and the players are at their spawns. At each time
// below it logs every player's origin + angles + health + alive flag to the server log
// (so the FINAL run can aim bo1_testclient_goto / _look at the other player and measure
// the rotation). The screenshots come from the engine-side bo1_shots schedule
// (+set bo1_shots "<ms after init> ...", win_main.cpp) - SP GSC has no clientCommand.
//
// BO1 SP GSC notes (learned the hard way, each cost a fatal compile error):
//   - no `local` keyword: variables are declared by assignment (`x = 1;`);
//   - no inline array literals ([ 1, 2, 3 ] is BO3+): use `a = [];` + index assignment;
//   - get_player_num() is MP-only: SP uses getplayers() (the g_scr_sp_players.cpp
//     builtin; get_players() comes from another script, not guaranteed at this load);
//   - SP has no level.time: use GetTime() (level time in ms), as the retail scripts do;
//   - println is a global function (as retail zombie_pentagon_traps.gsc PrintLn), not
//     a method: `p0 println(...)` is an unknown function.
//
// NOTE: fs_mods must be set on the COMMAND LINE (+set fs_mods "kbcoop,task4shots"), not
// in a cfg - FS_Startup builds the mod search paths from Com_StartupVariable (command
// line only) before +exec runs, so a cfg-set fs_mods is never added to the path.
// mods/ is COPIED into build\Release\mods by the build (CMake copy_mods target): after
// editing this file, copy it there (or rebuild), or the old copy loads.
main_start()
{
	task4_arm();
}

main_end()
{
	task4_arm();
}

// One probe thread per level load, whichever hook fires first (main_start is the useful
// one: it runs before the first frame, so the 92 s probe is armed from level time 0).
task4_arm()
{
	if ( IsDefined( level.task4_shots_started ) )
		return;
	level.task4_shots_started = true;
	level thread task4_shots();
}

task4_shots()
{
	println( "task4 shots armed at level time " + GetTime() + " (times 92-120 s)" );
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
		players = getplayers();
		line = "task4 t=" + GetTime() + " n=" + players.size;
		j = 0;
		while ( j < players.size )
		{
			line = line + " | p" + j + " o=" + players[j].origin + " a=" + players[j].angles
				+ " h=" + players[j].health + " alive=" + IsAlive( players[j] );
			j = j + 1;
		}
		println( line );
		i = i + 1;
	}
}
