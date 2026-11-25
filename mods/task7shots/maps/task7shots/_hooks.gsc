// task7shots (iteration 2, task 7, 2026-11-25): not part of the original game.
// 10-player spawn-point conflict run on Nacht der Untoten (zombie_cod5_prototype).
// Hooks the fix-for-the-day script like mods/task5shots and mods/task6shots; Five
// calls its own zombie_pentagon_ffotd, the other zombie maps use the shared
// _zombiemode_ffotd. _zombiemode.gsc threads _zombiemode_ffotd::main_start at the
// TOP of main(), so this hook runs BEFORE init_function_overrides() and can set
// level.Player_Spawn_func (that function only assigns the retail spawn function
// when the pointer is not defined yet). See maps\task7shots\_shots.gsc.
register()
{
	maps\_modstack::add( "zombie_pentagon_ffotd::main_start", maps\task7shots\_shots::main_start );
	maps\_modstack::add( "zombie_pentagon_ffotd::main_end", maps\task7shots\_shots::main_end );
	maps\_modstack::add( "_zombiemode_ffotd::main_start", maps\task7shots\_shots::main_start );
	maps\_modstack::add( "_zombiemode_ffotd::main_end", maps\task7shots\_shots::main_end );
}
