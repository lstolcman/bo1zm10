#include "sv_main_pc_mp.h"
#include <qcommon/common.h>
#include <qcommon/bo1_http.h>
#include "sv_main_mp.h"
#include <client_mp/sv_client_mp.h>
#include "sv_init_mp.h"
#include <game_mp/g_main_mp.h>
#include <live/live_win.h>
#include <game_mp/pregame.h>
#include <DW/dwUtils_pc.h>
#include <live/live_storage_pub.h>
#include <ui/ui_playlists.h>
#include <win32/win_main.h>
#include <cstring>
#include <win32/win_shared.h>
#include <game_mp/g_cmds_mp.h>
#include <client/cl_console.h>
#include <live/live_storage_win.h>
#include <client_mp/cl_main_mp.h>
#ifdef BO1_LINUX
#include <stdio.h>
#else
#include <wincrypt.h>
#endif

int s_region = 1;
int s_licensetype = -1;


int s_LSGTime;
bool sessionCreated;
bool sessionCreateFinished;
int s_numslotpasses;
reservedslot_t s_reservedSlots[6];

void __cdecl SV_ResetDWState()
{
    Com_Printf(0, "resetting state..\n");
    sessionCreated = 0;
    sessionCreateFinished = 0;
}

int __cdecl SV_GetRegion()
{
    return s_region;
}

void __cdecl SV_SetRegion(int region)
{
    s_region = region;
}

void __cdecl SV_SetTime(int time)
{
    s_LSGTime = time;
}

int __cdecl SV_GetTime()
{
    if ( !s_LSGTime
        && !Assert_MyHandler(
                    "C:\\projects_pc\\cod\\codsrc\\src\\server_mp\\sv_main_pc_mp.cpp",
                    199,
                    0,
                    "%s",
                    "0 != s_LSGTime") )
    {
        __debugbreak();
    }
    return s_LSGTime;
}

void __cdecl SV_DWUserDisconnected(unsigned __int64 userID)
{
    int i; // [esp+8h] [ebp-4h]

    if ( svs.clients )
    {
        for ( i = 0; i < com_maxclients->current.integer; ++i )
        {
            if ( svs.clients[i].header.state >= CS_CONNECTED
                && !svs.clients[i].bIsTestClient
                && !svs.clients[i].bIsDemoClient
                && svs.clients[i].dw_userID == userID )
            {
                Com_Printf(
                    0,
                    "Treason uncloaked! User %s is still connected, but the LSG says they're gone!\n",
                    svs.clients[i].name);
                SV_DropClient(&svs.clients[i], "EXE_DISCONNECTED", 1, 1);
                return;
            }
        }
    }
    else
    {
        Com_DPrintf(15, "Got user disconnected notification, but svs.clients is NULL.\n");
    }
}

int __cdecl SV_GetSlotForPasswordIfFree(const char *password)
{
    char *v1; // eax
    int i; // [esp+0h] [ebp-8h]
    int slot; // [esp+4h] [ebp-4h]

    slot = -1;
    for ( i = 0; i < s_numslotpasses; ++i )
    {
        if ( !I_strcmp(password, s_reservedSlots[i].pass) )
        {
            if ( !s_reservedSlots[i].inUse
                || (v1 = Info_ValueForKey(svs.clients[i].userinfo, "password"), I_strcmp(v1, s_reservedSlots[i].pass)) )
            {
                s_reservedSlots[i].inUse = 1;
                return i;
            }
            else
            {
                Com_Printf(15, "Reserved slot %d in use by %s.\n", i, svs.clients[i].name);
            }
            return slot;
        }
    }
    return slot;
}

void __cdecl SV_FreeReservedSlot(int slot)
{
    if ( (slot < 0 || slot > s_numslotpasses)
        && !Assert_MyHandler(
                    "C:\\projects_pc\\cod\\codsrc\\src\\server_mp\\sv_main_pc_mp.cpp",
                    284,
                    0,
                    "%s",
                    "slot >= 0 && slot <= s_numslotpasses") )
    {
        __debugbreak();
    }
    if ( !s_reservedSlots[slot].inUse
        && !Assert_MyHandler(
                    "C:\\projects_pc\\cod\\codsrc\\src\\server_mp\\sv_main_pc_mp.cpp",
                    285,
                    0,
                    "%s",
                    "s_reservedSlots[slot].inUse") )
    {
        __debugbreak();
    }
    if ( slot >= 0 && slot <= s_numslotpasses )
        s_reservedSlots[slot].inUse = 0;
}

int __cdecl SV_DropClientForReservedSlot(const char *password)
{
    int slot; // [esp+0h] [ebp-4h]

    slot = SV_GetSlotForPasswordIfFree(password);
    if ( !Demo_IsEnabled() || slot )
    {
        if ( slot >= 0 )
        {
            if ( (unsigned int)slot >= com_maxclients->current.integer
                && !Assert_MyHandler(
                            "C:\\projects_pc\\cod\\codsrc\\src\\server_mp\\sv_main_pc_mp.cpp",
                            309,
                            0,
                            "slot doesn't index com_maxclients->current.integer\n\t%i not in [0, %i)",
                            slot,
                            com_maxclients->current.integer) )
            {
                __debugbreak();
            }
            SV_DropClient(&svs.clients[slot], "EXE_SERVERISFULL", 1, 1);
        }
        return slot;
    }
    else
    {
        Com_DPrintf(15, "Reserved slot 0 can not be used when film recording is enabled.\n");
        return -1;
    }
}

void __cdecl SV_SetLicenseType(int licensetype)
{
    if ( licensetype == 5 )
        Com_Error(ERR_FATAL, "Incorrect licensetype for server!\n");
    else
        s_licensetype = licensetype;
}

int __cdecl SV_GetLicenseType()
{
    if ( Dvar_GetInt("sv_forcelicensetype") )
        return Dvar_GetInt("sv_forcelicensetype");
    else
        return s_licensetype;
}

bool __cdecl SV_IsWagerServer()
{
    return xblive_wagermatch && xblive_wagermatch->current.enabled;
}

const char *__cdecl SV_GetMapName()
{
    return sv_mapname->current.string;
}

const char *__cdecl SV_GetHostName()
{
    return sv_hostname->current.string;
}

unsigned int __cdecl SV_GetClientCount()
{
    int i; // [esp+0h] [ebp-8h]
    unsigned int clientCount; // [esp+4h] [ebp-4h]

    clientCount = 0;
    if ( com_sv_running && com_sv_running->current.enabled )
    {
        if ( xblive_wagermatch && xblive_wagermatch->current.enabled && Pregame_GetState() == PREGAME_GAMESTARTED )
        {
            return sv_maxclients->current.unsignedInt;
        }
        else
        {
            for ( i = 0; i < com_maxclients->current.integer; ++i )
            {
                if ( svs.clients[i].header.state >= CS_CONNECTED )
                    ++clientCount;
            }
        }
    }
    return clientCount;
}

