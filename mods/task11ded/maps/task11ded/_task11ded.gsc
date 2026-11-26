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
//   task11_kill_delay_ms N       wait N ms after the late joiner is seen before killing the round (default 20000)
//   task11_shot_prefix NAME      screenshot file prefix (default task11_late_join)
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
	level thread task11_watch();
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
	level thread task11_kill_round( late_name );
	level thread task11_watch_round_end( late_name );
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
				task11_schedule_late_shot( players[i] );
				return;
			}
			i = i + 1;
		}
		wait 0.25;
	}
	SetDvar( "task11_status", "late_spawn_timeout t=" + GetTime() + " player=" + late_name );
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
