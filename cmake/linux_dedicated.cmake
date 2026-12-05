# Task 70: native Linux 32-bit dedicated server target.
#
# Included from CMakeLists.txt only when CMAKE_SYSTEM_NAME is Linux (the Windows
# VS build returns before this file). Requires the i386 toolchain file
# (cmake/linux-i386.cmake) so project() and every find_package probe run 32-bit.

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "cmake/linux_dedicated.cmake is Linux-only")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR
        "The Linux dedicated server must be configured 32-bit: pass "
        "-DCMAKE_TOOLCHAIN_FILE=cmake/linux-i386.cmake (see COMPILING.md)")
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/curl/CMakeLists.txt")
    message(FATAL_ERROR "libs/curl is empty: run `git submodule update --init libs/curl`")
endif()

# ----- libcurl: Linux build with OpenSSL + zlib -----
# Same static library as Windows, but the TLS backend is OpenSSL (no Schannel) and
# zlib is available. HTTP(S) only, like the Windows configuration. CACHE ... FORCE
# so a stale cache cannot silently flip a setting.
set(BUILD_SHARED_LIBS OFF       CACHE BOOL "Build shared libraries" FORCE)
set(BUILD_STATIC_LIBS ON        CACHE BOOL "Build static libraries" FORCE)
set(BUILD_CURL_EXE OFF          CACHE BOOL "Build curl executable" FORCE)
set(BUILD_STATIC_CURL OFF       CACHE BOOL "Build curl executable with static libcurl" FORCE)
set(BUILD_TESTING OFF           CACHE BOOL "Build tests" FORCE)
set(BUILD_EXAMPLES OFF          CACHE BOOL "Build libcurl examples" FORCE)
set(BUILD_LIBCURL_DOCS OFF      CACHE BOOL "Build libcurl man pages" FORCE)
set(BUILD_MISC_DOCS OFF         CACHE BOOL "Build misc man pages" FORCE)
set(ENABLE_CURL_MANUAL OFF      CACHE BOOL "Build the curl manual" FORCE)
set(CURL_USE_OPENSSL ON         CACHE BOOL "Enable OpenSSL for SSL/TLS" FORCE)
# Task 71: a static libcurl has no compiled-in trust store, so bake the Debian/
# Ubuntu bundle path (autotools equivalent: --with-ca-bundle). Without it the
# master heartbeat fails with "unable to get local issuer certificate".
set(CURL_CA_BUNDLE "/etc/ssl/certs/ca-certificates.crt"
    CACHE STRING "CA bundle (autotools --with-ca-bundle)" FORCE)
set(CURL_USE_SCHANNEL OFF       CACHE BOOL "Enable Windows native SSL/TLS" FORCE)
set(CURL_WINDOWS_SSPI OFF       CACHE BOOL "Enable SSPI" FORCE)
set(CURL_ZLIB ON                CACHE BOOL "Use zlib" FORCE)
set(CURL_BROTLI OFF             CACHE BOOL "Use brotli" FORCE)
set(CURL_ZSTD OFF               CACHE BOOL "Use zstd" FORCE)
set(CURL_USE_LIBPSL OFF         CACHE BOOL "Use libpsl" FORCE)
set(CURL_USE_LIBSSH2 OFF        CACHE BOOL "Use libssh2" FORCE)
set(CURL_USE_LIBSSH OFF         CACHE BOOL "Use libssh" FORCE)
set(USE_NGHTTP2 OFF             CACHE BOOL "Use nghttp2" FORCE)
set(USE_NGTCP2 OFF              CACHE BOOL "Use ngtcp2" FORCE)
set(USE_QUICHE OFF              CACHE BOOL "Use quiche" FORCE)
set(USE_MSH3 OFF                CACHE BOOL "Use msh3" FORCE)
set(USE_LIBIDN2 OFF             CACHE BOOL "Use libidn2" FORCE)
set(HTTP_ONLY ON                CACHE BOOL "Disable all protocols except HTTP" FORCE)
set(CURL_DISABLE_FTP ON         CACHE BOOL "Disable FTP" FORCE)
set(CURL_DISABLE_FILE ON        CACHE BOOL "Disable FILE" FORCE)
set(CURL_DISABLE_LDAP ON        CACHE BOOL "Disable LDAP" FORCE)
set(CURL_DISABLE_LDAPS ON       CACHE BOOL "Disable LDAPS" FORCE)
set(CURL_DISABLE_IMAP ON        CACHE BOOL "Disable IMAP" FORCE)
set(CURL_DISABLE_POP3 ON        CACHE BOOL "Disable POP3" FORCE)
set(CURL_DISABLE_SMTP ON        CACHE BOOL "Disable SMTP" FORCE)
set(CURL_DISABLE_RTSP ON        CACHE BOOL "Disable RTSP" FORCE)
set(CURL_DISABLE_SMB ON         CACHE BOOL "Disable SMB" FORCE)
set(CURL_DISABLE_MQTT ON        CACHE BOOL "Disable MQTT" FORCE)
set(CURL_DISABLE_TELNET ON      CACHE BOOL "Disable TELNET" FORCE)
set(CURL_DISABLE_TFTP ON        CACHE BOOL "Disable TFTP" FORCE)
set(CURL_DISABLE_GOPHER ON      CACHE BOOL "Disable GOPHER" FORCE)
set(CURL_DISABLE_DICT ON        CACHE BOOL "Disable DICT" FORCE)
set(CURL_DISABLE_IPFS ON        CACHE BOOL "Disable IPFS" FORCE)
set(CURL_DISABLE_WEBSOCKETS ON  CACHE BOOL "Disable WebSocket" FORCE)
set(CURL_DISABLE_DOH ON         CACHE BOOL "Disable DNS-over-HTTPS" FORCE)