bool __cdecl SV_HasInfoChanged()
{
#ifdef BO1_LIVE
    int LicenseType; // eax
    int v1; // eax
    bool retval; // [esp+7h] [ebp-1h]

    retval = 0;
    if ( I_strcmp(g_matchmakingInfo->m_membermapname, sv_mapname->current.string) )
    {
        I_strncpyz(g_matchmakingInfo->m_membermapname, sv_mapname->current.string, 32);
        retval = 1;
    }
    if ( I_strcmp(g_matchmakingInfo->m_memberservername, sv_hostname->current.string) )
    {
        I_strncpyz(g_matchmakingInfo->m_memberservername, sv_hostname->current.string, 64);
        retval = 1;
    }
    if ( sv_maxclients->current.integer != g_matchmakingInfo->m_maxPlayers )
    {
        g_matchmakingInfo->m_maxPlayers = sv_maxclients->current.unsignedInt;
        retval = 1;
    }
#ifdef BO1_LIVE
    if ( Com_GametypeToInt(g_gametype->current.string) != g_matchmakingInfo->m_memberGAME_TYPE )
    {
        g_matchmakingInfo->m_memberGAME_TYPE = Com_GametypeToInt(g_gametype->current.string);
        retval = 1;
    }
#endif
    if ( LiveStorage_DoWeHavePlaylists() )
    {
        if ( g_matchmakingInfo->m_memberPLAYLIST_VERSION != Playlist_GetVersionNumber() )
        {
            g_matchmakingInfo->m_memberPLAYLIST_VERSION = Playlist_GetVersionNumber();
            retval = 1;
        }
        if ( playlist && g_matchmakingInfo->m_memberPLAYLIST != playlist->current.integer )
        {
            g_matchmakingInfo->m_memberPLAYLIST = playlist->current.integer;
            retval = 1;
        }
    }
    switch ( g_matchmakingInfo->m_memberserverType )
    {
        case 0:
        case 1:
            if ( SV_IsWagerServer() )
            {
                g_matchmakingInfo->m_memberserverType = 2;
                retval = 1;
            }
            break;
        case 2:
            if ( !SV_IsWagerServer() )
            {
                LicenseType = SV_GetLicenseType();
                g_matchmakingInfo->m_memberserverType = SV_IsServerRanked(LicenseType);
                retval = 1;
            }
            break;
        case 0x63:
            if ( SV_IsWagerServer() )
            {
                g_matchmakingInfo->m_memberserverType = 2;
            }
            else
            {
                v1 = SV_GetLicenseType();
                g_matchmakingInfo->m_memberserverType = SV_IsServerRanked(v1);
            }
            retval = 1;
            break;
        default:
            if ( !"Unhandled server type %i\n"
                && !Assert_MyHandler(
                            "C:\\projects_pc\\cod\\codsrc\\src\\server_mp\\sv_main_pc_mp.cpp",
                            503,
                            0,
                            "%s\n\t%s",
                            "\"Unhandled server type %i\\n\"",
                            (const char *)g_matchmakingInfo->m_memberserverType) )
            {
                __debugbreak();
            }
            break;
    }
    return retval;
#else
    return false;
#endif
}

bool __cdecl SV_IsServerRanked(int licensetype)
{
    if ( Dvar_GetBool("sv_forceunranked") )
        return 0;
    return licensetype == 4 || licensetype == 2;
}

