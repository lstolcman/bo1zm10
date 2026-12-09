// Task 69: typed null surface for the client, renderer, audio, UI and online systems
// that the shared server/game translation units still call.
//
// A dedicated server has none of these subsystems. Each definition below is a real
// no-op (or a zero/empty answer) meaning "that subsystem is absent"; none of them
// pretends to work and none calls Com_Error. The list is what the linker reported
// for the dedicated source whitelist; real server translation units were added to
// cmake/dedicated_files.cmake instead wherever the code was server logic.
//
// Generated from the bo1zombies_dedicated Release link error list (see
// docs/task69-dedicated-exe.md). Keep the declarations in the owning headers as the
// source of truth; regenerate/extend this file when the whitelist changes.

#include <Windows.h>
#include <list>
#include <map>
#include <string>
#include <vector>

#include <universal/q_shared.h>
#include <qcommon/common.h>
#include <qcommon/cmd.h>
#include <universal/q_parse.h> // Task 4: Com_Parse for the dedicated map-rotation token reader
#include <server_mp/sv_init_mp.h> // Task 4: sv_mapRotationCurrent
#include <clientscript/cscr_memorytree.h> // Task 72: MT_Alloc for CG_AllocAnimTree

#include <EffectsCore/fx_draw.h>
#include <EffectsCore/fx_marks.h>
#include <EffectsCore/fx_sprite.h>
#include <aim_assist/aim_assist.h>
#include <bgame/bg_public.h>
#include <cgame/cg_camera.h>
#include <cgame/cg_compass.h>
#include <cgame/cg_draw_debug.h>
#include <cgame/cg_drawtools.h>
#include <cgame/cg_event.h>
#include <cgame/cg_hudelem.h>
#include <cgame/cg_main.h>
#include <cgame/cg_perf.h>
#include <cgame/cg_scr_main.h>
#include <cgame/cg_sound.h>
#include <cgame/cg_sp_client_ext.h>
#include <cgame/cg_sp_nettrace.h>
#include <cgame/cg_visionsets.h>
#include <cgame/cg_weapon_options.h>
#include <cgame/cg_weapons.h>
#include <cgame/cg_world.h>
#include <cgame_mp/cg_animtree_mp.h>
#include <cgame_mp/cg_ents_mp.h>
#include <cgame_mp/cg_local_mp.h>
#include <cgame_mp/cg_main_mp.h>
#include <cgame_mp/cg_pose_mp.h>
#include <cgame_mp/cg_predict_mp.h>
#include <cgame_mp/cg_vehicles_mp.h>
#include <cgame_mp/cg_view_mp.h>
#include <client/cl_compositing.h>
#include <client/cl_console.h>
#include <client/cl_debugdata.h>
#include <client/cl_gamepad.h>
#include <client/cl_keys.h>
#include <client/cl_main.h>
#include <client/cl_milestone.h>
#include <client/client.h>
#include <client/screen_placement.h>
#include <client/splitscreen.h>
#include <client_mp/cl_cgame_mp.h>
#include <client_mp/cl_main_mp.h>
#include <client_mp/cl_net_chan_mp.h>
#include <client_mp/cl_parse_mp.h>
#include <client_mp/cl_scrn_mp.h>
#include <client_mp/console_mp.h>
#include <demo/demo_common.h>
#include <demo/demo_files.h>
#include <demo/demo_playback.h>
#include <demo/demo_profile.h>
#include <demo/demo_recording.h>
#include <demo/demo_version.h>
#include <devgui/devgui.h>
#include <flame/flame_class_chunk.h>
#include <flame/flame_class_drips.h>
#include <flame/flame_class_fire.h>
#include <flame/flame_class_smoke.h>
#include <flame/flame_class_stream.h>
#include <flame/flame_physics.h>
#include <flame/flame_sound.h>
#include <game/g_hudelem.h>
#include <gfx_d3d/r_bsp.h>
#include <gfx_d3d/r_buffers.h>
#include <gfx_d3d/r_cinematic.h>
#include <gfx_d3d/r_debug.h>
#include <gfx_d3d/r_debug_alloc.h>
#include <gfx_d3d/r_dobj_skin.h>
#include <gfx_d3d/r_dpvs.h>
#include <gfx_d3d/r_drawsurf.h>
#include <gfx_d3d/r_dvars.h>
#include <gfx_d3d/r_extracam.h>
#include <gfx_d3d/r_fog.h>
#include <gfx_d3d/r_foliage.h>
#include <gfx_d3d/r_image.h>
#include <gfx_d3d/r_init.h>
#include <gfx_d3d/r_marks.h>
#include <gfx_d3d/r_material.h>
#include <gfx_d3d/r_material_load_obj.h>
#include <gfx_d3d/r_model.h>
#include <gfx_d3d/r_model_lod.h>
#include <gfx_d3d/r_reflection_probe.h>
#include <gfx_d3d/r_rendercmds.h>
#include <gfx_d3d/r_rope_render.h>
#include <gfx_d3d/r_scene.h>
#include <gfx_d3d/r_sprite.h>
#include <gfx_d3d/r_staticmodelcache.h>
#include <gfx_d3d/r_stream.h>
#include <gfx_d3d/r_stream_util.h>
#include <gfx_d3d/r_ui3d.h>
#include <gfx_d3d/r_utils.h>
#include <gfx_d3d/r_vertexstream2.h>
#include <gfx_d3d/r_warn.h>
#include <gfx_d3d/r_water.h>
#include <gfx_d3d/r_water_sim.h>
#include <gfx_d3d/r_wind.h>
#include <gfx_d3d/r_workercmds.h>
#include <gfx_d3d/r_xsurface.h>
#include <gfx_d3d/r_xsurface_load_obj.h>
#include <gfx_d3d/rb_backend.h>
#include <gfx_d3d/rb_debug.h>
#include <gfx_d3d/rb_light.h>
#include <gfx_d3d/rb_resource.h>
#include <gfx_d3d/rb_shade.h>
#include <gfx_d3d/rb_state.h>
#include <glass/glass_client.h>
#include <glass/glass_renderer.h>
#include <glass/glass_shard.h>
#include <live/live.h>
#include <live/live_contracts.h>
#include <live/live_counter.h>
#include <live/live_fileshare_cache.h>
#include <live/live_friends_pc.h>
#include <live/live_pcache.h>
#include <live/live_pcache_profile.h>
#include <live/live_presence_win.h>
#include <live/live_sessions.h>
#include <live/live_sessions_win.h>
#include <live/live_stats.h>
#include <live/live_steam.h>
#include <live/live_steam_server.h>
#include <live/live_storage.h>
#include <live/live_storage_pub.h>
#include <live/live_storage_win.h>
#include <live/live_win.h>
#include <live/live_win_common.h>
#include <mjpeg/mjpeg.h>
#include <monkey/monkey.h>
#include <qcommon/cm_trace.h>
#include <sound/snd_bank.h>
#include <sound/snd_bo1_trace.h>
#include <sound/snd_dvar.h>
#include <sound/snd_public_async.h>
#include <sound/snd_utils.h>
#include <ui/l_precomp.h>
#include <ui/ui_atoms.h>
#include <ui/ui_main.h>
#include <ui/ui_main_pc.h>
#include <ui/ui_screenshot.h>
#include <ui/ui_shared.h>
#include <ui/ui_utils.h>
#include <ui/ui_viewer.h>
#include <ui_mp/ui_gametype_custom_mp.h>
#include <ui_mp/ui_gametype_variants_mp.h>
#include <ui_mp/ui_main_mp.h>
#include <universal/com_expressions_eval.h>
#include <win32/win_content.h>
#include <win32/win_gamerprofile.h>
#include <win32/win_input.h>
#include <win32/win_stream.h>
#include <win32/win_voice.h>

// ----- client / renderer / audio / UI / online entry points -----

// CG_GetEntityOriginAngles: bool subsystem absent in the dedicated build
bool __cdecl CG_GetEntityOriginAngles(int localClientNum, int entityNum, float *origin, float *angles) { return 0; }

// CG_IsEntWalkable: bool subsystem absent in the dedicated build
bool __cdecl CG_IsEntWalkable(int localClientNum, int entityNum) { return 0; }

// CG_IsMature: bool subsystem absent in the dedicated build
bool __cdecl CG_IsMature() { return 0; }

// CG_IsRagdollTrajectory: bool subsystem absent in the dedicated build
bool __cdecl CG_IsRagdollTrajectory(const trajectory_t *trajectory) { return 0; }

// CG_IsShowingZombieMap: bool subsystem absent in the dedicated build
bool __cdecl CG_IsShowingZombieMap() { return 0; }

// CG_IsValidRenderOption: bool subsystem absent in the dedicated build
bool __cdecl CG_IsValidRenderOption(renderOptions_s renderOptions) { return 0; }

// CG_SP_VisualsEnabled: bool subsystem absent in the dedicated build
bool CG_SP_VisualsEnabled() { return 0; }

// CG_SightTracePoint: bool subsystem absent in the dedicated build
bool __cdecl CG_SightTracePoint(int *hitNum, const float *start, const float *end, int mask, trace_t *trace) { return 0; }

// CL_PacketEvent: bool subsystem absent in the dedicated build
bool __cdecl CL_PacketEvent(int localClientNum, netadr_t from, msg_t *msg, int time, bool connectionlesss_packets_only) { return 0; }

// Com_IsRagdollTrajectory: bool subsystem absent in the dedicated build
bool __cdecl Com_IsRagdollTrajectory(const trajectory_t *trajectory) { return 0; }

// Demo_GetAnalyzePrintDataType: bool subsystem absent in the dedicated build
bool __cdecl Demo_GetAnalyzePrintDataType(int fieldBit) { return 0; }

// Demo_IsEnabled: bool subsystem absent in the dedicated build
bool __cdecl Demo_IsEnabled() { return 0; }

// Demo_IsIdle: bool subsystem absent in the dedicated build
bool __cdecl Demo_IsIdle() { return 0; }

// Demo_IsMovieCamera: bool subsystem absent in the dedicated build
bool __cdecl Demo_IsMovieCamera() { return 0; }

// Demo_IsPaused: bool subsystem absent in the dedicated build
bool __cdecl Demo_IsPaused() { return 0; }

// Demo_IsPlaying: bool subsystem absent in the dedicated build
bool __cdecl Demo_IsPlaying() { return 0; }

// Demo_IsRecording: bool subsystem absent in the dedicated build
bool __cdecl Demo_IsRecording() { return 0; }

// Demo_IsThirdPersonCamera: bool subsystem absent in the dedicated build
bool __cdecl Demo_IsThirdPersonCamera() { return 0; }

// Demo_ShouldBuildDemoSnapshot: bool subsystem absent in the dedicated build
bool __cdecl Demo_ShouldBuildDemoSnapshot() { return 0; }

// DevGui_IsActive: bool subsystem absent in the dedicated build
bool __cdecl DevGui_IsActive() { return 0; }

// GamerProfile_IsProfileLoggedIn: bool subsystem absent in the dedicated build
bool __cdecl GamerProfile_IsProfileLoggedIn(int controllerIndex) { return 0; }

// Key_IsValidGamePadChar: bool subsystem absent in the dedicated build
bool __cdecl Key_IsValidGamePadChar(char key) { return 0; }

// LiveSteam_LaunchOtherApp: bool subsystem absent in the dedicated build
bool __cdecl LiveSteam_LaunchOtherApp(const char *cmd) { return 0; }

// LiveStorage_DoWeHaveAllStats: bool subsystem absent in the dedicated build
bool __cdecl LiveStorage_DoWeHaveAllStats(int controllerIndex) { return 0; }

// LiveStorage_DoWeHavePlaylists: bool subsystem absent in the dedicated build
bool __cdecl LiveStorage_DoWeHavePlaylists() { return 0; }

// LiveStorage_FetchingOnlineWAD: bool subsystem absent in the dedicated build
bool __cdecl LiveStorage_FetchingOnlineWAD() { return 0; }

// Live_IsSignedInToLive: bool subsystem absent in the dedicated build
bool __cdecl Live_IsSignedInToLive() { return 0; }

// Material_HasImpactMaskTech: bool subsystem absent in the dedicated build
bool __cdecl Material_HasImpactMaskTech(const Material *material) { return 0; }

// Material_IsDefault: bool subsystem absent in the dedicated build
bool __cdecl Material_IsDefault(const Material *material) { return 0; }

// Monkey_IsRunning: bool subsystem absent in the dedicated build
bool __cdecl Monkey_IsRunning() { return 0; }

// PCache_TouchComponent: bool subsystem absent in the dedicated build
bool __cdecl PCache_TouchComponent(PCacheComponent *component) { return 0; }

// R_Cinematic_IsShowingFrameOf: bool subsystem absent in the dedicated build
bool __cdecl R_Cinematic_IsShowingFrameOf(const char *name) { return 0; }

// R_Cinematic_VideoExists: bool subsystem absent in the dedicated build
bool __cdecl R_Cinematic_VideoExists(const char *filename) { return 0; }

// R_IsInRemoteScreenUpdate: bool subsystem absent in the dedicated build
bool __cdecl R_IsInRemoteScreenUpdate() { return 0; }

// R_ReflectionProbeGenerateExitWhenDone: bool subsystem absent in the dedicated build
bool __cdecl R_ReflectionProbeGenerateExitWhenDone() { return 0; }

// R_WindowCanClientResize: bool subsystem absent in the dedicated build
bool __cdecl R_WindowCanClientResize(HWND hwnd) { return 0; }

// R_WindowOnSize: bool subsystem absent in the dedicated build
bool __cdecl R_WindowOnSize(HWND hwnd, int sizeType) { return 0; }

// R_WindowOnSizeEnd: bool subsystem absent in the dedicated build
bool __cdecl R_WindowOnSizeEnd(HWND hwnd) { return 0; }

