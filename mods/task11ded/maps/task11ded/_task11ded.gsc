// task11ded (Task 11, dedicated Windows server late-join evidence; not part of the original game).
//
// Task 11 verifies the late join on the DEDICATED server: nine players run round 1, a tenth
// client connects mid-round, kbcoop turns it into a spectator (mods/kbcoop spawn_client ->
// spawnSpectator) and respawns it at end_of_round (respawn_between_rounds -> level.spawnPlayer).
//
// This mod only provides the two pieces the automated run needs:
//   1. a test-only round cleaner: with task11_kill_zombies 1, once the late joiner has connected
//      it kills the remaining axis actors (zombie DoDamage(health + 100)) until the retail
//      round_wait sees get_enemy_count()==0 and level.zombie_total==0 and raises end_of_round.
//      A passive 10-client test never shoots, so without this the round would never end.
//   2. evidence: a spectator -> playing state log for the late joiner, and the 800x600 back-buffer
//      screenshot commands (bo1_clientCommands, Task 9's mechanism) pushed to that client after
//      it spawns: Tab scoreboard + screenshot, then a short +back walk and a clean HUD shot.
//
// Default is inert (task11_kill_zombies 0). The 10-player play run does not load this mod's
// kill path at all; it only uses mods/task8shots' task9_final scheduler for its JPG.
//
// Dvars:
//   task11_kill_zombies 1        arm the round cleaner + late-join evidence (default 0)
//   task11_late_wait_ms N        wait at most N ms after start_of_round for the late joiner (default 90000)
//   task11_kill_delay_ms N       wait N ms after the late joiner is seen in spectator state before killing
//                                the round (default 20000)
//   task11_shot_prefix NAME      screenshot file prefix (default task11_late_join)
//   task11_wait_shot 1           schedule the spectator / waiting screenshots when the late joiner reaches
//                                spectator state (default 1)
//   task11_scores 1              log task11b_scores at every start_of_round/end_of_round (default 1)
//   task11_earn_player NAME      Task 11b scenario 1: at the first start_of_round kill one zombie with a
//                                script DoDamage attributed to this player, so the retail kill score path
//                                really changes the score (default "" = off)
//   task11_earn_delay_ms N       wait N ms after start_of_round before the attributed kill (default 5000)
//
// The retail round end is a level notify ("end_of_round", maps\_zombiemode::round_think after
// round_wait); retail spectators_respawn can spawn the late joiner in that same server frame, and
// mods/kbcoop respawn_between_rounds repeats the spawn 1.5 s later if retail did not.
#include maps\_utility;
#include common_scripts\utility;
#include maps\_zombiemode_utility;

main_start()
{
	// The first SetDvar of a name is not logged, so arm twice: the second line is the evidence that
	// the mod loaded, and every later SetDvar("task11_status", ...) logs normally.
	SetDvar( "task11_status", "armed t=" + GetTime() + " map=" + GetDvar( "mapname" ) );
	SetDvar( "task11_status", "hook t=" + GetTime() + " map=" + GetDvar( "mapname" )
		+ " kill=" + GetDvarInt( "task11_kill_zombies" ) );
	SetDvar( "task11b_scores", "arm t=" + GetTime() );
	SetDvar( "task11b_earn", "arm t=" + GetTime() );
	level thread task11_watch();
	scores_dvar = GetDvar( "task11_scores" );
	if ( scores_dvar != "" && GetDvarInt( "task11_scores" ) == 0 )
	{
		SetDvar( "task11b_scores", "disabled t=" + GetTime() );
	}
	else
	{
		level thread task11b_score_watch();
	}
	if ( GetDvar( "task11_earn_player" ) != "" )
		level thread task11b_earn_watch();
}

// Task 11b evidence: every player's score/kills/headshots at each round boundary. This is how the
// scenario table proves "round 1 + initial score" after an empty reset and "no previous-game score".
task11b_score_watch()
{
	for ( ;; )
	{
		level waittill( "start_of_round" );
		task11b_log_scores( "start_of_round" );
		level waittill( "end_of_round" );
		task11b_log_scores( "end_of_round" );
	}
}