void __cdecl SV_MasterHeartbeat(int controllerIndex)
{
#ifdef BO1_LIVE
    int LicenseType; // eax
    bdTrulyRandomImpl *Instance; // eax
    const struct bdSecurityID *SessionSecID; // eax
    const struct bdSecurityID *v4; // eax
    unsigned intv5; // esi
    unsigned intv6; // esi
    int PlaylistFetchedTime; // eax
    int v8; // eax
    unsigned int v9; // ecx
    client_t *clients; // edx
    const bdSessionID *SessionID; // eax
    const bdSessionID *v12; // eax
    unsigned int v13; // [esp-4h] [ebp-1FCh]
    bdReference<bdCommonAddr> v14; // [esp+60h] [ebp-198h] BYREF
    bdReference<bdCommonAddr> v15; // [esp+64h] [ebp-194h] BYREF
    client_t *drop; // [esp+68h] [ebp-190h]
    int j; // [esp+6Ch] [ebp-18Ch]
    bdMatchMaking *v18; // [esp+70h] [ebp-188h]
    bdMatchMaking *matchmaking; // [esp+74h] [ebp-184h]
    int i; // [esp+78h] [ebp-180h]
    unsigned int notifyCount; // [esp+7Ch] [ebp-17Ch]
    unsigned __int64 toNotify[32]; // [esp+80h] [ebp-178h] BYREF
    char tmp[68]; // [esp+180h] [ebp-78h] BYREF
    bdQoSProbe *qosProbe; // [esp+1C4h] [ebp-34h]
    bdSecurityKey seckey; // [esp+1C8h] [ebp-30h] BYREF
    taskCompleteResults result; // [esp+1D8h] [ebp-20h]
    bdSecurityKey secKey; // [esp+1DCh] [ebp-1Ch] BYREF
    bdQoSProbe *qosprobe; // [esp+1F0h] [ebp-8h]
    bool forceSessionUpdate; // [esp+1F7h] [ebp-1h]

    if ( !G_ExitAfterToolComplete() )
    {
        forceSessionUpdate = 0;
        if ( !sv_authenticating )
            sv_authenticating = _Dvar_RegisterBool("sv_authenticating", 0, 0x40u, "");
        if ( sessionCreateFinished )
        {
            qosprobe = dwGetQoSProbe();
            bdQoSProbe::pump(qosprobe);
        }
        if ( (_S1_9 & 1) == 0 )
        {
            _S1_9 |= 1u;
            sessionupdatetimer = svs.g_msgTime;
        }
        if ( g_svdedicatedauthstate == SV_DWAUTHORIZED )
        {
            LiveStorage_CheckOngoingSessionTasks();
            if ( sessionCreated || (int)(Sys_Milliseconds() - lastdwattempt) <= s_dwBackOff )
            {
                if ( !sessionCreateFinished )
                {
                    result = dwCreateSessionComplete(createSessionTask);
                    if ( result == TASK_COMPLETE )
                    {
                        Com_Printf(0, "Session creation complete!\n");
                        sessionCreateFinished = 1;
                        Dvar_SetBool((dvar_s *)sv_dwlsgerror, 0);
                        lastdwattempt = 0;
                        s_dwBackOff = 2000;
                        qosProbe = dwGetQoSProbe();
                        memset(tmp, 0, 64);
                        bdSecurityKey::bdSecurityKey(&seckey);
                        SessionSecID = dwGetSessionSecID();
                        bdSecurityInfo::toString(SessionSecID, tmp, 0x24u);
                        Com_Printf(0, "listening for secid %s\n", tmp);
                        MatchMakingInfo::getSessionKey(g_matchmakingInfo, &seckey);
                        bdSecurityInfo::toString(&seckey, tmp, 0x24u);
                        Com_Printf(0, "listening for seckey %s\n", tmp);
                        if ( qosProbe && (v4 = dwGetSessionSecID(), bdQoSProbe::listen(qosProbe, v4, 0, 0)) )
                            Com_Printf(0, "Qos listener started\n");
                        else
                            SV_QuitIfNeeded();
                        LiveCounter_Init();
                        LiveCounter_SetupCounters();
                        s_lastDwGoodUpdate = Sys_Milliseconds();
                    }
                    else if ( result == TASK_ERROR )
                    {
                        SV_QuitIfNeeded();
                        sessionCreated = 0;
                        sessionCreateFinished = 1;
                        s_dwBackOff *= 2;
                    }
                }
            }
            else
            {
                lastdwattempt = Sys_Milliseconds();
                createSessionTask = TaskManager_GetOpenTaskSlot(overlappedTasks_1, 0, 2);
                g_matchmakingInfo->m_memberNETCODE_VERSION = 1044;
                if ( SV_IsWagerServer() )
                {
                    g_matchmakingInfo->m_memberserverType = 2;
                }
                else
                {
                    LicenseType = SV_GetLicenseType();
                    g_matchmakingInfo->m_memberserverType = SV_IsServerRanked(LicenseType);
                }
                I_strncpyz(g_matchmakingInfo->m_membermapname, sv_mapname->current.string, 32);
                I_strncpyz(g_matchmakingInfo->m_memberservername, sv_hostname->current.string, 64);
                g_matchmakingInfo->m_memberGAME_TYPE = Com_GametypeToInt(g_gametype->current.string);
                g_matchmakingInfo->m_maxPlayers = sv_maxclients->current.unsignedInt;
                g_matchmakingInfo->m_memberLICENSE = SV_GetLicenseType();
                if ( Dvar_GetBool("sv_nocacvalidate") )
                    g_matchmakingInfo->m_memberDDL_VERSION = LiveStats_GetStatsDDL()->version + 100;
                else
                    g_matchmakingInfo->m_memberDDL_VERSION = LiveStats_GetStatsDDL()->version;
                bdSecurityKey::bdSecurityKey(&secKey);
                Instance = bdSingleton<bdTrulyRandomImpl>::getInstance();
                bdTrulyRandomImpl::getRandomUByte8(Instance, secKey.ab, 0x10u);
                MatchMakingInfo::setSessionKey(g_matchmakingInfo, &secKey);
                dwGetOnlineUserID(0, &g_matchmakingInfo->m_memberdemonwareID);
                g_matchmakingInfo->m_memberGEOGRAPHICAL_LOCATION = SV_GetRegion();
                dwCreateSession((bdReference<bdCommonAddr> *)createSessionTask, g_matchmakingInfo);
                sessionCreated = 1;
                sessionCreateFinished = 0;
                SV_DWInitStats();
                SV_ReadWhiteListfile();
            }
            if ( outstandingnotifyjoin && bdRemoteTask::getStatus(notifyJoinTask) != BD_PENDING )
            {
                Com_Printf(0, "SERVER: notifyjoin complete!\n");
                outstandingnotifyjoin = 0;
            }
            if ( outstandingnotifyleave && bdRemoteTask::getStatus(notifyLeaveTask) != BD_PENDING )
            {
                Com_Printf(0, "SERVER: notifyleave complete!\n");
                outstandingnotifyleave = 0;
            }
            if ( sessionCreateFinished )
                forceSessionUpdate = SV_HasInfoChanged();
            if ( !updateSessionTask && (svs.g_msgTime - sessionupdatetimer > 180000 || forceSessionUpdate && sessionCreateFinished) )
            {
                updateSessionTask = TaskManager_GetOpenTaskSlot(overlappedTasks_1, 0, 4);
                dwUpdateSession(updateSessionTask, g_matchmakingInfo);
                if ( forceSessionUpdate )
                    Com_Printf(0, "Server: Updating session - serverinfo change\n");
                else
                    Com_Printf(0, "Server: Updating session (%ims)\n", svs.g_msgTime - sessionupdatetimer);
                sessionupdatetimer = svs.g_msgTime;
                sessionupdatehangtimer = svs.g_msgTime;
                forceSessionUpdate = 0;
                lastdwattempt = Sys_Milliseconds();
            }
            if ( updateSessionTask )
            {
                Com_Printf(0, ".");
                if ( svs.g_msgTime - sessionupdatehangtimer <= 10000 )
                {
                    if ( dwUpdateSessionComplete(updateSessionTask) )
                    {
                        if ( dwUpdateSessionComplete(updateSessionTask) == TASK_COMPLETE )
                        {
                            Com_Printf(0, "Server: Session updated - %ims\n", svs.g_msgTime - sessionupdatehangtimer);
                            Dvar_SetBool((dvar_s *)sv_dwlsgerror, 0);
                            s_lastDwGoodUpdate = Sys_Milliseconds();
                            s_dwBackOff = 2000;
                        }
                        else
                        {
                            Com_PrintWarning(0, "Session update error!\n");
                            Dvar_SetBool((dvar_s *)sv_dwlsgerror, 1);
                            sessionCreated = 0;
                            s_dwBackOff *= 2;
                        }
                        TaskManager_ClearTask(updateSessionTask);
                        updateSessionTask = 0;
                    }
                }
                else
                {
                    Com_Printf(0, "Server: Giving up on session update after %ims :(\n", svs.g_msgTime - sessionupdatehangtimer);
                    TaskManager_ClearTask(updateSessionTask);
                    updateSessionTask = 0;
                    Dvar_SetBool((dvar_s *)sv_dwlsgerror, 1);
                    s_dwBackOff *= 2;
                    sessionCreated = 0;
                }
            }
        }
        if ( sv_dwlsgerror->current.enabled
            && !sv_authenticating->current.enabled
            && (int)(Sys_Milliseconds() - s_lastConnectAttempt) > 1200000 )
        {
            Com_Printf(
                0,
                "\n************************\n************************\nRECREATING SESSION\n************************\n");
            dwNetStart(1);
            while ( g_dwNetStatus == DW_NET_STARTING_ONLINE )
                dwNetPump();
            Dvar_SetBool((dvar_s *)sv_authenticating, 1);
            Com_Printf(0, "reauthenticating dedicated server!\n");
            g_svdedicatedauthstate = SV_DWNOTAUTHORIZED;
            DW_DedicatedLogonStart(0);
        }
        if ( sv_authenticating->current.enabled )
        {
            if ( g_svdedicatedauthstate == SV_DWAUTHORIZING )
                DW_DedicatedLogonComplete(controllerIndex);
            if ( g_svdedicatedauthstate == SV_DWAUTHORIZED )
            {
                Dvar_SetBool((dvar_s *)sv_authenticating, 0);
                Dvar_SetBool((dvar_s *)sv_dwlsgerror, 0);
                sessionCreateFinished = 0;
                sessionCreated = 0;
                lastdwattempt = 0;
                s_dwBackOff = 2000;
            }
            if ( g_svdedicatedauthstate == SV_DWAUTHORIZEFAIL )
            {
                if ( sv_dwlsgerror->current.enabled )
                {
                    Dvar_SetBool((dvar_s *)sv_authenticating, 0);
                    s_lastConnectAttempt = Sys_Milliseconds() + 1200000;
                }
                else
                {
                    Com_Error(ERR_DROP, "Dedicated server authentication failure\n");
                }
            }
        }
        if ( playlist_enabled )
        {
            if ( playlist_enabled->current.enabled && LiveStorage_DoWeHavePlaylists() )
            {
                if ( sv_playlistFetchInterval )
                {
                    v5 = Sys_Milliseconds();
                    if ( (int)(v5 - SV_GetPlaylistFetchedTime()) > 1000 * sv_playlistFetchInterval->current.integer )
                    {
                        v6 = Sys_Milliseconds();
                        PlaylistFetchedTime = SV_GetPlaylistFetchedTime();
                        Com_Printf(15, "It's been %i seconds, fetching playlists\n", (int)(v6 - PlaylistFetchedTime) / 1000);
                        dwEnterDeferredCritsec();
                        LiveStorage_ForceWADFetch();
                        dwLeaveDeferredCritsec();
                    }
                }
            }
        }
        if ( svs.g_msgTime >= svs.nextHeartbeatTime )
        {
            svs.nextHeartbeatTime = svs.g_msgTime + 10000;
            notifyCount = 0;
            for ( i = 0; i < com_maxclients->current.integer; ++i )
            {
                if ( svs.clients[i].header.state >= CS_CONNECTED && !svs.clients[i].bIsTestClient && !svs.clients[i].bIsDemoClient )
                {
                    if ( svs.clients[i].notifyJoin )
                    {
                        v8 = i;
                        v9 = notifyCount;
                        clients = svs.clients;
                        LODWORD(toNotify[notifyCount]) = svs.clients[i].dw_userID;
                        HIDWORD(toNotify[v9]) = HIDWORD(clients[v8].dw_userID);
                        ++notifyCount;
                        svs.clients[i].notifyJoin = 0;
                    }
                }
            }
            if ( notifyCount )
            {
                matchmaking = dwGetMatchmaking(0);
                if ( matchmaking )
                {
                    Com_Printf(0, "Server: Starting notifyjoin for %u clients\n", notifyCount);
                    SessionID = dwGetSessionID();
                    notifyJoinTask = *(bdRemoteTask **)bdMatchMaking::notifyJoin(
                                                                                             matchmaking,
                                                                                             (int)&v15,
                                                                                             (int)SessionID,
                                                                                             (int)toNotify,
                                                                                             notifyCount);
                    bdReference<bdRemoteTask>::~bdReference<bdRemoteTask>(&v15);
                    outstandingnotifyjoin = 1;
                }
            }
            if ( g_notifyLeave[0] )
            {
                for ( notifyCount = 0;
                            notifyCount < 0x20 && HIDWORD(g_notifyLeave[notifyCount]) | LODWORD(g_notifyLeave[notifyCount]);
                            ++notifyCount )
                {
                    ;
                }
                v18 = dwGetMatchmaking(0);
                if ( v18 )
                {
                    v13 = notifyCount;
                    v12 = dwGetSessionID();
                    notifyLeaveTask = *(bdRemoteTask **)bdMatchMaking::notifyLeave(
                                                                                                v18,
                                                                                                (int)&v14,
                                                                                                (int)v12,
                                                                                                (int)g_notifyLeave,
                                                                                                v13);
                    bdReference<bdRemoteTask>::~bdReference<bdRemoteTask>(&v14);
                    outstandingnotifyleave = 1;
                    memset((unsigned __int8 *)g_notifyLeave, 0, sizeof(g_notifyLeave));
                }
            }
#ifdef BO1_LIVE_SERVICE
            if ( live_service && live_service->current.enabled )
            {
                for ( j = 0; j < com_maxclients->current.integer; ++j )
                {
                    drop = &svs.clients[j];
                    if ( drop->lastConnectTime )
                    {
                        if ( drop->dwchallenge )
                        {
                            if ( drop->header.sendAsActive )
                            {
                                Com_DPrintf(15, "Still waiting for challengeresponse from client %s\n", drop->name);
                                if ( svs.g_msgTime - drop->lastConnectTime > 60000 )
                                {
                                    Com_DPrintf(
                                        15,
                                        "DWCHALLENGERESPONSE: Dropping client %s because it's been %i msec and we've had no challengeresponse\n",
                                        drop->name,
                                        svs.g_msgTime - drop->lastConnectTime);
                                    if ( drop->header.state == CS_ACTIVE )
                                        SV_DropClient(drop, "EXE_BAD_CHALLENGE", 1, 1);
                                    else
                                        NET_OutOfBandPrint(NS_SERVER, drop->header.netchan.remoteAddress, "error\nEXE_BAD_CHALLENGE");
                                }
                            }
                        }
                    }
                }
            }
#endif
        }
    }
#endif
}

