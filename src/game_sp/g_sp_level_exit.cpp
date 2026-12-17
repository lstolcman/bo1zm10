#include "g_sp_level_exit.h"
#include "g_sp_levelstart.h"
#include "g_sp_loadgame.h"
// zombies: lane x2 - SP level exit (changelevel / missionsuccess / forcelevelend and the per-frame
// check that acts on them). Ported from the SP exe; addresses in the comments.
#include <game_mp/g_main_mp.h>
#include <game_mp/g_utils_mp.h>
#include <qcommon/common.h>
#include <clientscript/cscr_vm.h>
#include <clientscript/scr_const.h>
#include <server/sv_game.h>
#include <client_mp/g_client_mp.h>
#include <qcommon/cmd.h>
#include <universal/dvar.h>
#include <win32/win_shared.h>
#include <cstring>
#include <cfloat>
#include <cmath>

sp_level_exit_t g_spLevelExit;
const dvar_s *g_reloading;
const dvar_s *g_changelevel_time;

// Task 48/82: canonical server-side game-over latch. The client copy is the reliable "M 1"/"M 0"
// server command; this latch is the authority that drives G_SP_IsGameOver, SP_QuickRestart,
// joiner sync, map_rotate suppression and empty-reset behavior. Every real trigger sets it:
// missionfailed, ExitLevel, and the GSC sessionstate intermission transition.
static bool s_gameOver;
// Task 85: game-over camera state. Forced game over (bo1_gameover_force) leaves alive players at
// their spawn foot origins, so the clients get the reliable "V 1" eye-height camera mode. A
// natural GSC game over moves connected players onto authored game-over camera origins/angles
// (pm_type 5 uses ps.origin directly, "V 0"); joiners sync onto one connected client's pose.
static const int kMaxIntermissionCameraClients = 32;
static bool s_forceGameOverEyeHeight;
static bool s_intermissionCameraSync[kMaxIntermissionCameraClients];
static float s_intermissionCameraOrigin[kMaxIntermissionCameraClients][3];
static float s_intermissionCameraAngles[kMaxIntermissionCameraClients][3];
static cmd_function_s G_SP_ForceGameOver_f_VAR;
// Timed variants of the same diagnostics, for headless runs where command-line "wait" does not
// delay the command buffer. Values are absolute level.time in ms; 0 = off.
static int s_forceGameOverAt;
static int s_quickRestartAt;
static bool s_forceGameOverFired;
static bool s_quickRestartFired;

bool G_SP_IsGameOver()
{
    if ( !zombiemode || !zombiemode->current.enabled )
        return false;
    // Task 82: the canonical latch is set by missionfailed, ExitLevel and the GSC
    // sessionstate intermission transition, so g_reloading is no longer a second source here.
    return s_gameOver;
}

void G_SP_SendGameOverToClient(int clientNum)
{
    SV_GameSendServerCommand(clientNum, SV_CMD_RELIABLE, "M 1");
}

static void G_SP_SendIntermissionCameraMode(int clientNum, bool eyeHeight)
{
    SV_GameSendServerCommand(clientNum, SV_CMD_RELIABLE, eyeHeight ? "V 1" : "V 0");
}

static void G_SP_ClearIntermissionCameraState()
{
    s_forceGameOverEyeHeight = false;
    memset(s_intermissionCameraSync, 0, sizeof(s_intermissionCameraSync));
}

void G_SP_IntermissionCameraOnClientBegin(int clientNum)
{
    if (clientNum < 0 || clientNum >= kMaxIntermissionCameraClients || clientNum >= level.maxclients)
        return;
    s_intermissionCameraSync[clientNum] = false;
    if (s_forceGameOverEyeHeight)
    {
        G_SP_SendIntermissionCameraMode(clientNum, true);
        Com_Printf(15, "bo1_gameover: joiner client %d intermission camera eye-height mode (forced game over)\n", clientNum);
        return;
    }
    int source = -1;
    for (int i = 0; i < level.maxclients && i < kMaxIntermissionCameraClients; ++i)
    {
        if (i == clientNum)
            continue;
        if (level.clients[i].sess.connected == CON_CONNECTED
            && level.clients[i].sess.sessionState == SESS_STATE_INTERMISSION)
        {
            source = i;
            break;
        }
    }
    if (source >= 0)
    {
        for (int j = 0; j < 3; ++j)
        {
            s_intermissionCameraOrigin[clientNum][j] = level.clients[source].ps.origin[j];
            s_intermissionCameraAngles[clientNum][j] = level.clients[source].ps.viewangles[j];
        }
        s_intermissionCameraSync[clientNum] = true;
        G_SP_SendIntermissionCameraMode(clientNum, false);
        Com_Printf(15, "bo1_gameover: joiner client %d intermission camera sync from client %d origin=(%.2f, %.2f, %.2f)\n",
            clientNum, source,
            s_intermissionCameraOrigin[clientNum][0], s_intermissionCameraOrigin[clientNum][1], s_intermissionCameraOrigin[clientNum][2]);
        return;
    }
    G_SP_SendIntermissionCameraMode(clientNum, true);
    Com_Printf(15, "bo1_gameover: joiner client %d intermission camera eye-height fallback (no connected intermission pose)\n", clientNum);
}