task11b_log_scores( label )
{
	rn = -1;
	if ( IsDefined( level.round_number ) )
		rn = level.round_number;
	players = getplayers();
	line = "task11b_scores t=" + GetTime() + " event=" + label + " rn=" + rn + " n=" + players.size;
	i = 0;
	while ( i < players.size )
	{
		k = 0;
		hs = 0;
		s = 0;
		if ( IsDefined( players[i].kills ) )
			k = players[i].kills;
		if ( IsDefined( players[i].headshots ) )
			hs = players[i].headshots;
		if ( IsDefined( players[i].score ) )
			s = players[i].score;
		line = line + " | " + players[i].playername + " s=" + s + " k=" + k + " hs=" + hs;
		i = i + 1;
	}
	SetDvar( "task11b_scores", line );
}

// Task 11b scenario 1: a real score change from a real zombie death. The damage is scripted (a
// test has no mouse), but the attacker is the player and the kill runs the retail
// auto_adjust_enemy_died score path, so the points are the game's, not a test constant.
task11b_earn_watch()
{
	level waittill( "start_of_round" );
	delay = GetDvarInt( "task11_earn_delay_ms" );
	if ( delay <= 0 )
		delay = 5000;
	wait delay / 1000.0;
	target_name = GetDvar( "task11_earn_player" );
	target = undefined;
	players = getplayers();
	i = 0;
	while ( i < players.size )
	{
		if ( players[i].playername == target_name )
			target = players[i];
		i = i + 1;
	}
	if ( !IsDefined( target ) )
	{
		SetDvar( "task11b_earn", "t=" + GetTime() + " player=" + target_name + " result=no_player" );
		return;
	}
	start = GetTime();
	zombies = GetAiSpeciesArray( "axis", "all" );
	while ( zombies.size < 1 && GetTime() - start < 30000 )
	{
		wait 0.5;
		zombies = GetAiSpeciesArray( "axis", "all" );
	}
	if ( zombies.size < 1 )
	{
		SetDvar( "task11b_earn", "t=" + GetTime() + " player=" + target_name + " result=no_zombie" );
		return;
	}
	before = 0;
	if ( IsDefined( target.score ) )
		before = target.score;
	z = zombies[0];
	z.no_powerups = true;
	z DoDamage( z.health + 100, z.origin, target, undefined, "riflebullet", "none" );
	wait 0.5;
	after = 0;
	if ( IsDefined( target.score ) )
		after = target.score;
	kills = 0;
	if ( IsDefined( target.kills ) )
		kills = target.kills;
	SetDvar( "task11b_earn", "t=" + GetTime() + " player=" + target_name + " result=kill"
		+ " before=" + before + " after=" + after + " kills=" + kills );
	// Do not leave the round cleaner with nothing to do: this one death is not the round end.
}

task11_watch()
{
	level waittill( "start_of_round" );
	rn = -1;
	if ( IsDefined( level.round_number ) )
		rn = level.round_number;
	SetDvar( "task11_status", "start_of_round t=" + GetTime() + " rn=" + rn
		+ " n=" + getplayers().size + " kill=" + GetDvarInt( "task11_kill_zombies" ) );
	if ( GetDvarInt( "task11_kill_zombies" ) == 0 )
		return;

	maxwait = GetDvarInt( "task11_late_wait_ms" );
	if ( maxwait <= 0 )
		maxwait = 90000;
	start = GetTime();
	late_name = "";
	while ( GetTime() - start < maxwait )
	{
		players = getplayers();
		i = 0;
		while ( i < players.size )
		{
			if ( IsDefined( players[i].kbcoop_late ) && is_true( players[i].kbcoop_late ) )
			{
				late_name = players[i].playername;
				SetDvar( "task11_status", "late_join t=" + GetTime() + " player=" + late_name
					+ " ss=" + players[i].sessionstate + " h=" + players[i].health
					+ " o=" + players[i].origin + " score=" + players[i].score );
				i = players.size;
			}
			else
			{
				i = i + 1;
			}
		}
		if ( late_name != "" )
			break;
		wait 0.25;
	}

	if ( late_name == "" )
	{
		SetDvar( "task11_status", "late_join_timeout t=" + GetTime() + " waited_ms=" + ( GetTime() - start ) );
		return;
	}

	level thread task11_track_late( late_name );
	level thread task11_wait_spectator( late_name );
	level thread task11_kill_round( late_name );
	level thread task11_watch_round_end( late_name );
}