// ---------------------------------------------------------------------------
// Issue #21: master server list heartbeat.
//
// A running server announces itself to up to four master URLs (the Cloudflare
// Worker in masterserver/cloudflare) once every bo1_master_heartbeat seconds,
// and removes its entry again on shutdown. The record is ten UTF-8 fields
// separated by US (0x1F) and terminated by RS (0x1E):
//
//   ip US port US hostname US map US gametype US clients US maxclients US
//   password US version US key RS
//
// The production Worker ignores the ip field and uses CF-Connecting-IP. The
// trailing key is 32 hex characters generated once and kept in config.cfg
// (bo1_master_key, archive flag); the Worker stores only its SHA-256 hash.
// The production Worker still accepts a nine-field legacy heartbeat for an
// unkeyed row. Every request goes through the non-blocking HTTP client
// (bo1_http.cpp): this code only formats a small record and queues a POST, so
// no server frame ever waits on TLS.
// ---------------------------------------------------------------------------

#define BO1_MASTER_URL_COUNT 4
#define BO1_MASTER_US 0x1F
#define BO1_MASTER_RS 0x1E
#define BO1_MASTER_RECORD_CAP 511
#define BO1_MASTER_DRAIN_MS 1000
// A join or leave queues a heartbeat of its own, but no more often than this. It
// coalesces a ten-client connect burst into one or two records and keeps four
// configured masters under the documented 20 requests / 10 s / heartbeat-IP rule.
#define BO1_MASTER_EVENT_MIN_MS 2000

typedef struct bo1MasterSlot_s
{
    int index;
} bo1MasterSlot;

static const char *const s_bo1MasterUrlDvars[BO1_MASTER_URL_COUNT] = {
    "bo1_master_url1", "bo1_master_url2", "bo1_master_url3", "bo1_master_url4"
};

static int s_bo1MasterNextTime;   // Sys_Milliseconds() of the next regular heartbeat
static bool s_bo1MasterScheduled; // an interval is running (the first record was sent)
static int s_bo1MasterPort;       // port last announced (0 = never announced)
static int s_bo1MasterInFlight;   // queued POSTs whose callback has not run yet
static int s_bo1MasterLastClients = -1; // clients in the last queued record (-1 = none yet)
static int s_bo1MasterLastSend;         // Sys_Milliseconds() of the last queued record
static bool s_bo1MasterPending;         // a join/leave still has to be announced
static char s_bo1MasterReqUrl[BO1_MASTER_URL_COUNT][BO1_HTTP_MAX_URL]; // last URL per slot, for the callback
static bo1MasterSlot s_bo1MasterSlots[BO1_MASTER_URL_COUNT];

// Copy src into dst (at most cap bytes; dst has cap + 1) for the wire: drop C0
// controls and 0x7F, drop invalid UTF-8, and never split a multi-byte sequence.
static void BO1_MasterCopyField(char *dst, int cap, const char *src)
{
    const unsigned char *s = (const unsigned char *)src;
    int used = 0;

    if (!src)
    {
        dst[0] = 0;
        return;
    }
    while (*s && used < cap)
    {
        const unsigned char c = *s;
        int len;

        if (c < 0x20 || c == 0x7F)
        {
            ++s; // a control byte can never appear in a field
            continue;
        }
        if (c < 0x80)
            len = 1;
        else if (c >= 0xC2 && c <= 0xDF && s[1] >= 0x80 && s[1] <= 0xBF)
            len = 2;
        else if (c >= 0xE0 && c <= 0xEF
                 && s[1] >= 0x80 && s[1] <= 0xBF
                 && s[2] >= 0x80 && s[2] <= 0xBF
                 && !(c == 0xE0 && s[1] < 0xA0)    // overlong
                 && !(c == 0xED && s[1] >= 0xA0))  // UTF-16 surrogate
            len = 3;
        else if (c >= 0xF0 && c <= 0xF4
                 && s[1] >= 0x80 && s[1] <= 0xBF
                 && s[2] >= 0x80 && s[2] <= 0xBF
                 && s[3] >= 0x80 && s[3] <= 0xBF
                 && !(c == 0xF0 && s[1] < 0x90)    // overlong
                 && !(c == 0xF4 && s[1] >= 0x90))  // > U+10FFFF
            len = 4;
        else
        {
            ++s; // invalid lead or continuation byte
            continue;
        }

        if (used + len > cap)
            break; // no partial code point
        memcpy(dst + used, s, (size_t)len);
        used += len;
        s += len;
    }
    dst[used] = 0;
}

