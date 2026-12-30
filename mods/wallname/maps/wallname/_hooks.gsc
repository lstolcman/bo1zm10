// WALLNAME MOD - not part of the original game. With +set fs_mods "... wallname" (mods/_stack/maps/_modstack.gsc):
// keep the wall-buy gun name in the prompt after the first purchase. The default launchers load it in fs_mods.

register()
{
	maps\_modstack::add( "_zombiemode_ffotd::main_end", maps\wallname\_wallname::main );
	maps\_modstack::add( "zombie_pentagon_ffotd::main_end", maps\wallname\_wallname::main );
}
