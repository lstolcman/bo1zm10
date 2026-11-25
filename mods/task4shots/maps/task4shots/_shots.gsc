// task4shots (iteration 2, task 4, 2026-11-25): not part of the original game.
// 2-player visible screenshot run. level.time runs from the level load (the zombie
// lobby); the round starts ~88 s in and the players are at their spawns. At each time
// below it logs both players' origin AND angles to the server log (so the FINAL run can
// aim bo1_testclient_goto / _look at the other player and measure the rotation), then
// takes a back-buffer screenshot on the host's client (client 0, the visible one).
//
// BO1 GSC has NO inline array literals ([ 1, 2, 3 ] is BO3+ syntax) - arrays are made
// with `local a = [];` + index assignment.
//
// NOTE: fs_mods must be set on the COMMAND LINE (+set fs_mods "kbcoop,task4shots"), not
// in a cfg - FS_Startup builds the mod search paths from Com_StartupVariable (command
// line only) before +exec runs, so a cfg-set fs_mods is never added to the path.
main_end()
{
	level thread task4_shots();
}

task4_shots()
{
	// BO1 GSC: no `local x = [];` (the array literal needs a bare assignment, as in
	// retail _zombiemode_ai_dogs.gsc `level.enemy_dog_spawns = [];` and mods/horde).
	task4_times = [];
	task4_times[0] = 92000;
	task4_times[1] = 96000;
	task4_times[2] = 100000;
	task4_times[3] = 105000;
	task4_times[4] = 110000;
	task4_times[5] = 115000;
	task4_times[6] = 120000;
	for ( local i = 0; i < task4_times.size; i++ )
	{
		while ( level.time < task4_times[i] )
			wait 0.05;
		local p0 = get_player_num( 0 );
		local p1 = get_player_num( 1 );
		if ( IsDefined( p0 ) && IsDefined( p1 ) )
		{
			p0 printLn( "task4 t=" + level.time + " p0 o=" + p0.origin + " a=" + p0.angles
				+ " | p1 o=" + p1.origin + " a=" + p1.angles );
		}
		else if ( IsDefined( p0 ) )
		{
			p0 printLn( "task4 t=" + level.time + " p0 o=" + p0.origin + " a=" + p0.angles + " (no p1)" );
		}
		if ( IsDefined( p0 ) )
			p0 clientCommand( "screenshotJpeg task4_shot" + ( i + 1 ) );
	}
}