// SND_BO1NoDeviceAliasExists: bool subsystem absent in the dedicated build
bool SND_BO1NoDeviceAliasExists(const char *name) { return 0; }

// SND_BO1TraceEnabled: bool subsystem absent in the dedicated build
bool SND_BO1TraceEnabled() { return 0; }

// Session_IsHost: bool subsystem absent in the dedicated build
bool __cdecl Session_IsHost(SessionData_s *session, int clientNum) { return 0; }

// ShouldIgnoreHitEntity: bool subsystem absent in the dedicated build
bool __cdecl ShouldIgnoreHitEntity(int attackerNum, int hitEntNum) { return 0; }

// UI_Gametype_IsUsingCustom: bool subsystem absent in the dedicated build
bool __cdecl UI_Gametype_IsUsingCustom() { return 0; }

// CG_AllocAnimTree: NOT a no-op. Com_XAnimCreateSmallTree (qcommon/common.cpp),
// used by the server's UseAnimTree GSC builtin, passes this allocator to
// XAnimCreateTree. The old stub returned null, so XAnimCreateTree memset a null
// tree and every map whose scripts call UseAnimTree (coast, temple, moon,
// zombietron, pentagon) crashed at map load (0xC0000005 in XAnimCreateTree+0x61).
// Same body as cgame_mp/cg_ents_mp.cpp.
char *__cdecl CG_AllocAnimTree(int size) { return MT_Alloc(size, 5, SCRIPTINSTANCE_SERVER); }

// CL_GetConfigString: char * subsystem absent in the dedicated build
char *__cdecl CL_GetConfigString(unsigned int configStringIndex) { return 0; }

// GetExpressionResultStringCompile: char * subsystem absent in the dedicated build
char *__cdecl GetExpressionResultStringCompile( int localClientNum, itemDef_s *item, const char **text, void *compileBuffer, int compileBufferSize) { return 0; }

// LiveContracts_GetContractName: char * subsystem absent in the dedicated build
char *__cdecl LiveContracts_GetContractName(int index) { return 0; }

// LiveContracts_GetContractStatName: char * subsystem absent in the dedicated build
char *__cdecl LiveContracts_GetContractStatName(int index) { return 0; }

// LiveContracts_GetContractStatType: char * subsystem absent in the dedicated build
char *__cdecl LiveContracts_GetContractStatType(int index) { return 0; }

// LiveContracts_GetRequirementData: char * subsystem absent in the dedicated build
char *__cdecl LiveContracts_GetRequirementData(int contractIndex, unsigned int requirementIndex) { return 0; }

// LiveContracts_GetRequirementType: char * subsystem absent in the dedicated build
char *__cdecl LiveContracts_GetRequirementType(int contractIndex, unsigned int requirementIndex) { return 0; }

// LiveContracts_GetResetConditions: char * subsystem absent in the dedicated build
char *__cdecl LiveContracts_GetResetConditions(int contractIndex) { return 0; }

// UI_ReplaceConversionInt: char * subsystem absent in the dedicated build
char *__cdecl UI_ReplaceConversionInt(char *sourceString, int replaceInt) { return 0; }

// UI_SafeTranslateString: char * subsystem absent in the dedicated build
char *__cdecl UI_SafeTranslateString(const char *reference) { return 0; }

// CG_VehicleUpdateField: char subsystem absent in the dedicated build
char __cdecl CG_VehicleUpdateField(const char *vehicleInfoName, char *keyValue) { return 0; }

// CL_AllLocalClientsDisconnected: char subsystem absent in the dedicated build
char __cdecl CL_AllLocalClientsDisconnected() { return 1; }

// CL_AnyLocalClientsRunning: char subsystem absent in the dedicated build
char __cdecl CL_AnyLocalClientsRunning() { return 0; }

// CL_GetPredictedOriginForServerTime: char subsystem absent in the dedicated build
char __cdecl CL_GetPredictedOriginForServerTime( clientActive_t *cl, int serverTime, float *predictedOrigin, float *predictedVelocity, float *viewangles, int *bobCycle, int *movementDir) { return 0; }

// CL_LocalClient_IsFirstActive: char subsystem absent in the dedicated build
char __cdecl CL_LocalClient_IsFirstActive(int localClientNum) { (void)localClientNum; return 1; }

// Con_Restricted_ValidateConfig: char subsystem absent in the dedicated build
char __cdecl Con_Restricted_ValidateConfig(const char *fileName) { return 0; }

// Friends_GetByIndex: char subsystem absent in the dedicated build
char __cdecl Friends_GetByIndex(int controllerIndex, int filter, int index, FriendInfo *info) { return 0; }

// LiveStats_MoveToProItemVersion: char subsystem absent in the dedicated build
char __cdecl LiveStats_MoveToProItemVersion(ddlState_t *searchState, int itemIndex, int challengeIndex) { return 0; }

// LiveStats_SpendCurrency: char subsystem absent in the dedicated build
char __cdecl LiveStats_SpendCurrency( int controllerIndex, int currencyAmount, pointsSpent_t reasonType, int reasonIndex) { return 0; }

// R_CalculateTriangleTopMipAabb: char subsystem absent in the dedicated build
char __cdecl R_CalculateTriangleTopMipAabb( const float (*pos)[3], const float (*texCoord)[2], const float *textureSize, char filterState, float *outMins, float *outMaxs, float *outRadius) { return 0; }

// R_ReserveCodeMeshArgs: char subsystem absent in the dedicated build
char __cdecl R_ReserveCodeMeshArgs(int argCount, unsigned int *argOffsetOut) { return 0; }

// R_ReserveCodeMeshIndices: char subsystem absent in the dedicated build
char __cdecl R_ReserveCodeMeshIndices(int indexCount, r_double_index_t **indicesOut) { return 0; }

// R_ReserveCodeMeshVerts: char subsystem absent in the dedicated build
char __cdecl R_ReserveCodeMeshVerts(int vertCount, unsigned __int16 *baseVertex) { return 0; }

// R_StreamGetMaterialTextureSize: char subsystem absent in the dedicated build
char __cdecl R_StreamGetMaterialTextureSize( const Material *material, int texIndex, float *texSize, unsigned int *filterState) { return 0; }

// R_WaterSimulationGetAverageHeight: char subsystem absent in the dedicated build
char __cdecl R_WaterSimulationGetAverageHeight(float *pHeight) { return 0; }

// SV_CACValidate_SetIntStat: char subsystem absent in the dedicated build
char __cdecl SV_CACValidate_SetIntStat(unsigned __int8 *buffer, const char *stat, unsigned int value) { return 0; }

// Stream_Init: char subsystem absent in the dedicated build
char __cdecl Stream_Init() { return 0; }

// CL_ControllerIndex_GetUsername: the controller's `name` dvar is a real shared dvar;
// the existing dedicated path returns it too (client/splitscreen.cpp).
const char *__cdecl CL_ControllerIndex_GetUsername() { return name && name->current.string ? name->current.string : ""; }

// String_Alloc: const char * subsystem absent in the dedicated build
const char *__cdecl String_Alloc(const char *p) { return 0; }

// CG_flrand: double subsystem absent in the dedicated build
double __cdecl CG_flrand(float min, float max) { return 0; }

// R_CalculateTriangleArea2D: double subsystem absent in the dedicated build
double __cdecl R_CalculateTriangleArea2D(const float (*texCoord)[2]) { return 0; }

// R_CalculateTriangleArea3D: double subsystem absent in the dedicated build
double __cdecl R_CalculateTriangleArea3D(const float (*texCoord)[3]) { return 0; }

// R_GetAdjustedLodDist: double subsystem absent in the dedicated build
double __cdecl R_GetAdjustedLodDist(float dist, XModelLodRampType lodRampType) { return 0; }

// R_GetBaseLodDist: double subsystem absent in the dedicated build
double __cdecl R_GetBaseLodDist(const float *origin) { return 0; }

// R_WaterSimulationGetHeight: renderer water simulation is absent in the
// dedicated build. It must return the same "no water" sentinel the real
// R_WaterSimulationGetHeightGlobal() uses (-131072), not 0. CM_GetWaterHeight()
// feeds this into PM_SetWaterLevel(); a 0 makes every dry room look like deep
// water (0 >= origin.z + 60), so players on the Shi No Numa spawn floor
// (z=-528.875) were flung up to the map ceiling/water plane in the dedicated
// runs while the stock server kept them grounded. The value is far below any
// playable floor, so waterlevel stays 0 on dry ground.
double __cdecl R_WaterSimulationGetHeight(const float *queryPos) { return -131072.0; }

// Vec2NormalizeTo: NOT a no-op. This is pure 2D math used by the server-side actor
// push logic (game_mp/actor_mp.cpp Actor_CalcultatePlayerPushDelta: the pusher velocity
// and the player view direction are normalized into the push vector) and by g_missile.
// The old empty stub returned 0 without writing `out`, so moveDir/vDelta were stack
// garbage; on Windows the garbage became NaN and the touched actor's origin went NaN,
// after which SV_LinkEntity (sv_world 132) and the GJK AABB/trace asserts flooded the
// server emergency log every frame (task 74 run 1: 697,717 asserts). Body copied
// verbatim from cgame/cg_drawtools.cpp, the client's implementation.
double __cdecl Vec2NormalizeTo(const float *v, float *out)
{
    float scale;
    float length;

    length = sqrtf((float)(*v * *v) + (float)(v[1] * v[1]));
    if (-(length) < 0.0)
        scale = length;
    else
        scale = 1.0f;
    *out = *v * (float)(1.0 / scale);
    out[1] = v[1] * (float)(1.0 / scale);
    return length;
}

// Vec4Length: double subsystem absent in the dedicated build
double __cdecl Vec4Length(const float *v) { return 0; }

// R_GetCodeMeshArgs: float (* subsystem absent in the dedicated build
float (*__cdecl R_GetCodeMeshArgs(unsigned int argOffset))[4] { return 0; }

// CG_GetViewZoomScale: float subsystem absent in the dedicated build
float __cdecl CG_GetViewZoomScale() { return 0; }

// R_Cinematic_GetTimeRemaining: float subsystem absent in the dedicated build
float __cdecl R_Cinematic_GetTimeRemaining() { return 0; }

// CG_AreaEntities: int subsystem absent in the dedicated build
int __cdecl CG_AreaEntities(const float *mins, const float *maxs, int *entityList, int maxEntities, int contentMask) { return 0; }

// CG_DObjGetWorldBoneMatrix: int subsystem absent in the dedicated build
int __cdecl CG_DObjGetWorldBoneMatrix(const cpose_t *pose, DObj *obj, int boneIndex, float (*tagMat)[3], float *origin) { return 0; }

// CG_DObjGetWorldTagMatrix: int subsystem absent in the dedicated build
int __cdecl CG_DObjGetWorldTagMatrix( const cpose_t *pose, DObj *obj, unsigned int tagName, float (*tagMat)[3], float *origin) { return 0; }

// CG_DrawDevString: int subsystem absent in the dedicated build
int __cdecl CG_DrawDevString( const ScreenPlacement *scrPlace, float x, float y, float xScale, float yScale, char *s, const float *color, char align, Font_s *font) { return 0; }

// CG_GetBoneIndex: int subsystem absent in the dedicated build
int __cdecl CG_GetBoneIndex( int localClientNum, unsigned int dobjHandle, unsigned int boneName, unsigned __int8 *boneIndex) { return 0; }

// CG_GetEntityBModelContents: int subsystem absent in the dedicated build
int __cdecl CG_GetEntityBModelContents(const centity_s *cent) { return 0; }

// CG_GetPlayerWeapon: int subsystem absent in the dedicated build
int __cdecl CG_GetPlayerWeapon(const playerState_s *ps, int localClientNum) { return 0; }

// CG_WeaponDObjHandle: int subsystem absent in the dedicated build
int __cdecl CG_WeaponDObjHandle(int localClientNum) { return 0; }

// CG_rand: int subsystem absent in the dedicated build
int __cdecl CG_rand() { return 0; }

// CL_GetMilestoneRowNum: int subsystem absent in the dedicated build
int __cdecl CL_GetMilestoneRowNum( XAssetHeader *stringTable, int comparisonColumn1, const char *value1, int comparisonColumn2, const char *value2, int comparisonColumn3, const char *value3) { return 0; }

// CL_IsKeyPressed: int subsystem absent in the dedicated build
int __cdecl CL_IsKeyPressed(int localClientNum, const char *keyName) { return 0; }

// CL_LocalClient_GetActiveCount: int subsystem absent in the dedicated build
int __cdecl CL_LocalClient_GetActiveCount() { return 1; }

// CScr_SetObjectField: int subsystem absent in the dedicated build
int __cdecl CScr_SetObjectField(unsigned int classnum, unsigned int entnum, int clientNum, unsigned int offset) { return 0; }

// ConDrawInput_CompareStrings: int subsystem absent in the dedicated build
int __cdecl ConDrawInput_CompareStrings(const char **e0, const char **e1) { return 0; }

// Content_GetAvailableContentPacks: int subsystem absent in the dedicated build
int __cdecl Content_GetAvailableContentPacks() { return 0; }

// Demo_GetDemoClientIndex: int subsystem absent in the dedicated build
int __cdecl Demo_GetDemoClientIndex() { return 0; }

// Expression_GetIndexForFunction: int subsystem absent in the dedicated build
int __cdecl Expression_GetIndexForFunction(int func) { return 0; }

// Friends_GetCount: int subsystem absent in the dedicated build
int __cdecl Friends_GetCount(int __formal, int type) { return 0; }

// GamerProfile_GetPlaylistNum: int subsystem absent in the dedicated build
int __cdecl GamerProfile_GetPlaylistNum(int controllerIndex) { return 0; }

