// task13scale (Task 13, snapshot/bandwidth/zombie-scaling evidence; not part of the original game).
//
// Test-only. It does NOT change normal play (the base game never loads it): the launcher adds it with
// fs_mods for the Task 13 evidence runs, and everything is inert unless a task13_* dvar arms it.
//
// What it logs (SetDvar lines, so they land in the server console log next to the retail lines):
//   task13_round t=... rn=... n=... budget=... zt=... ec=... ai_limit=... max_ai=... per=...
//       expected=...   (at start_of_round + 1 s; budget = level.zombie_total + get_enemy_count())
//   task13_scores ... | <name> s=<points> k=<kills> hs=<headshots> ...   (the Tab columns' source)
//   task13_sample rn=... max_ec=... ai_limit=... waited_ms=...            (after the sample window)
//   task13_cap rn=... ec=... zt=... ai_limit=... time_to_cap_ms=...       (the 24-live cap reached)
//   task13_capdrain rn=... zt_start=... zt_end=... killed=... ec=...      (spawning continues at the cap)
//   task13_clean rn=... killed=... ec=... zt=...                          (round emptied)
//   task13_earn ... before=... after=... k=... hs=...                     (one scripted headshot kill)
//   task13_shot ... client=... found=... cmd=...                          (screenshot command pushed)
//
// Test-only round progression: a passive 10-client test never shoots, so with
// task13_kill_zombies 1 the cleaner kills the live axis actors with DoDamage (no power-up, no
// score credit) and sets level.zombie_total 0 to end the round; the retail round_wait then raises
// end_of_round normally. Rounds 1..cap_round-1 are sampled for wait_ms and then emptied; the
// cap_round is held at the live cap, screenshotted, then drained for drain_ms to show that the
// spawner keeps consuming the round budget while the 24-live cap holds. That is the measurement
// the Task 13 doc cites; the cleaner changes no retail constant.
//
// Dvars (all optional; defaults keep it inert):
//   task13_kill_zombies 1        arm the cleaner (default 0)
//   task13_max_round N           last round the cleaner acts on (default 0 = no limit)
//   task13_wait_ms N             sample window before emptying a normal round (default 8000)
//   task13_cap_round N           round held at level.zombie_ai_limit (default 0 = none)
//   task13_cap_wait_ms N         max wait for the cap (default 90000)
//   task13_drain_ms N            kill-and-refill window at the cap (default 20000)
//   task13_shot_round N          round whose start pushes a scoreboard shot (default 0 = off)
//   task13_shot_client NAME      client for that shot (default "Player 1")
//   task13_shot_prefix NAME      JPEG name (default "task13_scoreboard")
//   task13_shot_delay_ms N       +scores -> screenshot delay (default 2500)
//   task13_shot_round2 N         second round (the cap round) shot (default 0 = off)
//   task13_shot_client2 NAME     client for the second shot (default "Player 2")
//   task13_shot_prefix2 NAME     JPEG name (default "task13_scaling")
//   task13_shot_hold_ms N        hold after the second trigger before the drain (default 16000)
//   task13_earn_player NAME      at the first shot round, give this player one scripted headshot
//                                kill, so the Tab kills/headshots columns show a real non-zero row
//                                (default "" = off)
//   task13_zinfo_toggle 1        turn the optional zinfo Tab counter off for the clean row-layout
//                                shot, then on again for the cap shot (default 0 = leave it)
#include maps\_utility;
#include common_scripts\utility;
#include maps\_zombiemode_utility;

