cmake_minimum_required(VERSION 3.20)

project(bo1_updater LANGUAGES C CXX)

if(NOT WIN32)
  message(FATAL_ERROR "updater is a Windows-only console application")
endif()

if(NOT MSVC)
  message(FATAL_ERROR "updater is built with MSVC (static CRT, WinHTTP, BCrypt)")
endif()

get_filename_component(BO1_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(Z7_DIR "${BO1_REPO_ROOT}/libs/7zip/C")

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
  ${Z7_SOURCES}
)

target_include_directories(updater PRIVATE "${Z7_DIR}")

target_compile_definitions(updater PRIVATE
  Z7_EXTRACT_ONLY
  Z7_PPMD_SUPPORT
  _CRT_SECURE_NO_WARNINGS
)

target_compile_definitions(updater PRIVATE
  $<$<COMPILE_LANGUAGE:CXX>:UNICODE _UNICODE _WIN32_WINNT=0x0601>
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

target_link_libraries(updater PRIVATE winhttp bcrypt)