// GetCustomClassModifierForClass: int subsystem absent in the dedicated build
int __cdecl GetCustomClassModifierForClass(int controllerIndex, unsigned int classNum, const char *itemName) { return 0; }

// GetField: int subsystem absent in the dedicated build
int __cdecl GetField(const int *i, int size) { (void)i; (void)size; return 0; }

// Key_IsDown: int subsystem absent in the dedicated build
int __cdecl Key_IsDown(int localClientNum, int keynum) { return 0; }

// Key_StringToKeynum: int subsystem absent in the dedicated build
int __cdecl Key_StringToKeynum(const char *str) { return 0; }

// LiveContracts_GetContractRequiredCount: int subsystem absent in the dedicated build
int __cdecl LiveContracts_GetContractRequiredCount(int index) { return 0; }

// LiveContracts_GetContractRewardCP: int subsystem absent in the dedicated build
int __cdecl LiveContracts_GetContractRewardCP(int contractIndex) { return 0; }

// LiveContracts_GetContractRewardXP: int subsystem absent in the dedicated build
int __cdecl LiveContracts_GetContractRewardXP(int contractIndex) { return 0; }

// LiveContracts_SV_GetActiveContractProgress: int subsystem absent in the dedicated build
int __cdecl LiveContracts_SV_GetActiveContractProgress(unsigned int clientNum, unsigned int activeContractIndex) { return 0; }

// LiveContracts_SV_GetActiveContractStatus: int subsystem absent in the dedicated build
int __cdecl LiveContracts_SV_GetActiveContractStatus(unsigned int clientNum, unsigned int activeContractIndex) { return 0; }

// LiveContracts_SV_GetCombatTimePassed: int subsystem absent in the dedicated build
int __cdecl LiveContracts_SV_GetCombatTimePassed(unsigned int clientNum, unsigned int activeContractIndex) { return 0; }

// LiveCounter_CounterStringToID: int subsystem absent in the dedicated build
int __cdecl LiveCounter_CounterStringToID(const char *counterType) { return 0; }

// LiveCounter_GetCounterTotalValue: int subsystem absent in the dedicated build
int __cdecl LiveCounter_GetCounterTotalValue(int counterID) { return 0; }

// LiveStats_GetCurrency: int subsystem absent in the dedicated build
int __cdecl LiveStats_GetCurrency(int controllerIndex) { return 0; }

// LiveStats_GetPrestige: int subsystem absent in the dedicated build
int __cdecl LiveStats_GetPrestige(int controllerIndex) { return 0; }

// LiveStats_GetRank: int subsystem absent in the dedicated build
int __cdecl LiveStats_GetRank(int controllerIndex) { return 0; }

// Live_CountGuestsInUse: int subsystem absent in the dedicated build
int __cdecl Live_CountGuestsInUse() { return 0; }

// Live_GetClientNumForXuid: int subsystem absent in the dedicated build
int __cdecl Live_GetClientNumForXuid(const SessionData_s *session, unsigned __int64 xuid) { return 0; }

// Live_GetMapCount: int subsystem absent in the dedicated build
int __cdecl Live_GetMapCount() { return 0; }

// Live_GetMapIndex: int subsystem absent in the dedicated build
int __cdecl Live_GetMapIndex() { return 0; }

// Live_GetMapSource: int subsystem absent in the dedicated build
int __cdecl Live_GetMapSource(int mapIndex) { return 0; }

// Live_GetNecessaryBandwidth: not a missing subsystem. SV_SendClientMessages uses
// the result as the per-frame snapshot byte budget (/*160); returning 0 made every
// send loop break at "sv.bpsTotalBytes >= maxBytesPerFrame", so a joined client got
// no snapshots and never left CA_PRIMED. The client build answers with
// band_dedicated (client_mp/console_mp.cpp); the dedicated stub must answer the same.
int __cdecl Live_GetNecessaryBandwidth() { return band_dedicated->current.integer; }

// Menus_OpenByName: int subsystem absent in the dedicated build
int __cdecl Menus_OpenByName(int localClientNum, UiContext *dc, const char *p) { return 0; }

// PC_ReadTokenHandle: int subsystem absent in the dedicated build
int __cdecl PC_ReadTokenHandle(int handle, pc_token_s *pc_token) { return 0; }

// PC_SourceFileAndLine: int subsystem absent in the dedicated build
int __cdecl PC_SourceFileAndLine(int handle, char *filename, int *line) { return 0; }

// R_CullLine: int subsystem absent in the dedicated build
int __cdecl R_CullLine(int localClient, const float *p0, const float *p1, float cutoff) { return 0; }

// R_CullPoint: int subsystem absent in the dedicated build
int __cdecl R_CullPoint(int localClient, const float *p0, float cutoff) { return 0; }

// R_GetLocalClientNum: int subsystem absent in the dedicated build
int __cdecl R_GetLocalClientNum() { return 0; }

// R_PopRemoteScreenUpdate: int subsystem absent in the dedicated build
int __cdecl R_PopRemoteScreenUpdate() { return 0; }

// SND_FindAliasId: int subsystem absent in the dedicated build
int __cdecl SND_FindAliasId(char *name) { return 0; }

// SND_HashName: int subsystem absent in the dedicated build
int __cdecl SND_HashName(const char *name) { return 0; }

// UI_GetKeyBindingLocalizedString: int subsystem absent in the dedicated build
int __cdecl UI_GetKeyBindingLocalizedString(int localClientNum, const char *command, char *keys, int bindNum) { return 0; }

// UI_GetMenuScreen: int subsystem absent in the dedicated build
int __cdecl UI_GetMenuScreen() { return 0; }

// UI_GetMenuScreenForError: int subsystem absent in the dedicated build
int __cdecl UI_GetMenuScreenForError() { return 0; }

// UI_IsFullscreen: int subsystem absent in the dedicated build
int __cdecl UI_IsFullscreen(int localClientNum) { return 0; }

// UI_SetActiveMenu: int subsystem absent in the dedicated build
int __cdecl UI_SetActiveMenu(int localClientNum, uiMenuCommand_t menu) { return 0; }

// UI_TextWidth: int subsystem absent in the dedicated build
int __cdecl UI_TextWidth(const char *text, int maxChars, Font_s *font, float scale) { return 0; }

// XSurfaceGetNumVerts: int subsystem absent in the dedicated build
int __cdecl XSurfaceGetNumVerts(const XSurface *surface) { return 0; }

// GlassRenderer::AddColidingShard: bool subsystem absent in the dedicated build
bool __thiscall GlassRenderer::AddColidingShard(GlassShard *shard) { return 0; }

// GlassRenderer::AllocateShardMemory: Allocator::Memory ** subsystem absent in the dedicated build
Allocator::Memory **__thiscall GlassRenderer::AllocateShardMemory( unsigned int size, GlassShard *shard) { return 0; }

// GlassRenderer::AllocPhysics: GlassPhysics * subsystem absent in the dedicated build
GlassPhysics *__thiscall GlassRenderer::AllocPhysics() { return 0; }

// GlassRenderer::GetShardGroup: GlassPhysics * subsystem absent in the dedicated build
GlassPhysics *__thiscall GlassRenderer::GetShardGroup(const float *pos, const GlassDef *glassDef) { return 0; }

// GlassRenderer::AllocShard: GlassShard * subsystem absent in the dedicated build
GlassShard *__thiscall GlassRenderer::AllocShard() { return 0; }

// GlassRenderer::GetSmallestColidingShard: GlassShard * subsystem absent in the dedicated build
GlassShard *__thiscall GlassRenderer::GetSmallestColidingShard() { return 0; }

// GlassRenderer::CalcPackedPos: unsigned int subsystem absent in the dedicated build
unsigned int __thiscall GlassRenderer::CalcPackedPos(const float *pos) { return 0; }

// GlassRenderer::ShardMemorySize: unsigned int subsystem absent in the dedicated build
unsigned int __thiscall GlassRenderer::ShardMemorySize(unsigned int *ptr) { return 0; }

// GlassRenderer::AddGroupChange: void subsystem absent in the dedicated build
void __thiscall GlassRenderer::AddGroupChange(GlassShard *shard) {}

// GlassRenderer::FreePhysics: void subsystem absent in the dedicated build
void __thiscall GlassRenderer::FreePhysics(GlassPhysics *phys) {}

// GlassRenderer::FreeShard: void subsystem absent in the dedicated build
void __thiscall GlassRenderer::FreeShard(GlassShard *shard) {}

// GlassRenderer::FreeShardMemory: void subsystem absent in the dedicated build
void __thiscall GlassRenderer::FreeShardMemory(unsigned int *ptr) {}

// GlassRenderer::RemoveColidingShard: void subsystem absent in the dedicated build
void __thiscall GlassRenderer::RemoveColidingShard(GlassShard *shard) {}

// ShardGroup::Add: void subsystem absent in the dedicated build
void __thiscall ShardGroup::Add(GlassShard *shard) {}

// ShardGroup::Remove: void subsystem absent in the dedicated build
void __thiscall ShardGroup::Remove(GlassShard *shard) {}


// CG_PreProcess_GetDObj: DObj * subsystem absent in the dedicated build
DObj *__cdecl CG_PreProcess_GetDObj(int localClientNum, int entIndex, int entType, XModel *model, XModel *model2) { return 0; }

// CG_DObjCalcPose: DObjAnimMat * subsystem absent in the dedicated build
DObjAnimMat *__cdecl CG_DObjCalcPose(const cpose_t *remote_pose, DObj *obj, int *partBits) { return 0; }

// UI_GetFontHandle: Font_s * subsystem absent in the dedicated build
Font_s *__cdecl UI_GetFontHandle(const ScreenPlacement *scrPlace, int fontEnum, float scale) { return 0; }

// UI_GetFontHandleDefault: Font_s * subsystem absent in the dedicated build
Font_s *__cdecl UI_GetFontHandleDefault(float scale) { return 0; }

// FX_MarkFromHandle: FxMark * subsystem absent in the dedicated build
FxMark *__cdecl FX_MarkFromHandle(FxMarksSystem *marksSystem, unsigned __int16 handle) { return 0; }

// FX_GetMarksSystem: FxMarksSystem * subsystem absent in the dedicated build
FxMarksSystem *__cdecl FX_GetMarksSystem(unsigned int clientIndex) { return 0; }

// FX_TrailFromHandle: FxPool<FxTrail,FxTrail> * subsystem absent in the dedicated build
FxPool<FxTrail,FxTrail> *__cdecl FX_TrailFromHandle(FxSystem *system, unsigned __int16 handle) { return 0; }

// FX_TrailElemFromHandle: FxPool<FxTrailElem,FxTrailElem> * subsystem absent in the dedicated build
FxPool<FxTrailElem,FxTrailElem> *__cdecl FX_TrailElemFromHandle(FxSystem *system, unsigned __int16 handle) { return 0; }

// R_GetBrushModel: GfxBrushModel * subsystem absent in the dedicated build
GfxBrushModel *__cdecl R_GetBrushModel(unsigned int modelIndex) { return 0; }

// R_GetCodeMeshVerts: GfxPackedVertex * subsystem absent in the dedicated build
GfxPackedVertex *__cdecl R_GetCodeMeshVerts(unsigned __int16 baseVertex) { return 0; }

// R_GetScene: GfxScene * subsystem absent in the dedicated build
GfxScene *__cdecl R_GetScene() { return 0; }

// Material_RegisterHandle: Material * subsystem absent in the dedicated build
Material *__cdecl Material_RegisterHandle(char *name, int imageTrack) { return 0; }

// R_Rope_GetMaterialFromGfxWorld: const Material * subsystem absent in the dedicated build
const Material *__cdecl R_Rope_GetMaterialFromGfxWorld() { return 0; }

// Demo_GetNetFieldListForType: const NetFieldList * subsystem absent in the dedicated build
const NetFieldList *__cdecl Demo_GetNetFieldListForType(netFieldTypes_t fieldType) { return 0; }

// Demo_GetStateFieldListForEntityType: const NetFieldList * subsystem absent in the dedicated build
const NetFieldList *__cdecl Demo_GetStateFieldListForEntityType(int eType) { return 0; }

// PCache_GetComponent: PCacheComponent * subsystem absent in the dedicated build
PCacheComponent *__cdecl PCache_GetComponent(int controllerIndex, unsigned __int64 xuid, unsigned int type) { return 0; }

// R_RegisterModel: XModel * subsystem absent in the dedicated build
XModel *__cdecl R_RegisterModel(char *name) { return 0; }

// CG_GetLocalClientGlobalsForEnt: cg_s * subsystem absent in the dedicated build
cg_s *__cdecl CG_GetLocalClientGlobalsForEnt(int localClientNum, int entityNum) { return 0; }

// CL_GetLocalClientConnection: clientConnection_t * subsystem absent in the dedicated build
clientConnection_t *__cdecl CL_GetLocalClientConnection(int localClientNum) { return 0; }

// CG_GetPose: const cpose_t * subsystem absent in the dedicated build
const cpose_t *__cdecl CG_GetPose(int localClientNum, unsigned int handle) { return 0; }

// LiveStats_GetStatsDDL: ddlDef_t * subsystem absent in the dedicated build
ddlDef_t *__cdecl LiveStats_GetStatsDDL() { return 0; }

// LiveStats_GetCacDDLState: ddlState_t * subsystem absent in the dedicated build
ddlState_t *__cdecl LiveStats_GetCacDDLState() { return 0; }

// LiveStats_GetRootDDLState: ddlState_t * subsystem absent in the dedicated build
ddlState_t *__cdecl LiveStats_GetRootDDLState() { return 0; }

// RB_GetCmd: materialCommands_t * subsystem absent in the dedicated build
materialCommands_t *__cdecl RB_GetCmd() { return 0; }

