// Task 69: the null client/renderer/audio/input layer of bo1zombies_dedicated.
//
// The dedicated target links only server-side code (see cmake/dedicated_files.cmake).
// A few shared translation units still reference entry points that exist for the
// local client: the window procedure, the console window's initial text, the
// config writer's binding dump, Steam auth, video capture and the input backend.
// In a dedicated server those subsystems are genuinely absent, so the correct
// implementation is a real no-op - not Com_Error and not a stub that pretends to
// work. Each function below says why the no-op is correct.
//
// Add to this file only when the linker proves the call is reachable from the
// dedicated path. Server logic gets its real TU added to the whitelist instead.

#include <Windows.h>

#include <client/client.h>
#include <client/cl_keys.h>
#include <client/splitscreen.h>
#include <client_mp/cl_main_mp.h> // Task 15: playlist/category dvar globals registered below
#include <database/db_registry.h>
#include <flame/flame_system.h>
#include <gfx_d3d/r_dvars.h>
#include <mjpeg/mjpeg.h>
#include <physics/phys_main.h>
#include <qcommon/threads.h>
#include <ragdoll/ragdoll.h>
#include <server_mp/sv_init_mp.h>
#include <server_mp/sv_main_mp.h>
#include <cgame_mp/cg_main_mp.h>
#include <qcommon/com_gamemodes.h>
#include <ui/ui_main.h>
#include <ui_mp/ui_gametype_custom_mp.h>
#include <ui_mp/ui_gametype_variants_mp.h>
#include <universal/com_expressions_eval.h>
#include <universal/dvar.h>
#include <universal/mem_userhunk.h>
#include <universal/physicalmemory.h>
#include <universal/q_shared.h>
#include <win32/win_input.h>
#include <win32/win_main.h>
#include <win32/win_splash.h>
#include <win32/win_steam.h>
#include <win32/win_syscon.h>

// live/live_win.h has this one; live_win.cpp is not part of the dedicated build and
// com_gamemodes.h does not declare it. The storage is in dedicated_stubs.cpp.
extern const dvar_t *xblive_matchEndingSoon;

// The one local client slot the shared UI/input helpers read. A dedicated server
// has no local player, so the slot stays zero (CA_DISCONNECTED, no key catchers);
// win_wndproc's MainWndProc is never reached because no game window is created,
// but the code that reads the slot must still link.
clientUIActive_t clientUIActives[1];

// `name` is registered by client_mp/cl_main_mp.cpp's CL_InitOnceForAllClients in the
// client build. The shared server/game code reads it (player name fallback), so the
// dedicated build registers the same dvar here.
const dvar_t *name = 0;

void __cdecl CL_InitOnceForAllClients()
{
    // The client build registers the shared name dvar and initialises the game-side
    // systems here. Keep the server-relevant subset: physics (PMM_ALLOC has no memory
    // manager otherwise), flame state (SV_Flame_*) and ragdoll dvars. The renderer,
    // input, UI, demo and client script init are absent by design.
    name = _Dvar_RegisterString("name", "Unknown Soldier", 3u, "Player name");

    // Task 15: Playlist_ParsePlaylists calls Playlist_SetPrevPlaylist() before it
    // reads the first token. That helper reads category->current.integer,
    // wagerCategory->current.integer, wagerCategoryPlaylist->current.integer,
    // categoryPlaylist->current.integer and playlist->current.integer. The client
    // registers all five here (cl_main_mp.cpp CL_InitOnceForAllClients); the
    // dedicated target does not compile that TU, so dedicated_stubs.cpp left them
    // NULL. Loading a zombie map runs BG_UpdateZombieDvarDefaults ->
    // BG_SetZombieExternalDvars -> Playlist_ParsePlaylists("playlists_sp.info"),
    // and the first read died at 0x0070EAD7 (mov eax,[eax+0x18], eax=0) with exit
    // 3, before any fs_mods hook line. Register the same five dvars with the
    // client's retail defaults/ranges/flags; this runs before Com_Init executes
    // the command-line +devmap (common.cpp Cbuf_ExecuteBuffer, Com_Init+0xCE).
    playlist = _Dvar_RegisterInt("playlist", 1, 0, 64, 4u, "The playlist number");
    category = _Dvar_RegisterInt("category", 0, 0, 0x7FFFFFFF, 0, "The category number");
    categoryPlaylist = _Dvar_RegisterInt("categoryPlaylist", 0, 0, 0x7FFFFFFF, 0,
        "The playlist index in the category");
    wagerCategory = _Dvar_RegisterInt("wagerCategory", 0, 0, 0x7FFFFFFF, 0,
        "The wager category number");
    wagerCategoryPlaylist = _Dvar_RegisterInt("wagerCategoryPlaylist", 0, 0, 0x7FFFFFFF, 0,
        "The wager playlist index in the category");
    Com_Printf(16, "bo1_dedicated_playlist_dvars: registered playlist, category, "
        "categoryPlaylist, wagerCategory, wagerCategoryPlaylist\n");

    Flame_Init();
    Phys_Init();
    Ragdoll_Register();
}

