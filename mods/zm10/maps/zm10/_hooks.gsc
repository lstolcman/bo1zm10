// ZM10 MOD - not part of the original game. With +set fs_mods "... zm10" (mods/_stack/maps/_modstack.gsc):
// umbrella default mod (future home for zombie features); currently carries the wall-buy gun-name hint fix:
// keep the wall-buy gun name in the prompt after the first purchase. The default launchers load zm10 in fs_mods.

register()
{
	maps\_modstack::add( "_zombiemode_ffotd::main_end", maps\zm10\_wallname::main );
	maps\_modstack::add( "zombie_pentagon_ffotd::main_end", maps\zm10\_wallname::main );
}
