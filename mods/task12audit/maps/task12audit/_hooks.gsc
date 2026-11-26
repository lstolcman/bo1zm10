// task12audit (Task 12 retail-GSC risk audit evidence; not part of the original game).
// The mod stack runs _zombiemode_ffotd::main_start before the retail zombie game installs its
// overrides, so this thread can read the retail level vars after difficulty_init and every round.
register()
{
	maps\_modstack::add( "_zombiemode_ffotd::main_start", maps\task12audit\_task12audit::main_start );
}