static int BO1_MasterAppend(char *dst, int pos, const char *text)
{
    int len = (int)strlen(text);

    if (len > BO1_MASTER_RECORD_CAP - pos)
        len = BO1_MASTER_RECORD_CAP - pos;
    memcpy(dst + pos, text, (size_t)len);
    return pos + len;
}

static int BO1_MasterAppendInt(char *dst, int pos, int value)
{
    char tmp[16];

    Com_sprintf(tmp, sizeof(tmp), "%d", value);
    return BO1_MasterAppend(dst, pos, tmp);
}

static int BO1_MasterAppendByte(char *dst, int pos, char byte)
{
    if (pos < BO1_MASTER_RECORD_CAP)
        dst[pos++] = byte;
    return pos;
}

// base URL -> POST target. "http://host:8787" and "http://host:8787/" both
// become "http://host:8787/heartbeat"; a URL that already ends in /heartbeat
// is kept as it is.
static void BO1_MasterMakeUrl(const char *base, char *out, int outSize)
{
    int len = (int)strlen(base);

    while (len > 0 && base[len - 1] == '/')
        --len;
    if (len >= 10 && !I_strnicmp(base + len - 10, "/heartbeat", 10))
    {
        if (len > outSize - 1)
            len = outSize - 1;
        memcpy(out, base, (size_t)len);
        out[len] = 0;
        return;
    }
    if (len > outSize - 11)
        len = outSize - 11;
    memcpy(out, base, (size_t)len);
    memcpy(out + len, "/heartbeat", 11); // 10 chars + NUL
}

static const char *BO1_MasterIp(void)
{
    const char *ip = Dvar_GetString("net_ip");

    // "localhost" is net_ip's default and means the wildcard bind, not an address
    // the Worker can parse; the production Worker uses CF-Connecting-IP anyway.
    if (!ip || !ip[0] || !I_stricmp(ip, "localhost"))
        return "0.0.0.0";
    return ip;
}

// 16 random bytes -> 32 lowercase hex characters. CryptoAPI on Windows,
// /dev/urandom on Linux; the mixed LCG is only a last-resort fallback.
static bool BO1_MasterRandomBytes(unsigned char *out, int len)
{
#ifdef BO1_LINUX
    FILE *f = fopen("/dev/urandom", "rb");
    size_t got;

    if (!f)
        return false;
    got = fread(out, 1, (size_t)len, f);
    fclose(f);
    return got == (size_t)len;
#else
    HCRYPTPROV prov = 0;
    BOOL ok;

    if (!CryptAcquireContext(&prov, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT | CRYPT_SILENT))
        return false;
    ok = CryptGenRandom(prov, (DWORD)len, out);
    CryptReleaseContext(prov, 0);
    return ok != FALSE;
#endif
}

static bool BO1_MasterKeyValid(const char *key)
{
    int i;

    if (!key || strlen(key) != 32)
        return false;
    for (i = 0; i < 32; ++i)
    {
        const char c = key[i];

        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
            return false;
    }
    return true;
}

// The dvar value normalized to lowercase. A missing or malformed key is
// replaced by a fresh one and saved through the archived dvar, so the normal
// exit-time config.cfg write (or Com_WriteConfiguration, when the build allows
// it) keeps it for the next run.
static const char *BO1_MasterKey(void)
{
    static const char hex[] = "0123456789abcdef";
    static char key[33];
    unsigned char bytes[16];
    const char *current = Dvar_GetString("bo1_master_key");
    int i;

    if (BO1_MasterKeyValid(current))
    {
        for (i = 0; i < 32; ++i)
            key[i] = (current[i] >= 'A' && current[i] <= 'F')
                         ? (char)(current[i] - 'A' + 'a')
                         : current[i];
        key[32] = 0;
        return key;
    }

    if (!BO1_MasterRandomBytes(bytes, 16))
    {
        unsigned int seed = Sys_Milliseconds() ^ (unsigned int)(size_t)key ^ (unsigned int)com_frameTime;

        for (i = 0; i < 16; ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            bytes[i] = (unsigned char)(seed >> 24);
        }
        Com_PrintWarning(13, "bo1_master: no system random source; using a weaker server key\n");
    }
    for (i = 0; i < 16; ++i)
    {
        key[2 * i] = hex[bytes[i] >> 4];
        key[2 * i + 1] = hex[bytes[i] & 15];
    }
    key[32] = 0;
    Dvar_SetStringByName("bo1_master_key", key);
    Com_WriteConfiguration(0);
    Com_Printf(13, "bo1_master: generated a new server key (bo1_master_key, archive dvar)\n");
    return key;
}

static void BO1_MasterDone(long statusCode, const char *body, int bodyLen,
                           const char *error, void *userData)
{
    const bo1MasterSlot *slot = (const bo1MasterSlot *)userData;
    const char *url = "?";

    (void)body;
    (void)bodyLen;
    if (slot && slot->index >= 0 && slot->index < BO1_MASTER_URL_COUNT)
        url = s_bo1MasterReqUrl[slot->index];

    if (error)
        Com_PrintWarning(13, "bo1_master: %s failed: %s\n", url, error);
    else
        Com_Printf(13, "bo1_master: %s HTTP %ld ok\n", url, statusCode);

    if (s_bo1MasterInFlight > 0)
        --s_bo1MasterInFlight;
}

// Queue the same record to every configured master, in url1..url4 order.
static int BO1_MasterQueue(const char *record, int recordLen)
{
    int i;
    int queued = 0;

    for (i = 0; i < BO1_MASTER_URL_COUNT; ++i)
    {
        const char *base = Dvar_GetString(s_bo1MasterUrlDvars[i]);
        char url[BO1_HTTP_MAX_URL];

        if (!base || !base[0])
            continue;
        BO1_MasterMakeUrl(base, url, (int)sizeof(url));
        s_bo1MasterSlots[i].index = i;
        if (BO1_Http_Post(url, record, recordLen, BO1_MasterDone, &s_bo1MasterSlots[i]))
        {
            I_strncpyz(s_bo1MasterReqUrl[i], url, (int)sizeof(s_bo1MasterReqUrl[i]));
            ++queued;
        }
        else
        {
            Com_PrintWarning(13, "bo1_master: %s failed: could not queue the POST\n", url);
        }
    }
    s_bo1MasterInFlight += queued;
    return queued;
}

// The count a record announces: every connected slot, except bots and demo clients.
// CS_ZOMBIE is below CS_CONNECTED, so a drop lowers the count on the drop itself.
static int BO1_MasterClientCount(void)
{
    int clients = 0;
    int i;

    if (!svs.clients)
        return 0;
    for (i = 0; i < com_maxclients->current.integer; ++i)
    {
        const client_t *cl = &svs.clients[i];

        if (cl->header.state >= CS_CONNECTED && !cl->bIsTestClient && !cl->bIsDemoClient)
            ++clients;
    }
    return clients;
}

// The gametype a record announces. This port leaves g_gametype at the MP
// default ("tdm") on zombie maps; the master list calls the zombies mode "zom".
// Any other explicit value is kept.
static const char *BO1_MasterGameType(void)
{
    const char *gameType = Dvar_GetString("g_gametype");

    if ((!gameType[0] || !I_stricmp(gameType, "tdm")) && zombiemode && zombiemode->current.enabled)
        return "zom";
    if (!gameType[0])
        return "zom";
    return gameType;
}

static int BO1_MasterMaxClients(void)
{
    int maxclients = sv_maxclients ? sv_maxclients->current.integer : com_maxclients->current.integer;

    if (maxclients < 1)
        maxclients = 1;
    if (maxclients > 255)
        maxclients = 255;
    return maxclients;
}

