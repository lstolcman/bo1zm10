// task11ded (Task 11 dedicated-server late-join evidence; not part of the original game).
// The mod stack runs _zombiemode_ffotd::main_start before the retail zombie game installs its
// overrides, so the thread below sees the whole game (see mods/_stack/maps/_zombiemode_ffotd.gsc).
register()
{
	maps\_modstack::add( "_zombiemode_ffotd::main_start", maps\task11ded\_task11ded::main_start );
}
