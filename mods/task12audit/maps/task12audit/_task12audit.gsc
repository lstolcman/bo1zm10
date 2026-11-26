// task12audit (Task 12, retail zombie GSC 10-player risk audit; not part of the original game).
//
// Read-only evidence: no gameplay changes. At start_of_round (and 10 s later) it logs the retail
// values the Task 12 audit cites, so the docs can show the live game state next to the GSC source:
//
//   task12_audit t=<ms> event=<label> n=<players.size> expected=<getnumexpectedplayers()>
//       connected=<getnumconnectedplayers()> score_key=zombie_score_start_<n>p
//       score_start=<level.zombie_vars[key]> max_ai=<zombie_max_ai>
//       ai_per_player=<zombie_ai_per_player> ai_limit=<level.zombie_ai_limit>
//       zombie_total=<level.zombie_total> ec=<get_enemy_count()>
//       structs=<initial_spawn_points count> | <name> e=<entity_num> s=<score> ss=<sessionstate> ...
//
// The dvar is a string; SetDvar logs every change, so the two lines land in the server log. A
// dvar string is capped at 1023 characters, which is enough for 10 players at ~60 chars each.
//
// Dvars:
//   task12_audit_probe_ms N   delay before the second line (default 10000)
#include maps\_utility;
#include common_scripts\utility;
#include maps\_zombiemode_utility;

main_start()
{
	// The first SetDvar of a name is not logged; seed it so the first real line shows up.
	SetDvar( "task12_audit", "arm t=" + GetTime() + " map=" + GetDvar( "mapname" ) );
	level thread task12_watch();
}

task12_watch()
{
	for ( ;; )
	{
		level waittill( "start_of_round" );
		wait 1.0;
		task12_log( "start_of_round" );

		delay = GetDvarInt( "task12_audit_probe_ms" );
		if ( delay <= 0 )
			delay = 10000;
		wait delay / 1000.0;
		task12_log( "round+" + ( delay / 1000 ) + "s" );
	}
}

task12_log( label )
{
	players = getplayers();
	n = players.size;

	score_key = "zombie_score_start_" + n + "p";
	score_start = -1;
	if ( IsDefined( level.zombie_vars[score_key] ) )
		score_start = level.zombie_vars[score_key];

	ai_limit = -1;
	if ( IsDefined( level.zombie_ai_limit ) )
		ai_limit = level.zombie_ai_limit;

	zt = -1;
	if ( IsDefined( level.zombie_total ) )
		zt = level.zombie_total;

	structs = getstructarray( "initial_spawn_points", "targetname" );

	line = "task12_audit t=" + GetTime() + " event=" + label
		+ " n=" + n + " expected=" + getnumexpectedplayers()
		+ " connected=" + getnumconnectedplayers()
		+ " score_key=" + score_key + " score_start=" + score_start
		+ " max_ai=" + level.zombie_vars["zombie_max_ai"]
		+ " ai_per_player=" + level.zombie_vars["zombie_ai_per_player"]
		+ " ai_limit=" + ai_limit
		+ " zombie_total=" + zt + " ec=" + get_enemy_count()
		+ " structs=" + structs.size;

	i = 0;
	while ( i < players.size )
	{
		s = -1;
		e = -1;
		if ( IsDefined( players[i].score ) )
			s = players[i].score;
		if ( IsDefined( players[i].entity_num ) )
			e = players[i].entity_num;
		line = line + " | " + players[i].playername + " e=" + e + " s=" + s
			+ " ss=" + players[i].sessionstate;
		i = i + 1;
	}

	SetDvar( "task12_audit", line );
}
