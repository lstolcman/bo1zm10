// task18shots (Task 18 persistent-points evidence; test-only, not part of the original game).
//
// The launcher adds it with fs_mods for the Task 18 runs. Everything is inert unless
// a task18_* dvar arms it; normal play stays fs_mods kbcoop,task8shots.
//
// What it does on round 1:
//   - optionally gives the subject one real scripted headshot kill (the retail
//     kill-score path, 500 -> 550 at 1-4p) and pushes a "before" Tab shot;
//   - watches kbcoop_points for the subject's "source=restore-store" line after the
//     client is killed and rejoins, then pushes the "after" Tab shot with
//     bo1_clientCommands (the same schedule Task 9/13 used);
//   - logs task18_scores every 2 s so the server log has the before/after values.
//
// Dvars:
//   task18_subject        subject player name (default "Player 1")
//   task18_earn           1 = give the subject one scripted headshot kill at round 1
//   task18_earn_delay_ms  delay after start_of_round before the kill (default 3000)
//   task18_before_prefix  before JPG name (default "task18-before")
//   task18_after_prefix   after JPG name (default "task18-points-rejoin")
//   task18_shot_delay_ms  +scores -> screenshot delay (default 1200)
//   task18_restore_wait_ms max wait for the restore line (default 120000)
#include maps\_utility;
#include common_scripts\utility;
#include maps\_zombiemode_utility;

main_start()
{
	// The first SetDvar of a name is not logged; seed every line.
	SetDvar( "task18_status", "arm t=" + GetTime() );
	SetDvar( "task18_earn", "arm t=" + GetTime() );
	SetDvar( "task18_scores", "arm t=" + GetTime() );
	SetDvar( "task18_shot", "arm t=" + GetTime() );
	level thread task18_watch();
	level thread task18_new_watch();
}

task18_watch()
{
	level waittill( "start_of_round" );
	if ( level.round_number != 1 )
		return;
	subject = GetDvar( "task18_subject" );
	if ( subject == "" )
		subject = "Player 1";
	delay = GetDvarInt( "task18_earn_delay_ms" );
	if ( delay <= 0 )
		delay = 3000;
	wait delay / 1000.0;
	if ( GetDvarInt( "task18_earn" ) != 0 )
	{
		task18_earn( subject );
		task18_push_before_shot( subject );
	}
	level thread task18_log_scores();
	level thread task18_restore_watch( subject );
}

task18_find_player( name )
{
	players = getplayers();
	i = 0;
	while ( i < players.size )
	{
		if ( players[i].playername == name )
			return players[i];
		i = i + 1;
	}
	return undefined;
}