// Task 4: this is server rotation state, not a UI resource. The UI build reads one token
// from sv_mapRotationCurrent in ui_main_pc.cpp; SV_MapRotate_f calls the same function on
// a dedicated server. Returning null here made every map_rotate fall through to
// "No map specified in sv_mapRotation - forcing map_restart", so a rotation server could
// never advance. Keep the two implementations identical, including the empty-string reset.
parseInfo_t *__cdecl UI_GetMapRotationToken()
{
    const char *value = sv_mapRotationCurrent->current.string;
    parseInfo_t *token = Com_Parse(&value);
    if (value)
    {
        Dvar_SetString((dvar_s *)sv_mapRotationCurrent, value);
        return token;
    }
    Dvar_SetString((dvar_s *)sv_mapRotationCurrent, "");
    return 0;
}

// LiveStorage_GetStatsBuffer: persistentStats * subsystem absent in the dedicated build
persistentStats *__cdecl LiveStorage_GetStatsBuffer( int controllerIndex, statsLocation playerStatsLocation, bool verifyLocation) { return 0; }

// SND_FindAlias: snd_alias_list_t * subsystem absent in the dedicated build
snd_alias_list_t *__cdecl SND_FindAlias(const char *name) { return 0; }

// UI_GetInfo: uiInfo_s * subsystem absent in the dedicated build
uiInfo_s *__cdecl UI_GetInfo(int localClientNum) { return 0; }

// CG_GetVehicleInfo: const vehicle_info_t * subsystem absent in the dedicated build
const vehicle_info_t *__cdecl CG_GetVehicleInfo(int index) { return 0; }

// CG_SndEntHandle: SndEntHandle subsystem absent in the dedicated build
SndEntHandle __cdecl CG_SndEntHandle(int localClientNum, int entIndex) { return {}; }

// CG_SpawnStruct: VariableUnion subsystem absent in the dedicated build
VariableUnion __cdecl CG_SpawnStruct(const SpawnVar *spawnVar) { return {}; }

// LiveSteam_GetUid: unsigned __int64 subsystem absent in the dedicated build
unsigned __int64 __cdecl LiveSteam_GetUid() { return 0; }

// Live_GetXuid: unsigned long long subsystem absent in the dedicated build
unsigned long long __cdecl Live_GetXuid(int controllerIndex) { return 0; }

// R_VertexStream2_Lock: unsigned __int8 * subsystem absent in the dedicated build
unsigned __int8 *__cdecl R_VertexStream2_Lock(unsigned int *stream2LockedSize) { return 0; }

// UI_Alloc: unsigned __int8 * subsystem absent in the dedicated build
unsigned __int8 *__cdecl UI_Alloc(unsigned int size, int alignment) { return 0; }

// GetCustomClassLoadoutItemForClassName: unsigned __int8 subsystem absent in the dedicated build
unsigned __int8 __cdecl GetCustomClassLoadoutItemForClassName( int controllerIndex, const char *className, const char *itemName) { return 0; }

// GetCustomClassLoadoutItemForSlot: unsigned __int8 subsystem absent in the dedicated build
unsigned __int8 __cdecl GetCustomClassLoadoutItemForSlot( int controllerIndex, unsigned int slotNum, const char *itemName) { return 0; }

// R_Rope_CalcVisibility: unsigned __int8 subsystem absent in the dedicated build
unsigned __int8 __cdecl R_Rope_CalcVisibility(const float *minmax, unsigned int localClientNum) { return 0; }

// CG_GetEntityDObjContents: unsigned int subsystem absent in the dedicated build
unsigned int __cdecl CG_GetEntityDObjContents(const centity_s *cent, const DObj *dobj) { return 0; }

// CG_PlayBoltedEffect: unsigned int subsystem absent in the dedicated build
unsigned int __cdecl CG_PlayBoltedEffect( int localClientNum, const FxEffectDef *fxDef, int dobjHandle, unsigned int boneName) { return 0; }

// CG_SetEntityScriptVariableInternal: unsigned int subsystem absent in the dedicated build
unsigned int __cdecl CG_SetEntityScriptVariableInternal(const char *key, char *value) { return 0; }

// GlassCl_AreaGlasses: unsigned int subsystem absent in the dedicated build
unsigned int __cdecl GlassCl_AreaGlasses( const float *mins, const float *maxs, const Glass **glasses, unsigned int maxGlasses) { return 0; }

// LiveContracts_SV_GetIndexForActiveContract: unsigned int subsystem absent in the dedicated build
unsigned int __cdecl LiveContracts_SV_GetIndexForActiveContract( unsigned int clientNum, unsigned int activeContractIndex) { return 0; }

// R_CalcReflectionProbeIndex: unsigned int subsystem absent in the dedicated build
unsigned int __cdecl R_CalcReflectionProbeIndex(const float *origin) { return 0; }

// R_GetDebugReflectionProbeLocs: unsigned int subsystem absent in the dedicated build
unsigned int __cdecl R_GetDebugReflectionProbeLocs(float (*locArray)[3], unsigned int maxCount) { return 0; }

// R_HashString: unsigned int subsystem absent in the dedicated build
unsigned int __cdecl R_HashString(const char *string) { return 0; }

// SND_HashAlias: unsigned int subsystem absent in the dedicated build
unsigned int __cdecl SND_HashAlias(const snd_alias_list_t *alias) { return 0; }

// CG_GetVehicleTypeString: unsigned __int16 subsystem absent in the dedicated build
unsigned __int16 __cdecl CG_GetVehicleTypeString(int clientNum, int entityNum) { return 0; }

// CScr_ExecEntThread: unsigned __int16 subsystem absent in the dedicated build
unsigned __int16 __cdecl CScr_ExecEntThread(centity_s *ent, int handle, unsigned int paramcount) { return 0; }

// FX_MarkToHandle: unsigned __int16 subsystem absent in the dedicated build
unsigned __int16 __cdecl FX_MarkToHandle(FxMarksSystem *marksSystem, FxMark *mark) { return 0; }

// CScr_GetFunction: void ( * subsystem absent in the dedicated build
void (__cdecl *__cdecl CScr_GetFunction(const char **pName, int *type))() { return 0; }

// CScr_GetMethod: void ( * subsystem absent in the dedicated build
void (__cdecl *__cdecl CScr_GetMethod(const char **pName, int *type))(scr_entref_t) { return 0; }

// AimAssist_UpdateMeleeRangeDefault: void subsystem absent in the dedicated build
void AimAssist_UpdateMeleeRangeDefault() {}

// BG_Player_DoControllers: void subsystem absent in the dedicated build
void __cdecl BG_Player_DoControllers(const CEntPlayerInfo *player, const DObj *obj, int *partBits) {}

// Byte4PackRgba: void subsystem absent in the dedicated build
void __cdecl Byte4PackRgba(const float *from, unsigned __int8 *to) {}

// CG_CalcEyePoint: void subsystem absent in the dedicated build
void __cdecl CG_CalcEyePoint(int localClientNum, int entityNum, float *eyePos) {}

// CG_DObjCalcBone: void subsystem absent in the dedicated build
void __cdecl CG_DObjCalcBone(const cpose_t *pose, DObj *obj, int boneIndex) {}

// CG_DebugBox: void subsystem absent in the dedicated build
void __cdecl CG_DebugBox( const float *origin, const float *mins, const float *maxs, float yaw, const float *color, int depthTest, int duration) {}

// CG_DebugBoxOriented: void subsystem absent in the dedicated build
void __cdecl CG_DebugBoxOriented( const float *origin, const float *mins, const float *maxs, const float (*rotation)[3], const float *color, int depthTest, int duration) {}

// CG_DebugLine: void subsystem absent in the dedicated build
void __cdecl CG_DebugLine(const float *start, const float *end, const float *color, int depthTest, int duration) {}

// CG_DebugSphere: void subsystem absent in the dedicated build
void __cdecl CG_DebugSphere( const float *center, float radius, const float *floatColor, int sideCount, int depthTest, int duration) {}

// CG_DrawStringExt: void subsystem absent in the dedicated build
void __cdecl CG_DrawStringExt( const ScreenPlacement *scrPlace, float x, float y, char *string, const float *setColor, int forceColor, int shadow, float charHeight) {}

// CG_FireManagerUpdate: void subsystem absent in the dedicated build
void __cdecl CG_FireManagerUpdate(unsigned int listener, unsigned int index, const float *location, float level) {}

// CG_GetDObjOrientation: void subsystem absent in the dedicated build
void __cdecl CG_GetDObjOrientation(int localClientNum, int dobjHandle, float (*axis)[3], float *origin) {}

// CG_GetEntityBModelBounds: void subsystem absent in the dedicated build
void CG_GetEntityBModelBounds( const centity_s *cent, float *mins, float *maxs, float *absMins, float *absMaxs) {}

// CG_GetViewDirection: void subsystem absent in the dedicated build
void __cdecl CG_GetViewDirection(int localClientNum, int entityNum, float *forward, float *right, float *up) {}

// CG_LocationalTrace: void subsystem absent in the dedicated build
void __cdecl CG_LocationalTrace( trace_t *results, const float *start, const float *end, int passEntityNum, int contentMask, bool checkRopes, col_context_t *context) {}

// CG_PlaySound: void subsystem absent in the dedicated build
void __cdecl CG_PlaySound( int localClientNum, int entitynum, float *origin, int fadeMs, bool doNotify, float attenuation, char *name) {}

// CG_ProcessFakeEntClientNoteTracks: void subsystem absent in the dedicated build
void __cdecl CG_ProcessFakeEntClientNoteTracks(int localClientNum, int entityNum) {}

// CG_QuickPrint: void subsystem absent in the dedicated build
void CG_QuickPrint(const char *fmt, ...) {}

// CG_QuickPrintFlush: void subsystem absent in the dedicated build
void __cdecl CG_QuickPrintFlush() {}

// CG_RandomEffectAxis: void subsystem absent in the dedicated build
void __cdecl CG_RandomEffectAxis(float *forward, float *left, float *up) {}

// CG_SP_NetTraceServerCmd: void subsystem absent in the dedicated build
void CG_SP_NetTraceServerCmd(const client_t *cl, const usercmd_s *cmd) {}

// CG_SP_NetTraceServerFrame: void subsystem absent in the dedicated build
void CG_SP_NetTraceServerFrame(int stage) {}

// CG_SP_NetTraceServerSnap: void subsystem absent in the dedicated build
void CG_SP_NetTraceServerSnap(const client_t *cl) {}

// CG_SafeDObjFree: void subsystem absent in the dedicated build
void __cdecl CG_SafeDObjFree(int localClientNum, int entIndex) {}

// CG_SetAngle: void subsystem absent in the dedicated build
void __cdecl CG_SetAngle(centity_s *ent, const float *angle) {}

// CG_SetOrigin: void subsystem absent in the dedicated build
void __cdecl CG_SetOrigin(centity_s *ent, const float *origin) {}

// CG_SetupWeaponDef: void subsystem absent in the dedicated build
void __cdecl CG_SetupWeaponDef() {}

// CG_TraceCapsule: void subsystem absent in the dedicated build
void __cdecl CG_TraceCapsule( trace_t *results, const float *start, const float *mins, const float *maxs, const float *end, int passEntityNum, int contentMask, col_context_t *context) {}

// CG_VisionSetMyChanges: void subsystem absent in the dedicated build
void __cdecl CG_VisionSetMyChanges() {}

// CG_WeaponMyChanges: void subsystem absent in the dedicated build
void __cdecl CG_WeaponMyChanges() {}

// CL_AddDebugBox: void subsystem absent in the dedicated build
void __cdecl CL_AddDebugBox( const float *origin, const float *mins, const float *maxs, float yaw, const float *color, int depthTest, int duration) {}

// CL_AddDebugLine: void subsystem absent in the dedicated build
void __cdecl CL_AddDebugLine(const float *start, const float *end, const float *color, int depthTest, int duration) {}

// CL_AddDebugStar: void subsystem absent in the dedicated build
void __cdecl CL_AddDebugStar(const float *point, const float *color, int duration) {}

// CL_AddDebugStarWithText: void subsystem absent in the dedicated build
void __cdecl CL_AddDebugStarWithText( const float *point, const float *starColor, const float *textColor, char *string, float fontsize, int duration) {}

// CL_AddDebugString: void subsystem absent in the dedicated build
void __cdecl CL_AddDebugString(const float *xyz, const float *color, float scale, char *text, int duration) {}

// CL_AllocatePerLocalClientMemory is implemented in dedicated_null.cpp: the server's
// client_t/snapshot arrays are server state, not local-client state.

// CL_CharEvent: void subsystem absent in the dedicated build
void __cdecl CL_CharEvent(int localClientNum, int key) {}

// CL_CompositeClearLayer: void subsystem absent in the dedicated build
void __cdecl CL_CompositeClearLayer(CompositeEmblemLayer *layer) {}

// CL_ConsoleFixPosition: void subsystem absent in the dedicated build
void __cdecl CL_ConsoleFixPosition() {}

// CL_ConsolePrint: void subsystem absent in the dedicated build
void __cdecl CL_ConsolePrint(int localClientNum, int channel, const char *txt, int duration, int pixelWidth, int flags) {}

// CL_DebugInitSVThreadVariables: void subsystem absent in the dedicated build
void __cdecl CL_DebugInitSVThreadVariables() {}

// CL_Disconnect: void subsystem absent in the dedicated build
void __cdecl CL_Disconnect(unsigned int localClientNum, bool deactivateClient) {}

// CL_FlushDebugServerData: void subsystem absent in the dedicated build
void __cdecl CL_FlushDebugServerData() {}

// CL_ForwardCommandToServer: void subsystem absent in the dedicated build
void __cdecl CL_ForwardCommandToServer(int localClientNum, const char *string) {}

// CL_FreePerLocalClientMemory is implemented in dedicated_null.cpp: it frees only the
// server-side allocations this build made.

