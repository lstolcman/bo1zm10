// task18shots (Task 18 persistent-points evidence; test-only, not part of the original game).
// The mod stack runs _zombiemode_ffotd::main_start before the retail zombie game installs its
// overrides, so the thread below sees the whole game (see mods/_stack/maps/_zombiemode_ffotd.gsc).
register()
{
	maps\_modstack::add( "_zombiemode_ffotd::main_start", maps\task18shots\_task18shots::main_start );
}