// Called from SV_Frame on the main thread while the server runs. Formats the
// record and queues one POST per master; returns at once.
void BO1_MasterHeartbeat_Frame(void)
{
    const dvar_t *heartbeatDvar;
    LARGE_INTEGER frequency;
    LARGE_INTEGER start;
    LARGE_INTEGER end;
    char record[BO1_MASTER_RECORD_CAP + 1];
    char ipField[64];
    char hostname[32];
    char map[32];
    char gametype[16];
    char version[32];
    const char *svHost;
    const char *gameType;
    const char *key;
    const char *reason;
    int now;
    int interval;
    int port;
    int clients;
    int recordClients;
    int maxclients;
    int password;
    int recordLen;
    int queued;
    int micros;
    int i;
    bool anyUrl;

    if (!com_sv_running || !com_sv_running->current.enabled)
        return;
    if (sv.state != SS_GAME)
        return; // map still loading: the record would not be final yet

    anyUrl = false;
    for (i = 0; i < BO1_MASTER_URL_COUNT; ++i)
    {
        const char *configured = Dvar_GetString(s_bo1MasterUrlDvars[i]);

        if (configured && configured[0])
        {
            anyUrl = true;
            break;
        }
    }
    if (!anyUrl)
        return;

    // The SP front end is the local UI. It runs a local server with the UI client connected, so
    // the client-slot test cannot tell it apart from a listen host. This port leaves sv_mapname
    // empty in the front end, so test the loaded map with the engine's own front-end level rule
    // (map "frontend" or menu_*): that level is a menu, never a joinable game, and is never
    // announced.
    if (Com_IsSPFrontEndLevel(Dvar_GetString("mapname")))
        return;

    now = Sys_Milliseconds();
    heartbeatDvar = Dvar_FindVar("bo1_master_heartbeat");
    interval = heartbeatDvar && heartbeatDvar->current.integer > 0 ? heartbeatDvar->current.integer : 300;

    // Compare the live count with the one the master already has. This catches every path
    // that changes it - connect, drop, kick, timeout - without a hook in each.
    clients = BO1_MasterClientCount();
    if (s_bo1MasterScheduled && clients != s_bo1MasterLastClients)
        s_bo1MasterPending = true;

    // Send when the interval is due or when the client count changed. The first record after
    // startup is always sent at once, whatever the count is.
    if (s_bo1MasterScheduled && !s_bo1MasterPending && (int)(now - s_bo1MasterNextTime) < 0)
        return;
    // A POST from the previous record is still running: keep the change pending and retry on
    // a later frame instead of pushing it out by a whole interval.
    if (s_bo1MasterInFlight > 0)
        return;
    // Coalesce a burst of joins/leaves and stay under the master's heartbeat rate limit.
    if (s_bo1MasterPending && s_bo1MasterLastSend
        && (int)(now - s_bo1MasterLastSend) < BO1_MASTER_EVENT_MIN_MS)
        return;

    port = Dvar_GetInt("net_port");
    if (port <= 0 || port > 65535)
    {
        Com_PrintWarning(13, "bo1_master: no usable net_port (%d); no heartbeat\n", port);
        s_bo1MasterScheduled = true;
        s_bo1MasterNextTime = now + interval * 1000;
        s_bo1MasterLastSend = now; // throttle a pending count change to the same 2 s window
        return;
    }

    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);

    BO1_MasterCopyField(ipField, 63, BO1_MasterIp());
    svHost = sv_hostname ? sv_hostname->current.string : "";
    BO1_MasterCopyField(hostname, 31, svHost[0] ? svHost : "BO1 Server");
    BO1_MasterCopyField(map, 31, Dvar_GetString("mapname"));
    gameType = BO1_MasterGameType();
    BO1_MasterCopyField(gametype, 15, gameType);
    BO1_MasterCopyField(version, 31, Dvar_GetString("bo1_version"));

    maxclients = BO1_MasterMaxClients();
    if (clients > maxclients)
        recordClients = maxclients; // never announce clients > maxclients: the Worker rejects that record
    else
        recordClients = clients;
    password = Dvar_GetString("sv_password")[0] ? 1 : 0;
    key = BO1_MasterKey();

    recordLen = BO1_MasterAppend(record, 0, ipField);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_US);
    recordLen = BO1_MasterAppendInt(record, recordLen, port);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_US);
    recordLen = BO1_MasterAppend(record, recordLen, hostname);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_US);
    recordLen = BO1_MasterAppend(record, recordLen, map);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_US);
    recordLen = BO1_MasterAppend(record, recordLen, gametype);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_US);
    recordLen = BO1_MasterAppendInt(record, recordLen, recordClients);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_US);
    recordLen = BO1_MasterAppendInt(record, recordLen, maxclients);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_US);
    recordLen = BO1_MasterAppendInt(record, recordLen, password);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_US);
    recordLen = BO1_MasterAppend(record, recordLen, version);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_US);
    recordLen = BO1_MasterAppend(record, recordLen, key);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_RS);
    record[recordLen] = 0;

    queued = BO1_MasterQueue(record, recordLen);
    reason = s_bo1MasterPending ? " (clients changed)" : "";

    QueryPerformanceCounter(&end);
    micros = (int)((end.QuadPart - start.QuadPart) * 1000000 / frequency.QuadPart);

    s_bo1MasterScheduled = true;
    s_bo1MasterNextTime = now + interval * 1000;
    s_bo1MasterLastSend = now;
    if (queued > 0)
    {
        s_bo1MasterPort = port;
        s_bo1MasterLastClients = clients;
        s_bo1MasterPending = false;
    }

    Com_Printf(13, "bo1_master: heartbeat%s '%s:%d' '%s' '%s' '%s' %d/%d pw %d -> %d url(s), %d us (frame %d ms)\n",
               reason, ipField, port, hostname, map, gametype, recordClients, maxclients, password, queued, micros, com_frameTime);
}

// Called from SV_Shutdown before the server state is cleared. Queues the
// three-field down record for the last announced port; never waits, except for
// a bounded drain when the whole process is quitting and the record would
// otherwise be lost with the process.
void BO1_MasterShutdown(void)
{
    char record[BO1_MASTER_RECORD_CAP + 1];
    const char *key;
    int recordLen;
    int queued;
    int port;
    int waited;

    port = s_bo1MasterPort;
    if (port <= 0 || port > 65535)
        return; // this server never announced itself

    s_bo1MasterPort = 0; // one down record per announcement
    s_bo1MasterScheduled = false;
    s_bo1MasterPending = false;
    s_bo1MasterLastClients = -1;
    s_bo1MasterLastSend = 0;

    key = BO1_MasterKey();
    recordLen = BO1_MasterAppend(record, 0, "down");
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_US);
    recordLen = BO1_MasterAppendInt(record, recordLen, port);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_US);
    recordLen = BO1_MasterAppend(record, recordLen, key);
    recordLen = BO1_MasterAppendByte(record, recordLen, BO1_MASTER_RS);
    record[recordLen] = 0;

    queued = BO1_MasterQueue(record, recordLen);
    Com_Printf(13, "bo1_master: down port %d -> %d url(s)\n", port, queued);
    if (queued == 0)
        return;

    if (!Sys_IsQuitRequested())
        return; // the server keeps running: the worker delivers the POST asynchronously

    // The process is about to exit (Com_Quit_f set the request before SV_Shutdown).
    // Give the worker a bounded moment to deliver the down record; this is a
    // shutdown, never a frame, and it does not wait for the answer.
    for (waited = 0; waited < BO1_MASTER_DRAIN_MS && s_bo1MasterInFlight > 0; waited += 5)
    {
        BO1_Http_Poll();
        Sleep(5);
    }
    Com_Printf(13, "bo1_master: shutdown drain %d ms, %d request(s) still in flight\n", waited, s_bo1MasterInFlight);
}