// One scripted headshot kill attributed to the subject: the same DoDamage path the
// retail auto_adjust_enemy_died uses, so the point change is a real game kill.
task18_earn( name )
{
	target = task18_find_player( name );
	if ( !IsDefined( target ) )
	{
		SetDvar( "task18_earn", "t=" + GetTime() + " player=" + name + " result=no_player" );
		return;
	}
	start = GetTime();
	zombies = GetAiSpeciesArray( "axis", "all" );
	while ( zombies.size < 1 && GetTime() - start < 10000 )
	{
		wait 0.5;
		zombies = GetAiSpeciesArray( "axis", "all" );
	}
	if ( zombies.size < 1 )
	{
		SetDvar( "task18_earn", "t=" + GetTime() + " player=" + name + " result=no_zombie" );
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
	SetDvar( "task18_earn", "t=" + GetTime() + " player=" + name + " result=headshot"
		+ " before=" + before + " after=" + after + " k=" + k + " hs=" + hs );
}

task18_shot_delay()
{
	delay = GetDvarInt( "task18_shot_delay_ms" );
	if ( delay <= 0 )
		delay = 1200;
	return delay;
}

task18_push_before_shot( name )
{
	target = task18_find_player( name );
	if ( !IsDefined( target ) )
		return;
	prefix = GetDvar( "task18_before_prefix" );
	if ( prefix == "" )
		prefix = "task18-before";
	delay = task18_shot_delay();
	cmd = "0:+scores;" + delay + ":screenshotJpeg " + prefix + ";" + ( delay + 1200 ) + ":-scores;";
	target SetClientDvar( "bo1_clientCommands", cmd );
	SetDvar( "task18_shot", "t=" + GetTime() + " kind=before client=" + name + " cmd=" + cmd );
}

task18_push_after_shot( name )
{
	target = task18_find_player( name );
	if ( !IsDefined( target ) )
	{
		SetDvar( "task18_shot", "t=" + GetTime() + " kind=after client=" + name + " result=no_player" );
		return;
	}
	prefix = GetDvar( "task18_after_prefix" );
	if ( prefix == "" )
		prefix = "task18-points-rejoin";
	delay = task18_shot_delay();
	cmd = "0:+scores;" + delay + ":screenshotJpeg " + prefix + ";" + ( delay + 1200 ) + ":-scores;";
	target SetClientDvar( "bo1_clientCommands", cmd );
	SetDvar( "task18_shot", "t=" + GetTime() + " kind=after client=" + name + " cmd=" + cmd );
}

task18_restore_watch( subject )
{
	wait_ms = GetDvarInt( "task18_restore_wait_ms" );
	if ( wait_ms <= 0 )
		wait_ms = 120000;
	start = GetTime();
	for ( ;; )
	{
		line = GetDvar( "kbcoop_points" );
		if ( IsSubStr( line, "source=restore-store" ) && IsSubStr( line, "player=" + subject ) )
			break;
		if ( IsSubStr( line, "source=restore " ) && IsSubStr( line, "player=" + subject ) )
			break;
		if ( GetTime() - start > wait_ms )
		{
			SetDvar( "task18_status", "t=" + GetTime() + " restore_watch=timeout subject=" + subject + " last=" + line );
			return;
		}
		wait 0.5;
	}
	SetDvar( "task18_status", "t=" + GetTime() + " restore_watch=restored subject=" + subject + " line=" + line );
	wait 2.0;
	task18_push_after_shot( subject );
}

task18_log_scores()
{
	for ( ;; )
	{
		players = getplayers();
		line = "task18_scores t=" + GetTime() + " n=" + players.size;
		i = 0;
		while ( i < players.size )
		{
			s = 0;
			k = 0;
			hs = 0;
			ss = "";
			if ( IsDefined( players[i].score ) )
				s = players[i].score;
			if ( IsDefined( players[i].kills ) )
				k = players[i].kills;
			if ( IsDefined( players[i].headshots ) )
				hs = players[i].headshots;
			if ( IsDefined( players[i].sessionstate ) )
				ss = players[i].sessionstate;
			line = line + " | " + players[i].playername + " s=" + s + " k=" + k + " hs=" + hs + " ss=" + ss;
			i = i + 1;
		}
		SetDvar( "task18_scores", line );
		wait 2;
	}
}

// A brand-new identity (no store record) that joins mid-round is granted
// bo1_persist_new_points (3200). Log it and take a Tab shot from the observer.
task18_new_watch()
{
	start = GetTime();
	for ( ;; )
	{
		line = GetDvar( "kbcoop_points" );
		if ( IsSubStr( line, "source=new-persist" ) )
			break;
		if ( GetTime() - start > 240000 )
			return;
		wait 0.5;
	}
	SetDvar( "task18_status", "t=" + GetTime() + " new_persist line=" + line );
	wait 2.5;
	observer = GetDvar( "task18_new_shot_player" );
	if ( observer == "" )
		observer = "Player 1";
	target = task18_find_player( observer );
	if ( !IsDefined( target ) )
		return;
	prefix = GetDvar( "task18_new_prefix" );
	if ( prefix == "" )
		prefix = "task18-new";
	delay = task18_shot_delay();
	cmd = "0:+scores;" + delay + ":screenshotJpeg " + prefix + ";" + ( delay + 1200 ) + ":-scores;";
	target SetClientDvar( "bo1_clientCommands", cmd );
	SetDvar( "task18_shot", "t=" + GetTime() + " kind=new client=" + observer + " cmd=" + cmd );
}
