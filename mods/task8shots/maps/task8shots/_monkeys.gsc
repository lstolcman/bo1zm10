// task8shots COSMODROME-ONLY test probe: task8_force_monkeys N.
//
// IMPORTANT: do not reference this file from _shots.gsc or any other always-loaded
// script. It calls maps\_zombiemode_ai_monkey, which only exists on Ascension
// (zombie_cosmodrome). A compile-time reference breaks the server script compile on
// every other map. Observed on Kino before the split:
//   Error: Could not load rawfile "maps/_zombiemode_ai_monkey.gsc".
//   Com_ERROR: Server script compile error Could not find script
//   'maps/_zombiemode_ai_monkey' maps/task8shots/_shots.gsc(1358):
//   maps\_zombiemode_ai_monkey::monkey_round_start();
// For a cosmodrome monkey cell, load this function from a cosmodrome-only mod/zone
// hook (or a temporary build) with task8_force_monkeys set at server start.

task8_force_monkeys_watch()
{
	level endon( "end_game" );
	SetDvar( "task8_monkeys_watch", "start t=0" );
	SetDvar( "task8_monkeys_state", "init 0" );
	SetDvar( "task8_monkeys_spawners", "init 0" );
	SetDvar( "task8_monkeys_zonefix", "init 0" );
	SetDvar( "task8_monkeys_watch", "start t=" + GetTime() );
	polls = 0;
	while ( !IsDefined( level.task8_force_monkeys ) )
	{
		wait 0.5;
		polls++;
		if ( polls % 20 == 0 )
			SetDvar( "task8_monkeys_watch", "poll force=" + GetDvarInt( "task8_force_monkeys" ) + " t=" + GetTime() );
		if ( GetDvarInt( "task8_force_monkeys" ) <= 0 )
			continue;
		level.task8_force_monkeys = GetDvarInt( "task8_force_monkeys" );
	}
	// One pack is enough for the live animation evidence; 9 keeps every state
	// dvar under the 1023-character SetDvar limit even with one origin per monkey.
	if ( level.task8_force_monkeys > 9 )
		level.task8_force_monkeys = 9;
	SetDvar( "task8_monkeys_state", "requested " + level.task8_force_monkeys + " t=" + GetTime() );
	SetDvar( "task8_monkeys_watch", "flag wait t=" + GetTime() );
	while ( !IsDefined( level.flag ) || !IsDefined( level.flag["all_players_connected"] ) )
		wait 0.05;
	flag_wait( "all_players_connected" );
	// The harness sets task8_force_monkeys before the strict round gate opens, so
	// all_players_connected fires while the clients are still spectators. Wait for
	// one in-world player before the pack chooses an enemy.
	live = 0;
	live_tries = 0;
	while ( live_tries < 300 && live <= 0 )
	{
		players = getplayers();
		for ( i = 0; i < players.size; i++ )
		{
			if ( players[i].sessionstate != "spectator" && IsAlive( players[i] ) )
				live++;
		}
		if ( live <= 0 )
		{
			wait 0.5;
			live_tries++;
		}
	}
	SetDvar( "task8_monkeys_watch", "flag ready live=" + live + " t=" + GetTime() );
	if ( live <= 0 )
	{
		SetDvar( "task8_monkeys_state", "no live player after " + live_tries + " polls t=" + GetTime() );
		return;
	}
	// monkey_setup_health() multiplies level.zombie_health, which the round spawner
	// has not set yet when the force runs at the first spawn tick (the observed
	// "pair 'undefined' and '0.25'" script errors killed two monkey think threads).
	// Seed the retail round-1 base health only under the forced path.
	if ( !IsDefined( level.zombie_health ) )
	{
		level.zombie_health = 150;
		SetDvar( "task8_monkeys_state", "seeded zombie_health=150 t=" + GetTime() );
	}
	init_done = 0;
	if ( IsDefined( level.num_monkey_zombies ) )
		init_done = 1;
	spawners = 0;
	if ( IsDefined( level.monkey_zombie_spawners ) )
		spawners = level.monkey_zombie_spawners.size;
	SetDvar( "task8_monkeys_state", "players_ready spawners=" + spawners + " init=" + init_done + " t=" + GetTime() );
	if ( spawners <= 0 )
	{
		SetDvar( "task8_monkeys_state", "no monkey_zombie_spawner on the map t=" + GetTime() );
		return;
	}
	if ( !IsDefined( level.monkey_pack ) || !IsDefined( level.monkey_zombie_spawners ) )
	{
		SetDvar( "task8_monkeys_state", "monkey module not initialized t=" + GetTime() );
		return;
	}
	// Spawner -> zone map (zone names come from the map's actor_zombie_monkey_01
	// script_noteworthy fields). Truncated after eight spawners so the dvar fits.
	line = "spawners=" + spawners;
	shown = 0;
	for ( i = 0; i < level.monkey_zombie_spawners.size; i++ )
	{
		if ( shown >= 8 )
		{
			line = line + " +" + ( level.monkey_zombie_spawners.size - shown );
			break;
		}
		s = level.monkey_zombie_spawners[i];
		zone_on = 0;
		zone_name = "none";
		if ( IsDefined( s.script_noteworthy ) )
		{
			zone_name = s.script_noteworthy;
			if ( IsDefined( level.zones ) && IsDefined( level.zones[ zone_name ] ) && level.zones[ zone_name ].is_enabled )
				zone_on = 1;
		}
		line = line + " " + zone_name + "=" + zone_on + "@" + s.origin[0] + "," + s.origin[1] + "," + s.origin[2];
		shown++;
	}
	SetDvar( "task8_monkeys_spawners", line );

	// Retail round setup (cosmodrome's monkey_round_tracker would call this after
	// power_on + perk_bought). monkey_pack_spawn is called separately so the pack
	// size is the probe's N instead of the retail 3.
	maps\_zombiemode_ai_monkey::monkey_round_start();
	enabled = 0;
	if ( IsDefined( level.current_monkey_spawners ) )
		enabled = level.current_monkey_spawners.size;
	SetDvar( "task8_monkeys_state", "round_start spawners=" + spawners + " enabled=" + enabled
		+ " pack_max=" + level.monkey_pack_max + " t=" + GetTime() );
	if ( enabled <= 0 )
	{
		// Test-only fallback, logged: round 1 has only the starting zone enabled.
		fixed = "";
		for ( i = 0; i < level.monkey_zombie_spawners.size; i++ )
		{
			if ( !IsDefined( level.monkey_zombie_spawners[i].script_noteworthy ) )
				continue;
			zone = level.monkey_zombie_spawners[i].script_noteworthy;
			if ( !IsDefined( level.zones ) || !IsDefined( level.zones[ zone ] ) )
				continue;
			if ( level.zones[ zone ].is_enabled )
				continue;
			maps\_zombiemode_zone_manager::enable_zone( zone );
			fixed = fixed + zone + ",";
		}
		SetDvar( "task8_monkeys_zonefix", "enabled " + fixed + " t=" + GetTime() );
		maps\_zombiemode_ai_monkey::monkey_setup_spawners();
		enabled = 0;
		if ( IsDefined( level.current_monkey_spawners ) )
			enabled = level.current_monkey_spawners.size;
		SetDvar( "task8_monkeys_state", "zone_fallback enabled=" + enabled + "/" + spawners + " t=" + GetTime() );
		if ( enabled <= 0 )
		{
			SetDvar( "task8_monkeys_state", "no_enabled_spawner abort t=" + GetTime() );
			return;
		}
	}
	level.monkeys_per_pack = level.task8_force_monkeys;
	SetDvar( "task8_monkeys_state", "spawning requested=" + level.monkeys_per_pack
		+ " enabled=" + enabled + " t=" + GetTime() );
	level maps\_zombiemode_ai_monkey::monkey_pack_spawn();

	// monkey_pack_think waits 2.2-4.4 s between monkey spawns and then sets
	// spawning_done on the newest pack.
	tries = 0;
	while ( tries < 45 )
	{
		wait 1;
		tries++;
		if ( IsDefined( level.monkey_pack ) && level.monkey_pack.size > 0 )
		{
			pack = level.monkey_pack[ level.monkey_pack.size - 1 ];
			if ( IsDefined( pack.spawning_done ) && pack.spawning_done )
				break;
		}
		if ( tries % 5 == 0 )
			SetDvar( "task8_monkeys_state", "spawning tries=" + tries
				+ " spawned=" + level.num_monkey_zombies + " t=" + GetTime() );
	}
	line = "spawned=" + level.num_monkey_zombies + "/" + level.task8_force_monkeys
		+ " packs=" + level.monkey_pack.size + " tries=" + tries;
	for ( i = 0; i < level.monkey_pack.size; i++ )
	{
		pack = level.monkey_pack[i];
		if ( !IsDefined( pack.monkeys ) )
			continue;
		for ( j = 0; j < pack.monkeys.size; j++ )
		{
			m = pack.monkeys[j];
			if ( !IsDefined( m ) )
				continue;
			alive = 0;
			if ( IsAlive( m ) )
				alive = 1;
			line = line + " e" + m GetEntityNumber() + " a" + alive + "@" + m.origin[0] + "," + m.origin[1] + "," + m.origin[2];
		}
	}
	SetDvar( "task8_monkeys_state", line );
	// One live follow-up: same entity list, so the engine actorsnap/animcmd lines
	// can be matched to the forced pack.
	wait 30;
	line = "live30 spawned=" + level.num_monkey_zombies + " t=" + GetTime();
	for ( i = 0; i < level.monkey_pack.size; i++ )
	{
		pack = level.monkey_pack[i];
		if ( !IsDefined( pack.monkeys ) )
			continue;
		for ( j = 0; j < pack.monkeys.size; j++ )
		{
			m = pack.monkeys[j];
			if ( !IsDefined( m ) )
				continue;
			alive = 0;
			if ( IsAlive( m ) )
				alive = 1;
			line = line + " e" + m GetEntityNumber() + " a" + alive + "@" + m.origin[0] + "," + m.origin[1] + "," + m.origin[2];
		}
	}
	SetDvar( "task8_monkeys_state", line );
}