// client/client.h declares this inline over clientUIActives. The port's
// client/splitscreen.cpp hardcodes a single local slot as active (the existing
// dedicated path returns 1 here too), and the GSC lexer's EOF path uses the
// active-count as "is this a client process" - returning 0 made yylex restart
// a source buffer forever. Match the existing dedicated behaviour: one slot.
char __cdecl CL_LocalClient_IsActive(int localClientNum)
{
    (void)localClientNum;
    return 1;
}

// CL_GetLocalClientUIGlobals lives in cgame_mp/cg_newDraw_mp.cpp, which is a cgame
// TU and is not part of the dedicated build. Returning the zeroed local slot keeps
// the keyCatchers checks false (no UI is active).
clientUIActive_t *__cdecl CL_GetLocalClientUIGlobals(int localClientNum)
{
    (void)localClientNum;
    return &clientUIActives[0];
}

// R_RegisterDvars lives in gfx_d3d/r_dvars.cpp. The dedicated build does not compile
// that renderer TU, but two of its dvars are read by shared code that runs on the
// server: r_smp_worker_threads sizes CM_InitAllThreadData's per-worker trace contexts,
// and r_reflectionProbeGenerate is registered by R_ReflectionProbeRegisterDvars (called
// from Com_InitHunkMemory). Register the worker count here; the reflection-probe dvars
// are real in R_ReflectionProbeRegisterDvars. Everything else stays out: no renderer.
void __cdecl R_RegisterDvars()
{
    r_smp_worker_threads = _Dvar_RegisterInt("r_smp_worker_threads",
        Sys_GetDefaultWorkerThreadsCount(), 2, 8, 0, "Number of worker threads");
}

