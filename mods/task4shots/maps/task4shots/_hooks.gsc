// task4shots (iteration 2, task 4, 2026-11-25): not part of the original game.
// The 2-player visible screenshot run: at fixed level times it prints both
// players' origins (server log) and sends screenshotJpeg to the host's client,
// so the run can aim the visible client's bo1_testclient_goto / _look switches
// at the other player. See maps\task4shots\_shots.gsc.
register()
{
	maps\_modstack::add( "_zombiemode_ffotd::main_end", maps\task4shots\_shots::main_end );
}
