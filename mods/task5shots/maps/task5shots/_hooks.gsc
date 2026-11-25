// task5shots (iteration 2, task 5, 2026-11-25): not part of the original game.
// 4-player visible screenshot run on Nacht der Untoten. Hooks the fix-for-the-day
// script like mods/task4shots; Five calls its own zombie_pentagon_ffotd, the other
// zombie maps use the shared _zombiemode_ffotd. See maps\task5shots\_shots.gsc.
register()
{
	maps\_modstack::add( "zombie_pentagon_ffotd::main_start", maps\task5shots\_shots::main_start );
	maps\_modstack::add( "zombie_pentagon_ffotd::main_end", maps\task5shots\_shots::main_end );
	maps\_modstack::add( "_zombiemode_ffotd::main_start", maps\task5shots\_shots::main_start );
	maps\_modstack::add( "_zombiemode_ffotd::main_end", maps\task5shots\_shots::main_end );
}
