// task8shots (iteration 2, task 8, 2026-11-25): not part of the original game.
// 10-MINUTE CRASH-RESISTANCE SOAK on Nacht der Untoten (zombie_cod5_prototype),
// with 6, 8 or 10 players, infinite life for ALL players, and ONE of them the
// human user's playable client ("User 1", real keyboard + mouse, no harness).
// Hooks the fix-for-the-day script like mods/task4shots..task7shots; Five calls
// its own zombie_pentagon_ffotd, the other zombie maps use the shared
// _zombiemode_ffotd. _zombiemode.gsc threads _zombiemode_ffotd::main_start at the
// TOP of main(), so this hook runs BEFORE init_function_overrides() and can set
// level.Player_Spawn_func (that function only assigns the retail spawn function
// when the pointer is not defined yet). See maps\task8shots\_shots.gsc.
register()
{
	maps\_modstack::add( "zombie_pentagon_ffotd::main_start", maps\task8shots\_shots::main_start );
	maps\_modstack::add( "zombie_pentagon_ffotd::main_end", maps\task8shots\_shots::main_end );
	maps\_modstack::add( "_zombiemode_ffotd::main_start", maps\task8shots\_shots::main_start );
	maps\_modstack::add( "_zombiemode_ffotd::main_end", maps\task8shots\_shots::main_end );
}
