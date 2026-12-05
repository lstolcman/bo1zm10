# Task 69: source whitelist for bo1zombies_dedicated (server-only executable).
#
# The group variables come from cmake_files.cmake, which is included just before this
# file; it is deliberately not edited. Only server/game code and the minimal Win32
# layer it needs are listed here. No gfx_d3d, sound device, input backend, UI, cgame,
# demo, bink, video-capture, Steam, Tracy, voice, monkey, NVAPI or DXSDK translation
# unit is part of this target.
#
# Keep every entry explicit: a new file in one of the shared groups is picked up here
# automatically, but a renderer/client file is only ever added on purpose.

set(BO1_DEDICATED_FILES
    # ----- shared engine/game groups (server side) -----
    ${BGAME_FILES}
    ${CLIENTSCRIPT_FILES}
    ${COMMON_FILES}
    ${DATABASE_FILES}
    ${DDL_FILES}
    ${DYNENTITY_FILES}
    ${GAME_FILES}
    ${GAME_MP_FILES}
    ${GAME_SP_FILES}
    ${IK_FILES}
    ${PHYSICS_FILES}
    ${QCOMMON_FILES}
    ${RAGDOLL_FILES}
    ${SERVER_FILES}
    ${SERVER_MP_FILES}
    ${TURRET_FILES}
    ${UNIVERSAL_FILES}
    ${VEHICLE_FILES}
    ${XANIM_FILES}
    ${ZLIB_FILES}
    ${MINILZO_FILES}
    ${LIBS_FILES}
    ${STRINGED_FILES}
    ${TL_TLROOT_FILES}
    ${TL_BASE_FILES}
    ${TL_JOBQUEUE_FILES}
    ${TL_PHYSICS_FILES}
)

# com_expressions_eval is the UI menu expression evaluator: 457 rpnFunctions and
# the UI/cgame/Live queries they call. It is live only through Expression_Init,
# which loads expressions/functions.txt for the menus; a dedicated server has no
# menus. Remove it and let dedicated_null.cpp supply Expression_MapIndexToFunction.
list(REMOVE_ITEM BO1_DEDICATED_FILES
    "${SRC_DIR}/universal/com_expressions_eval.cpp"
    "${SRC_DIR}/universal/com_expressions_eval.h"
)

# EffectsCore state (register/play/update) is shared with the server's script and
# damage path. The three drawing files (fx_draw, fx_marks, fx_sprite) are renderer
# TUs and stay out.
list(APPEND BO1_DEDICATED_FILES
    "${SRC_DIR}/EffectsCore/FxCurve.cpp"
    "${SRC_DIR}/EffectsCore/FxCurve.h"
    "${SRC_DIR}/EffectsCore/FxCurve_load_obj.cpp"
    "${SRC_DIR}/EffectsCore/FxCurve_load_obj.h"
    "${SRC_DIR}/EffectsCore/fx_archive.cpp"
    "${SRC_DIR}/EffectsCore/fx_archive.h"
    "${SRC_DIR}/EffectsCore/fx_beam.cpp"
    "${SRC_DIR}/EffectsCore/fx_beam.h"
    "${SRC_DIR}/EffectsCore/fx_convert.cpp"
    "${SRC_DIR}/EffectsCore/fx_convert.h"
    "${SRC_DIR}/EffectsCore/fx_dvars.cpp"
    "${SRC_DIR}/EffectsCore/fx_dvars.h"
    "${SRC_DIR}/EffectsCore/fx_graph.cpp"
    "${SRC_DIR}/EffectsCore/fx_graph.h"
    "${SRC_DIR}/EffectsCore/fx_load_obj.cpp"
    "${SRC_DIR}/EffectsCore/fx_load_obj.h"
    "${SRC_DIR}/EffectsCore/fx_postlight.cpp"
    "${SRC_DIR}/EffectsCore/fx_postlight.h"
    "${SRC_DIR}/EffectsCore/fx_profile.cpp"
    "${SRC_DIR}/EffectsCore/fx_profile.h"
    "${SRC_DIR}/EffectsCore/fx_random.cpp"
    "${SRC_DIR}/EffectsCore/fx_random.h"
    "${SRC_DIR}/EffectsCore/fx_sort.cpp"
    "${SRC_DIR}/EffectsCore/fx_sort.h"
    "${SRC_DIR}/EffectsCore/fx_system.cpp"
    "${SRC_DIR}/EffectsCore/fx_system.h"
    "${SRC_DIR}/EffectsCore/fx_unique_handle.cpp"
    "${SRC_DIR}/EffectsCore/fx_unique_handle.h"
    "${SRC_DIR}/EffectsCore/fx_update.cpp"
    "${SRC_DIR}/EffectsCore/fx_update.h"
    "${SRC_DIR}/EffectsCore/fx_update_util.cpp"
    "${SRC_DIR}/EffectsCore/fx_update_util.h"
    "${SRC_DIR}/EffectsCore/fx_wind.cpp"
    "${SRC_DIR}/EffectsCore/fx_wind.h"
)