main_start()
{
	// The first SetDvar of a name is not logged; seed every line so the first real value shows up.
	SetDvar( "task13_scale", "arm t=" + GetTime() + " map=" + GetDvar( "mapname" ) );
	SetDvar( "task13_round", "arm t=" + GetTime() );
	SetDvar( "task13_scores", "arm t=" + GetTime() );
	SetDvar( "task13_sample", "arm t=" + GetTime() );
	SetDvar( "task13_cap", "arm t=" + GetTime() );
	SetDvar( "task13_capdrain", "arm t=" + GetTime() );
	SetDvar( "task13_clean", "arm t=" + GetTime() );
	SetDvar( "task13_earn", "arm t=" + GetTime() );
	SetDvar( "task13_shot", "arm t=" + GetTime() );
	SetDvar( "task13_activity", "arm t=" + GetTime() );
	level thread task13_watch();
}

task13_watch()
{
	max_round = GetDvarInt( "task13_max_round" );
	for ( ;; )
	{
		level waittill( "start_of_round" );
		rn = level.round_number;
		if ( max_round > 0 && rn > max_round )
			return;
		level thread task13_round_start( rn );
		if ( GetDvarInt( "task13_kill_zombies" ) != 0 )
			level thread task13_round_control( rn );
		if ( max_round > 0 && rn >= max_round )
			return; // the last round's control thread runs on its own
	}
}

// One line per round, 1 s after start_of_round: the retail budget (remaining spawns + live AI at
// that instant), the live cap and the values the formula uses. expected= is the same formula read
// back from level.zombie_vars, so a mismatch in the table is visible in the log.
task13_round_start( rn )
{
	if ( rn == 1 )
	{
		task13_start_activity();
		if ( GetDvarInt( "task13_zinfo_toggle" ) != 0 )
			SetDvar( "zinfo", "0" ); // clean row-layout shot; the cap shot turns it back on
	}
	wait 1.0;
	n = getplayers().size;
	zt = -1;
	if ( IsDefined( level.zombie_total ) )
		zt = level.zombie_total;
	ec = get_enemy_count();
	budget = -1;
	if ( zt >= 0 )
		budget = zt + ec;
	ai_limit = -1;
	if ( IsDefined( level.zombie_ai_limit ) )
		ai_limit = level.zombie_ai_limit;
	line = "task13_round t=" + GetTime() + " rn=" + rn + " n=" + n
		+ " budget=" + budget + " zt=" + zt + " ec=" + ec
		+ " ai_limit=" + ai_limit
		+ " max_ai=" + level.zombie_vars["zombie_max_ai"]
		+ " per=" + level.zombie_vars["zombie_ai_per_player"]
		+ " expected=" + task13_expected_budget( n, rn );
	SetDvar( "task13_round", line );
	task13_log_scores( rn );

	if ( rn == GetDvarInt( "task13_shot_round" ) && GetDvar( "task13_shot_prefix" ) != "" )
		task13_schedule_shot( rn, 1 );
}

task13_log_scores( rn )
{
	players = getplayers();
	line = "task13_scores t=" + GetTime() + " rn=" + rn + " n=" + players.size;
	i = 0;
	while ( i < players.size )
	{
		s = 0;
		k = 0;
		hs = 0;
		if ( IsDefined( players[i].score ) )
			s = players[i].score;
		if ( IsDefined( players[i].kills ) )
			k = players[i].kills;
		if ( IsDefined( players[i].headshots ) )
			hs = players[i].headshots;
		line = line + " | " + players[i].playername + " s=" + s + " k=" + k + " hs=" + hs;
		i = i + 1;
	}
	SetDvar( "task13_scores", line );
}

// The retail budget formula, read from the level vars: zombie_max_ai + (n-1)*zombie_ai_per_player
// with the round multiplier, then the round 1..5 fraction (default_max_zombie_func).
task13_expected_budget( n, rn )
{
	max = level.zombie_vars["zombie_max_ai"];
	per = level.zombie_vars["zombie_ai_per_player"];
	mult = rn / 5;
	if ( mult < 1 )
		mult = 1;
	if ( rn >= 10 )
		mult = mult * rn * 0.15;
	if ( n == 1 )
		max = max + int( 0.5 * per * mult );
	else
		max = max + int( ( n - 1 ) * per * mult );
	factor = 1.0;
	if ( rn == 1 )
		factor = 0.25;
	else if ( rn < 3 )
		factor = 0.3;
	else if ( rn < 4 )
		factor = 0.5;
	else if ( rn < 5 )
		factor = 0.7;
	else if ( rn < 6 )
		factor = 0.9;
	return int( max * factor );
}