// Task 76: a normal client process registers these in its UI/cgame module. The
// dedicated build does not compile those TUs, so the stubs in dedicated_stubs.cpp
// stay NULL, but shared server code still runs the same paths. The first one is a
// real fault, not a debug switch:
//
//   ui_gv_reloadSpeedModifier  bg_weapons.cpp PM_Weapon_WeaponTimeAdjust reads
//                              `ui_gv_reloadSpeedModifier->current.value` on the
//                              weapon-state 10..16 (reload) branch. On the dedicated
//                              build the pointer stayed NULL, so the first reload or
//                              weapon raise died with 0xC0000005 at 0x004485F9
//                              (`movss xmm1,[eax+0x18]`, eax = the dvar; task 74 run 3
//                              and the task 76 baseline). Retail default 0.0, range
//                              0..4, flags 0 (UI_InitGametypeVariants).
//
// The rest are read by shared bgame/game code or set by SP code through null-safe
// Dvar_GetInt(), or are game-mode flags ValidateGameModes() dereferences without a
// null check. Registering the retail UI/live defaults keeps the dedicated server's
// dvar set the same as a listen server's for those paths, instead of silently
// answering "missing dvar" to scripts.
static void Dedicated_RegisterGameplayDvars()
{
    ui_gv_reloadSpeedModifier = _Dvar_RegisterFloat("ui_gv_reloadSpeedModifier", 0.0, 0.0, 4.0, 0,
        "Adjusts the reload speed");
    // bg_unlockable_items.cpp (weapon attachments / custom classes) reads these with Dvar_GetInt.
    ui_items_no_cost = _Dvar_RegisterInt("ui_items_no_cost", 0, 0, 1, 0x80u,
        "Set to 1 if you want items to have no cost");
    custom_class_mode = _Dvar_RegisterInt("custom_class_mode", 0, 0, 1, 0,
        "Set to 1 if you want to use custom classes");
    ui_useCustomClassInfo = _Dvar_RegisterInt("ui_useCustomClassInfo", 0, 0, 4, 0,
        "set to 1 to divert ui class functions to use custmo class data");
    // game_sp/g_sp_loadgame.cpp sets this through Dvar_SetBool (which is not null-safe).
    ui_readingSaveDevice = _Dvar_RegisterBool("ui_readingSaveDevice", false, 0, "");
    // game_sp/g_scr_sp_ai.cpp setzombiename reads it; retail r_dvars.cpp default is true.
    r_zombieNameAllowDevList = _Dvar_RegisterBool("r_zombieNameAllowDevList", true, 0x1000u, "Allow Dev List");
    // qcommon/com_gamemodes.cpp ValidateGameModes dereferences these live flags. With the
    // retail `false` defaults the function takes its "no mode set" path instead of faulting.
    xblive_clanmatch = _Dvar_RegisterBool("xblive_clanmatch", 0, 0, "Current game is a clan match");
    xblive_theater = _Dvar_RegisterBool("xblive_theater", 0, 0, "Current game is a theater mode");
    xblive_wagermatch = _Dvar_RegisterBool("xblive_wagermatch", 0, 4u, "Current game is a wager match");
    xblive_basictraining = _Dvar_RegisterBool("xblive_basictraining", 0, 4u, "Current game is basic training");
    xblive_matchEndingSoon = _Dvar_RegisterBool("xblive_matchEndingSoon", 0, 0, "True if the match is ending soon");
    // cgame registers its `cg_paused` global as the shared "cl_paused" dvar; alias the same
    // dvar so bg_wind/ragdoll shared code sees a valid pointer on the dedicated server.
    cg_paused = cl_paused;
    // A melee/damage trace that reaches a destructible piece with a damageSound runs
    // physics/destructible.cpp:967-977. The check at 967 only logs an assert; with
    // bo1_assert_nonfatal 1 it returns and line 977 dereferences the dvar anyway. The
    // dedicated target does not compile cgame_mp/cg_main_mp.cpp, so the stub in
    // dedicated_stubs.cpp left this pointer NULL and the server died with SIGSEGV
    // (assert "destructible.cpp(1151): cg_vehicle_piece_damagesfx_threshold", then
    // status=11/SEGV) as soon as a knife hit a boarded window. A listen server registers
    // this dvar, which is why the same knife worked there. Register the retail value
    // (cg_main_mp.cpp:1923) so the shared physics path is identical on a dedicated server.
    cg_vehicle_piece_damagesfx_threshold = _Dvar_RegisterFloat(
        "vehicle_piece_damagesfx_threshold", 10.0f, 0.0f, 3.4028235e38f, 0x80u,
        "Minimum amount of damage for which a destructible piece damageSound SFX will be played.");
    // Task 78: the zombie map scripts SetSavedDvar() these renderer/client dvars during
    // map init (zombie_coast.gsc -> zombie_coast_fx::main -> createart/zombie_coast_art.gsc
    // and _load_common.gsc). The dedicated target does not compile r_dvars.cpp or
    // cl_console.cpp, so they were missing; SetSavedDvar throws "The dvar ... does not
    // exist", the map-init thread dies, and level._vehicle_effect is never created. The
    // leftover _vehicle.gsc effect loop then throws "undefined is not an array" every
    // repeatRate forever (184,057 errors / 16 MB per minute in task 78 run B). Register
    // the retail types/defaults/flags so the scripts complete; a dedicated server never
    // reads the values, it only has to provide the same dvar surface as a listen server.

    // r_dvars.cpp: sm_sunShadowSmallScriptPS3OnlyEnable bool 0, flags 0x1000.
    (void)_Dvar_RegisterBool("sm_sunShadowSmallScriptPS3OnlyEnable", false, 0x1000u,
        "use quarter resolution sun shadow map");
    // r_dvars.cpp: r_lightGridEnableTweaks bool 0, 0x1100.
    (void)_Dvar_RegisterBool("r_lightGridEnableTweaks", false, 0x1100u,
        "Enable tweaks of the light color from the light grid");
    // r_dvars.cpp: r_lightGridIntensity float 1.0 [0, 2], 0x1100.
    (void)_Dvar_RegisterFloat("r_lightGridIntensity", 1.0f, 0.0f, 2.0f, 0x1100u,
        "Adjust the intensity of light color from the light grid");
    // r_dvars.cpp: r_lightGridContrast float 0.0 [-1, 1], 0x1100.
    (void)_Dvar_RegisterFloat("r_lightGridContrast", 0.0f, -1.0f, 1.0f, 0x1100u,
        "Adjust the contrast of light color from the light grid");
    // cl_console.cpp: con_typewriterColorBase vec3 1 1 1 [0, 1], 0x1000.
    (void)_Dvar_RegisterVec3("con_typewriterColorBase", 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0x1000u,
        "Base color of typewritten objective text.");
    Com_Printf(16, "bo1_dedicated_dvars: registered ui_gv_reloadSpeedModifier=0.0 [0,4], "
        "ui_items_no_cost, custom_class_mode, ui_useCustomClassInfo, ui_readingSaveDevice, "
        "r_zombieNameAllowDevList, xblive_* mode flags, cg_paused=cl_paused, "
        "vehicle_piece_damagesfx_threshold, "
        "renderer script dvars (sm_sunShadowSmallScriptPS3OnlyEnable, r_lightGrid*, "
        "con_typewriterColorBase)\n");
}