// A late joiner that has finished loading is in sessionstate "spectator". The client cannot take a
// screenshot before CA_ACTIVE, so schedule the waiting shot here, then let the round cleaner end
// the round. If the state never arrives, release the cleaner after 90 s anyway.
task11_wait_spectator( late_name )
{
	start = GetTime();
	while ( GetTime() - start < 90000 )
	{
		players = getplayers();
		i = 0;
		while ( i < players.size )
		{
			if ( players[i].playername == late_name && players[i].sessionstate == "spectator" )
			{
				SetDvar( "task11_status", "late_spectator t=" + GetTime() + " player=" + late_name
					+ " ss=spectator h=" + players[i].health + " score=" + players[i].score
					+ " o=" + players[i].origin );
				if ( GetDvar( "task11_wait_shot" ) == "" || GetDvarInt( "task11_wait_shot" ) != 0 )
					task11_schedule_wait_shot( players[i] );
				level.task11b_spectator_at = GetTime();
				return;
			}
			i = i + 1;
		}
		wait 0.25;
	}
	SetDvar( "task11_status", "late_spectator_timeout t=" + GetTime() + " player=" + late_name
		+ " waited_ms=" + ( GetTime() - start ) );
	level.task11b_spectator_at = GetTime();
}

// Logs every sessionstate change of the late joiner (spectator -> playing is the Task 11 proof).
task11_track_late( late_name )
{
	last = "";
	for ( ;; )
	{
		players = getplayers();
		i = 0;
		while ( i < players.size )
		{
			if ( players[i].playername == late_name )
			{
				ss = players[i].sessionstate;
				if ( ss != last )
				{
					SetDvar( "task11_status", "late_state t=" + GetTime() + " player=" + late_name
						+ " ss=" + ss + " h=" + players[i].health + " al=" + IsAlive( players[i] )
						+ " score=" + players[i].score + " o=" + players[i].origin );
					last = ss;
					if ( ss == "playing" )
						return;
				}
			}
			i = i + 1;
		}
		wait 0.25;
	}
}

// Test-only round cleaner. Retail round_wait() returns when get_enemy_count() == 0 AND
// level.zombie_total == 0; the spawner decrements zombie_total as it places each actor, so
// killing the live actors as they appear empties the budget and the round ends normally.
// task11_kill_delay_ms gives the late client time to finish loading the map and reach its
// spectator state before the round is ended (the client log shows the load; the server only
// sees the connect, so the delay covers that window).
task11_kill_round( late_name )
{
	// Wait for task11_wait_spectator: the waiting screenshot must exist before the round ends.
	start = GetTime();
	while ( !IsDefined( level.task11b_spectator_at ) && GetTime() - start < 90000 )
		wait 0.25;
	delay = GetDvarInt( "task11_kill_delay_ms" );
	if ( delay < 0 )
		delay = 20000;
	SetDvar( "task11_status", "kill_wait t=" + GetTime() + " player=" + late_name + " delay_ms=" + delay );
	if ( delay > 0 )
		wait delay / 1000.0;

	level endon( "end_of_round" );
	zt = -1;
	if ( IsDefined( level.zombie_total ) )
		zt = level.zombie_total;
	SetDvar( "task11_status", "kill_start t=" + GetTime() + " ec=" + get_enemy_count() + " zt=" + zt );
	killed = 0;
	ticks = 0;
	for ( ;; )
	{
		zombies = GetAiSpeciesArray( "axis", "all" );
		z = 0;
		while ( z < zombies.size )
		{
			// A test cull is not a player kill: no power-up drop and no score/kill credit.
			zombies[z].no_powerups = true;
			zombies[z] DoDamage( zombies[z].health + 100, zombies[z].origin );
			killed = killed + 1;
			z = z + 1;
		}
		ticks = ticks + 1;
		if ( ticks % 4 == 0 )
		{
			zt = -1;
			if ( IsDefined( level.zombie_total ) )
				zt = level.zombie_total;
			SetDvar( "task11_status", "kill t=" + GetTime() + " ec=" + get_enemy_count()
				+ " zt=" + zt + " z=" + zombies.size + " killed=" + killed );
		}
		wait 0.5;
	}
}