// CL_GetDebugViewForward: void subsystem absent in the dedicated build
void __cdecl CL_GetDebugViewForward(float *forward) {}

// CL_GetDebugViewPos: void subsystem absent in the dedicated build
void __cdecl CL_GetDebugViewPos(float *pos) {}

// CL_InitGamepadAxisBindings: void subsystem absent in the dedicated build
void __cdecl CL_InitGamepadAxisBindings() {}

// CL_InitGamepadCommands: void subsystem absent in the dedicated build
void __cdecl CL_InitGamepadCommands() {}

// CL_InitKeyCommands: void subsystem absent in the dedicated build
void __cdecl CL_InitKeyCommands() {}

// CL_InitLoad: void subsystem absent in the dedicated build
void CL_InitLoad(char *mapname, const char *gametype) {}

// CL_InitOnceForAllClients is implemented in dedicated_null.cpp: it registers the
// shared `name` dvar the server/game code reads.

// CL_InitRenderer: void subsystem absent in the dedicated build
void __cdecl CL_InitRenderer() {}

// CL_KeyEvent: void subsystem absent in the dedicated build
void __cdecl CL_KeyEvent(int localClientNum, int key, int down, unsigned int time) {}

// CL_MapLoading: void subsystem absent in the dedicated build
void __cdecl CL_MapLoading(const char *mapname) {}

// CL_Netchan_AddOOBProfilePacket: void subsystem absent in the dedicated build
void __cdecl CL_Netchan_AddOOBProfilePacket(int localClientNum, int iLength) {}

// CL_Netchan_PrintProfileStats: void subsystem absent in the dedicated build
void __cdecl CL_Netchan_PrintProfileStats(int localClientNum, int bPrintToConsole) {}

// CL_Shutdown: void subsystem absent in the dedicated build
void __cdecl CL_Shutdown(int localClientNum) {}

// CL_ShutdownAll: void subsystem absent in the dedicated build
void __cdecl CL_ShutdownAll() {}

// CL_ShutdownDebugData: void subsystem absent in the dedicated build
void __cdecl CL_ShutdownDebugData() {}

// CL_ShutdownDemo: void subsystem absent in the dedicated build
void __cdecl CL_ShutdownDemo() {}

// CL_ShutdownHunkUsers: void subsystem absent in the dedicated build
void __cdecl CL_ShutdownHunkUsers() {}

// CL_ShutdownRef: void subsystem absent in the dedicated build
void __cdecl CL_ShutdownRef() {}

// CL_ShutdownWorld: void subsystem absent in the dedicated build
void __cdecl CL_ShutdownWorld() {}

// CL_StartHunkUsers: void subsystem absent in the dedicated build
void __cdecl CL_StartHunkUsers() {}

// CL_StartLoading: void subsystem absent in the dedicated build
void CL_StartLoading() {}

// CL_UpdateDebugServerData: void subsystem absent in the dedicated build
void __cdecl CL_UpdateDebugServerData() {}

// CL_UpdateZombiePresentationDefaults: void subsystem absent in the dedicated build
void CL_UpdateZombiePresentationDefaults() {}

// CScr_GetObjectField: void subsystem absent in the dedicated build
void __cdecl CScr_GetObjectField(unsigned int classnum, unsigned int entnum, int clientNum, unsigned int offset) {}

// Con_Restricted_AddBuf is implemented in dedicated_null.cpp: it forwards the console line to Cbuf_AddText.

// Con_Restricted_ExecuteBuf: the dedicated build has no console, but exec files
// are still part of the server (config.cfg, dedicated.cfg, an operator's
// +exec). Run them through the shared, unrestricted command buffer. The old
// empty stub read the file and dropped it, so every dedicated restart lost
// archive dvars such as bo1_master_key.
void __cdecl Con_Restricted_ExecuteBuf(int localClientNum, int controllerIndex, char *buffer)
{
    Cbuf_ExecuteBuffer(localClientNum, controllerIndex, buffer);
}

// Con_Restricted_InitLists: void subsystem absent in the dedicated build
void __cdecl Con_Restricted_InitLists() {}

// Con_Restricted_SecureConfigs: void subsystem absent in the dedicated build
void __cdecl Con_Restricted_SecureConfigs() {}

// ConvertQuatToMat: NOT a no-op. This is pure math used by the server-side skeleton
// calculation (dobj_skel.cpp MatrixTransformVectorQuatTransEquals) as well as by the
// game module. The old empty stub left the caller's 3x3 axis matrix uninitialised;
// on Linux the stack garbage was a NaN pattern and every animated zombie produced
// dobj_skel.cpp 406/461/701 and cm_trace 1939/1970 asserts (Windows' stack happened to
// be benign, which is why the same code was quiet there). Body copied verbatim from
// cgame/cg_drawtools.cpp, the client's implementation.
void __cdecl ConvertQuatToMat(const DObjAnimMat *mat, float (*axis)[3])
{
    float transWeight;
    float yy, xy, zz, zw, scaledQuat, scaledQuat_4, scaledQuat_8;
    float yw, xz, yz, xx, xw;

    if ( ((LODWORD(mat->quat[0]) & 0x7F800000) == 0x7F800000
         || (LODWORD(mat->quat[1]) & 0x7F800000) == 0x7F800000
         || (LODWORD(mat->quat[2]) & 0x7F800000) == 0x7F800000
         || (LODWORD(mat->quat[3]) & 0x7F800000) == 0x7F800000)
        && !Assert_MyHandler(
                    "c:\\projects_pc\\cod\\codsrc\\src\\universal\\com_math.h",
                    1501,
                    0,
                    "%s",
                    "!IS_NAN((mat->quat)[0]) && !IS_NAN((mat->quat)[1]) && !IS_NAN((mat->quat)[2]) && !IS_NAN((mat->quat)[3])") )
    {
        __debugbreak();
    }
    if ( (LODWORD(mat->transWeight) & 0x7F800000) == 0x7F800000
        && !Assert_MyHandler(
                    "c:\\projects_pc\\cod\\codsrc\\src\\universal\\com_math.h",
                    1502,
                    0,
                    "%s",
                    "!IS_NAN(mat->transWeight)") )
    {
        __debugbreak();
    }
    transWeight = mat->transWeight;
    scaledQuat = transWeight * mat->quat[0];
    scaledQuat_4 = transWeight * mat->quat[1];
    scaledQuat_8 = transWeight * mat->quat[2];
    xx = scaledQuat * mat->quat[0];
    xy = scaledQuat * mat->quat[1];
    xz = scaledQuat * mat->quat[2];
    xw = scaledQuat * mat->quat[3];
    yy = scaledQuat_4 * mat->quat[1];
    yz = scaledQuat_4 * mat->quat[2];
    yw = scaledQuat_4 * mat->quat[3];
    zz = scaledQuat_8 * mat->quat[2];
    zw = scaledQuat_8 * mat->quat[3];
    (*axis)[0] = 1.0 - (float)(yy + zz);
    (*axis)[1] = xy + zw;
    (*axis)[2] = xz - yw;
    (*axis)[3] = xy - zw;
    (*axis)[4] = 1.0 - (float)(xx + zz);
    (*axis)[5] = yz + xw;
    (*axis)[6] = xz + yw;
    (*axis)[7] = yz - xw;
    (*axis)[8] = 1.0 - (float)(xx + yy);
}

// Demo_AddBookmark: void subsystem absent in the dedicated build
void __cdecl Demo_AddBookmark(int type, int time, int clientNum1, int clientNum2) {}

// Demo_AllocatePlaybackMemory: void subsystem absent in the dedicated build
void __cdecl Demo_AllocatePlaybackMemory(unsigned int location) {}

// Demo_BuildDemoSnapshot: void subsystem absent in the dedicated build
void __cdecl Demo_BuildDemoSnapshot() {}

// Demo_ClientConnected: void subsystem absent in the dedicated build
void __cdecl Demo_ClientConnected(int clientNum) {}

// Demo_DeallocatePlaybackMemory: void subsystem absent in the dedicated build
void __cdecl Demo_DeallocatePlaybackMemory() {}

// Demo_End: void subsystem absent in the dedicated build
void __cdecl Demo_End(bool abnormalTermination) {}

// Demo_Frame: void subsystem absent in the dedicated build
void __cdecl Demo_Frame(int msec) {}

// Demo_InitFileHandlerSystem: void subsystem absent in the dedicated build
void __cdecl Demo_InitFileHandlerSystem() {}

// Demo_Printf: void subsystem absent in the dedicated build
void __cdecl Demo_Printf(int channel, const char *string) {}

// Demo_RecordPlayerSessionState: void subsystem absent in the dedicated build
void __cdecl Demo_RecordPlayerSessionState(int clientNum, int state) {}

// Demo_RegisterCommands: void subsystem absent in the dedicated build
void __cdecl Demo_RegisterCommands() {}

// Demo_RegisterDvars: void subsystem absent in the dedicated build
void __cdecl Demo_RegisterDvars() {}

// Demo_SetDemoClientState: void subsystem absent in the dedicated build
void __cdecl Demo_SetDemoClientState(int state) {}

// Demo_SetIntermissionPoint: void subsystem absent in the dedicated build
void __cdecl Demo_SetIntermissionPoint(float *origin, float *angles) {}

// Demo_WriteGamestateToBuffer: void subsystem absent in the dedicated build
void __cdecl Demo_WriteGamestateToBuffer(int clientNum, int demoMsgType, msg_t *msg, int msgSequence) {}

// DevGui_AddGraph: void subsystem absent in the dedicated build
void __cdecl DevGui_AddGraph(const char *path, DevGraph *graph) {}

// FX_BeginIteratingOverEffects_Cooperative: void subsystem absent in the dedicated build
void __cdecl FX_BeginIteratingOverEffects_Cooperative(FxSystem *system) {}

// FX_CreateImpactMark: void subsystem absent in the dedicated build
void __cdecl FX_CreateImpactMark( int localClientNum, const FxElemDef *elemDef, const FxSpatialFrame *spatialFrame, int randomSeed, unsigned int markEntnum) {}

// FX_DrawNonSpriteElems: void subsystem absent in the dedicated build
void __cdecl FX_DrawNonSpriteElems(FxSystem *system, const FxReflectParams *reflect, char cameraType) {}

// FX_DrawSpotLight: void subsystem absent in the dedicated build
void __cdecl FX_DrawSpotLight(FxSystem *system) {}

// FX_GetNullReflection: void subsystem absent in the dedicated build
void __cdecl FX_GetNullReflection(FxReflectParams *params) {}

// FX_GetReflection: void subsystem absent in the dedicated build
void __cdecl FX_GetReflection(bool on, float height, FxReflectParams *params) {}

// FX_InitMarksSystem: void subsystem absent in the dedicated build
void __cdecl FX_InitMarksSystem(FxMarksSystem *marksSystem) {}

// FX_MarkEntUpdateHidePartBits: void subsystem absent in the dedicated build
void __cdecl FX_MarkEntUpdateHidePartBits( const unsigned int *oldHidePartBits, const unsigned int *newHidePartBits, unsigned int localClientNum, unsigned int entnum) {}

// FX_SpriteBegin: void subsystem absent in the dedicated build
void __cdecl FX_SpriteBegin() {}

// Flame_Class_Chunk_Age: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Chunk_Age(bool is_server, int time) {}

// Flame_Class_Chunk_Init: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Chunk_Init() {}

// Flame_Class_Chunk_Render_All: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Chunk_Render_All(int localClientNum) {}

// Flame_Class_Drips_Age: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Drips_Age(bool is_server, int time) {}

// Flame_Class_Drips_Init: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Drips_Init() {}

// Flame_Class_Drips_Render_All: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Drips_Render_All(int localClientNum) {}

// Flame_Class_Drips_Render_Local_List: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Drips_Render_Local_List(int localClientNum, flameDrips_t *start) {}

// Flame_Class_Fire_Age: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Fire_Age(bool is_server, int time) {}

// Flame_Class_Fire_Init: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Fire_Init() {}

// Flame_Class_Fire_Render_All: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Fire_Render_All(int localClientNum) {}

// Flame_Class_Fire_Render_Local_List: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Fire_Render_Local_List(int localClientNum, flameFire_t *start) {}

// Flame_Class_Smoke_Age: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Smoke_Age(bool is_server, int time) {}

// Flame_Class_Smoke_Init: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Smoke_Init() {}

// Flame_Class_Smoke_Render_All: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Smoke_Render_All(int localClientNum) {}

// Flame_Class_Source_Sound: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Source_Sound( int localClientNum, bool isFiring, bool isFirstPerson, int time, flameTable *table, flameSource_t *source) {}

// Flame_Class_Source_Sound_Init: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Source_Sound_Init(flameSource_t *source) {}

// Flame_Class_Stream_Age: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Stream_Age(bool is_server) {}

// Flame_Class_Stream_Fire_Chunks: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Stream_Fire_Chunks( flameSource_t *source, flameWeaponConfig_t *weaponConfig, int inTime, struct flameRender_s *flameRend) {}

// Flame_Class_Stream_Init: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Stream_Init() {}

// Flame_Class_Stream_Render_All: void subsystem absent in the dedicated build
void __cdecl Flame_Class_Stream_Render_All(int localClientNum) {}

// GamerProfile_SetPlaylistNum: void subsystem absent in the dedicated build
void __cdecl GamerProfile_SetPlaylistNum(int controllerIndex, int playlistNum) {}

// GlassCl_AllocateMemory: void subsystem absent in the dedicated build
void __cdecl GlassCl_AllocateMemory() {}

// GlassCl_FreeMemory: void subsystem absent in the dedicated build
void __cdecl GlassCl_FreeMemory() {}

// GlassCl_WaitUpdate: void subsystem absent in the dedicated build
void __cdecl GlassCl_WaitUpdate() {}

// IN_Frame: void subsystem absent in the dedicated build
void __cdecl IN_Frame() {}