add_subdirectory(libs/curl EXCLUDE_FROM_ALL)

# ----- target -----
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/linux_files.cmake)

add_executable(bo1zombies_dedicated ${BO1_LINUX_DEDICATED_FILES})

target_compile_definitions(bo1zombies_dedicated PRIVATE
    _GNU_SOURCE
    _FILE_OFFSET_BITS=64
    BO1_MP
    BO1_LINUX
    BO1_DEDICATED
    NDEBUG
    _CRT_SECURE_NO_WARNINGS
    CURL_STATICLIB
    BO1_BUILD_CONFIG="Release"
)
target_compile_definitions(bo1zombies_dedicated PRIVATE
    $<$<CONFIG:Debug>:_DEBUG>
)

target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs")
target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs/libtomcrypt-1.17/src/headers")
target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/libs/libtommath-1.0")
target_include_directories(bo1zombies_dedicated PUBLIC "${CMAKE_BINARY_DIR}/generated")
# The Win32/POSIX shim headers (windows.h, winsock2.h, intrin.h, ...). BEFORE so
# they win over any system header with the same name.
#
# The decompiled source spells several SDK headers with a capital letter
# (<Windows.h>, <Psapi.h>, <ShlObj.h>, ...). NTFS cannot hold two names that
# differ only in case, so the case aliases are generated in the build directory
# (ext4 in the WSL build) instead of the source tree.
set(BO1_LINUX_CASE_INCLUDE "${CMAKE_BINARY_DIR}/linux-shim-case")
file(MAKE_DIRECTORY "${BO1_LINUX_CASE_INCLUDE}")
foreach(_bo1_alias
        "Windows.h=windows.h"
        "Winsock2.h=winsock2.h"
        "Winsock.h=winsock2.h"
        "Dbghelp.h=dbghelp.h"
        "Psapi.h=psapi.h"
        "shlobj.h=ShlObj.h"
        "Memoryapi.h=memoryapi.h"
        "Minwindef.h=minwindef.h"
        "Corecrt_malloc.h=corecrt_malloc.h"
        "Direct.h=direct.h"
        "Io.h=io.h"
        "Wincrypt.h=wincrypt.h"
        "Intrin.h=intrin.h")
    string(REPLACE "=" ";" _bo1_alias_pair "${_bo1_alias}")
    list(GET _bo1_alias_pair 0 _bo1_alias_name)
    list(GET _bo1_alias_pair 1 _bo1_alias_target)
    file(WRITE "${BO1_LINUX_CASE_INCLUDE}/${_bo1_alias_name}"
        "#pragma once\n#include <${_bo1_alias_target}>\n")
endforeach()
target_include_directories(bo1zombies_dedicated BEFORE PRIVATE "${BO1_LINUX_CASE_INCLUDE}")
target_include_directories(bo1zombies_dedicated BEFORE PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/linux/include")

# The decompiled MSVC source needs a permissive dialect. The flags are the agreed
# task-70 set; -fpermissive downgrades the many pointer-size diagnostics to
# warnings (the original build relies on MSVC's permissive C++).
target_compile_options(bo1zombies_dedicated PRIVATE
    -m32
    -msse2
    -mfpmath=387
    -malign-double
    -fshort-wchar
    -fno-strict-aliasing
    -fwrapv
    -fno-delete-null-pointer-checks
    -std=gnu++20
    -O2
    -g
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
    -Wno-return-type
    -Wno-switch
    -Wno-parentheses
    -Wno-missing-field-initializers
    -Wno-class-memaccess
    -Wno-error
    -ffunction-sections
    -fdata-sections
)
# -include only for C/C++: an assembly source must never see the C++ header.
target_compile_options(bo1zombies_dedicated PRIVATE
    "$<$<COMPILE_LANGUAGE:C,CXX>:-include;${CMAKE_CURRENT_SOURCE_DIR}/src/linux/include/bo1_compat.h>"
)

target_link_options(bo1zombies_dedicated PRIVATE -m32 -Wl,--gc-sections)
target_link_libraries(bo1zombies_dedicated PRIVATE libcurl pthread dl m)

set_target_properties(bo1zombies_dedicated PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

if(NOT EXISTS "${CMAKE_BINARY_DIR}/generated")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/generated")
endif()
