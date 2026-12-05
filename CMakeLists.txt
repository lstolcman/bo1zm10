cmake_minimum_required(VERSION 3.18)
# Debug, Release, and Profile: Release plus the Tracy profiler (TRACY_ON_DEMAND, so it costs almost nothing until the
# Tracy 0.13.x viewer connects). Profile writes BO1Zombies_profile.exe next to the Release exe, so it runs from the same
# folder (Play.bat profile). The multi-config list and the VS platform only exist on a Windows host; the Linux
# dedicated build (Task 70) is a single-config Ninja/Make build and must not inherit either.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set(CMAKE_CONFIGURATION_TYPES "Debug;Release;Profile")
    # The engine is 32-bit: the VS generator picks its platform at project(), so the Win32 platform must
    # be a cache variable set before it. A plain set() after project() is too late and the build then
    # targets x64, which fails on x86-only code (inline asm, _CONTEXT.Eip/Ebp, __readfsdword, SSE _si64
    # intrinsics). FORCE so a stale cache cannot keep the wrong platform.
    set(CMAKE_GENERATOR_PLATFORM "Win32" CACHE STRING "VS generator platform (32-bit engine)" FORCE)
endif()
project(BO1Zombies)

set(BIN_NAME "BO1Zombies")

set(CMAKE_CXX_STANDARD 20)