task13_round_control( rn )
{
	max_round = GetDvarInt( "task13_max_round" );
	if ( max_round > 0 && rn > max_round )
		return;
	cap_round = GetDvarInt( "task13_cap_round" );
	if ( cap_round > 0 && rn == cap_round )
	{
		task13_cap_control( rn );
		return;
	}

	wait_ms = GetDvarInt( "task13_wait_ms" );
	if ( wait_ms <= 0 )
		wait_ms = 8000;
	start = GetTime();
	maxec = 0;
	while ( GetTime() - start < wait_ms )
	{
		ec = get_enemy_count();
		if ( ec > maxec )
			maxec = ec;
		wait 0.5;
	}
	ai_limit = -1;
	if ( IsDefined( level.zombie_ai_limit ) )
		ai_limit = level.zombie_ai_limit;
	SetDvar( "task13_sample", "t=" + GetTime() + " rn=" + rn + " max_ec=" + maxec
		+ " ai_limit=" + ai_limit + " waited_ms=" + wait_ms );
	level.zombie_total = 0;
	task13_kill_all( rn );
}

// The cap round: wait until the live count reaches level.zombie_ai_limit while the round still has
// unspawned zombies, take the scaling screenshot there, then kill for drain_ms and record how far
// level.zombie_total fell. A falling zt at a flat 24 live proves the cap throttles, not starves.
task13_cap_control( rn )
{
	cap_wait = GetDvarInt( "task13_cap_wait_ms" );
	if ( cap_wait <= 0 )
		cap_wait = 90000;
	start = GetTime();
	maxec = 0;
	cap_at = -1;
	zt_at_cap = -1;
	ec_at_cap = 0;
	ai_limit = -1;
	if ( IsDefined( level.zombie_ai_limit ) )
		ai_limit = level.zombie_ai_limit;
	while ( GetTime() - start < cap_wait )
	{
		ec = get_enemy_count();
		zt = -1;
		if ( IsDefined( level.zombie_total ) )
			zt = level.zombie_total;
		if ( ec > maxec )
			maxec = ec;
		if ( ai_limit > 0 && zt > 0 && ec >= ai_limit )
		{
			cap_at = GetTime();
			zt_at_cap = zt;
			ec_at_cap = ec;
			break;
		}
		wait 0.5;
	}
	if ( cap_at < 0 )
	{
		SetDvar( "task13_cap", "t=" + GetTime() + " rn=" + rn + " result=timeout"
			+ " max_ec=" + maxec + " ai_limit=" + ai_limit + " waited_ms=" + ( GetTime() - start ) );
	}
	else
	{
		SetDvar( "task13_cap", "t=" + GetTime() + " rn=" + rn + " result=reached"
			+ " ec=" + ec_at_cap + " zt=" + zt_at_cap + " ai_limit=" + ai_limit
			+ " time_to_cap_ms=" + ( cap_at - start ) );
	}

	if ( rn == GetDvarInt( "task13_shot_round2" ) && GetDvar( "task13_shot_prefix2" ) != "" )
	{
		if ( GetDvarInt( "task13_zinfo_toggle" ) != 0 )
			SetDvar( "zinfo", "1" ); // the scaled live/left count is the point of this shot
		task13_schedule_shot( rn, 2 );
	}

	hold = GetDvarInt( "task13_shot_hold_ms" );
	if ( hold <= 0 )
		hold = 16000;
	if ( cap_at > 0 && hold > 0 )
		wait hold / 1000.0;

	drain_ms = GetDvarInt( "task13_drain_ms" );
	if ( drain_ms <= 0 )
		drain_ms = 20000;
	zt0 = -1;
	if ( IsDefined( level.zombie_total ) )
		zt0 = level.zombie_total;
	killed = 0;
	drain_start = GetTime();
	while ( GetTime() - drain_start < drain_ms )
	{
		zombies = GetAiSpeciesArray( "axis", "all" );
		z = 0;
		while ( z < zombies.size )
		{
			zombies[z].no_powerups = true;
			zombies[z] DoDamage( zombies[z].health + 100, zombies[z].origin );
			killed = killed + 1;
			z = z + 1;
		}
		wait 1.5;
	}
	zt1 = -1;
	if ( IsDefined( level.zombie_total ) )
		zt1 = level.zombie_total;
	SetDvar( "task13_capdrain", "t=" + GetTime() + " rn=" + rn
		+ " zt_start=" + zt0 + " zt_end=" + zt1 + " killed=" + killed
		+ " ec=" + get_enemy_count() + " drain_ms=" + drain_ms );
	level.zombie_total = 0;
	task13_kill_all( rn );
}