// ---------------------------------------------------------------------------
// Issue #33: standard UDP getinfo responder.
//
// The client verifier (bo1_masterlist.cpp) sends one short query to each master
// row. The reply echoes the challenge and a seven-key info string. Only the
// first 128 rows are queried, so the traffic stays bounded; the per-IP and
// global windows here bound a spoofed reflection source as well.
// ---------------------------------------------------------------------------
#define BO1_QUERY_STAMPS 1000
#define BO1_QUERY_WINDOW_MS 1000
#define BO1_QUERY_PROTOCOL 1044
#define BO1_QUERY_CHALLENGE_MAX 32

typedef struct bo1QueryStamp_s
{
    bool used;
    unsigned int ip;
    unsigned int time;
} bo1QueryStamp;

static bo1QueryStamp s_bo1QueryStamps[BO1_QUERY_STAMPS];
static int s_bo1QueryStampNext;

static unsigned int BO1_QueryIp(netadr_t from)
{
    return ((unsigned int)from.ip[0] << 24) | ((unsigned int)from.ip[1] << 16)
         | ((unsigned int)from.ip[2] << 8) | (unsigned int)from.ip[3];
}

static int BO1_QueryDvar(const char *name, int fallback)
{
    const dvar_t *dvar = Dvar_FindVar(name);

    return dvar ? dvar->current.integer : fallback;
}

// Sliding one-second log. Accepts when both the per-IP and the global count are
// below their limits, then records the request. The table is as large as the
// largest global setting, so an accepted entry never overwrites a live one.
static bool BO1_QueryAllow(netadr_t from)
{
    const unsigned int now = Sys_Milliseconds();
    const unsigned int ip = BO1_QueryIp(from);
    int perIp = BO1_QueryDvar("bo1_query_rate_per_ip", 5);
    int global = BO1_QueryDvar("bo1_query_rate_global", 100);
    int live = 0;
    int same = 0;
    int i;

    if (perIp < 1)
        perIp = 1;
    if (global < 1)
        global = 1;
    if (global > BO1_QUERY_STAMPS)
        global = BO1_QUERY_STAMPS;

    for (i = 0; i < BO1_QUERY_STAMPS; ++i)
    {
        const bo1QueryStamp *stamp = &s_bo1QueryStamps[i];

        if (!stamp->used || (int)(now - stamp->time) >= BO1_QUERY_WINDOW_MS)
            continue;
        ++live;
        if (stamp->ip == ip)
            ++same;
    }

    if (same >= perIp || live >= global)
        return false;

    s_bo1QueryStamps[s_bo1QueryStampNext].used = true;
    s_bo1QueryStamps[s_bo1QueryStampNext].ip = ip;
    s_bo1QueryStamps[s_bo1QueryStampNext].time = now;
    s_bo1QueryStampNext = (s_bo1QueryStampNext + 1) % BO1_QUERY_STAMPS;
    return true;
}

// Echo the token as-is when it is short and clean. The verifier uses a decimal
// challenge, but a stock client may send anything the tokenizer accepts.
static void BO1_QueryChallenge(char *out, int outSize)
{
    const char *arg = SV_Cmd_Argv(1);
    int used = 0;

    while (arg && *arg && used < outSize - 1 && used < BO1_QUERY_CHALLENGE_MAX)
    {
        const unsigned char c = (unsigned char)*arg++;

        if (c >= 0x20 && c <= 0x7E && c != '\\' && c != '"' && c != ';')
            out[used++] = (char)c;
    }
    out[used] = 0;
    if (!out[0])
        strcpy(out, "0");
}

void BO1_ServerGetInfo(netadr_t from)
{
    const dvar_t *queryDvar;
    char hostname[32];
    char map[32];
    char gametype[16];
    char challenge[BO1_QUERY_CHALLENGE_MAX + 1];
    char info[1024];
    char response[1200];
    const char *svHost;
    int clients;
    int maxclients;
    int password;

    if (!com_sv_running || !com_sv_running->current.enabled)
        return;
    if (sv.state != SS_GAME)
        return; // map still loading: the record would not be final yet
    if (Dvar_GetString("mapname")[0] == 0)
        return;
    queryDvar = Dvar_FindVar("bo1_query");
    if (queryDvar && !queryDvar->current.enabled)
        return;
    if (from.type != NA_IP && from.type != NA_LOOPBACK)
        return;
    if (!BO1_QueryAllow(from))
        return;

    svHost = sv_hostname ? sv_hostname->current.string : "";
    BO1_MasterCopyField(hostname, 31, svHost[0] ? svHost : "BO1 Server");
    BO1_MasterCopyField(map, 31, Dvar_GetString("mapname"));
    BO1_MasterCopyField(gametype, 15, BO1_MasterGameType());
    maxclients = BO1_MasterMaxClients();
    clients = BO1_MasterClientCount();
    if (clients > maxclients)
        clients = maxclients; // the same rule as the master heartbeat
    password = Dvar_GetString("sv_password")[0] ? 1 : 0;

    info[0] = 0;
    Info_SetValueForKey(info, "hostname", hostname);
    Info_SetValueForKey(info, "mapname", map);
    Info_SetValueForKey(info, "gametype", gametype);
    Info_SetValueForKey(info, "clients", va("%d", clients));
    Info_SetValueForKey(info, "sv_maxclients", va("%d", maxclients));
    Info_SetValueForKey(info, "pswrd", va("%d", password));
    Info_SetValueForKey(info, "protocol", va("%d", BO1_QUERY_PROTOCOL));

    BO1_QueryChallenge(challenge, (int)sizeof(challenge));
    Com_sprintf(response, sizeof(response), "infoResponse %s %s", challenge, info);
    NET_OutOfBandPrint(NS_SERVER, from, response);
}

void SV_ReadWhiteListfile()
{
    char *v0; // eax
    _iobuf *fp; // [esp+4h] [ebp-8h]
    int i; // [esp+8h] [ebp-4h]

    i = 0;
    fp = fopen("reservedslots.txt", "r");
    if ( fp )
    {
        while ( !feof(fp) && i < sv_numreservedslots->current.integer && i < com_maxclients->current.integer )
        {
            fgets(s_reservedSlots[i].pass, 24, fp);
            v0 = strchr(s_reservedSlots[i].pass, 0xAu);
            if ( v0 )
                *v0 = 0;
            ++i;
        }
        s_numslotpasses = i;
    }
    Com_DPrintf(15, "Parsed %i reserved slot passwords\n", s_numslotpasses);
}

int s_dwBackOff = 2000;
int s_lastDwGoodUpdate;
int SV_QuitIfNeeded()
{
    int result; // eax

    if (!s_lastDwGoodUpdate || (int)(Sys_Milliseconds() - s_lastDwGoodUpdate) > 10800000)
    {
        Com_PrintWarning(0, "Session creation failed. Killing server\n");
        Sys_Quit();
    }
    result = 2 * s_dwBackOff;
    s_dwBackOff *= 2;
    return result;
}