void G_SP_IntermissionCameraSync(int clientNum, float *origin, float *viewangles)
{
    if (clientNum < 0 || clientNum >= kMaxIntermissionCameraClients)
        return;
    if (!s_gameOver || s_forceGameOverEyeHeight || !s_intermissionCameraSync[clientNum])
        return;
    for (int j = 0; j < 3; ++j)
    {
        origin[j] = s_intermissionCameraOrigin[clientNum][j];
        viewangles[j] = s_intermissionCameraAngles[clientNum][j];
    }
}

void G_SP_SetGameOver(bool on)
{
    if ( !zombiemode || !zombiemode->current.enabled )
        return;
    if ( on )
    {
        if ( s_gameOver )
            return;
        s_gameOver = true;
        G_SP_ClearIntermissionCameraState();
        SV_GameSendServerCommand(-1, SV_CMD_RELIABLE, "M 1");
        Com_Printf(15, "bo1_gameover: server latch set (waiting for R, no map_rotate)\n");
        return;
    }
    // Task 82: every transition out of game over broadcasts M 0, even when the latch was not the
    // evidence (for example a restart on the pm_type == 5 fallback path or a missionfailed path).
    s_gameOver = false;
    G_SP_ClearIntermissionCameraState();
    SV_GameSendServerCommand(-1, SV_CMD_RELIABLE, "M 0");
    Com_Printf(15, "bo1_gameover: server latch cleared (waiting for R, no map_rotate)\n");
}

// TEST SWITCH (off by default): force the zombie game-over state without having to die, for
// headless and headed verification of the scoreboard / hint / restart flow.
void G_SP_ForceGameOver()
{
    if ( !G_SP_IsSPLevel() || !Dvar_GetBool("sv_running") || !Dvar_GetBool("zombiemode") )
    {
        Com_Printf(15, "bo1_gameover_force: no zombies level running\n");
        return;
    }
    const bool wasGameOver = s_gameOver;
    Dvar_SetInt((dvar_s *)g_reloading, 1);
    G_SP_SetGameOver(true);
    // Task 85: on a fresh forced game over the players are still alive at their spawn foot
    // origins, so every client (including later joiners) needs the eye-height camera offset. If
    // game over was already active from the GSC end screen, keep its scripted camera pose.
    const bool eyeHeight = !wasGameOver;
    if (eyeHeight)
        s_forceGameOverEyeHeight = true;
    int forcedClients = 0;
    for ( int i = 0; i < level.maxclients; ++i )
    {
        if ( level.clients[i].sess.connected == CON_CONNECTED )
        {
            level.clients[i].sess.sessionState = SESS_STATE_INTERMISSION;
            G_SP_SendGameOverToClient(i);
            if (eyeHeight)
            {
                G_SP_SendIntermissionCameraMode(i, true);
                ++forcedClients;
            }
        }
    }
    Com_Printf(15, "bo1_gameover_force: game over on %s, maxclients %d\n", Dvar_GetString("mapname"), level.maxclients);
    if (eyeHeight)
        Com_Printf(15, "bo1_gameover_force: eye-height intermission camera sent to %d connected clients\n", forcedClients);
}

static void G_SP_ForceGameOver_f()
{
    G_SP_ForceGameOver();
}

void G_SP_RegisterGameOverCommands()
{
    Cmd_AddCommandInternal("bo1_gameover_force", G_SP_ForceGameOver_f, &G_SP_ForceGameOver_f_VAR);
    _Dvar_RegisterInt("bo1_gameover_force_at", 0, 0, 0x7FFFFFFF, 0,
        "TEST SWITCH: force zombie game over at this level.time (ms, 0 = off)");
    _Dvar_RegisterInt("bo1_gameover_restart_at", 0, 0, 0x7FFFFFFF, 0,
        "TEST SWITCH: run bo1_quickrestart at this level.time (ms, 0 = off)");
}

