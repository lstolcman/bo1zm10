// task13scale (Task 13 snapshot/bandwidth/zombie-scaling evidence; not part of the original game).
// The mod stack runs _zombiemode_ffotd::main_start before the retail zombie game installs its
// overrides, so the thread below sees the whole game (see mods/_stack/maps/_zombiemode_ffotd.gsc).
register()
{
	maps\_modstack::add( "_zombiemode_ffotd::main_start", maps\task13scale\_task13scale::main_start );
}