void __cdecl SV_FlushRedirect(char *outputbuf)
{
    char c; // [esp+13h] [ebp-49Dh]
    char buf[1168]; // [esp+18h] [ebp-498h] BYREF
    int len; // [esp+4ACh] [ebp-4h]

    len = strlen(outputbuf);
    while ( len > 1156 )
    {
        c = outputbuf[1156];
        outputbuf[1156] = 0;
        buf[0] = 1;
        Com_sprintf(&buf[1], 0x48Bu, "print\n%s", outputbuf);
#ifdef BO1_LIVE
        dwRawSendTo(&svs.redirectAddress, (unsigned __int8 *)buf, 0x48Cu);
#else
        NET_OutOfBandPrint(NS_SERVER, svs.redirectAddress, buf);
#endif
        len -= 1156;
        outputbuf += 1156;
        *outputbuf = c;
    }
    buf[0] = 1;
    Com_sprintf(&buf[1], 0x48Bu, "print\n%s", outputbuf);
#ifdef BO1_LIVE
    dwRawSendTo(&svs.redirectAddress, (unsigned __int8 *)buf, 0x48Cu);
#else
    NET_OutOfBandPrint(NS_SERVER, svs.redirectAddress, buf);
#endif
}

static int lasttime;
void __cdecl SVC_RemoteCommand(netadr_t from)
{
    char *v1; // eax
    char *v2; // eax
    const char *v3; // eax
    int v4; // [esp-Ch] [ebp-C2Ch]
    const char *v5; // [esp-4h] [ebp-C24h]
    const char *v6; // [esp-4h] [ebp-C24h]
    char remaining[1024]; // [esp+18h] [ebp-C08h] BYREF
    char sv_outputbuf[2032]; // [esp+418h] [ebp-808h] BYREF
    int valid; // [esp+C08h] [ebp-18h]
    int len; // [esp+C0Ch] [ebp-14h]
    const char *password; // [esp+C10h] [ebp-10h]
    int time; // [esp+C14h] [ebp-Ch]
    int i; // [esp+C18h] [ebp-8h]

    time = Sys_Milliseconds();
    if ( !lasttime || time - lasttime >= 500 )
    {
        lasttime = time;
        password = SV_Cmd_Argv(1);
        if ( *(_BYTE *)rcon_password->current.integer && !strcmp(password, rcon_password->current.string) )
        {
            valid = 1;
            v6 = SV_Cmd_Argv(2);
            v2 = NET_AdrToStringDW(from);
            Com_Printf(15, "Rcon from %s:\n%s\n", v2, v6);
        }
        else
        {
            valid = 0;
            v5 = SV_Cmd_Argv(2);
            v1 = NET_AdrToStringDW(from);
            Com_Printf(15, "Bad rcon from %s:\n%s\n", v1, v5);
        }
        svs.redirectAddress = from;
        Com_BeginRedirect(sv_outputbuf, 0x7F0u, SV_FlushRedirect);
        if ( *(_BYTE *)rcon_password->current.integer )
        {
            if ( valid )
            {
                len = 0;
                for ( i = 2; i < SV_Cmd_Argc(); ++i )
                {
                    v4 = len;
                    v3 = SV_Cmd_Argv(i);
                    len = Com_AddToString(v3, remaining, v4, 1024, 1);
                    len = Com_AddToString(" ", remaining, len, 1024, 0);
                }
                if ( len < 1024 )
                {
                    remaining[len] = 0;
                    Con_Restricted_ExecuteBuf(0, 0, remaining);
                }
            }
            else if ( *password )
            {
                Com_Printf(15, "Invalid password.\n");
            }
            else
            {
                Com_Printf(15, "You must log in with 'rcon login <password>' before using 'rcon'.\n");
            }
        }
        else
        {
            Com_Printf(15, "The server must set 'rcon_password' for clients to use 'rcon'.\n");
        }
        Com_EndRedirect();
    }
}

void __cdecl SV_MatchEnd()
{
    void *v0; // ecx

    if ( onlinegame )
    {
        if ( onlinegame->current.enabled )
        {
            Com_DPrintf(0, "\n*******SERVER: SV_MatchEnd called, uploading leaderboards.\n");
            SV_CommitClientLeaderboards();
        }
    }
}

void __cdecl SV_SysLog_LogMessage(int severity, const char *msg)
{
#ifdef BO1_LIVE
    netadr_t to; // [esp+10h] [ebp-420h] BYREF
    char syslogMsg[1036]; // [esp+20h] [ebp-410h] BYREF

    if ( (int)(Sys_Milliseconds() - lastCall) >= 1000 )
    {
        lastCall = Sys_Milliseconds();
        memset(syslogMsg, 0, 1025);
        to.type = NA_IP;
        to.port = 514;
        to.ip[0] = -48;
        to.ip[1] = -89;
        to.ip[2] = -7;
        to.ip[3] = -95;
        Com_sprintf(syslogMsg, 0x400u, "<%u>BLACKOPS: %s: %s", severity + 128, sv_hostname->current.string, msg);
        dwSendSysLogPacket(&to, syslogMsg, &syslogMsg[strlen(syslogMsg) + 1] - &syslogMsg[1]);
    }
#endif
}

void __cdecl SV_SysLog_LogMessage_f()
{
    const char *v0; // eax
    const char *message; // [esp+18h] [ebp-8h]
    int severity; // [esp+1Ch] [ebp-4h]

    if ( Cmd_Argc() == 3 )
    {
        message = Cmd_Argv(2);
        v0 = Cmd_Argv(1);
        severity = atoi(v0);
        SV_SysLog_LogMessage(severity, message);
    }
    else
    {
        Com_Printf(0, "Usage: logmessage severity message\n");
    }
}

unsigned __int64 __cdecl SV_GetOwnerID()
{
    unsigned __int64 retval; // [esp+0h] [ebp-8h] BYREF

    retval = 0;
    if ( sv_ownerid && *(_BYTE *)sv_ownerid->current.integer )
        StringToXUID(sv_ownerid->current.string, &retval);
    return retval;
}

bool __cdecl SV_CanLoadCustomGameType()
{
    int LicenseType; // eax

    LicenseType = SV_GetLicenseType();
    return !SV_IsServerRanked(LicenseType) && !playlist_enabled->current.enabled;
}

void __cdecl SV_RegisterRconKey_f()
{
#ifdef BO1_LIVE
    unsigned __int8 *v0; // eax
    unsigned int v1; // [esp+0h] [ebp-5Ch]
    int v2; // [esp+18h] [ebp-44h]
    int v3; // [esp+1Ch] [ebp-40h]
    bdSecurityID rconkeyIdString; // [esp+30h] [ebp-2Ch] BYREF
    bdSecurityID rconkeyID; // [esp+3Ch] [ebp-20h] BYREF
    int size; // [esp+44h] [ebp-18h]
    bdSecurityKey rconkey; // [esp+48h] [ebp-14h] BYREF

    if ( Cmd_Argc() == 2 )
    {
        strcpy((char *)&rconkeyIdString, "rconkey1");
        bdSecurityKey::bdSecurityKey(&rconkey);
        bdSecurityID::bdSecurityID(&rconkeyID);
        memset(&rconkey, 0, sizeof(rconkey));
        *(unsigned int *)rconkeyID.ab = 0;
        *(unsigned int *)&rconkeyID.ab[4] = 0;
        v2 = strlen(Cmd_Argv(1));
        if ( v2 < 16 )
            v3 = v2;
        else
            v3 = 16;
        if ( v3 > 1 )
            v1 = v3;
        else
            v1 = 1;
        size = v1;
        v0 = (unsigned __int8 *)Cmd_Argv(1);
        memcpy(rconkey.ab, v0, v1);
        rconkeyID = rconkeyIdString;
        dwRegisterSecIDAndKey(&rconkeyID, &rconkey);
    }
    else
    {
        Com_Printf(15, "usage: setrconkey key\n");
    }
#endif
}

