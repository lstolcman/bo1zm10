#include maps\_utility;
#include common_scripts\utility;

// ZCAP MOD - not part of the original game. Loaded with +set fs_mods "zcap".
// Live zombie cap = max( 24, connected_players * 6 ):
//   1-4 players 24, 5p 30, 6p 36, 7p 42, 8p 48, 9p 54, 10p 60.
// The player count is read every 0.5 s with getplayers().size, so it follows joins and disconnects.
// Dvar:
//   zcap 0/1 (default 1 when loaded): 0 keeps the retail cap of 24.
// The engine actor cap comes from bo1_mod_maxactors (engine default 84; 32 if missing or below 32). Player-scaled mode clamps
// the limit to (engine_max - 8), floored at 24, leaving 8 actor slots for specials like retail's 24 of 32. With the
// launchers' bo1_mod_maxactors 84 this does not bind (max 76, 10p = 60). Do not load together with mods/horde: both
// write level.zombie_ai_limit.

main_end()
{
	if ( IsDefined( level.zcap_started ) )
	{
		return;
	}
	level.zcap_started = true;
	if ( GetDvar( #"zcap" ) == "" )
	{
		SetDvar( "zcap", "1" );
	}
	level thread zcap_watch();
}


zcap_engine_max()
{
	engine_max = GetDvarInt( #"bo1_mod_maxactors" );
	if ( engine_max < 32 )
	{
		engine_max = 32;
	}
	return engine_max;
}


// level.zombie_ai_limit is read by retail round_spawning() before every spawn; SetAILimit() is the engine cap
zcap_watch()
{
	// wait for retail initialization (level.zombie_vars and the retail cap) to run first
	wait( 0.5 );
	last = -1;
	for ( ;; )
	{
		engine_max = zcap_engine_max();
		players = getplayers().size;
		if ( GetDvarInt( #"zcap" ) == 0 )
		{
			limit = 24;
		}
		else
		{
			limit = players * 6;
			if ( limit < 24 )
			{
				limit = 24;
			}
			max_limit = engine_max - 8;
			if ( max_limit < 24 )
			{
				max_limit = 24;
			}
			if ( limit > max_limit )
			{
				limit = max_limit;
			}
		}
		if ( limit != last )
		{
			level.zombie_ai_limit = limit;
			SetAILimit( limit );
			// above retail's 24, turn off retail's 30 s stuck-zombie failsafe (mirrors mods/horde)
			if ( IsDefined( level.zombie_vars ) )
			{
				level.zombie_vars["zombie_use_failsafe"] = ( limit <= 24 );
			}
			LogPrint( "zcap: players " + players + " limit " + limit + " (engine actors " + engine_max + ") t " + GetTime() + "\n" );
			last = limit;
		}
		wait( 0.5 );
	}
}