// Image_Release: void subsystem absent in the dedicated build
void __cdecl Image_Release(GfxImage *image) {}

// Key_RestoreBindingsFromTempBuf: void subsystem absent in the dedicated build
void __cdecl Key_RestoreBindingsFromTempBuf(int localClientNum) {}

// Key_SetCatcher: void subsystem absent in the dedicated build
void __cdecl Key_SetCatcher(int localClientNum, int catcher) {}

// Key_Shutdown: void subsystem absent in the dedicated build
void __cdecl Key_Shutdown() {}

// Key_WriteBindingsToTempBuf: void subsystem absent in the dedicated build
void __cdecl Key_WriteBindingsToTempBuf(int localClientNum) {}

// LiveContracts_SV_IncrementActiveContractProgress: void subsystem absent in the dedicated build
void __cdecl LiveContracts_SV_IncrementActiveContractProgress( unsigned int clientNum, unsigned int activeContractIndex, int increment) {}

// LiveContracts_SV_IncrementActiveContractTime: void subsystem absent in the dedicated build
void __cdecl LiveContracts_SV_IncrementActiveContractTime( unsigned int clientNum, unsigned int activeContractIndex, int increment) {}

// LiveContracts_SV_ResetActiveContractProgress: void subsystem absent in the dedicated build
void __cdecl LiveContracts_SV_ResetActiveContractProgress(unsigned int clientNum, unsigned int activeContractIndex) {}

// LiveCounter_IncrementCounterValue: void subsystem absent in the dedicated build
void __cdecl LiveCounter_IncrementCounterValue(int counterID, __int64 increment) {}

// LiveCounter_IncrementCounterValueByName: void subsystem absent in the dedicated build
void __cdecl LiveCounter_IncrementCounterValueByName(const char *counterType, unsigned __int64 increment) {}

// LiveSteam_Frame: void subsystem absent in the dedicated build
void __cdecl LiveSteam_Frame() {}

// LiveSteam_Init: void subsystem absent in the dedicated build
void __cdecl LiveSteam_Init() {}

// LiveSteam_Server_ClientSteamAuthentication: void subsystem absent in the dedicated build
void __cdecl LiveSteam_Server_ClientSteamAuthentication( unsigned __int64 clientSteamID, netadr_t netAddr, void *authBlob, unsigned int authBlobSize) {}

// LiveSteam_Server_ClientSteamDisconnect: void subsystem absent in the dedicated build
void __cdecl LiveSteam_Server_ClientSteamDisconnect(unsigned __int64 clientSteamID) {}

// LiveSteam_Server_Init: void subsystem absent in the dedicated build
void __cdecl LiveSteam_Server_Init() {}

// LiveSteam_Server_RunCallbacks: void subsystem absent in the dedicated build
void __cdecl LiveSteam_Server_RunCallbacks() {}

// LiveSteam_Server_Shutdown: void subsystem absent in the dedicated build
void __cdecl LiveSteam_Server_Shutdown() {}

// LiveSteam_Shutdown: void subsystem absent in the dedicated build
void __cdecl LiveSteam_Shutdown() {}

// LiveStorage_FetchPlaylistsLocal: void subsystem absent in the dedicated build
void __cdecl LiveStorage_FetchPlaylistsLocal(int controllerIndex) {}

// Live_FileShare_CacheShutdown: void subsystem absent in the dedicated build
void __cdecl Live_FileShare_CacheShutdown() {}

// Live_Init: void subsystem absent in the dedicated build
void __cdecl Live_Init() {}

// Load_BuildVertexDecl: void subsystem absent in the dedicated build
void __cdecl Load_BuildVertexDecl(MaterialVertexDeclaration **mtlVertDecl) {}

// Load_CreateMaterialPixelShader: void subsystem absent in the dedicated build
void __cdecl Load_CreateMaterialPixelShader(GfxPixelShaderLoadDef *loadDef, MaterialPixelShader *mtlShader) {}

// Load_CreateMaterialVertexShader: void subsystem absent in the dedicated build
void __cdecl Load_CreateMaterialVertexShader(GfxVertexShaderLoadDef *loadDef, MaterialVertexShader *mtlShader) {}

// Load_PicmipWater: void subsystem absent in the dedicated build
void __cdecl Load_PicmipWater(water_t **waterRef) {}

// Load_Texture: void subsystem absent in the dedicated build
void __cdecl Load_Texture(GfxTexture *remoteLoadDef, GfxImage *image) {}

// Load_VertexBuffer: void subsystem absent in the dedicated build
void __cdecl Load_VertexBuffer(IDirect3DVertexBuffer9 **vb, unsigned __int8 *bufferData, int sizeInBytes) {}

// Material_DirtySort: void subsystem absent in the dedicated build
void __cdecl Material_DirtySort() {}

// Material_FreeTechniqueSet: void subsystem absent in the dedicated build
void __cdecl Material_FreeTechniqueSet(XAssetHeader header) {}

// Material_GetInfo: void subsystem absent in the dedicated build
void __cdecl Material_GetInfo(Material *handle, MaterialInfo *matInfo) {}

// Material_SetAlwaysUseDefaultMaterial: void subsystem absent in the dedicated build
void __cdecl Material_SetAlwaysUseDefaultMaterial(bool alwaysUseDefaultMaterial) {}

// MatrixTransformVectorQuatTrans: void subsystem absent in the dedicated build
void __cdecl MatrixTransformVectorQuatTrans(const float *in, const DObjAnimMat *mat, float *out) {}

// Menus_CloseByName: void subsystem absent in the dedicated build
void __cdecl Menus_CloseByName(int localClientNum, UiContext *dc, const char *p) {}

// Menus_RemoveMenu: void subsystem absent in the dedicated build
void __cdecl Menus_RemoveMenu(XAssetHeader header) {}

// Monkey_ComPrintHook: void subsystem absent in the dedicated build
void __cdecl Monkey_ComPrintHook(const char *msg) {}

// Monkey_Error: void subsystem absent in the dedicated build
void __cdecl Monkey_Error(const char *text) {}

// Monkey_Event: void subsystem absent in the dedicated build
void __cdecl Monkey_Event(const char *event) {}

// Monkey_Frame: void subsystem absent in the dedicated build
void __cdecl Monkey_Frame() {}

// Monkey_GrabComPrints: void subsystem absent in the dedicated build
void __cdecl Monkey_GrabComPrints(bool enable) {}

// Monkey_KeepAlive: void subsystem absent in the dedicated build
void __cdecl Monkey_KeepAlive() {}

// Monkey_Start: void subsystem absent in the dedicated build
void __cdecl Monkey_Start() {}

// PC_InitSigninState: void subsystem absent in the dedicated build
void __cdecl PC_InitSigninState() {}

// PCache_GetProfileEmblem: void subsystem absent in the dedicated build
void __cdecl PCache_GetProfileEmblem( PCachePublicProfile *profile, CompositeEmblemLayer *layers, int layerCount, __int16 *backgroundID) {}

// PCache_Lock: void subsystem absent in the dedicated build
void __cdecl PCache_Lock() {}

// PCache_Unlock: void subsystem absent in the dedicated build
void __cdecl PCache_Unlock() {}

// QuatMultiplyEquals: void subsystem absent in the dedicated build
void __cdecl QuatMultiplyEquals(const float *in, float *inout) {}

// RB_ApplySunLight: void subsystem absent in the dedicated build
void __cdecl RB_ApplySunLight(const float (*verts)[3], const float *color, float *out_color) {}

// RB_BeginCollisionPolygons: void subsystem absent in the dedicated build
void __cdecl RB_BeginCollisionPolygons(bool faceDepthTest, bool faceBlend) {}

// RB_ClearPixelShader: void subsystem absent in the dedicated build
void __cdecl RB_ClearPixelShader() {}

// RB_ClearVertexDecl: void subsystem absent in the dedicated build
void __cdecl RB_ClearVertexDecl() {}

// RB_ClearVertexShader: void subsystem absent in the dedicated build
void __cdecl RB_ClearVertexShader() {}

// RB_DrawCollisionPolygon: void subsystem absent in the dedicated build
void __cdecl RB_DrawCollisionPolygon( int vertCount, const float (*verts)[3], const float *faceColor, bool faceDepthTest, int debug_partition) {}

// RB_EndCollisionPolygons: void subsystem absent in the dedicated build
void __cdecl RB_EndCollisionPolygons() {}

// RB_Resource_Callback: void subsystem absent in the dedicated build
void __cdecl RB_Resource_Callback(void (__cdecl *callback)()) {}

// RB_Resource_Flush: void subsystem absent in the dedicated build
void __cdecl RB_Resource_Flush() {}

// RB_Resource_Update: void subsystem absent in the dedicated build
void __cdecl RB_Resource_Update(int msec) {}

// RB_SetDebugBrushesAndPatchesCallback: void subsystem absent in the dedicated build
void __cdecl RB_SetDebugBrushesAndPatchesCallback(void (__cdecl *callback)()) {}

// RB_SetPolyVert: void subsystem absent in the dedicated build
void __cdecl RB_SetPolyVert(float *xyz, GfxColor color, int tessVertIndex) {}

// RB_TessOverflow: void subsystem absent in the dedicated build
void __cdecl RB_TessOverflow() {}

// RB_UnbindAllImages: void subsystem absent in the dedicated build
void __cdecl RB_UnbindAllImages() {}

// R_AddCodeMeshDrawSurf: void subsystem absent in the dedicated build
void __cdecl R_AddCodeMeshDrawSurf( Material *material, r_double_index_t *indices, unsigned int indexCount, unsigned int argOffset, unsigned int argCount, const char *fxName, unsigned int region) {}

// R_AddDebugPolygon: void subsystem absent in the dedicated build
void __cdecl R_AddDebugPolygon( DebugGlobals *debugGlobalsEntry, int pointCount, float (*points)[3], const float *faceColor, bool faceDepthTest, const float *edgeColor, bool edgeDepthTest) {}

// R_AddPersistentDebugPolygon: void subsystem absent in the dedicated build
void __cdecl R_AddPersistentDebugPolygon( DebugGlobals *debugGlobalsEntry, int pointCount, float (*points)[3], const float *faceColor, bool faceDepthTest, const float *edgeColor, bool edgeDepthTest) {}

// R_BeginCodeMeshVerts: void subsystem absent in the dedicated build
void __cdecl R_BeginCodeMeshVerts() {}

// R_BeginRemoteScreenUpdate: void subsystem absent in the dedicated build
void __cdecl R_BeginRemoteScreenUpdate() {}

// R_BoxSurfaces: void subsystem absent in the dedicated build
void R_BoxSurfaces( const float *mins, const float *maxs, int (__cdecl **allowSurf)(int, void *), void *callbackContext, GfxSurface ***surfLists, unsigned int surfListSize, unsigned int *surfCounts, unsigned int listCount) {}

// R_Cinematic_ForceRelinquishIO: void subsystem absent in the dedicated build
void __cdecl R_Cinematic_ForceRelinquishIO() {}

// R_Cinematic_StopPlayback: void subsystem absent in the dedicated build
void __cdecl R_Cinematic_StopPlayback() {}

// R_ClearAllStaticModelCacheRefs: void subsystem absent in the dedicated build
void __cdecl R_ClearAllStaticModelCacheRefs() {}

// R_ClearPersistentDebugPolygons: void subsystem absent in the dedicated build
void __cdecl R_ClearPersistentDebugPolygons() {}

// R_ConvertColorToBytes: void subsystem absent in the dedicated build
void __cdecl R_ConvertColorToBytes(const float *colorFloat, unsigned __int8 *colorBytes) {}

// R_DebugAlloc: void subsystem absent in the dedicated build
void __cdecl R_DebugAlloc(void **memPtr, int size, const char *name) {}

// R_DelayLoadImage: void subsystem absent in the dedicated build
void __cdecl R_DelayLoadImage(XAssetHeader header, void *data) {}

// R_DynSModelWaitWorker: void subsystem absent in the dedicated build
void __cdecl R_DynSModelWaitWorker() {}

// R_EnableOccluder: void subsystem absent in the dedicated build
void __cdecl R_EnableOccluder(const char *name, bool enable) {}

// R_EndCodeMeshVerts: void subsystem absent in the dedicated build
void __cdecl R_EndCodeMeshVerts() {}

// R_EndRemoteScreenUpdate: void subsystem absent in the dedicated build
void __cdecl R_EndRemoteScreenUpdate(void (__cdecl *pumpfunc)()) {}

// R_EnumImages: void subsystem absent in the dedicated build
void __cdecl R_EnumImages(void (__cdecl *func)(struct GfxImage *, void *), void *data) {}

// R_EnumMaterials: void subsystem absent in the dedicated build
void __cdecl R_EnumMaterials(void (__cdecl *func)(Material *, void *), void *data) {}

// R_EnumTechniqueSets: void subsystem absent in the dedicated build
void __cdecl R_EnumTechniqueSets(void (__cdecl *func)(MaterialTechniqueSet *, void *), void *data) {}

// R_ExtraCam_Init: void subsystem absent in the dedicated build
void __cdecl R_ExtraCam_Init(int location) {}

// R_ExtraCam_Shutdown: void subsystem absent in the dedicated build
void __cdecl R_ExtraCam_Shutdown() {}

// R_FilterXModelIntoScene: void subsystem absent in the dedicated build
void __cdecl R_FilterXModelIntoScene( const XModel *model, const GfxScaledPlacement *placement, unsigned __int16 renderFxFlags, unsigned __int16 *cachedLightingHandle, float lightToleranceSq) {}

// R_FoliageNotifyBurn: void subsystem absent in the dedicated build
void __cdecl R_FoliageNotifyBurn(float *loc, float rad, int *models, int models_count, bool instant) {}