// CL_AllocatePerLocalClientMemory lives in client_mp/cl_main_mp.cpp and normally
// allocates the local client plus the server's client_t/snapshot arrays. The dedicated
// server has no local client, but it still needs svs.clients and the snapshot pools for
// SV_SpawnServer/SV_SetXUIDConfigStrings and every connected client. Allocate only that
// server part on its own hunk; the local client/cgame/fx allocations are omitted.
static HunkUser *s_dedicatedServerHunk;
static unsigned __int8 *s_dedicatedServerMemBuffer;
static int s_dedicatedServerHunkClients;

void __cdecl CL_AllocatePerLocalClientMemory()
{
    const int maxClients = sv_dedicatedmaxclients->current.integer;
    if ( s_dedicatedServerHunk && s_dedicatedServerHunkClients == maxClients )
        return;

    CL_FreePerLocalClientMemory();

    const int size = (int)SV_AllocateClientMemory_SizeRequired(0, maxClients);
    PMem_BeginAlloc("DedicatedServerClients", 1u, TRACK_CLIENT);
    s_dedicatedServerMemBuffer = _PMem_AllocNamed((unsigned int)size, 0x80u, 4, 1u,
        "DedicatedServerClients", TRACK_CLIENT);
    memset(s_dedicatedServerMemBuffer, 0, size);
    PMem_EndAlloc("DedicatedServerClients", 1u);
    s_dedicatedServerHunk = Hunk_UserCreateFromBuffer(s_dedicatedServerMemBuffer, (unsigned int)size,
        HU_SCHEME_DEFAULT, 8u, 0, "Dedicated server clients", 42);
    SV_AllocateClientMemory(s_dedicatedServerHunk, 0, maxClients);
    s_dedicatedServerHunkClients = maxClients;
    // The client path also keeps com_maxclients equal to the allocation.
    Dvar_SetIntIfChanged((dvar_s *)com_maxclients, maxClients);
}

void __cdecl CL_FreePerLocalClientMemory()
{
    if ( s_dedicatedServerHunk )
    {
        SV_FreeClientMemory(s_dedicatedServerHunk);
        Hunk_UserDestroy(s_dedicatedServerHunk);
        s_dedicatedServerHunk = 0;
    }
    if ( s_dedicatedServerMemBuffer )
    {
        PMem_Free("DedicatedServerClients");
        s_dedicatedServerMemBuffer = 0;
    }
    s_dedicatedServerHunkClients = 0;
}

// Com_EventLoop hands every console line to Con_Restricted_AddBuf. The client console
// implementation lives in client/cl_console.cpp; the dedicated server has no restricted
// console, so the line goes straight into the command buffer (the same else branch).
void __cdecl Con_Restricted_AddBuf(char *buf)
{
    Cbuf_AddText(0, buf);
    Cbuf_AddText(0, "\n");
}

// CL_InitDedicated lives in client_mp/cl_main_mp.cpp and normally runs the renderer's
// dedicated setup (SetupGfxConfig/R_MakeDedicated) before showing the console. The
// renderer-free part of R_MakeDedicated is DB_LoadGraphicsAssetsForPC: the code_post_gfx
// and patch zones (emblemset and other assets) are loaded by the shared game init even
// when no device exists. The device/D3D setup is exactly what the dedicated build omits;
// then hide the splash, open the task68 console window and initialise the normal exit path.
void __cdecl CL_InitDedicated()
{
    R_RegisterDvars();
    Dedicated_RegisterGameplayDvars();
    DB_LoadGraphicsAssetsForPC();
    Sys_HideSplashWindow();
    Sys_ShowConsole();
    Sys_NormalExit();
}

