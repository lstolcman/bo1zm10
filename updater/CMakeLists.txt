cmake_minimum_required(VERSION 3.20)

project(bo1_updater LANGUAGES C CXX RC)

if(NOT WIN32)
  message(FATAL_ERROR "updater is a Windows-only console application")
endif()

if(NOT MSVC)
  message(FATAL_ERROR "updater is built with MSVC (static CRT, WinHTTP, BCrypt)")
endif()

get_filename_component(BO1_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(Z7_DIR "${BO1_REPO_ROOT}/libs/7zip/C")

# ----- Generated VERSIONINFO resource -----
# Reuse cmake/build_info.cmake (script mode) with the same git/build identity
# rules as BO1Zombies.exe: FileVersion/ProductVersion are <short7>-<config>[-dirty],
# numeric FILEVERSION/PRODUCTVERSION are the UTC build date YYYY,M,D,0.
set(BO1_BUILD_INFO_SCRIPT "${BO1_REPO_ROOT}/cmake/build_info.cmake")
set(BO1_UPDATER_BI_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/bo1_build_info.h")
set(BO1_UPDATER_BI_TIME_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/bo1_build_time.h")
set(BO1_UPDATER_VERSION_RC "${CMAKE_CURRENT_BINARY_DIR}/generated/updater_version.rc")
set(BO1_UPDATER_VERSION_RC_TEMPLATE "${CMAKE_CURRENT_SOURCE_DIR}/updater_version.rc.in")

find_package(Git QUIET)
if(Git_FOUND AND GIT_EXECUTABLE)
  set(BO1_UPDATER_GIT "${GIT_EXECUTABLE}")
else()
  find_program(BO1_UPDATER_GIT NAMES git git.exe)
endif()

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  set(BO1_UPDATER_ARCH "Win32")
else()
  set(BO1_UPDATER_ARCH "x64")
endif()
set(BO1_UPDATER_COMPILER "MSVC ${CMAKE_CXX_COMPILER_VERSION} (CMake ${CMAKE_VERSION})")

if(CMAKE_BUILD_TYPE)
  set(BO1_UPDATER_INITIAL_CONFIG "${CMAKE_BUILD_TYPE}")
elseif(CMAKE_CONFIGURATION_TYPES)
  list(GET CMAKE_CONFIGURATION_TYPES 0 BO1_UPDATER_INITIAL_CONFIG)
else()
  set(BO1_UPDATER_INITIAL_CONFIG "unknown")
endif()

execute_process(
  COMMAND "${CMAKE_COMMAND}"
    "-DBO1_BI_OUTPUT=${BO1_UPDATER_BI_OUTPUT}"
    "-DBO1_BI_TEMPLATE=${BO1_REPO_ROOT}/cmake/bo1_build_info.h.in"
    "-DBO1_BI_TIME_OUTPUT=${BO1_UPDATER_BI_TIME_OUTPUT}"
    "-DBO1_BI_TIME_TEMPLATE=${BO1_REPO_ROOT}/cmake/bo1_build_time.h.in"
    "-DBO1_BI_RC_OUTPUT=${BO1_UPDATER_VERSION_RC}"
    "-DBO1_BI_RC_TEMPLATE=${BO1_UPDATER_VERSION_RC_TEMPLATE}"
    "-DBO1_BI_CONFIG=${BO1_UPDATER_INITIAL_CONFIG}"
    "-DBO1_BI_SOURCE_DIR=${BO1_REPO_ROOT}"
    "-DBO1_BI_GIT=${BO1_UPDATER_GIT}"
    "-DBO1_BI_ARCH=${BO1_UPDATER_ARCH}"
    "-DBO1_BI_COMPILER=${BO1_UPDATER_COMPILER}"
    -P "${BO1_BUILD_INFO_SCRIPT}"
  RESULT_VARIABLE BO1_UPDATER_BI_RESULT)
if(NOT BO1_UPDATER_BI_RESULT EQUAL 0)
  message(FATAL_ERROR "failed to generate updater VERSIONINFO resource (${BO1_UPDATER_BI_RESULT})")
endif()

add_custom_target(updater_version ALL
  COMMAND "${CMAKE_COMMAND}"
    "-DBO1_BI_OUTPUT=${BO1_UPDATER_BI_OUTPUT}"
    "-DBO1_BI_TEMPLATE=${BO1_REPO_ROOT}/cmake/bo1_build_info.h.in"
    "-DBO1_BI_TIME_OUTPUT=${BO1_UPDATER_BI_TIME_OUTPUT}"
    "-DBO1_BI_TIME_TEMPLATE=${BO1_REPO_ROOT}/cmake/bo1_build_time.h.in"
    "-DBO1_BI_RC_OUTPUT=${BO1_UPDATER_VERSION_RC}"
    "-DBO1_BI_RC_TEMPLATE=${BO1_UPDATER_VERSION_RC_TEMPLATE}"
    "-DBO1_BI_CONFIG=$<CONFIG>"
    "-DBO1_BI_SOURCE_DIR=${BO1_REPO_ROOT}"
    "-DBO1_BI_GIT=${BO1_UPDATER_GIT}"
    "-DBO1_BI_ARCH=${BO1_UPDATER_ARCH}"
    "-DBO1_BI_COMPILER=${BO1_UPDATER_COMPILER}"
    -P "${BO1_BUILD_INFO_SCRIPT}"
  COMMENT "Refreshing updater VERSIONINFO (git commit/config/date)"
  VERBATIM)

set(Z7_SOURCES
  "${Z7_DIR}/7zAlloc.c"
  "${Z7_DIR}/7zArcIn.c"
  "${Z7_DIR}/7zBuf.c"
  "${Z7_DIR}/7zBuf2.c"
  "${Z7_DIR}/7zCrc.c"
  "${Z7_DIR}/7zCrcOpt.c"
  "${Z7_DIR}/7zDec.c"
  "${Z7_DIR}/7zFile.c"
  "${Z7_DIR}/7zStream.c"
  "${Z7_DIR}/Bcj2.c"
  "${Z7_DIR}/Bra.c"
  "${Z7_DIR}/Bra86.c"
  "${Z7_DIR}/BraIA64.c"
  "${Z7_DIR}/CpuArch.c"
  "${Z7_DIR}/Delta.c"
  "${Z7_DIR}/Lzma2Dec.c"
  "${Z7_DIR}/LzmaDec.c"
  "${Z7_DIR}/Ppmd7.c"
  "${Z7_DIR}/Ppmd7Dec.c"
)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")

add_executable(updater
  "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/ui.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/ui.h"
  "${BO1_UPDATER_VERSION_RC}"
  ${Z7_SOURCES}
)

# Refresh updater_version.rc before compiling its resource object so a commit or
# dirty-tree change is never left stale after configure.
add_dependencies(updater updater_version)

target_include_directories(updater PRIVATE "${Z7_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/generated")

target_compile_definitions(updater PRIVATE
  Z7_EXTRACT_ONLY
  Z7_PPMD_SUPPORT
  _CRT_SECURE_NO_WARNINGS
)

target_compile_definitions(updater PRIVATE
  $<$<COMPILE_LANGUAGE:CXX>:UNICODE _UNICODE _WIN32_WINNT=0x0601 BO1_BUILD_CONFIG="$<CONFIG>">
)

set_target_properties(updater PROPERTIES
  OUTPUT_NAME "updater"
  MSVC_RUNTIME_LIBRARY "MultiThreaded"
)

target_compile_options(updater PRIVATE
  $<$<COMPILE_LANGUAGE:CXX>:/W4 /O1 /Os /GL /Gy /GR- /GS- /EHsc /Zc:inline>
  $<$<COMPILE_LANGUAGE:C>:/W0 /O1 /Os /GL /Gy /GS->
)

target_link_options(updater PRIVATE
  /LTCG
  /OPT:REF
  /OPT:ICF
  /INCREMENTAL:NO
  /DYNAMICBASE
  /NXCOMPAT
)

target_link_libraries(updater PRIVATE winhttp bcrypt comctl32)