// R_FoliageSetGrassWindForces: void subsystem absent in the dedicated build
void __cdecl R_FoliageSetGrassWindForces(int clientIdx, float *pos, float radius, float strength) {}

// R_FoliageSetInitialBurnState: void subsystem absent in the dedicated build
void __cdecl R_FoliageSetInitialBurnState() {}

// R_FreeWaterSimulationBuffers: void subsystem absent in the dedicated build
void __cdecl R_FreeWaterSimulationBuffers() {}

// R_GenerateQuadStampCodeMeshVerts: void subsystem absent in the dedicated build
void __cdecl R_GenerateQuadStampCodeMeshVerts( Material *material, const float *viewAngles, const float *origin, float worldRadius, const unsigned __int8 *rgbaColor, float frameFrac) {}

// R_GenerateQuadStampCodeMeshVertsArray: void subsystem absent in the dedicated build
void __cdecl R_GenerateQuadStampCodeMeshVertsArray( Material *material, renderQuad_t *quads, int numQuads, float (*viewAxis)[3]) {}

// R_GetAverageLightingAtPoint: void subsystem absent in the dedicated build
void __cdecl R_GetAverageLightingAtPoint(const float *samplePos, float *outColor) {}

// R_GetFogSettings: void subsystem absent in the dedicated build
void __cdecl R_GetFogSettings(float *fogSettings) {}

// R_GetReflectionProbePosition: void subsystem absent in the dedicated build
void __cdecl R_GetReflectionProbePosition(unsigned int index, float *pos) {}

// R_InitWaterSimulationBuffers: void subsystem absent in the dedicated build
void __cdecl R_InitWaterSimulationBuffers(unsigned int location) {}

// R_LinkDynEnt: void subsystem absent in the dedicated build
void __cdecl R_LinkDynEnt(unsigned int dynEntId, DynEntityDrawType drawType, float *mins, float *maxs) {}

// R_PushRemoteScreenUpdate: void subsystem absent in the dedicated build
void __cdecl R_PushRemoteScreenUpdate(int remoteScreenUpdateNesting) {}

// R_ReflectionProbeRegisterDvars: the renderer's reflection-probe dvars are read
// unconditionally by shared memory/game code (Com_InitHunkMemory checks
// r_reflectionProbeGenerate->current.enabled), so the dvars must be real even though
// the dedicated build never generates a probe. Registration is the only side effect.
void __cdecl R_ReflectionProbeRegisterDvars()
{
    r_reflectionProbeGenerate = _Dvar_RegisterBool("r_reflectionProbeGenerate", 0, 0,
        "Generate cube maps for reflection probes.");
    r_reflectionProbeRegenerateAll = _Dvar_RegisterBool("r_reflectionProbeRegenerateAll", 0, 0,
        "Regenerate cube maps for all reflection probes.");
    r_reflectionProbeGenerateExit = _Dvar_RegisterBool("r_reflectionProbeGenerateExit", 0, 0,
        "Exit when done generating reflection cubes.");
}

// R_Rope_Add: void subsystem absent in the dedicated build
void __cdecl R_Rope_Add(const VisualRope *vropeIn) {}

// R_SetLocalWind: void subsystem absent in the dedicated build
void __cdecl R_SetLocalWind(const float *position, float radius, const float *rustleAngle) {}

// R_SetVariantWindRustleAngle: void subsystem absent in the dedicated build
void __cdecl R_SetVariantWindRustleAngle(unsigned int windIndex, float *angles) {}

// R_SetVariantWindSpringAngle: void subsystem absent in the dedicated build
void __cdecl R_SetVariantWindSpringAngle(unsigned int index, float angle) {}

// R_SetWindDirection: void subsystem absent in the dedicated build
void __cdecl R_SetWindDirection(float *dir, float speed) {}

// R_Shutdown: void subsystem absent in the dedicated build
void __cdecl R_Shutdown(int destroyWindow) {}

// R_ShutdownStreams: void subsystem absent in the dedicated build
void __cdecl R_ShutdownStreams() {}

// R_StreamPopSyncDisable: void subsystem absent in the dedicated build
void __cdecl R_StreamPopSyncDisable() {}

// R_StreamPushSyncDisable: void subsystem absent in the dedicated build
void __cdecl R_StreamPushSyncDisable() {}

// R_StreamSetInitData: void subsystem absent in the dedicated build
void __cdecl R_StreamSetInitData(int buffer_size) {}

// R_StreamUpdate_CompletePreload: void subsystem absent in the dedicated build
void __cdecl R_StreamUpdate_CompletePreload(void (__cdecl *pumpfunc)()) {}

// R_StreamUpdate_SetupInitialImageList: void subsystem absent in the dedicated build
void __cdecl R_StreamUpdate_SetupInitialImageList() {}

// R_Stream_ReleaseImage: void subsystem absent in the dedicated build
void __cdecl R_Stream_ReleaseImage(GfxImage *image, bool lock, bool delayDirty) {}

// R_SyncRenderThread: void subsystem absent in the dedicated build
void __cdecl R_SyncRenderThread() {}

// R_UI3D_OnetimeInit: void subsystem absent in the dedicated build
void __cdecl R_UI3D_OnetimeInit( unsigned __int16 width, unsigned __int16 height, bool useDisplaySize, int pmemLocation, bool allocatePingPongBuffer) {}

// R_UI3D_Shutdown: void subsystem absent in the dedicated build
void __cdecl R_UI3D_Shutdown() {}

// R_UnlinkDynEnt: void subsystem absent in the dedicated build
void __cdecl R_UnlinkDynEnt(unsigned int dynEntId, DynEntityDrawType drawType) {}

// R_UnloadWorld: void subsystem absent in the dedicated build
void __cdecl R_UnloadWorld() {}

// R_VertexStream2_Clear: void subsystem absent in the dedicated build
void __cdecl R_VertexStream2_Clear() {}

// R_VertexStream2_Unlock: void subsystem absent in the dedicated build
void __cdecl R_VertexStream2_Unlock() {}

// R_WarnOncePerFrame: void subsystem absent in the dedicated build
void R_WarnOncePerFrame(GfxWarningType warnType, ...) {}

// RotatePoint: void subsystem absent in the dedicated build
void __cdecl RotatePoint(float *point, const float (*mat)[3]) {}

// RotatePoint: void subsystem absent in the dedicated build
void __cdecl RotatePoint(const float *v, const float *q, float *out) {}

// SND_AddBank: void subsystem absent in the dedicated build
void __cdecl SND_AddBank(SndBank *bank) {}

// SND_AddPatch: void subsystem absent in the dedicated build
void __cdecl SND_AddPatch(SndPatch *patch) {}

// SND_BO1Trace: void subsystem absent in the dedicated build
void SND_BO1Trace(const char *side, const char *api, unsigned int id, int ent, const float *origin, const char *extra ) {}

// SND_BO1TraceBanks: void subsystem absent in the dedicated build
void SND_BO1TraceBanks(const char *when) {}

// SND_BO1TraceInit: void subsystem absent in the dedicated build
void SND_BO1TraceInit() {}

// SND_BO1TraceSetTime: void subsystem absent in the dedicated build
void SND_BO1TraceSetTime(bool client, int ms) {}

// SND_BO1TraceText: void subsystem absent in the dedicated build
void SND_BO1TraceText(const char *fmt, ...) {}

// SND_Play: void subsystem absent in the dedicated build
void __cdecl SND_Play( char *alias, int fadeTimeMs, float attenuation, SndEntHandle entHandle, const float *position, const float *direction, bool notify) {}

// SND_RemoveBank: void subsystem absent in the dedicated build
void __cdecl SND_RemoveBank(SndBank *bank) {}

// SND_RemovePatch: void subsystem absent in the dedicated build
void __cdecl SND_RemovePatch(SndPatch *patch) {}

// SND_StopSounds: void subsystem absent in the dedicated build
void __cdecl SND_StopSounds(snd_stop_sound_flags flags) {}

// SV_CommitClientLeaderboards: void subsystem absent in the dedicated build
void SV_CommitClientLeaderboards() {}

// SV_DWReadClientCAC: void subsystem absent in the dedicated build
void __cdecl SV_DWReadClientCAC(client_t *client) {}

// SV_DWReadClientStats: void subsystem absent in the dedicated build
void __cdecl SV_DWReadClientStats(client_t *client) {}

// SV_DWWriteClientStats: void subsystem absent in the dedicated build
void __cdecl SV_DWWriteClientStats(client_t *client) {}

// SV_FetchWADDeferred: void subsystem absent in the dedicated build
void __cdecl SV_FetchWADDeferred() {}

// SV_SetShouldMapRotate: void subsystem absent in the dedicated build
void __cdecl SV_SetShouldMapRotate(bool should) {}

// SV_UpdatePersonalBestsForClient: void subsystem absent in the dedicated build
void __cdecl SV_UpdatePersonalBestsForClient(int clientnum) {}

// Scr_GameVariants_GetRule: void subsystem absent in the dedicated build
void __cdecl Scr_GameVariants_GetRule() {}

// SocketRouter_EmergencyFrame: void subsystem absent in the dedicated build
void __cdecl SocketRouter_EmergencyFrame() {}

// UI_BO1PlayerName_ForgetCopies: void subsystem absent in the dedicated build
void UI_BO1PlayerName_ForgetCopies() {}

// UI_CloseAll: void subsystem absent in the dedicated build
void __cdecl UI_CloseAll(int localClientNum) {}

// UI_DrawText: void subsystem absent in the dedicated build
void __cdecl UI_DrawText( const ScreenPlacement *scrPlace, char *text, int maxChars, Font_s *font, float x, float y, int horzAlign, int vertAlign, float scale, const float *color, int style) {}

// UI_FillRect: void subsystem absent in the dedicated build
void __cdecl UI_FillRect( const ScreenPlacement *scrPlace, float x, float y, float width, float height, int horzAlign, int vertAlign, const float *color) {}

// UI_FilterStringForButtonAnimation: void subsystem absent in the dedicated build
void __cdecl UI_FilterStringForButtonAnimation(char *str, unsigned int strMaxSize) {}

// UI_Gametype_CustomGameModeDataToDvars: void subsystem absent in the dedicated build
void __cdecl UI_Gametype_CustomGameModeDataToDvars() {}

// UI_Gametype_Custom_WriteClientData: void subsystem absent in the dedicated build
void __cdecl UI_Gametype_Custom_WriteClientData(msg_t *msg) {}

// UI_Gametype_EquipCustomClassLoadoutItem: void subsystem absent in the dedicated build
void __cdecl UI_Gametype_EquipCustomClassLoadoutItem( int controllerIndex, const char *customClassName, unsigned __int8 itemIndex, const char *loadoutName) {}

// UI_OpenMenu: void subsystem absent in the dedicated build
void __cdecl UI_OpenMenu(int localClientNum, const char *menuName) {}

// UI_ScreenshotShutdown: void subsystem absent in the dedicated build
void __cdecl UI_ScreenshotShutdown() {}

// UI_SetLoadingScreenMaterial: void subsystem absent in the dedicated build
void __cdecl UI_SetLoadingScreenMaterial(const char *name) {}

// UI_SetMap: void subsystem absent in the dedicated build
void __cdecl UI_SetMap(char *mapname, const char *gametype) {}

// UI_ViewerCheckStreamer: void subsystem absent in the dedicated build
void __cdecl UI_ViewerCheckStreamer() {}

// UI_ViewerShutdown: void subsystem absent in the dedicated build
void __cdecl UI_ViewerShutdown() {}

// XModelReadSurface: void subsystem absent in the dedicated build
void __cdecl XModelReadSurface(XModel *model, unsigned __int8 **pos, void *(__cdecl *Alloc)(int), XSurface *surface) {}

// XSurfaceGetVerts: void subsystem absent in the dedicated build
void __cdecl XSurfaceGetVerts(const XSurface *surf, float *pVert, float *pTexCoord, float *pNormal) {}

// XSurfaceReleaseResources: void subsystem absent in the dedicated build
void __cdecl XSurfaceReleaseResources(XSurface *surf) {}

// XSurfaceRenderString: void subsystem absent in the dedicated build
void __cdecl XSurfaceRenderString(const float *pos, char *string) {}

// mjpeg_initonce: void subsystem absent in the dedicated build
void mjpeg_initonce() {}

// ----- globals owned by the absent client/renderer systems -----

// gVehicleRelativeGunnerAngles: zeroed because the owning subsystem is absent
 bool gVehicleRelativeGunnerAngles = {};

// skipShaderCreationHack: zeroed because the owning subsystem is absent
 bool skipShaderCreationHack = {};

// updateScreenCalled: zeroed because the owning subsystem is absent
 bool updateScreenCalled = {};

// actorLocationalMaxs: zeroed because the owning subsystem is absent
 float actorLocationalMaxs[3] = {};

// actorLocationalMaxsBig: zeroed because the owning subsystem is absent
 float actorLocationalMaxsBig[3] = {};

// actorLocationalMins: zeroed because the owning subsystem is absent
 float actorLocationalMins[3] = {};

// actorLocationalMinsBig: zeroed because the owning subsystem is absent
 float actorLocationalMinsBig[3] = {};

// cgCollWorldLocalClientNum: zeroed because the owning subsystem is absent
 int cgCollWorldLocalClientNum = {};

// fx_maxLocalClients: zeroed because the owning subsystem is absent
 int fx_maxLocalClients = {};

// g_msgTime: zeroed because the owning subsystem is absent
 int g_msgTime = {};

// dx: zeroed because the owning subsystem is absent
 DxGlobals dx = {};

// fx_marksSystemPool: zeroed because the owning subsystem is absent
 FxMarksSystem *fx_marksSystemPool = {};

// frontEndDataOut: zeroed because the owning subsystem is absent
 GfxBackEndData *frontEndDataOut = {};

// s_world: zeroed because the owning subsystem is absent
 GfxWorld s_world = {};

