#pragma once

// zombies: SP level-exit state and its per-frame check (lane x2). KB's level_locals_t keeps its MP
// layout, so the SP fields live here. Reset per level from G_SP_ResetEntityBuiltins (zombiemode).
struct sp_level_exit_t
{
    int exitTime;          // SP 0x01C0700C: absolute level.time at which the level exits (0 = none)
    int loadGameTime;      // SP 0x01C07010: Sys_Milliseconds deadline for "loadgame_continue" (0 = none)
    int changeLevel;       // SP 0x01C07014: changelevel requested, the exit starts next frame
    int missionSuccess;    // SP 0x01C07018
    int loadGameContinue;  // SP 0x01C0701C: set by missionfailed (not this lane)
    int changeLevelDelay;  // SP 0x01C07020: exit delay in ms from changelevel's third argument
    char cinematic[64];    // SP 0x01C07024: only ever filled by a save restore in SP; empty otherwise
    int savePersist;       // SP 0x01C0532C: changelevel's persistent flag
    char nextMap[64];      // SP 0x01C018B0
    int forceLevelEnd;     // SP 0x01C08AC8: forcelevelend
};

extern sp_level_exit_t g_spLevelExit;

// Level reset plus the SP registrations of g_reloading / g_changelevel_time.
void G_SP_ResetLevelExit();
// SP 0x0041DE40, called from G_RunFrame (SP 0x0045AB15) unless g_gametype is "vs".
void G_SP_CheckLevelExit();
// SP 0x007FBBB0 / 0x007FBCD0 / 0x00804AB0 (the builtins read these, the table registers them).
void G_SP_ChangeLevel();

extern const struct dvar_s *g_reloading;
extern const struct dvar_s *g_changelevel_time;

// Task 48/82: zombie game-over latch. Task 82 makes this one canonical server latch, set by
// every real trigger: missionfailed (g_scr_sp_players.cpp), exitlevel/ExitLevel
// (g_main_mp.cpp), and the GSC sessionstate intermission transition (g_client_fields.cpp),
// plus the bo1_gameover_force diagnostic. G_SP_IsGameOver, SP_QuickRestart (pm_type == 5 only
// as a fallback), M 1/M 0 broadcasts, joiner sync, map_rotate suppression and empty-reset
// behavior all follow the latch. Reset on every level init.
bool G_SP_IsGameOver();
// Sets the latch and replicates it to every connected client as reliable command "M <0|1>".
// Turning it off always broadcasts "M 0", including a restart that started from missionfailed.
void G_SP_SetGameOver(bool on);
// Also sends "M 1" to one client (a joiner that arrives while the latch is set).
void G_SP_SendGameOverToClient(int clientNum);
// Task 85: game-over scoreboard background camera mode for one client.
// - ClientBegin calls this for a joiner that enters while the latch is set: it either syncs the
//   joiner onto an existing connected intermission client's scripted game-over camera pose
//   (V 0), or selects the standing eye-height offset (V 1) for forced game over / no source pose.
// - IntermissionClientEndFrame calls G_SP_IntermissionCameraSync each frame to keep a synced
//   joiner on that scripted camera pose (kbcoop spawns the joiner at a normal spawn point).
void G_SP_IntermissionCameraOnClientBegin(int clientNum);
void G_SP_IntermissionCameraSync(int clientNum, float *origin, float *viewangles);
// Diagnostic console command: put the current zombie level straight into game over.
void G_SP_ForceGameOver();
void G_SP_RegisterGameOverCommands();