void G_SP_ResetLevelExit()
{
    // The timed test switches are absolute level.time values: a fast_restart keeps level.time
    // running, so they must NOT re-arm or they would force game over again right after R.
    // Task 82: a new level is a transition out of game over; broadcast M 0 when the latch was set
    // (ClientBegin also sends M 0 to each client entering a fresh zombie level).
    const bool wasGameOver = s_gameOver;
    s_gameOver = false;
    G_SP_ClearIntermissionCameraState();
    if ( wasGameOver )
    {
        SV_GameSendServerCommand(-1, SV_CMD_RELIABLE, "M 0");
        Com_Printf(15, "bo1_gameover: server latch cleared on level reset\n");
    }
    memset(&g_spLevelExit, 0, sizeof(g_spLevelExit));
    // zombies: SP G_RegisterDvars registrations (0x007E0C8B g_reloading int 0, 0..4, flags 0x40;
    // 0x007E167F g_changelevel_time float 0, 0..FLT_MAX, flags 0x2000; both without a description).
    g_reloading = _Dvar_RegisterInt("g_reloading", 0, 0, 4, 0x40, "");
    g_changelevel_time = _Dvar_RegisterFloat("g_changelevel_time", 0.0f, 0.0f, FLT_MAX, 0x2000, "");
    // zombies: SP G_InitGame clears it for the new level (SP 0x0051E9CE).
    Dvar_SetInt((dvar_s *)g_reloading, 0);
}

// zombies: SP 0x0049B530, the next map name (64 chars).
static void G_SP_SetNextMap(const char *mapname)
{
    I_strncpyz(g_spLevelExit.nextMap, mapname, sizeof(g_spLevelExit.nextMap));
}

// zombies: SP 0x007E30B0, the exit starts: fade/music commands to the clients, then the deadline.
static void G_SP_BeginLevelExit()
{
    gentity_s *player = G_Find(0, offsetof(gentity_s, classname), scr_const.player);
    if (player->health <= 0 || g_reloading->current.integer)
        return;
    int delay = g_spLevelExit.changeLevelDelay;
    if (delay)
    {
        // SP sends 'U' (0x55) "1 250 <delay+750>"; KB's cgame has no consumer yet.
        SV_GameSendServerCommand(-1, SV_CMD_RELIABLE, va("%c 1 %i %i", 'U', 250, delay + 750));
        delay = g_spLevelExit.changeLevelDelay;
    }
    if (!g_spLevelExit.missionSuccess)
    {
        // SP sends 'q' (0x71) "0 <delay+1000>"; KB's cgame has no consumer yet.
        SV_GameSendServerCommand(-1, SV_CMD_RELIABLE, va("%c 0 %i\n", 'q', delay + 1000));
        delay = g_spLevelExit.changeLevelDelay;
    }
    g_spLevelExit.exitTime = level.time + delay + 1000;
    Dvar_SetInt((dvar_s *)g_reloading, 4);
}

// zombies: SP 0x00510690, the exit itself. SP runs "spmap"/"spdevmap"; KB (the MP exe) has no SP
// map commands, so the same choice runs its "map"/"devmap".
static void G_SP_ExitLevel()
{
    if (!g_spLevelExit.nextMap[0])
    {
        Cbuf_AddText(0, "disconnect\n");
        return;
    }
    // Task 35: a scripted map keeps the current session type (solo stays offline, an online level change
    // stays online). SV_Map_f consumes the marker; without it, the devmap below would look like a
    // console-created network session.
    Dvar_SetBoolByName("bo1_scripted_map", 1);
    if (Dvar_GetBool("sv_cheats"))
        Cbuf_AddText(0, va("devmap %s\n", g_spLevelExit.nextMap));
    else
        Cbuf_AddText(0, va("map %s\n", g_spLevelExit.nextMap));
}