set(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(TL_DIR  "${CMAKE_CURRENT_SOURCE_DIR}/tl")
set(DW_DIR  "${CMAKE_CURRENT_SOURCE_DIR}/DemonWare")

# Task 70: on Linux only the source group variables are wanted from
# cmake_files.cmake; the Windows client target is created after the Linux branch
# would have returned, but cmake_files is included first, so tell it to skip the
# target. Windows never sets this variable.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(BO1_LINUX_SKIP_TARGET ON)
endif()

include(cmake_files.cmake)

# ----- Generated build info (Task 16c) -----
# cmake/build_info.cmake queries git and writes <build>/generated/bo1_build_info.h
# (stable identity) and bo1_build_time.h (build wall-clock) at configure time; the
# bo1_build_info target refreshes both on every build so a commit, a tracked
# modification or a new build time is reflected without a manual CMake re-run.
# -DBO1_GIT_EXECUTABLE=<path> overrides the detected git; an empty value
# (-DBO1_GIT_EXECUTABLE=) simulates a machine without git (SHA becomes "unknown").
set(BO1_GIT_EXECUTABLE "AUTO" CACHE STRING
    "git.exe for the generated build info (AUTO = detect; empty = simulate no git)")
include(cmake/build_info.cmake)
set(BO1_BUILD_INFO_HEADER "${CMAKE_BINARY_DIR}/generated/bo1_build_info.h")
set(BO1_BUILD_TIME_HEADER "${CMAKE_BINARY_DIR}/generated/bo1_build_time.h")

# ----- Task 70: native Linux 32-bit dedicated server -----
# On Linux the whole Windows client/dedicated configuration below is skipped:
# no MSVC flags, no DXSDK, no Windows libraries. The Linux target is configured
# from cmake/linux_dedicated.cmake with -DCMAKE_TOOLCHAIN_FILE=cmake/linux-i386.cmake.
# The Windows cache and target set are unchanged (this branch is not taken).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(cmake/linux_dedicated.cmake)
    return()
endif()

# phys_gjk.cpp specific flag (experimental)
set_source_files_properties(
    "${SRC_DIR}/physics/phys_gjk.cpp"
    PROPERTIES
    COMPILE_OPTIONS "/arch:IA32"
)

# MSVC 19.43 (VS 2022 17.13) crashes in c2.dll (access violation, fault offset 0x56aa6, "Generating Code...") when
# optimizing rb_draw3d.cpp; 19.44 (17.14) compiles it fine. Older toolsets get /Od for that file, the rest keeps /O2.
# Paths are under src/.
if(MSVC AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 19.44)
    set(NO_OPT_SOURCES
        gfx_d3d/rb_draw3d.cpp
    )
    foreach(f ${NO_OPT_SOURCES})
        set_source_files_properties("${SRC_DIR}/${f}" PROPERTIES COMPILE_OPTIONS "/Od")
    endforeach()
endif()

# ----- Preprocessor Defines -----
# Common to both Debug and Release
target_compile_definitions(BO1Zombies PUBLIC
    WIN32
    _CONSOLE
    BO1_MP
    _CRT_SECURE_NO_WARNINGS
    _WINSOCK_NO_DEPRECATED_NO_WARNINGS
)
# Debug-only
target_compile_definitions(BO1Zombies PUBLIC
    $<$<CONFIG:Debug>:_DEBUG>
)
# Debug and Profile: Tracy. The client listens on 127.0.0.1 only (no firewall prompt, nothing on the network), so run
# the viewer on the same PC.
target_compile_definitions(BO1Zombies PUBLIC
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:Profile>>:TRACY_ENABLE>
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:Profile>>:TRACY_ON_DEMAND>
    $<$<OR:$<CONFIG:Debug>,$<CONFIG:Profile>>:TRACY_ONLY_LOCALHOST>
)
# Release and Profile
target_compile_definitions(BO1Zombies PUBLIC
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

# ----- Include directories -----
target_include_directories(BO1Zombies PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(BO1Zombies PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_include_directories(BO1Zombies PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs")
target_include_directories(BO1Zombies PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs/libtomcrypt-1.17/src/headers")
target_include_directories(BO1Zombies PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs/libtommath-1.0")
target_include_directories(BO1Zombies PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs/libvpx-1.5.0/include")
target_include_directories(BO1Zombies PUBLIC "${CMAKE_BINARY_DIR}/generated")
# DXSDK_DIR: the June 2010 DirectX SDK root (Include/, Lib/x86/). Defaults to its installer's path;
# pass -DDXSDK_DIR=<dir> to use an extracted copy instead.
set(DXSDK_DIR "C:/Program Files (x86)/Microsoft DirectX SDK (June 2010)" CACHE PATH "June 2010 DirectX SDK root")
target_include_directories(BO1Zombies PUBLIC "${DXSDK_DIR}/Include")

# Task 16c: Release/Debug/Profile from the generator ($<CONFIG> cannot be expanded
# by configure_file), and recompile the sources that expand the BO1_BUILD_* macros
# when the generated headers change. MSBuild does not reliably track a header that a
# custom target rewrites in the same build, so both com_buildinfo.cpp (the banner/title)
# and win_crashdump.cpp (the crash folder name, crash.txt identity) list them explicitly;
# without the second entry an incremental rebuild keeps the previous commit's short in
# crash reports. The custom target runs before the compiler reads the headers.
# The wall-clock macros live in bo1_build_time.h, which changes on every build and is
# included only by those two files. The other eight translation units that include
# com_buildinfo.h depend on the stable bo1_build_info.h, so an unchanged rebuild
# recompiles two files instead of ten.
target_compile_definitions(BO1Zombies PRIVATE BO1_BUILD_CONFIG="$<CONFIG>")
set_source_files_properties(
    "${SRC_DIR}/universal/com_buildinfo.cpp"
    "${SRC_DIR}/win32/win_crashdump.cpp"
    PROPERTIES OBJECT_DEPENDS "${BO1_BUILD_INFO_HEADER};${BO1_BUILD_TIME_HEADER}")
add_dependencies(BO1Zombies bo1_build_info)

# ----- Library directories -----
target_link_directories(BO1Zombies PUBLIC "${DXSDK_DIR}/Lib/x86")
target_link_directories(BO1Zombies PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs/libvpx-1.5.0")
target_link_directories(BO1Zombies PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/steam/redistributable_bin")
target_link_directories(BO1Zombies PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/binklib")
target_link_directories(BO1Zombies PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/nvapi")

# ----- Warning suppression (Task 41) -----
# Every warning site in the project is decompiled or third-party source that is byte-identical to the
# read-only `bo1-zombies-decompiled` tree at the same line. "Fixing" a site in the source would change
# rounding, struct layout, the ABI or printf behaviour, so the codes are disabled at compile time
# instead: this changes diagnostics only, never behaviour, and no file under src/ is touched.
#
# The first list is the inventory of the last Release log that was believed complete
# (`%TEMP%\opencode\t36-build-1.log`, 1360 warnings in the categories below). That log was in fact an
# incremental build - only 11 translation units were compiled - so the first truly full rebuild
# (1254 TUs, Task 41) reported 952 more sites in the same upstream files; their codes are the second
# list. Both lists are needed to reach a warning-free build.
#   C4244/C4305/C4056  narrowing conversions (int/float/double, __int64) from decompiled literals
#                      - never rewrite those literals.
#   C4359/C4369/C4099  alignment specifier, enum underlying size, struct-vs-class naming
#                      - never change a declaration.
#   C4002/C4101/C4273/C4005/C4018/C4302/C4477
#                      macro and third-party/header noise from the 2010 code base: too many
#                      arguments to a macro, unreferenced locals, inconsistent DLL linkage,
#                      macro redefinition, signed/unsigned compare, pointer truncation,
#                      printf format mismatch.
#   C4838/C4309/C4267  narrowing in braced initialisers, truncated constants and size_t -> smaller
#                      conversions (C4838/C4309 are the braced/constant form of C4244/C4305).
#   C4805/C4804        bool/BOOL/int mixed in '=='/'|' - the decompiler kept the 2010 BOOL idioms.
#   C4530              a C++ try/except in CubeMapGenLib and MSVC's own <vector> without /EHsc;
#                      adding /EHsc would change code generation, so it stays off.
#   C4102              unreferenced labels left by the decompiler's goto structure.
#   C4778/C4474        the decompiled `_snprintf("fog.colorScale = %.4", value)` format string.
#   C5056/C4390        array-identity compare and empty controlled statement, both upstream verbatim.
#   C4133/C4013        C sources (jpeg, libtomcrypt) with pre-ANSI prototypes/pointers.
#   C4717              q_shared.cpp:110 `LittleLong64` self-calls: the decompiler turned the commented
#                      2010 swap-table entry (`LittleLong64 = Long64NoSwap`, a no-op on x86) into a
#                      function; reached only by the unused Steam-auth path, file is upstream verbatim.
#   C4715              cscr_animtree.cpp:1999 `ParseBottomRankExpr`'s `//return 0;` after the fatal
#                      AnimTreeCompileError, upstream verbatim.
# One space-separated string on purpose: the variable is expanded inside the CMAKE_*_FLAGS_* strings
# below, and a CMake list would put semicolons into the compiler command line.
set(MSVC_WARNING_DISABLES "/wd4244 /wd4305 /wd4056 /wd4359 /wd4369 /wd4099 /wd4002 /wd4101 /wd4273 /wd4005 /wd4018 /wd4302 /wd4477 /wd4838 /wd4309 /wd4267 /wd4805 /wd4804 /wd4530 /wd4102 /wd4778 /wd4474 /wd5056 /wd4390 /wd4133 /wd4013 /wd4717 /wd4715")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /MT  /O2 /MP /W3 ${MSVC_WARNING_DISABLES} /permissive")
set(CMAKE_CXX_FLAGS_DEBUG   "${CMAKE_CXX_FLAGS_DEBUG} /MTd /Od /MP /W3 ${MSVC_WARNING_DISABLES} /permissive")
# The same codes for the C sources (jpeg, zlib, libtomcrypt); without this their /W3 warnings remain.
set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} ${MSVC_WARNING_DISABLES}")
set(CMAKE_C_FLAGS_DEBUG   "${CMAKE_C_FLAGS_DEBUG} ${MSVC_WARNING_DISABLES}")
# LNK4075 ("ignoring /INCREMENTAL due to /LTCG") in Release/Profile: an /LTCG link cannot be
# incremental, so drop the incremental-link request (the VS generator writes it from this flag)
# instead of suppressing the diagnostic.
set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /INCREMENTAL:NO")
# Profile compiles and links exactly like Release
set(CMAKE_CXX_FLAGS_PROFILE        "${CMAKE_CXX_FLAGS_RELEASE}")
set(CMAKE_C_FLAGS_PROFILE          "${CMAKE_C_FLAGS_RELEASE}")
set(CMAKE_EXE_LINKER_FLAGS_PROFILE "${CMAKE_EXE_LINKER_FLAGS_RELEASE}")

# Whole-program optimisation (Release and Profile): /GL compiles to an intermediate form and the linker optimises
# across files (inlining between translation units, dropping unreferenced code with /OPT:REF, which /DEBUG otherwise
# turns off). /LTCG:INCREMENTAL regenerates only the functions whose inputs changed, so a one-file edit still links
# quickly. No /OPT:ICF: folding identical functions would make crash offsets symbolize to the wrong name.
# -DBO1_LTCG=OFF for the plain per-file /O2 build.
option(BO1_LTCG "Whole-program optimisation (/GL + /LTCG) for Release and Profile" ON)
if(MSVC AND BO1_LTCG)
    target_compile_options(BO1Zombies PRIVATE $<$<NOT:$<CONFIG:Debug>>:/GL>)
    target_link_options(BO1Zombies PRIVATE "$<$<NOT:$<CONFIG:Debug>>:/LTCG:INCREMENTAL;/OPT:REF;/CGTHREADS:8>")
endif()

if (MSVC AND WIN32 AND NOT MSVC_VERSION VERSION_LESS 142)
    target_link_options(BO1Zombies PRIVATE $<$<CONFIG:Debug>:/INCREMENTAL>)
    target_compile_options(BO1Zombies PRIVATE $<$<CONFIG:Debug>:/ZI>)

    set(CMAKE_CXX_FLAGS_DEBUG           "${CMAKE_CXX_FLAGS_DEBUG} /SAFESEH:NO")
    set(CMAKE_EXE_LINKER_FLAGS_DEBUG    "${CMAKE_EXE_LINKER_FLAGS_DEBUG} /SAFESEH:NO")
    set(CMAKE_SHARED_LINKER_FLAGS_DEBUG "${CMAKE_SHARED_LINKER_FLAGS_DEBUG} /SAFESEH:NO")
    set(CMAKE_MODULE_LINKER_FLAGS_DEBUG "${CMAKE_MODULE_LINKER_FLAGS_DEBUG} /SAFESEH:NO")
endif()

# ----- libcurl (issue #21: non-blocking HTTPS) -----
# libs/curl is a git submodule pinned to curl 8.13.0 (tag curl-8_13_0). A fresh
# clone needs `git submodule update --init libs/curl`. Licence: libs/curl/COPYING.
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/curl/CMakeLists.txt")
    message(FATAL_ERROR "libs/curl is empty: run `git submodule update --init libs/curl`")
endif()

# libcurl is a static library, Schannel TLS (the Windows certificate store, so
# no CA bundle), no zlib/brotli/zstd/PSL/SSH/HTTP2 and no non-HTTP protocol.
# CACHE ... FORCE so a stale cache or a stray -D cannot silently flip one of
# these.
set(BUILD_SHARED_LIBS OFF           CACHE BOOL "Build shared libraries" FORCE)
set(BUILD_STATIC_LIBS ON            CACHE BOOL "Build static libraries" FORCE)
set(BUILD_CURL_EXE OFF              CACHE BOOL "Build curl executable" FORCE)
set(BUILD_STATIC_CURL OFF           CACHE BOOL "Build curl executable with static libcurl" FORCE)
set(BUILD_TESTING OFF               CACHE BOOL "Build tests" FORCE)
set(BUILD_EXAMPLES OFF              CACHE BOOL "Build libcurl examples" FORCE)
set(BUILD_LIBCURL_DOCS OFF          CACHE BOOL "Build libcurl man pages" FORCE)
set(BUILD_MISC_DOCS OFF             CACHE BOOL "Build misc man pages" FORCE)
set(ENABLE_CURL_MANUAL OFF          CACHE BOOL "Build the curl manual" FORCE)
# OFF: keep libcurl on the engine's actual runtime. The engine is /MD because
# CMake's RuntimeLibrary property (MultiThreadedDLL) overrides the /MT appended
# to CMAKE_CXX_FLAGS_RELEASE. libcurl is still a static library (above); only
# its CRT matches the engine, so the link has no LNK4098.
set(CURL_STATIC_CRT OFF             CACHE BOOL "Build libcurl with static CRT (/MT); OFF matches the engine's dynamic CRT (/MD)" FORCE)
set(CURL_USE_SCHANNEL ON            CACHE BOOL "Enable Windows native SSL/TLS" FORCE)
set(CURL_WINDOWS_SSPI ON            CACHE BOOL "Enable SSPI on Windows" FORCE)
set(CURL_USE_OPENSSL OFF            CACHE BOOL "Enable OpenSSL for SSL/TLS" FORCE)
set(CURL_USE_LIBPSL OFF             CACHE BOOL "Use libpsl" FORCE)
set(CURL_ZLIB OFF                   CACHE BOOL "Use zlib" FORCE)
set(CURL_BROTLI OFF                 CACHE BOOL "Use brotli" FORCE)
set(CURL_ZSTD OFF                   CACHE BOOL "Use zstd" FORCE)
set(CURL_USE_LIBSSH2 OFF            CACHE BOOL "Use libssh2" FORCE)
set(CURL_USE_LIBSSH OFF             CACHE BOOL "Use libssh" FORCE)
set(USE_NGHTTP2 OFF                 CACHE BOOL "Use nghttp2" FORCE)
set(USE_NGTCP2 OFF                  CACHE BOOL "Use ngtcp2" FORCE)
set(USE_QUICHE OFF                  CACHE BOOL "Use quiche" FORCE)
set(USE_MSH3 OFF                    CACHE BOOL "Use msh3" FORCE)
set(USE_LIBIDN2 OFF                 CACHE BOOL "Use libidn2" FORCE)
# HTTP(S) only. HTTP_ONLY already forces all of these; the explicit entries keep
# the intent visible and survive if the upstream aggregate ever changes.
set(HTTP_ONLY ON                    CACHE BOOL "Disable all protocols except HTTP" FORCE)
set(CURL_DISABLE_FTP ON             CACHE BOOL "Disable FTP" FORCE)
set(CURL_DISABLE_FILE ON            CACHE BOOL "Disable FILE" FORCE)
set(CURL_DISABLE_LDAP ON            CACHE BOOL "Disable LDAP" FORCE)
set(CURL_DISABLE_LDAPS ON           CACHE BOOL "Disable LDAPS" FORCE)
set(CURL_DISABLE_IMAP ON            CACHE BOOL "Disable IMAP" FORCE)
set(CURL_DISABLE_POP3 ON            CACHE BOOL "Disable POP3" FORCE)
set(CURL_DISABLE_SMTP ON            CACHE BOOL "Disable SMTP" FORCE)
set(CURL_DISABLE_RTSP ON            CACHE BOOL "Disable RTSP" FORCE)
set(CURL_DISABLE_SMB ON             CACHE BOOL "Disable SMB" FORCE)
set(CURL_DISABLE_MQTT ON            CACHE BOOL "Disable MQTT" FORCE)
set(CURL_DISABLE_TELNET ON          CACHE BOOL "Disable TELNET" FORCE)
set(CURL_DISABLE_TFTP ON            CACHE BOOL "Disable TFTP" FORCE)
set(CURL_DISABLE_GOPHER ON          CACHE BOOL "Disable GOPHER" FORCE)
set(CURL_DISABLE_DICT ON            CACHE BOOL "Disable DICT" FORCE)
set(CURL_DISABLE_IPFS ON            CACHE BOOL "Disable IPFS" FORCE)
set(CURL_DISABLE_WEBSOCKETS ON      CACHE BOOL "Disable WebSocket" FORCE)
set(CURL_DISABLE_DOH ON             CACHE BOOL "Disable DNS-over-HTTPS" FORCE)

add_subdirectory(libs/curl EXCLUDE_FROM_ALL)

# ----- Links -----
target_link_libraries(BO1Zombies PUBLIC
    steam_api.lib
    binkw32.lib
    nvapi.lib
    d3d9.lib
    ws2_32.lib
    dxguid.lib
    dsound.lib
    winmm.lib
    xinput.lib
    xapobase.lib
    dxerr.lib
    libvpx.lib
    # Task 16b: crash bundle (SHGetKnownFolderPath/SHCreateDirectoryEx + CoTaskMemFree,
    # EnumProcessModules, registry reads, TaskDialogIndirect + MessageBox fallback).
    shell32.lib
    ole32.lib
    advapi32.lib
    psapi.lib
    comctl32.lib
    user32.lib
    gdi32.lib
    # June-2010 DirectX SDK libs (xapobase, dxerr) reference pre-VS2015 CRT
    # symbols (_vsnprintf, etc.) that the modern UCRT no longer exports.
    # legacy_stdio_definitions.lib provides shims so those static libs link.
    legacy_stdio_definitions.lib
)
# Issue #21: static libcurl from libs/curl. CURL_STATICLIB stops curl.h from
# declaring the API dllimport, which would otherwise fail against the .lib.
target_link_libraries(BO1Zombies PRIVATE libcurl)
target_compile_definitions(BO1Zombies PRIVATE CURL_STATICLIB)
# ----- Debug Links -----
target_link_libraries(BO1Zombies PUBLIC $<$<CONFIG:Debug>:d3dx9d.lib>)
# ----- Release and Profile Links -----
target_link_libraries(BO1Zombies PUBLIC $<$<NOT:$<CONFIG:Debug>>:d3dx9.lib>)
target_link_options(BO1Zombies PRIVATE /machine:x86)
# LNK4099: libvpx.lib is the prebuilt upstream libvpx 1.5.0 binary and ships no libvpx.pdb, so
# every one of its 100 objects warns on `/DEBUG` links. The PDB cannot be produced here, and the
# static lib's CodeView is irrelevant for our own symbolization; suppress the lookup.
target_link_options(BO1Zombies PRIVATE "/ignore:4099")

# ----- Linker Options -----
# /DYNAMICBASE:NO - Turning this off causes directx to crash "directx has encountered an unrecoverable error". 
# /LARGEADDRESSAWARE - for convenience (4gb)
# /DEBUG - PDB for both configs 
target_link_options(BO1Zombies PRIVATE /DYNAMICBASE:NO /LARGEADDRESSAWARE /DEBUG)
# Debug: full PDB with locals/types. /ZI + /INCREMENTAL already produce one, but spell out /DEBUG:FULL so a
# generator or VS update cannot silently switch Debug to /DEBUG:FASTLINK (a fastlink PDB has public symbols only
# and cdb then says "Private symbols (symbols.pri) are required for locals"). Comes after /DEBUG so it wins.
target_link_options(BO1Zombies PRIVATE $<$<CONFIG:Debug>:/DEBUG:FULL>)

set_target_properties(BO1Zombies PROPERTIES WIN32_EXECUTABLE TRUE)
# Profile: build\Release\BO1Zombies_profile.exe (+ .pdb), beside the Release exe and its game files
set_target_properties(BO1Zombies PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY_PROFILE "${CMAKE_BINARY_DIR}/Release"
    OUTPUT_NAME_PROFILE "${BIN_NAME}_profile"
)
# Set the VS debugger's working directory to the exe's folder for whichever config is active
set_target_properties(BO1Zombies PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:BO1Zombies>"
)

# Mods live apart from the base game: mods/<name>/ is copied next to the exe on every build and is only
# loaded with +set fs_game mods/<name> (see mods/sandbox/README.md), or several at once with +set fs_mods "a b c"
# (mods/_stack/maps/_modstack.gsc). Without fs_game / fs_mods nothing in it is read.
add_custom_target(copy_mods ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/mods" "$<TARGET_FILE_DIR:BO1Zombies>/mods"
    COMMENT "Copying mods/ to the run folder")

# Base-game data files the install does not carry (data/main/ -> main/ next to the exe), e.g. playlists_sp.info,
# the offline stand-in for the retail online WAD entry (see BG_SetZombieExternalDvars in src/bgame/bg_misc.cpp).
add_custom_target(copy_base_data ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/data/main" "$<TARGET_FILE_DIR:BO1Zombies>/main"
    COMMENT "Copying data/main/ to the run folder")

# Keep the build machine's folder out of the binary: source paths in asserts are trimmed to the project and the
# PDB is referenced by file name only.
file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}" BO1_SOURCE_DIR_NATIVE)
target_compile_options(BO1Zombies PRIVATE "/d1trimfile:${BO1_SOURCE_DIR_NATIVE}")
# Task 16b: keep the CodeView PDB name equal to the file next to the exe. The
# previous %_PDB% form reached link.exe as %%_PDB%% through MSBuild and produced
# the literal name "%%%BO1Zombies.pdb%%%", so crash symbolization could not find
# the PDB. The output name is fixed (BO1Zombies.pdb, and BO1Zombies_profile.pdb
# for the Profile exe via %_PDB% below).
target_link_options(BO1Zombies PRIVATE "/PDBALTPATH:$<TARGET_PDB_FILE_NAME:BO1Zombies>")

# ----- Task 69: server-only executable -----
# A second target built from the whitelist in cmake/dedicated_files.cmake. It is a
# console-subsystem program (WIN32_EXECUTABLE FALSE, CRT entry point main) started
# by src/dedicated/dedicated_main.cpp, which forwards the raw command-line tail to
# the existing WinMain. BO1_DEDICATED makes IsDedicatedServer() compile-time true
# and DEFAULT_CFG "default_dedicated.cfg". The client target above is unchanged.
option(BO1_BUILD_DEDICATED "Build bo1zombies_dedicated (server only, no renderer/DirectX/audio/input)" ON)

if(BO1_BUILD_DEDICATED)
    include(cmake/dedicated_files.cmake)

    add_executable(bo1zombies_dedicated ${BO1_DEDICATED_FILES})
    set_target_properties(bo1zombies_dedicated PROPERTIES WIN32_EXECUTABLE FALSE)

    target_compile_definitions(bo1zombies_dedicated PUBLIC
        WIN32
        _CONSOLE
        BO1_MP
        BO1_DEDICATED
        _CRT_SECURE_NO_WARNINGS
        _WINSOCK_NO_DEPRECATED_NO_WARNINGS
    )
    target_compile_definitions(bo1zombies_dedicated PUBLIC
        $<$<CONFIG:Debug>:_DEBUG>
    )
    target_compile_definitions(bo1zombies_dedicated PUBLIC
        $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
    )
    # Issue #21: the dedicated server uploads crash bundles through the same static
    # libcurl as the client. CURL_STATICLIB stops curl.h declaring dllimport.
    target_compile_definitions(bo1zombies_dedicated PRIVATE CURL_STATICLIB)
    target_compile_definitions(bo1zombies_dedicated PRIVATE BO1_BUILD_CONFIG="$<CONFIG>")

    # Same include set as the client minus the June-2010 DirectX SDK: no renderer,
    # sound device, XAudio2/XAPO or d3dx9 header is part of the dedicated build.
    target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
    target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs")
    target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs/libtomcrypt-1.17/src/headers")
    target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs/libtommath-1.0")
    target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs/libvpx-1.5.0/include")
    target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_BINARY_DIR}/generated")
    # The DXSDK Include path is compile-time only: shared game headers include
    # sound/snd.h -> snd_dsp.h -> snd_driver_xaudio2_dsp.h, which includes
    # XAPOBase.h/XAudio2.h. No DXSDK library is linked and no DXSDK TU is built.
    target_include_directories(bo1zombies_dedicated PUBLIC "${DXSDK_DIR}/Include")

    # Task 16c: the banner uses the generated build identity; refresh it on every
    # build exactly like the client target. Only com_buildinfo.cpp includes the
    # wall-clock header.
    set_source_files_properties(
        "${SRC_DIR}/universal/com_buildinfo.cpp"
        PROPERTIES OBJECT_DEPENDS "${BO1_BUILD_INFO_HEADER};${BO1_BUILD_TIME_HEADER}")
    add_dependencies(bo1zombies_dedicated bo1_build_info)

    # The dedicated target deliberately does not use /GL + /LTCG. With whole-program
    # optimisation the linker resolves every reference in every IL module before it can
    # drop the shared game code's client-only functions. Plain /O2 with /Gy + /OPT:REF
    # discards each unreferenced function COMDAT before symbol resolution, so the client
    # surface that a dedicated server cannot reach does not become an unresolved external.
    target_compile_options(bo1zombies_dedicated PRIVATE /Gy)
    target_link_options(bo1zombies_dedicated PRIVATE /OPT:REF)
    if (MSVC AND WIN32 AND NOT MSVC_VERSION VERSION_LESS 142)
        target_link_options(bo1zombies_dedicated PRIVATE $<$<CONFIG:Debug>:/INCREMENTAL>)
        target_compile_options(bo1zombies_dedicated PRIVATE $<$<CONFIG:Debug>:/ZI>)
    endif()

    # Reduced link set: no d3d9/dxguid/d3dx9/dsound/xinput/xapobase/dxerr/binkw32/
    # nvapi/steam_api/libvpx. winmm is needed by timeBeginPeriod in Sys_Init.
    target_link_libraries(bo1zombies_dedicated PUBLIC
        ws2_32.lib
        winmm.lib
        shell32.lib
        ole32.lib
        advapi32.lib
        psapi.lib
        comctl32.lib
        user32.lib
        gdi32.lib
    )
    target_link_libraries(bo1zombies_dedicated PRIVATE libcurl)

    target_link_options(bo1zombies_dedicated PRIVATE /machine:x86)
    target_link_options(bo1zombies_dedicated PRIVATE "/ignore:4099")
    target_link_options(bo1zombies_dedicated PRIVATE /DYNAMICBASE:NO /LARGEADDRESSAWARE /DEBUG)
    target_link_options(bo1zombies_dedicated PRIVATE $<$<CONFIG:Debug>:/DEBUG:FULL>)
    target_compile_options(bo1zombies_dedicated PRIVATE "/d1trimfile:${BO1_SOURCE_DIR_NATIVE}")
    target_link_options(bo1zombies_dedicated PRIVATE "/PDBALTPATH:$<TARGET_PDB_FILE_NAME:bo1zombies_dedicated>")
    set_target_properties(bo1zombies_dedicated PROPERTIES
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:bo1zombies_dedicated>"
    )
endif()