task13_kill_all( rn )
{
	killed = 0;
	start = GetTime();
	for ( ;; )
	{
		zombies = GetAiSpeciesArray( "axis", "all" );
		z = 0;
		while ( z < zombies.size )
		{
			zombies[z].no_powerups = true;
			zombies[z] DoDamage( zombies[z].health + 100, zombies[z].origin );
			killed = killed + 1;
			z = z + 1;
		}
		zt = -1;
		if ( IsDefined( level.zombie_total ) )
			zt = level.zombie_total;
		ec = get_enemy_count();
		if ( ec <= 0 && ( zt <= 0 || zt == -1 ) )
		{
			SetDvar( "task13_clean", "t=" + GetTime() + " rn=" + rn + " killed=" + killed
				+ " ec=" + ec + " zt=" + zt );
			return;
		}
		if ( GetTime() - start > 120000 )
		{
			SetDvar( "task13_clean", "t=" + GetTime() + " rn=" + rn + " result=timeout"
				+ " killed=" + killed + " ec=" + ec + " zt=" + zt );
			return;
		}
		wait 0.5;
	}
}

// One scripted headshot kill attributed to a player: the Tab kills/headshots columns then show a
// real non-zero row (the game's own kill-scoring path, not a test constant).
task13_earn( name )
{
	target = undefined;
	players = getplayers();
	i = 0;
	while ( i < players.size )
	{
		if ( players[i].playername == name )
			target = players[i];
		i = i + 1;
	}
	if ( !IsDefined( target ) )
	{
		SetDvar( "task13_earn", "t=" + GetTime() + " player=" + name + " result=no_player" );
		return;
	}
	start = GetTime();
	zombies = GetAiSpeciesArray( "axis", "all" );
	while ( zombies.size < 1 && GetTime() - start < 8000 )
	{
		wait 0.5;
		zombies = GetAiSpeciesArray( "axis", "all" );
	}
	if ( zombies.size < 1 )
	{
		SetDvar( "task13_earn", "t=" + GetTime() + " player=" + name + " result=no_zombie" );
		return;
	}
	before = 0;
	if ( IsDefined( target.score ) )
		before = target.score;
	z = zombies[0];
	z.no_powerups = true;
	z DoDamage( z.health + 666, z.origin + ( 0, 0, 60 ), target, undefined, "riflebullet", "head" );
	wait 0.75;
	after = 0;
	k = 0;
	hs = 0;
	if ( IsDefined( target.score ) )
		after = target.score;
	if ( IsDefined( target.kills ) )
		k = target.kills;
	if ( IsDefined( target.headshots ) )
		hs = target.headshots;
	SetDvar( "task13_earn", "t=" + GetTime() + " player=" + name + " result=headshot"
		+ " before=" + before + " after=" + after + " k=" + k + " hs=" + hs );
}