task11_watch_round_end( late_name )
{
	level waittill( "end_of_round" );
	rn = -1;
	if ( IsDefined( level.round_number ) )
		rn = level.round_number;
	SetDvar( "task11_status", "end_of_round t=" + GetTime() + " rn=" + rn + " ec=" + get_enemy_count() );
	start = GetTime();
	while ( GetTime() - start < 30000 )
	{
		players = getplayers();
		i = 0;
		while ( i < players.size )
		{
			if ( players[i].playername == late_name && players[i].sessionstate == "playing" )
			{
				SetDvar( "task11_status", "late_spawn t=" + GetTime() + " player=" + late_name
					+ " ss=" + players[i].sessionstate + " h=" + players[i].health
					+ " al=" + IsAlive( players[i] ) + " score=" + players[i].score
					+ " o=" + players[i].origin );
				if ( !IsDefined( level.task11b_wait_shot_scheduled ) )
					task11_schedule_late_shot( players[i] );
				return;
			}
			i = i + 1;
		}
		wait 0.25;
	}
	SetDvar( "task11_status", "late_spawn_timeout t=" + GetTime() + " player=" + late_name );
}

// Task 11b: the waiting/late-join evidence. Scheduled when the late joiner first reaches the
// spectator state (the client is CA_ACTIVE then, so bo1_clientCommands starts here). The round
// cleaner ends round 1 about 20 s later and kbcoop spawns the player; the later entries take the
// post-spawn scoreboard. One list only: Sys_HeadlessClientCommandsFrame never restarts a list.
task11_schedule_wait_shot( player )
{
	prefix = GetDvar( "task11_shot_prefix" );
	if ( prefix == "" )
		prefix = "task11_late_join";
	cmd = "2000:screenshotJpeg " + prefix
		+ ";3500:+scores;5000:screenshotJpeg " + prefix + "_scores;6500:-scores"
		+ ";30000:+scores;31500:screenshotJpeg " + prefix + "_spawn;33000:-scores";
	player SetClientDvar( "bo1_clientCommands", cmd );
	level.task11b_wait_shot_scheduled = true;
	SetDvar( "task11_status", "late_wait_shot t=" + GetTime() + " player=" + player.playername + " cmd=" + cmd );
}

// Push the evidence screenshots to the late joiner's own client. bo1_clientCommands is a CLIENT
// dvar: SetDvar on the server would not reach a remote client, so SetClientDvar (the same retail
// path Task 9 uses) is required. The scheduler starts when the dvar first becomes non-empty on
// the client's CA_ACTIVE frame, so these offsets are from the spawn, not from client startup.
task11_schedule_late_shot( player )
{
	prefix = GetDvar( "task11_shot_prefix" );
	if ( prefix == "" )
		prefix = "task11_late_join";
	cmd = "2500:+scores;4000:screenshotJpeg " + prefix + ";5500:-scores;7000:+back;8500:-back;10500:screenshotJpeg " + prefix + "_play";
	player SetClientDvar( "bo1_clientCommands", cmd );
	SetDvar( "task11_status", "late_shot t=" + GetTime() + " player=" + player.playername + " cmd=" + cmd );
}
