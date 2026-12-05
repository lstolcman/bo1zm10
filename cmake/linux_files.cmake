# Task 70: source whitelist for the native Linux 32-bit dedicated server.
#
# It starts from the task 69 Windows whitelist (cmake/dedicated_files.cmake) and
# replaces the Windows platform layer with src/linux. Only the Win32 translation
# units that are portable through the shim stay:
#   win_common.cpp      directory scan + critical sections (POSIX shims)
#   win_shared.cpp      Sys_Milliseconds (one BO1_LINUX rounding branch)
#   win_localize.cpp    localization.txt reader (FILE API only)
#   win_net.cpp         the game's entire UDP transport (BSD sockets; 3 small
#                       BO1_LINUX branches: SOL_SOCKET, fd_set, sin_addr)
#   win_tasks.cpp       Demoneware overlapped-task bookkeeping
#   win_workercmds.cpp  worker command queue
#   win_splash.cpp      g_splashWnd is always NULL; DestroyWindow/ShowWindow no-ops
#
# Excluded Windows-only TUs (a real renderer/main/crash UI is absent on Linux):
#   win_main.cpp, win_syscon.cpp, win_wndproc.cpp, win_configure.cpp,
#   win_mini_dumper.cpp, win_crashdump.cpp.
#
# dedicated_main.cpp is replaced by src/linux/linux_main.cpp. dedicated_null.cpp
# and dedicated_stubs.cpp are shared: they contain no D3D call, only the typed
# null definitions of the client/renderer surface, and compile against the
# type-only bo1_d3d_types.h selected by the BO1_LINUX branches in the gfx headers.

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/dedicated_files.cmake)

set(BO1_LINUX_DEDICATED_FILES ${BO1_DEDICATED_FILES})

list(REMOVE_ITEM BO1_LINUX_DEDICATED_FILES
    "${SRC_DIR}/win32/win_main.cpp"
    "${SRC_DIR}/win32/win_main.h"
    "${SRC_DIR}/win32/win_syscon.cpp"
    "${SRC_DIR}/win32/win_syscon.h"
    "${SRC_DIR}/win32/win_wndproc.cpp"
    "${SRC_DIR}/win32/win_wndproc.h"
    "${SRC_DIR}/win32/win_configure.cpp"
    "${SRC_DIR}/win32/win_configure.h"
    "${SRC_DIR}/win32/win_mini_dumper.cpp"
    "${SRC_DIR}/win32/win_mini_dumper.h"
    "${SRC_DIR}/win32/win_crashdump.cpp"
    "${SRC_DIR}/win32/win_crashdump.h"
    "${SRC_DIR}/dedicated/dedicated_main.cpp"
)

list(APPEND BO1_LINUX_DEDICATED_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/linux/linux_main.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/linux/linux_platform.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/linux/linux_console.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/linux/linux_stubs.cpp"
)