// zombies: SP 0x0041DE40, from G_RunFrame (SP 0x0045AAF7) when g_gametype is not "vs".
void G_SP_CheckLevelExit()
{
    if (g_gametype && !I_stricmp(g_gametype->current.string, "vs"))
        return;
    // Task 48: in zombie game over no deadline may auto-restart the map. Both the
    // missionfailed continuation and the level-exit continuation are suppressed; R is the
    // only way out, and it goes through SP_QuickRestart -> fast_restart on the server.
    // TEST SWITCHES (off by default): level.time-scheduled force / R, for headless runs.
    // bo1_gameover_force_at is a level.time deadline (a joiner's devmap begins at level.time 0,
    // so it cannot force game over there); bo1_gameover_restart_at is an elapsed-ms deadline in
    // Sys_Milliseconds time, so a pure client can restart after its own intermission appears.
    if ( !s_forceGameOverFired && Dvar_GetInt("bo1_gameover_force_at") > 0
         && level.time >= Dvar_GetInt("bo1_gameover_force_at") )
    {
        s_forceGameOverFired = true;
        Com_Printf(15, "bo1_gameover_force: scheduled at level time %d\n", level.time);
        G_SP_ForceGameOver();
    }
    if ( !s_quickRestartFired && Dvar_GetInt("bo1_gameover_restart_at") > 0
         && (int)(Dvar_GetInt("bo1_gameover_restart_at") - Sys_Milliseconds()) < 0 )
    {
        s_quickRestartFired = true;
        Com_Printf(15, "bo1_quickrestart: scheduled at system time %d\n", Sys_Milliseconds());
        SP_QuickRestart(true);
    }
    const bool zombieOver = G_SP_IsGameOver();
    if (g_spLevelExit.changeLevel)
    {
        g_spLevelExit.changeLevel = 0;
        G_SP_BeginLevelExit();
    }
    if (g_spLevelExit.exitTime && g_spLevelExit.exitTime < level.time)
    {
        g_spLevelExit.exitTime = 0;
        if (g_spLevelExit.missionSuccess)
        {
            g_spLevelExit.missionSuccess = 0;
            if (g_spLevelExit.cinematic[0])
            {
                Cbuf_AddText(0, va("cinematic %s 0\n", g_spLevelExit.cinematic));
                g_spLevelExit.cinematic[0] = 0;
            }
            else
            {
                // SP '1' (0x31); KB's cgame has no consumer yet.
                SV_GameSendServerCommand(-1, SV_CMD_RELIABLE, va("%c", '1'));
                g_spLevelExit.cinematic[0] = 0;
            }
        }
        else if (g_spLevelExit.loadGameContinue)
        {
            g_spLevelExit.loadGameContinue = 0;
            if ( zombieOver )
                Com_Printf(15, "bo1_gameover: suppressed loadgame_continue from exitTime (waiting for R)\n");
            else
                Cbuf_AddText(0, "loadgame_continue\n");
        }
        else
        {
            G_SP_ExitLevel();
        }
    }
    if (g_spLevelExit.loadGameTime && (int)(g_spLevelExit.loadGameTime - Sys_Milliseconds()) < 0)
    {
        g_spLevelExit.loadGameTime = 0;
        if ( zombieOver )
        {
            g_spLevelExit.loadGameContinue = 0;
            Com_Printf(15, "bo1_gameover: suppressed loadgame_continue from loadGameTime (waiting for R)\n");
        }
        else
            Cbuf_AddText(0, "loadgame_continue\n");
    }
}

// SP: seconds * 1000.0f stored as a float, + 9.313225746154785e-10 (double 0x009D3F88), then fistp,
// which rounds to nearest in the default FPU mode (lrint), not a C truncation.
static int G_SP_MsecFromSeconds(float seconds)
{
    float msec = seconds * 1000.0f;
    return (int)lrint((double)msec + 9.313225746154785e-10);
}

// zombies: changelevel (SP 0x007FBBB0). changelevel(mapname [, persistent [, exitTime seconds]]).
void G_SP_ChangeLevel()
{
    gentity_s *player = G_Find(0, offsetof(gentity_s, classname), scr_const.player);
    if (player->health <= 0 || g_reloading->current.integer)
        return;
    unsigned int numParam = Scr_GetNumParam(SCRIPTINSTANCE_SERVER);
    if (numParam != 1)
    {
        if (numParam != 2)
        {
            g_spLevelExit.changeLevelDelay = G_SP_MsecFromSeconds((float)Scr_GetFloat(2, SCRIPTINSTANCE_SERVER));
            if (g_spLevelExit.changeLevelDelay < 0)
                // SP passes parameter index 1 here although the time is the third argument.
                Scr_ParamError(1, "exitTime cannot be negative", SCRIPTINSTANCE_SERVER);
        }
        g_spLevelExit.savePersist = Scr_GetInt(1, SCRIPTINSTANCE_SERVER);
    }
    const char *mapname = Scr_GetString(0, SCRIPTINSTANCE_SERVER);
    if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) < 3 && g_changelevel_time->current.value >= 0.0f)
        g_spLevelExit.changeLevelDelay = G_SP_MsecFromSeconds(g_changelevel_time->current.value);
    g_spLevelExit.changeLevel = 1;
    G_SP_SetNextMap(mapname);
}
