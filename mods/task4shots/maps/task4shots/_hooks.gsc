// task4shots (iteration 2, task 4, 2026-11-25): not part of the original game.
// The 2-player visible screenshot run: at fixed level times it prints every player's
// origin, angles, health and alive flag to the server log, so the run can aim the
// visible client's bo1_testclient_goto / _look switches at the other player and
// measure the rotation. See maps\task4shots\_shots.gsc.
//
// Five (zombie_pentagon) calls its OWN fix-for-the-day script, zombie_pentagon_ffotd,
// at the start and end of maps\zombie_pentagon::main(); _zombiemode_ffotd::main_end is
// the shared hook for the other zombie maps (the same split mods/horde uses). Hooking
// only _zombiemode_ffotd::main_end never fires on Five.
register()
{
	maps\_modstack::add( "zombie_pentagon_ffotd::main_start", maps\task4shots\_shots::main_start );
	maps\_modstack::add( "zombie_pentagon_ffotd::main_end", maps\task4shots\_shots::main_end );
	maps\_modstack::add( "_zombiemode_ffotd::main_start", maps\task4shots\_shots::main_start );
	maps\_modstack::add( "_zombiemode_ffotd::main_end", maps\task4shots\_shots::main_end );
}
