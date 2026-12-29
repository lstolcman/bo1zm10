// ZCAP MOD - not part of the original game. Loaded with +set fs_mods "zcap" (mods/_stack/maps/_modstack.gsc).
// Live zombie cap scaled by how many players are connected; registered in the fs_mods base hooks.

register()
{
	// Five's own "fix for the day" hook, end of maps\zombie_pentagon::main()
	maps\_modstack::add( "zombie_pentagon_ffotd::main_end", maps\zcap\_zcap::main_end );
	// every other map: the shared hook of maps\_zombiemode::main()
	maps\_modstack::add( "_zombiemode_ffotd::main_end", ::main_end_any_map );
}

// Five keeps its own hook (above); every other map gets zcap here. Skip the shared hook on Five and if already started.
main_end_any_map()
{
	if ( Tolower( GetDvar( #"mapname" ) ) == "zombie_pentagon" || IsDefined( level.zcap_started ) )
	{
		return;
	}
	maps\zcap\_zcap::main_end();
}