// Expression_MapIndexToFunction builds the UI menu expression dispatch table
// (com_expressions_eval.cpp). Expression_Init loads expressions/functions.txt at
// startup, but a dedicated server has no menus and no expression evaluation; the
// mapping is therefore intentionally empty.
void __cdecl Expression_MapIndexToFunction(int index, const char *function)
{
    (void)index;
    (void)function;
}

// The syscon window asks the in-game console for its initial text when it is
// created. The dedicated server has no in-game console (CL_ConsolePrint is not
// called), so the copy is empty by definition.
void __cdecl Con_GetTextCopy(char *text, int maxSize)
{
    if ( text && maxSize > 0 )
        text[0] = 0;
}

// Com_WriteConfigToFile writes key bindings for the local player. A dedicated
// server has no local player and no keyboard, so there is nothing to write.
void __cdecl Gamepad_WriteBindings(int localClientNum, int f)
{
    (void)localClientNum;
    (void)f;
}

// ----- input backend (win_input.cpp is not built) -----
// There is no mouse, keyboard or gamepad on a dedicated server. All input entry
// points are reached only from the client window procedure or Sys_Init, neither of
// which has any effect here; the empty bodies are the correct behaviour.
void __cdecl IN_Init()
{
}

void __cdecl IN_Shutdown()
{
}

void __cdecl IN_MouseEvent(int mstate)
{
    (void)mstate;
}

void __cdecl IN_ActivateMouse(int force)
{
    (void)force;
}

void __cdecl IN_Activate(int active)
{
    (void)active;
}

void __cdecl IN_RecenterMouse()
{
}

// Task 92: dedicated has no cursor or mouse ownership; the loading-pump hooks are no-ops.
bool __cdecl Sys_IsLoadingCursorReleased()
{
    return false;
}

void __cdecl IN_LoadingPumpBegan()
{
}

void __cdecl IN_LoadingPumpTick()
{
}

void __cdecl IN_LoadingPumpFinished()
{
}

void __cdecl Key_ClearStates(int localClientNum)
{
    (void)localClientNum;
}

// ----- Steam client/game-server integration (win_steam.cpp is not built) -----
// The dedicated target does not link steam_api. g_steamInitialized stays false,
// which makes sv_client_mp admit clients unauthenticated exactly like the existing
// no-Steam LAN path; every Steam entry point is therefore unreachable at runtime.
bool g_steamInitialized = false;
bool g_steamAPIInitialized = false;

void Steam_Init()
{
}

void Steam_PrintInitStatus()
{
}

void Steam_Shutdown()
{
}

bool Steam_UpdateClientAuthTicket(netadr_t serverIpv4)
{
    (void)serverIpv4;
    return false;
}

bool Steam_GetRawClientTicket(unsigned char **pBuffer, uint32 *pSize)
{
    if ( pBuffer )
        *pBuffer = 0;
    if ( pSize )
        *pSize = 0;
    return false;
}

void Steam_CancelClientTicket()
{
}

uint64_t Steam_GetClientSteamID64()
{
    return 0;
}

bool Steam_CheckClientTicket(const void *pAuthTicket, uint32 authTicketLen, uint64_t steamID64)
{
    (void)pAuthTicket;
    (void)authTicketLen;
    (void)steamID64;
    return false;
}

void Steam_CheckClients()
{
}

void Steam_OnClientDropped(uint64_t steamID64)
{
    (void)steamID64;
}

void Steam_SV_AddTestCommands()
{
}

// ----- movie capture (mjpeg/ is not built) -----
// movie_start/movie_stop are registered by Sys_Init and capture the renderer's
// back buffer. The dedicated server has no renderer, so a requested capture is a
// silent no-op; nothing is written and no encoder thread starts.
void __cdecl mjpeg_init()
{
}

void __cdecl mjpeg_create(const char *szFile, int width, int height, unsigned int fps)
{
    (void)szFile;
    (void)width;
    (void)height;
    (void)fps;
}

void __cdecl mjpeg_close()
{
}