// The bo1_clientCommands schedule (win_main.cpp, headless client only) runs once per client
// process. The first round's shot and the cap round's shot therefore go to different clients in
// the 10-player run; the 6/8-player runs only use the first one.
//
// A passive client is kicked by g_inactivity 120 if it sends no usercmd for 120 s, which killed
// every client at t=162 s in the first Task 13 run (the empty reset then restarted the map before
// round 6). The schedule therefore also sends a harmless +back pulse every 20 s to every client;
// g_active_mp.cpp:404-407 counts a non-zero forwardmove/rightmove, and +back sets forwardmove
// without walking out of the spawn room (the player presses against the back wall). The cap-round
// client's list has already run some of those commands by then, so its shot list repeats 20
// harmless commands first: win_main.cpp skips the entries below s_clientCommandsRun and only
// checks the offsets of the entries it has not run yet.
task13_activity_cmd()
{
	cmd = "";
	t = 20000;
	while ( t <= 160000 )
	{
		cmd = cmd + t + ":+back;" + ( t + 500 ) + ":-back;";
		t = t + 20000;
	}
	return cmd;
}

task13_start_activity()
{
	start = GetTime();
	level.task13_activity_start = start;
	shot_client = "";
	if ( GetDvarInt( "task13_shot_round" ) == 1 && GetDvar( "task13_shot_prefix" ) != "" )
	{
		shot_client = GetDvar( "task13_shot_client" );
		if ( shot_client == "" )
			shot_client = "Player 1";
	}
	cmd = task13_activity_cmd();
	players = getplayers();
	i = 0;
	while ( i < players.size )
	{
		if ( players[i].playername != shot_client )
			players[i] SetClientDvar( "bo1_clientCommands", cmd );
		i = i + 1;
	}
	SetDvar( "task13_activity", "t=" + GetTime() + " start=" + start
		+ " exclude=" + shot_client + " cmd=" + cmd );
}

task13_schedule_shot( rn, which )
{
	if ( which == 1 )
	{
		client = GetDvar( "task13_shot_client" );
		if ( client == "" )
			client = "Player 1";
		prefix = GetDvar( "task13_shot_prefix" );
		if ( prefix == "" )
			prefix = "task13_scoreboard";
		delay = GetDvarInt( "task13_shot_delay_ms" );
		if ( delay <= 0 )
			delay = 2500;
		earn = GetDvar( "task13_earn_player" );
		if ( earn != "" )
			task13_earn( earn );
		cmd = delay + ":+scores;" + ( delay + 1500 ) + ":screenshotJpeg " + prefix
			+ ";" + ( delay + 3500 ) + ":-scores;" + task13_activity_cmd();
	}
	else
	{
		client = GetDvar( "task13_shot_client2" );
		if ( client == "" )
			client = "Player 2";
		prefix = GetDvar( "task13_shot_prefix2" );
		if ( prefix == "" )
			prefix = "task13_scaling";
		// The client has run its activity list for the whole round; the new list repeats enough
		// harmless entries to pass s_clientCommandsRun, then schedules the shot in the future
		// relative to the list start (the same clock as GetTime() - level.task13_activity_start).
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
		delay = now + 10000;
		cmd = dummy + delay + ":+scores;" + ( delay + 2000 ) + ":screenshotJpeg " + prefix
			+ ";" + ( delay + 4000 ) + ":-scores";
	}
	task13_push_shot( client, cmd, rn, which );
}

task13_push_shot( want, cmd, rn, which )
{
	players = getplayers();
	found = false;
	i = 0;
	while ( i < players.size )
	{
		if ( players[i].playername == want )
		{
			players[i] SetClientDvar( "bo1_clientCommands", cmd );
			found = true;
		}
		i = i + 1;
	}
	SetDvar( "task13_shot", "t=" + GetTime() + " rn=" + rn + " which=" + which
		+ " client=" + want + " found=" + found + " cmd=" + cmd );
}
