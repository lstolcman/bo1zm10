# Task 11c: native Linux dedicated server (BO1_PLATFORM=linux).
# This target is 32-bit (the same pointer/struct layout work as the Win32 engine)
# and links no renderer, no sound driver, no local client and no X11.

enable_language(ASM)
set(BIN_NAME "BO1ZombiesDed")
set(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(TL_DIR  "${CMAKE_CURRENT_SOURCE_DIR}/tl")
set(DW_DIR  "${CMAKE_CURRENT_SOURCE_DIR}/DemonWare")
set(BO1_LINUX_SKIP_TARGET ON)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake_files.cmake)

# Windows/client-only modules are not part of the dedicated server.
set(BO1_LINUX_SOURCES
    ${DW_DEMONWAREROOT_FILES}
    ${DW_BDCORE_FILES}
    ${DW_BDPLATFORM_FILES}
    ${DW_FILES}
    ${DYNENTITY_FILES}
    ${EFFECTSCORE_FILES}
    ${AIM_ASSIST_FILES}
    ${BGAME_FILES}
    ${CLIENTSCRIPT_FILES}
    ${COMMON_FILES}
    ${DATABASE_FILES}
    ${DDL_FILES}
    ${FLAME_FILES}
    ${GAME_FILES}
    ${GAME_MP_FILES}
    ${GAME_SP_FILES}
    ${GLASS_FILES}
    ${IK_FILES}
    ${JPEG_FILES}
    ${LIBS_FILES}
    ${MINILZO_FILES}
    ${MONKEY_FILES}
    ${PHYSICS_FILES}
    ${QCOMMON_FILES}
    ${RAGDOLL_FILES}
    ${SERVER_FILES}
    ${SERVER_MP_FILES}
    ${STRINGED_FILES}
    ${TURRET_FILES}
    ${UNIVERSAL_FILES}
    ${VEHICLE_FILES}
    ${XANIM_FILES}
    ${ZLIB_FILES}
    ${TL_TLROOT_FILES}
    ${TL_BASE_FILES}
    ${TL_JOBQUEUE_FILES}
    ${TL_PHYSICS_FILES}
)

# The platform layer: POSIX implementations of the Win32 APIs the server uses,
# plus the server console and main loop.
list(APPEND BO1_LINUX_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/linux/linux_main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/linux/linux_platform.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/linux/linux_console.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/linux/linux_server_glue.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/linux/linux_weak_stubs.S
    ${CMAKE_CURRENT_SOURCE_DIR}/src/client_mp/g_client_mp.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/client_mp/sv_client_mp.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/physics/phys_render.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/win32/win_common.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/win32/win_shared.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/win32/win_localize.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/win32/win_net.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/win32/win_tasks.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/win32/win_workercmds.cpp
)

# The renderer, the client-side glass pass and the UI expression engine are not
# used by a dedicated zombie server. Excluding them keeps the link surface to
# the server/game core.
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/gfx_d3d/")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/glass/glass_renderer\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/glass/glass_client\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/glass/glass_shard\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/physics/phys_render\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/DynEntity/DynEntity_client\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/flame/")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/aim_assist/")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/bgame/bg_unlockable_items\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/bgame/bg_emblems\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/bgame/bg_wind\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/vehicle/")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/universal/com_expressions\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/universal/com_expressions_eval\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/qcommon/radiant_remote\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/EffectsCore/fx_draw\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/EffectsCore/fx_marks\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/EffectsCore/fx_sprite\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/EffectsCore/fx_postlight\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/EffectsCore/fx_sort\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/EffectsCore/fx_profile\\.cpp$")
# These SP-only client helpers need the renderer/UI; the zombie server does not.
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/game_sp/g_sp_client\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/game_sp/g_sp_headless_replay\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/game_sp/g_sp_playtrace\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/game_sp/g_sp_savegame\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/game_sp/g_sp_loadgame\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/game_sp/g_sp_headless_dice\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/game_sp/g_sp_headless_move\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/game_sp/g_sp_headless_throw\\.cpp$")
list(FILTER BO1_LINUX_SOURCES EXCLUDE REGEX "/game_sp/g_sp_headless_labs\\.cpp$")

add_executable(${BIN_NAME} ${BO1_LINUX_SOURCES})

target_compile_definitions(${BIN_NAME} PRIVATE
    _GNU_SOURCE
    BO1_MP
    BO1_LINUX
    BO1_DEDICATED
    NDEBUG
    _CRT_SECURE_NO_WARNINGS
)
target_include_directories(${BIN_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/libs
    ${CMAKE_CURRENT_SOURCE_DIR}/src/libs/libtomcrypt-1.17/src/headers
    ${CMAKE_CURRENT_SOURCE_DIR}/src/libs/libtommath-1.0
    ${CMAKE_CURRENT_SOURCE_DIR}/src/linux/include
)
# The Win32/POSIX shim headers (windows.h, d3d9.h, winsock2.h, ...).
target_include_directories(${BIN_NAME} BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/linux/include)

target_compile_options(${BIN_NAME} PRIVATE
    -m32
    -msse2
    -mfpmath=387
    -malign-double
    -fshort-wchar
    -fno-strict-aliasing
    -fno-delete-null-pointer-checks
    -fpermissive
    -Wno-narrowing
    -Wno-attributes
    -Wno-volatile
    -Wno-invalid-offsetof
    -Wno-write-strings
    -Wno-deprecated-declarations
    -Wno-sign-compare
    -Wno-unused-result
    -Wno-unused-variable
    -Wno-unused-but-set-variable
    -include ${CMAKE_CURRENT_SOURCE_DIR}/src/linux/include/bo1_compat.h
)
target_link_options(${BIN_NAME} PRIVATE -m32 -Wl,--no-demangle)
target_link_libraries(${BIN_NAME} PRIVATE pthread dl m)

set_target_properties(${BIN_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

# The run folder holds the binary plus symlinks to the /mnt/c game data and the
# repo mods; no game file is copied.
add_custom_command(TARGET ${BIN_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/run"
    COMMAND ${CMAKE_COMMAND} -E create_symlink "${CMAKE_BINARY_DIR}/${BIN_NAME}" "${CMAKE_BINARY_DIR}/run/${BIN_NAME}"
    COMMENT "Linux dedicated server: binary in build-linux/run (game data symlinked separately)"
)
