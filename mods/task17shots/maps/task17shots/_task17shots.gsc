// task17shots (Task 17, overhead-name / Tab colour identity evidence; not part of the original game).
//
// Test-only and inert unless task17_overhead 1. The normal game never loads it; the Task 17 evidence
// runner adds it with fs_mods. It stages a real overhead-name frame for the same clients the Tab
// board shows: after round 1 starts (and after Task 13's Tab shot), it parks the target players on
// the open floor in front of the host player and pushes one 800x600 screenshot through the existing
// headless bo1_clientCommands schedule (win_main.cpp). Nothing is composited: the JPG is the client's
// own rendered frame.
//
// Dvars (all optional; the gate default keeps it inert):
//   task17_overhead 1            arm the staging thread (default 0)
//   task17_host_player NAME      camera player (default "Player 1")
//   task17_target_player NAME    first target parked in view (default "Player 2")
//   task17_target_player2 NAME   second target (default "Player 3"; "none" = only one)
//   task17_shot_prefix NAME      JPEG name (default "task17-overhead")
//   task17_wait_ms N             wait after start_of_round before staging (default 8000)
//
// Evidence dvar task17_status (SetDvar lines land in the server console log):
//   task17_status t=... found=... host=... target=... distance=... spot2=... spot3=... cmd=...
#include maps\_utility;
#include common_scripts\utility;
#include maps\_zombiemode_utility;

main_start()
{
	// The first SetDvar of a name is not logged; the status dvar is re-set with the real values.
	SetDvar( "task17_status", "arm t=" + GetTime() + " map=" + GetDvar( "mapname" )
		+ " gate=" + GetDvar( "task17_overhead" ) );
	if ( GetDvarInt( "task17_overhead" ) == 0 )
		return;
	level thread task17_watch();
}

task17_watch()
{
	level waittill( "start_of_round" );
	if ( level.round_number != 1 )
		return;
	wait_ms = GetDvarInt( "task17_wait_ms" );
	if ( wait_ms <= 0 )
		wait_ms = 8000;
	wait wait_ms / 1000.0;

	host_name = GetDvar( "task17_host_player" );
	if ( host_name == "" )
		host_name = "Player 1";
	target_name = GetDvar( "task17_target_player" );
	if ( target_name == "" )
		target_name = "Player 2";
	target2_name = GetDvar( "task17_target_player2" );
	if ( target2_name == "" )
		target2_name = "Player 3";
	if ( target2_name == "none" )
		target2_name = "";
	prefix = GetDvar( "task17_shot_prefix" );
	if ( prefix == "" )
		prefix = "task17-overhead";

	host = undefined;
	target = undefined;
	target2 = undefined;
	players = getplayers();
	i = 0;
	while ( i < players.size )
	{
		if ( players[i].playername == host_name )
			host = players[i];
		else if ( players[i].playername == target_name )
			target = players[i];
		else if ( target2_name != "" && players[i].playername == target2_name )
			target2 = players[i];
		i = i + 1;
	}
	if ( !IsDefined( host ) || !IsDefined( target ) )
	{
		SetDvar( "task17_status", "t=" + GetTime() + " found=0 host=" + host_name
			+ " target=" + target_name + " n=" + players.size );
		return;
	}

	// Keep the host's yaw, park the targets on the floor ahead at +-12 degrees, and prefer the
	// farthest distance with a clear line from the host's eye to both chests.
	yaw = host.angles[1];
	distance = 0;
	d = 110;
	while ( d >= 60 && distance == 0 )
	{
		spot2 = task17_floor_spot( host, yaw + 12, d );
		spot3 = spot2;
		if ( IsDefined( target2 ) )
			spot3 = task17_floor_spot( host, yaw - 12, d );
		eye = host.origin + ( 0, 0, 60 ) + AnglesToForward( ( 0, yaw, 0 ) ) * 16;
		if ( BulletTracePassed( eye, spot2 + ( 0, 0, 60 ), false, undefined )
			&& ( !IsDefined( target2 ) || BulletTracePassed( eye, spot3 + ( 0, 0, 60 ), false, undefined ) ) )
		{
			distance = d;
			level.task17_spot2 = spot2;
			level.task17_spot3 = spot3;
		}
		d = d - 25;
	}
	if ( distance == 0 )
	{
		SetDvar( "task17_status", "t=" + GetTime() + " found=1 clear=0 host=" + host_name
			+ " target=" + target_name + " origin=" + host.origin + " yaw=" + yaw );
		return;
	}

	target setorigin( level.task17_spot2 );
	if ( IsDefined( target2 ) )
		target2 setorigin( level.task17_spot3 );
	mid = level.task17_spot2;
	if ( IsDefined( target2 ) )
		mid = ( ( level.task17_spot2[0] + level.task17_spot3[0] ) * 0.5,
			( level.task17_spot2[1] + level.task17_spot3[1] ) * 0.5,
			( level.task17_spot2[2] + level.task17_spot3[2] ) * 0.5 );
	host setplayerangles( VectorToAngles( mid + ( 0, 0, 64 ) - ( host.origin + ( 0, 0, 60 ) ) ) );
	wait 1.5;

	// The bo1_clientCommands schedule runs once per client process and counts executed entries, so
	// the new list repeats harmless entries first (Task 13's second-shot pattern). The timed entries
	// use the same clock: level.task13_activity_start is the client's schedule start when Task 13 is
	// also loaded; without it the first push below becomes the start.
	now = 0;
	if ( IsDefined( level.task13_activity_start ) )
		now = GetTime() - level.task13_activity_start;
	dummy = "";
	j = 0;
	while ( j < 20 )
	{
		dummy = dummy + "0:-back;";
		j = j + 1;
	}
	delay = now + 3000;
	cmd = dummy + delay + ":screenshotJpeg " + prefix;
	if ( !IsDefined( level.task13_activity_start ) )
	{
		// Standalone run: this is the first schedule, so its own start is CA_ACTIVE-relative;
		// 0 ms would run at once, so repeat the harmless entries and wait 3 s from the push.
		cmd = dummy + "3000:screenshotJpeg " + prefix;
	}
	host SetClientDvar( "bo1_clientCommands", cmd );
	SetDvar( "task17_status", "t=" + GetTime() + " found=1 clear=1 host=" + host_name
		+ " target=" + target_name + " target2=" + target2_name
		+ " distance=" + distance
		+ " spot2=" + level.task17_spot2 + " spot3=" + level.task17_spot3
		+ " origin=" + host.origin + " angles=" + host.angles + " cmd=" + cmd );
}

// Floor point at yaw/distance from the host, via a downward player physics trace. The trace returns
// the impact position, so a flat spawn-room floor gives the feet level for setorigin.
task17_floor_spot( host, yaw, distance )
{
	spot = host.origin + AnglesToForward( ( 0, yaw, 0 ) ) * distance;
	return PlayerPhysicsTrace( spot + ( 0, 0, 64 ), spot - ( 0, 0, 64 ) );
}