// g_worldDraw: zeroed because the owning subsystem is absent
 GfxWorldDraw *g_worldDraw = {};

// clGlasses: zeroed because the owning subsystem is absent
 GlassesClient *clGlasses = {};

// scrPlaceView: zeroed because the owning subsystem is absent
 ScreenPlacement scrPlaceView[1] = {};

// scrPlaceFull: zeroed because the owning subsystem is absent
 ScreenPlacement scrPlaceFull = {};

// g_serverSession: zeroed because the owning subsystem is absent
 SessionData_s g_serverSession = {};

// cl_flame_proftimer: zeroed because the owning subsystem is absent
 cdl_proftimer cl_flame_proftimer = {};

// sv_flame_proftimer: zeroed because the owning subsystem is absent
 cdl_proftimer sv_flame_proftimer = {};

// cg_entitiesArray: zeroed because the owning subsystem is absent
 centity_s *cg_entitiesArray[1] = {};

// cgMedia: zeroed because the owning subsystem is absent
 struct cgMedia_t cgMedia = {};

// cg_level: zeroed because the owning subsystem is absent
 cg_level_locals_t cg_level = {};

// cgArray: zeroed because the owning subsystem is absent
 cg_s *cgArray = {};

// cgsArray: zeroed because the owning subsystem is absent
 cgs_t *cgsArray = {};

// clients: zeroed because the owning subsystem is absent
 clientActive_t *clients = {};

// clientConnections: zeroed because the owning subsystem is absent
 clientConnection_t *clientConnections = {};

// cls: zeroed because the owning subsystem is absent
 clientStatic_t cls = {};

// cg_scr_data: zeroed because the owning subsystem is absent
 cscr_data_t cg_scr_data = {};

// ai_useServerAnims: zeroed because the owning subsystem is absent
 const dvar_s *ai_useServerAnims = {};

// ai_useServerAnimsEntity: zeroed because the owning subsystem is absent
 const dvar_s *ai_useServerAnimsEntity = {};

// category: zeroed because the owning subsystem is absent
 const dvar_t *category = {};

// categoryPlaylist: zeroed because the owning subsystem is absent
 const dvar_t *categoryPlaylist = {};

// cg_blood: zeroed because the owning subsystem is absent
 const dvar_s *cg_blood = {};

// cg_paused: zeroed because the owning subsystem is absent
 const dvar_s *cg_paused = {};

// cg_vehicle_piece_damagesfx_threshold: zeroed because the owning subsystem is absent
 const dvar_s *cg_vehicle_piece_damagesfx_threshold = {};

// cl_shownet: zeroed because the owning subsystem is absent
 const dvar_t *cl_shownet = {};

// clanName: zeroed because the owning subsystem is absent
 const dvar_t *clanName = {};

// com_statmon: zeroed because the owning subsystem is absent
 const dvar_s *com_statmon = {};

// custom_class_mode: zeroed because the owning subsystem is absent
 const dvar_s *custom_class_mode = {};

// debugStats: zeroed because the owning subsystem is absent
 const dvar_t *debugStats = {};

// g_compassShowEnemies: zeroed because the owning subsystem is absent
 const dvar_s *g_compassShowEnemies = {};

// livesteam_sv_vac: zeroed because the owning subsystem is absent
 const dvar_t *livesteam_sv_vac = {};

// playlist: zeroed because the owning subsystem is absent
 const dvar_t *playlist = {};

// r_cacheSModelLighting: zeroed because the owning subsystem is absent
 const dvar_s *r_cacheSModelLighting = {};

// r_clipFPS: zeroed because the owning subsystem is absent
 const dvar_s *r_clipFPS = {};

// r_clipSize: zeroed because the owning subsystem is absent
 const dvar_s *r_clipSize = {};

// r_fullscreen: zeroed because the owning subsystem is absent
 const dvar_s *r_fullscreen = {};

// r_mod_fxElems: zeroed because the owning subsystem is absent
 const dvar_s *r_mod_fxElems = {};

// r_offscreenCasterLodScale: zeroed because the owning subsystem is absent
 const dvar_s *r_offscreenCasterLodScale = {};

// r_reflectionProbeGenerate: zeroed because the owning subsystem is absent
 const dvar_s *r_reflectionProbeGenerate = {};

// The other two reflection-probe dvars are registered by the function above; these
// definitions only give that registration a home.
const dvar_t *r_reflectionProbeRegenerateAll = 0;
const dvar_t *r_reflectionProbeGenerateExit = 0;

// r_shaderWarming: zeroed because the owning subsystem is absent
 const dvar_s *r_shaderWarming = {};

// r_smp_worker_threads: zeroed because the owning subsystem is absent
 const dvar_s *r_smp_worker_threads = {};

// r_warm_dobj: zeroed because the owning subsystem is absent
 const dvar_s *r_warm_dobj = {};

// r_zombieNameAllowDevList: zeroed because the owning subsystem is absent
 const dvar_s *r_zombieNameAllowDevList = {};

// snd_boat_current_rpm: zeroed because the owning subsystem is absent
 const dvar_t *snd_boat_current_rpm = {};

// snd_boat_lerp_rpm: zeroed because the owning subsystem is absent
 const dvar_t *snd_boat_lerp_rpm = {};

// snd_boat_using_lerp_rpm: zeroed because the owning subsystem is absent
 const dvar_t *snd_boat_using_lerp_rpm = {};

// ui_gv_reloadSpeedModifier: zeroed because the owning subsystem is absent
 const dvar_t *ui_gv_reloadSpeedModifier = {};

// ui_items_no_cost: zeroed because the owning subsystem is absent
 const dvar_t *ui_items_no_cost = {};

// ui_readingSaveDevice: zeroed because the owning subsystem is absent
 const dvar_t *ui_readingSaveDevice = {};

// ui_useCustomClassInfo: zeroed because the owning subsystem is absent
 const dvar_t *ui_useCustomClassInfo = {};

// vid_xpos: zeroed because the owning subsystem is absent
 const dvar_s *vid_xpos = {};

// vid_ypos: zeroed because the owning subsystem is absent
 const dvar_s *vid_ypos = {};

// wagerCategory: zeroed because the owning subsystem is absent
 const dvar_t *wagerCategory = {};

// wagerCategoryPlaylist: zeroed because the owning subsystem is absent
 const dvar_t *wagerCategoryPlaylist = {};

// xblive_basictraining: zeroed because the owning subsystem is absent
 const dvar_t *xblive_basictraining = {};

// xblive_clanmatch: zeroed because the owning subsystem is absent
 const dvar_t *xblive_clanmatch = {};

// xblive_matchEndingSoon: zeroed because the owning subsystem is absent
 const dvar_t *xblive_matchEndingSoon = {};

// xblive_theater: zeroed because the owning subsystem is absent
 const dvar_t *xblive_theater = {};

// xblive_wagermatch: zeroed because the owning subsystem is absent
 const dvar_t *xblive_wagermatch = {};

// cg_fakeEntitiesArray: zeroed because the owning subsystem is absent
 fake_centity_s *cg_fakeEntitiesArray = {};

// g_hudelems: zeroed because the owning subsystem is absent
 game_hudelem_s g_hudelems[1024] = {};

// dobj_skelModule: zeroed because the owning subsystem is absent
 jqModule dobj_skelModule = {};

// dobj_skinModule: zeroed because the owning subsystem is absent
 jqModule dobj_skinModule = {};

// fx_drawModule: zeroed because the owning subsystem is absent
 jqModule fx_drawModule = {};

// fx_marks_drawModule: zeroed because the owning subsystem is absent
 jqModule fx_marks_drawModule = {};

// fx_updateModule: zeroed because the owning subsystem is absent
 jqModule fx_updateModule = {};

// fx_update_remainingModule: zeroed because the owning subsystem is absent
 jqModule fx_update_remainingModule = {};

// fx_update_spotModule: zeroed because the owning subsystem is absent
 jqModule fx_update_spotModule = {};

// r_add_sceneentModule: zeroed because the owning subsystem is absent
 jqModule r_add_sceneentModule = {};

// r_dpvs_dynbrushModule: zeroed because the owning subsystem is absent
 jqModule r_dpvs_dynbrushModule = {};

// r_dpvs_dynmodelModule: zeroed because the owning subsystem is absent
 jqModule r_dpvs_dynmodelModule = {};

// r_dpvs_entityModule: zeroed because the owning subsystem is absent
 jqModule r_dpvs_entityModule = {};

// r_dpvs_sceneentModule: zeroed because the owning subsystem is absent
 jqModule r_dpvs_sceneentModule = {};

// r_dpvs_staticModule: zeroed because the owning subsystem is absent
 jqModule r_dpvs_staticModule = {};

// r_model_skinModule: zeroed because the owning subsystem is absent
 jqModule r_model_skinModule = {};

// r_skin_cached_staticmodelModule: zeroed because the owning subsystem is absent
 jqModule r_skin_cached_staticmodelModule = {};

// r_spot_shadow_entModule: zeroed because the owning subsystem is absent
 jqModule r_spot_shadow_entModule = {};

// dobj_skelWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd dobj_skelWorkerCmd = {};

// dobj_skinWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd dobj_skinWorkerCmd = {};

// fx_drawWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd fx_drawWorkerCmd = {};

// fx_marks_drawWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd fx_marks_drawWorkerCmd = {};

// fx_updateWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd fx_updateWorkerCmd = {};

// fx_update_remainingWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd fx_update_remainingWorkerCmd = {};

// fx_update_spotWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd fx_update_spotWorkerCmd = {};

// r_add_sceneentWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd r_add_sceneentWorkerCmd = {};

// r_dpvs_dynbrushWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd r_dpvs_dynbrushWorkerCmd = {};

// r_dpvs_dynmodelWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd r_dpvs_dynmodelWorkerCmd = {};

// r_dpvs_entityWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd r_dpvs_entityWorkerCmd = {};

// r_dpvs_sceneentWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd r_dpvs_sceneentWorkerCmd = {};

// r_dpvs_staticWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd r_dpvs_staticWorkerCmd = {};

// r_model_skinWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd r_model_skinWorkerCmd = {};

// r_skin_cached_staticmodelWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd r_skin_cached_staticmodelWorkerCmd = {};

// r_spot_shadow_entWorkerCmd: zeroed because the owning subsystem is absent
 jqWorkerCmd r_spot_shadow_entWorkerCmd = {};

// tess: zeroed because the owning subsystem is absent
 materialCommands_t tess = {};

// cg_pmove: zeroed because the owning subsystem is absent
 pmove_t cg_pmove[1] = {};

// g_skinErrorFlags: zeroed because the owning subsystem is absent
 r_SkinConditions g_skinErrorFlags = {};

// rgp: zeroed because the owning subsystem is absent
 r_global_permanent_t rgp = {};

// sharedUiInfo: zeroed because the owning subsystem is absent
 sharedUiInfo_t sharedUiInfo = {};

// vidConfig: zeroed because the owning subsystem is absent
 vidConfig_t vidConfig = {};

// gRunFrameTicks: zeroed because the owning subsystem is absent
 unsigned __int64 gRunFrameTicks = {};

// riflePriorityMap: zeroed because the owning subsystem is absent
 unsigned __int8 riflePriorityMap[19] = {};

// cg_centInNextSnapshot: zeroed because the owning subsystem is absent
 unsigned int cg_centInNextSnapshot[MAX_CL_ENTNUM / 32] = {};

// controller_names: zeroed because the owning subsystem is absent
 const unsigned short *controller_names[6] = {};


// ----- globals and constructors whose declarations live in a .cpp file -----
// Aim assist is a client camera aid; a dedicated server never runs it.
AimAssistGlobals *aaGlobArray = 0;
// The client cgame script tables are absent. They are arrays with a terminating
// sentinel (the *_count values are ARRAY_COUNT - 1), so one zero entry means the
// dedicated server registers and runs no client-side script functions/methods.
extern const BuiltinFunctionDef g_csp_client_functions[1] = {};
extern const BuiltinFunctionDef g_csp_notported_functions[1] = {};
extern const BuiltinMethodDef g_csp_client_methods[1] = {};
extern const BuiltinMethodDef g_csp_notported_methods[1] = {};
extern const unsigned int g_csp_client_function_count = 0;
extern const unsigned int g_csp_client_method_count = 0;
extern const unsigned int g_csp_notported_function_count = 0;
extern const unsigned int g_csp_notported_method_count = 0;

// GetField is the MP client-field reader used by g_client_fields' script accessor.
// There is no local client in the dedicated build, so the field is absent (0).

// CG_PlaySound is the cgame's positional sound helper. The dedicated build has no
// audio backend and no cgame sound state, so the call is correctly silent.
void __cdecl CG_PlaySound(int localClientNum, int entitynum, float *origin, int fadeMs, bool doNotify, float attenuation, unsigned int name)
{
    (void)localClientNum;
    (void)entitynum;
    (void)origin;
    (void)fadeMs;
    (void)doNotify;
    (void)attenuation;
    (void)name;
}

// CL_AddDebugBox draws a client debug box. The dedicated server has no renderer and
// no debug draw queue, so the box is not drawn.
void __cdecl CL_AddDebugBox(const float (*axis)[3], const float *origin, const float *mins, const float *maxs, const float *color, int depthTest, int duration)
{
    (void)axis;
    (void)origin;
    (void)mins;
    (void)maxs;
    (void)color;
    (void)depthTest;
    (void)duration;
}

// pmove_t's constructors only copy/clear movement state. The server creates its own
// pmove_t values; these definitions satisfy the shared physics code that copies one.
pmove_t::pmove_t(const pmove_t *__that)
{
    if (__that)
        *this = *__that;
    else
        memset(this, 0, sizeof(*this));
}

pmove_t::pmove_t()
{
    memset(this, 0, sizeof(*this));
}