# Glass server state and shard physics. glass_renderer.cpp and glass_client.cpp are
# the client's draw/material side and stay out.
list(APPEND BO1_DEDICATED_FILES
    "${SRC_DIR}/glass/glass.h"
    "${SRC_DIR}/glass/glass_allocator.cpp"
    "${SRC_DIR}/glass/glass_allocator.h"
    "${SRC_DIR}/glass/glass_load_obj.cpp"
    "${SRC_DIR}/glass/glass_load_obj.h"
    "${SRC_DIR}/glass/glass_server.cpp"
    "${SRC_DIR}/glass/glass_server.h"
    "${SRC_DIR}/glass/glass_shard.cpp"
    "${SRC_DIR}/glass/glass_shard.h"
)

# Flame damage/aging is server game state; the per-class draw files stay out.
list(APPEND BO1_DEDICATED_FILES
    "${SRC_DIR}/flame/flame_damage.cpp"
    "${SRC_DIR}/flame/flame_damage.h"
    "${SRC_DIR}/flame/flame_system.cpp"
    "${SRC_DIR}/flame/flame_system.h"
)

# Playlist parsing is data, not a menu: a dedicated server loads the playlist table
# (UI_LoadArenas / UI_LoadMaps in game_mp use it) but draws nothing.
list(APPEND BO1_DEDICATED_FILES
    "${SRC_DIR}/ui/ui_playlists.cpp"
    "${SRC_DIR}/ui/ui_playlists.h"
)

list(APPEND BO1_DEDICATED_FILES
    # ----- the two client_mp translation units that are server logic -----
    # g_client_mp: the server-side client slot / userinfo / script entity helpers.
    # sv_client_mp: the server's connected-client state machine.
    # The rest of CLIENT_MP is the local client and stays out.
    "${SRC_DIR}/client_mp/g_client_mp.cpp"
    "${SRC_DIR}/client_mp/g_client_mp.h"
    "${SRC_DIR}/client_mp/sv_client_mp.cpp"
    "${SRC_DIR}/client_mp/sv_client_mp.h"

    # ----- console channel filtering -----
    # Com_Printf uses Con_IsChannelVisible and Com_WriteConfigToFile uses
    # Con_WriteFilterConfigString; the filter tables are engine state, not UI.
    "${SRC_DIR}/client/con_channels.cpp"
    "${SRC_DIR}/client/con_channels.h"

    # ----- Win32 platform layer -----
    # The server still needs the network, the console window (task68), the
    # localization reader, the task/worker pools, the crash bundle and the main
    # window class. win_input/win_gamepad/win_voice are not part of it: dedicated
    # input and audio are no-ops.
    "${SRC_DIR}/win32/win_main.cpp"
    "${SRC_DIR}/win32/win_main.h"
    "${SRC_DIR}/win32/win_common.cpp"
    "${SRC_DIR}/win32/win_common.h"
    "${SRC_DIR}/win32/win_shared.cpp"
    "${SRC_DIR}/win32/win_shared.h"
    "${SRC_DIR}/win32/win_localize.cpp"
    "${SRC_DIR}/win32/win_localize.h"
    "${SRC_DIR}/win32/win_net.cpp"
    "${SRC_DIR}/win32/win_net.h"
    "${SRC_DIR}/win32/win_syscon.cpp"
    "${SRC_DIR}/win32/win_syscon.h"
    "${SRC_DIR}/win32/win_tasks.cpp"
    "${SRC_DIR}/win32/win_tasks.h"
    "${SRC_DIR}/win32/win_workercmds.cpp"
    "${SRC_DIR}/win32/win_workercmds.h"
    "${SRC_DIR}/win32/win_mini_dumper.cpp"
    "${SRC_DIR}/win32/win_mini_dumper.h"
    "${SRC_DIR}/win32/win_splash.cpp"
    "${SRC_DIR}/win32/win_splash.h"
    "${SRC_DIR}/win32/win_wndproc.cpp"
    "${SRC_DIR}/win32/win_wndproc.h"
    # Crash bundle (task16b/task67): the dedicated server reports crashes and uploads
    # them unattended. It queries GPU information through passed D3D pointers and
    # never creates a device itself.
    "${SRC_DIR}/win32/win_crashdump.cpp"
    "${SRC_DIR}/win32/win_crashdump.h"
    # CPU/memory detection for sys_info; its D3D adapter probe is compiled out for
    # the dedicated target (there is no renderer and no d3d9 import).
    "${SRC_DIR}/win32/win_configure.cpp"
    "${SRC_DIR}/win32/win_configure.h"

    # ----- platform entry point and the null client/renderer/audio surface -----
    "${SRC_DIR}/dedicated/dedicated_main.cpp"
    "${SRC_DIR}/dedicated/dedicated_null.cpp"
    "${SRC_DIR}/dedicated/dedicated_stubs.cpp"
)
