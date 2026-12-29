# Task 16c: generated BO1 port build identity (git SHA, dirty flag, build date,
# config, arch, compiler).
#
# This file is used twice:
#   * include()d from CMakeLists.txt at configure time. It resolves git, queries
#     the work tree and writes ${CMAKE_BINARY_DIR}/generated/bo1_build_info.h
#     (the stable identity) and bo1_build_time.h (the build wall-clock) with
#     configure_file(). The headers live in the build tree, never in the source
#     tree, so they cannot make the working tree dirty.
#   * run as `cmake -P cmake/build_info.cmake ...` by the bo1_build_info custom
#     target on every build. It re-queries git and rewrites each header only when
#     its content changed, so a commit or a tracked modification is picked up
#     without a manual CMake re-run. The wall-clock header does change on every
#     build; that is why only the two sources that include it recompile.
#
# Dirty means tracked files only: `git status --porcelain --untracked-files=no`.
# Untracked todos/, build outputs and the generated header never set -dirty.
# With git unavailable the SHA/short/branch stay "unknown" and BO1_BUILD_GIT_STATUS
# says why; the build is not failed.

function(bo1_build_info_collect source_dir git_exe)
    set(BO1_BI_SHA "unknown")
    set(BO1_BI_SHORT "unknown")
    set(BO1_BI_BRANCH "unknown")
    set(BO1_BI_DIRTY 0)
    set(BO1_BI_AVAILABLE 0)
    set(BO1_BI_STATUS "git unavailable")
    string(TIMESTAMP BO1_BI_DATE_UTC "%Y-%m-%dT%H:%M:%SZ" UTC)
    string(TIMESTAMP BO1_BI_DATE_LOCAL "%Y-%m-%dT%H:%M:%S%z")
    # Task 24: the window-title form of the local build time. 24-hour clock, one
    # space between date and time, no timezone suffix (the title is exact).
    string(TIMESTAMP BO1_BI_DATE_TITLE "%Y-%m-%d %H:%M:%S")

    if(git_exe AND EXISTS "${git_exe}")
        execute_process(
            COMMAND "${git_exe}" rev-parse HEAD
            WORKING_DIRECTORY "${source_dir}"
            OUTPUT_VARIABLE head_out
            ERROR_VARIABLE head_err
            RESULT_VARIABLE head_res
            OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(head_res EQUAL 0 AND head_out MATCHES "^[0-9a-fA-F]+$")
            set(BO1_BI_SHA "${head_out}")
            set(BO1_BI_AVAILABLE 1)
            set(BO1_BI_STATUS "ok")
        else()
            string(REPLACE "\n" " " head_err "${head_err}")
            set(BO1_BI_STATUS "git rev-parse HEAD failed (${head_res}): ${head_err}")
        endif()

        if(BO1_BI_AVAILABLE)
            execute_process(
                COMMAND "${git_exe}" rev-parse --short=7 HEAD
                WORKING_DIRECTORY "${source_dir}"
                OUTPUT_VARIABLE short_out
                ERROR_VARIABLE short_err
                RESULT_VARIABLE short_res
                OUTPUT_STRIP_TRAILING_WHITESPACE)
            if(short_res EQUAL 0 AND short_out MATCHES "^[0-9a-fA-F]+$")
                set(BO1_BI_SHORT "${short_out}")
            else()
                # 7+ characters (the plan requires 7 or more): fall back to the full SHA prefix.
                string(SUBSTRING "${BO1_BI_SHA}" 0 7 BO1_BI_SHORT)
            endif()

            execute_process(
                COMMAND "${git_exe}" rev-parse --abbrev-ref HEAD
                WORKING_DIRECTORY "${source_dir}"
                OUTPUT_VARIABLE branch_out
                ERROR_VARIABLE branch_err
                RESULT_VARIABLE branch_res
                OUTPUT_STRIP_TRAILING_WHITESPACE)
            if(branch_res EQUAL 0 AND branch_out)
                set(BO1_BI_BRANCH "${branch_out}")
            else()
                set(BO1_BI_BRANCH "unknown")
            endif()

            execute_process(
                COMMAND "${git_exe}" status --porcelain --untracked-files=no
                WORKING_DIRECTORY "${source_dir}"
                OUTPUT_VARIABLE status_out
                ERROR_VARIABLE status_err
                RESULT_VARIABLE status_res
                OUTPUT_STRIP_TRAILING_WHITESPACE)
            if(status_res EQUAL 0)
                if(status_out)
                    set(BO1_BI_DIRTY 1)
                else()
                    set(BO1_BI_DIRTY 0)
                endif()
            else()
                string(REPLACE "\n" " " status_err "${status_err}")
                set(BO1_BI_STATUS "git status failed (${status_res}); dirty flag not reliable: ${status_err}")
            endif()
        endif()
    elseif(git_exe)
        set(BO1_BI_STATUS "git executable not found: ${git_exe}")
    else()
        set(BO1_BI_STATUS "git unavailable: BO1_GIT_EXECUTABLE is empty")
    endif()

    # The status goes into a C string in the generated header.
    string(REPLACE "\\" "\\\\" BO1_BI_STATUS "${BO1_BI_STATUS}")
    string(REPLACE "\"" "\\\"" BO1_BI_STATUS "${BO1_BI_STATUS}")
    string(REPLACE "\r" " " BO1_BI_STATUS "${BO1_BI_STATUS}")
    string(REPLACE "\n" " " BO1_BI_STATUS "${BO1_BI_STATUS}")

    set(BO1_BI_SHA "${BO1_BI_SHA}" PARENT_SCOPE)
    set(BO1_BI_SHORT "${BO1_BI_SHORT}" PARENT_SCOPE)
    set(BO1_BI_BRANCH "${BO1_BI_BRANCH}" PARENT_SCOPE)
    set(BO1_BI_DIRTY "${BO1_BI_DIRTY}" PARENT_SCOPE)
    set(BO1_BI_AVAILABLE "${BO1_BI_AVAILABLE}" PARENT_SCOPE)
    set(BO1_BI_STATUS "${BO1_BI_STATUS}" PARENT_SCOPE)
    # File-details strings for bo1_version.rc.in: <short>-<config>[-dirty].
    if(NOT DEFINED BO1_BI_CONFIG OR BO1_BI_CONFIG STREQUAL "")
        set(BO1_BI_CONFIG "unknown")
    endif()
    string(TOLOWER "${BO1_BI_CONFIG}" BO1_BI_CONFIG_LOWER)
    set(BO1_BI_COMMIT_CONFIG "${BO1_BI_SHORT}-${BO1_BI_CONFIG_LOWER}")
    if(BO1_BI_DIRTY)
        set(BO1_BI_COMMIT_CONFIG "${BO1_BI_COMMIT_CONFIG}-dirty")
    endif()
    # Explorer FileVersion/ProductVersion strings are just the build identity (no
    # retail 7.0.61 prefix). The numeric FILEVERSION/PRODUCTVERSION fields use the
    # UTC build date as YYYY,M,D,0 because a SHA cannot fit in four 16-bit numbers.
    set(BO1_BI_VERSION_STR "${BO1_BI_COMMIT_CONFIG}")
    string(SUBSTRING "${BO1_BI_DATE_UTC}" 0 4 BO1_BI_VER_YEAR)
    string(SUBSTRING "${BO1_BI_DATE_UTC}" 5 2 BO1_BI_VER_MONTH)
    string(SUBSTRING "${BO1_BI_DATE_UTC}" 8 2 BO1_BI_VER_DAY)
    string(REGEX REPLACE "^0+" "" BO1_BI_VER_MONTH "${BO1_BI_VER_MONTH}")
    string(REGEX REPLACE "^0+" "" BO1_BI_VER_DAY "${BO1_BI_VER_DAY}")
    if(BO1_BI_VER_MONTH STREQUAL "")
        set(BO1_BI_VER_MONTH "0")
    endif()
    if(BO1_BI_VER_DAY STREQUAL "")
        set(BO1_BI_VER_DAY "0")
    endif()
    set(BO1_BI_VERSION_NUM "${BO1_BI_VER_YEAR},${BO1_BI_VER_MONTH},${BO1_BI_VER_DAY},0")

    set(BO1_BI_SHA "${BO1_BI_SHA}" PARENT_SCOPE)
    set(BO1_BI_SHORT "${BO1_BI_SHORT}" PARENT_SCOPE)
    set(BO1_BI_BRANCH "${BO1_BI_BRANCH}" PARENT_SCOPE)
    set(BO1_BI_DIRTY "${BO1_BI_DIRTY}" PARENT_SCOPE)
    set(BO1_BI_AVAILABLE "${BO1_BI_AVAILABLE}" PARENT_SCOPE)
    set(BO1_BI_STATUS "${BO1_BI_STATUS}" PARENT_SCOPE)
    set(BO1_BI_DATE_UTC "${BO1_BI_DATE_UTC}" PARENT_SCOPE)
    set(BO1_BI_DATE_LOCAL "${BO1_BI_DATE_LOCAL}" PARENT_SCOPE)
    set(BO1_BI_DATE_TITLE "${BO1_BI_DATE_TITLE}" PARENT_SCOPE)
    set(BO1_BI_COMMIT_CONFIG "${BO1_BI_COMMIT_CONFIG}" PARENT_SCOPE)
    set(BO1_BI_VERSION_STR "${BO1_BI_VERSION_STR}" PARENT_SCOPE)
    set(BO1_BI_VERSION_NUM "${BO1_BI_VERSION_NUM}" PARENT_SCOPE)
endfunction()

# Expand @BO1_BI_*@ and write only when the content changed. Keeping the file
# untouched when nothing changed avoids a needless recompile of the sources that
# include it. The optional third argument "quiet" suppresses the status line for
# the wall-clock header, which by design changes on every build.
function(bo1_build_info_write output template)
    file(READ "${template}" content)
    string(CONFIGURE "${content}" content @ONLY)
    set(existing "")
    if(EXISTS "${output}")
        file(READ "${output}" existing)
    endif()
    if(NOT existing STREQUAL content)
        get_filename_component(out_dir "${output}" DIRECTORY)
        file(MAKE_DIRECTORY "${out_dir}")
        file(WRITE "${output}" "${content}")
        if(NOT ARGV2 STREQUAL "quiet")
            set(dirty_suffix "")
            if(BO1_BI_DIRTY)
                set(dirty_suffix "-dirty")
            endif()
            message(STATUS "bo1_build_info: updated ${output} (${BO1_BI_SHA}${dirty_suffix})")
        endif()
    endif()
endfunction()

if(CMAKE_SCRIPT_MODE_FILE)
    # Build-time refresh, started by the bo1_build_info custom target.
    # BO1_BI_SOURCE_DIR / BO1_BI_GIT / BO1_BI_OUTPUT / BO1_BI_TEMPLATE /
    # BO1_BI_TIME_OUTPUT / BO1_BI_TIME_TEMPLATE / BO1_BI_ARCH / BO1_BI_COMPILER
    # arrive as -D arguments.
    # Same value as the configure-time branch below. Without it the placeholder
    # expands to "" here but to "unknown" there, so the stable header changed on
    # every build and every source that included it recompiled each time.
    set(BO1_BI_CONFIG_FALLBACK "unknown")
    if(NOT DEFINED BO1_BI_CONFIG OR BO1_BI_CONFIG STREQUAL "")
        set(BO1_BI_CONFIG "unknown")
    endif()
    bo1_build_info_collect("${BO1_BI_SOURCE_DIR}" "${BO1_BI_GIT}")
    if(NOT BO1_BI_AVAILABLE)
        message(STATUS "bo1_build_info: ${BO1_BI_STATUS}")
    endif()
    bo1_build_info_write("${BO1_BI_OUTPUT}" "${BO1_BI_TEMPLATE}")
    bo1_build_info_write("${BO1_BI_TIME_OUTPUT}" "${BO1_BI_TIME_TEMPLATE}" quiet)
    if(DEFINED BO1_BI_RC_OUTPUT AND DEFINED BO1_BI_RC_TEMPLATE)
        bo1_build_info_write("${BO1_BI_RC_OUTPUT}" "${BO1_BI_RC_TEMPLATE}" quiet)
    endif()
else()
    # Configure time. BO1_GIT_EXECUTABLE defaults to AUTO (find git); an empty
    # value is the documented way to simulate a machine without git.
    if(BO1_GIT_EXECUTABLE STREQUAL "AUTO")
        find_package(Git QUIET)
        if(Git_FOUND AND GIT_EXECUTABLE)
            set(BO1_GIT_RESOLVED "${GIT_EXECUTABLE}")
        else()
            find_program(BO1_GIT_RESOLVED NAMES git git.exe)
        endif()
    else()
        set(BO1_GIT_RESOLVED "${BO1_GIT_EXECUTABLE}")
    endif()

    if(BO1_GIT_RESOLVED AND EXISTS "${BO1_GIT_RESOLVED}")
        message(STATUS "bo1_build_info: git ${BO1_GIT_RESOLVED}")
    else()
        message(WARNING "bo1_build_info: git unavailable (BO1_GIT_EXECUTABLE='${BO1_GIT_EXECUTABLE}'); the generated SHA will be 'unknown'")
    endif()

    bo1_build_info_collect("${CMAKE_CURRENT_SOURCE_DIR}" "${BO1_GIT_RESOLVED}")

    set(BO1_BI_OUTPUT "${CMAKE_BINARY_DIR}/generated/bo1_build_info.h")
    set(BO1_BI_TEMPLATE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/bo1_build_info.h.in")
    # The wall-clock values go into their own header. It changes on every build,
    # so only the two .cpp files that include it recompile on an unchanged build.
    set(BO1_BI_TIME_OUTPUT "${CMAKE_BINARY_DIR}/generated/bo1_build_time.h")
    set(BO1_BI_TIME_TEMPLATE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/bo1_build_time.h.in")
    set(BO1_BI_CONFIG_FALLBACK "unknown")
    # Task 16: the arch label is printed in the build banner and crash reports,
    # so it must name the target platform, not just the pointer size. A 32-bit
    # Linux server is i386, not Win32. Use ET Legacy style on Linux
    # ("Linux i386" / "Linux x86_64") and keep the existing Windows labels.
    if(WIN32)
        if(CMAKE_SIZEOF_VOID_P EQUAL 4)
            set(BO1_BI_ARCH "Win32")
        else()
            set(BO1_BI_ARCH "x64")
        endif()
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        if(CMAKE_SIZEOF_VOID_P EQUAL 4)
            set(BO1_BI_ARCH "Linux i386")
        else()
            set(BO1_BI_ARCH "Linux x86_64")
        endif()
    else()
        if(CMAKE_SIZEOF_VOID_P EQUAL 4)
            set(BO1_BI_ARCH "${CMAKE_SYSTEM_NAME} 32-bit")
        else()
            set(BO1_BI_ARCH "${CMAKE_SYSTEM_NAME} 64-bit")
        endif()
    endif()
    if(MSVC)
        set(BO1_BI_COMPILER "MSVC ${CMAKE_CXX_COMPILER_VERSION} (CMake ${CMAKE_VERSION})")
    else()
        set(BO1_BI_COMPILER "${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION} (CMake ${CMAKE_VERSION})")
    endif()

    get_filename_component(BO1_BI_OUT_DIR "${BO1_BI_OUTPUT}" DIRECTORY)
    file(MAKE_DIRECTORY "${BO1_BI_OUT_DIR}")
    configure_file("${BO1_BI_TEMPLATE}" "${BO1_BI_OUTPUT}" @ONLY)
    configure_file("${BO1_BI_TIME_TEMPLATE}" "${BO1_BI_TIME_OUTPUT}" @ONLY)

    # VERSIONINFO resource for BO1Zombies.exe (Windows Explorer file details). It is
    # refreshed by the same build-time custom target as the identity headers, using
    # the real $<CONFIG> so Debug/Release/Profile builds name themselves correctly.
    set(BO1_BI_RC_OUTPUT "${CMAKE_BINARY_DIR}/generated/bo1_version.rc")
    set(BO1_BI_RC_TEMPLATE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/bo1_version.rc.in")
    configure_file("${BO1_BI_RC_TEMPLATE}" "${BO1_BI_RC_OUTPUT}" @ONLY)
    target_sources(BO1Zombies PRIVATE "${BO1_BI_RC_OUTPUT}")

    add_custom_target(bo1_build_info ALL
        COMMAND ${CMAKE_COMMAND}
            "-DBO1_BI_OUTPUT=${BO1_BI_OUTPUT}"
            "-DBO1_BI_TEMPLATE=${BO1_BI_TEMPLATE}"
            "-DBO1_BI_TIME_OUTPUT=${BO1_BI_TIME_OUTPUT}"
            "-DBO1_BI_TIME_TEMPLATE=${BO1_BI_TIME_TEMPLATE}"
            "-DBO1_BI_RC_OUTPUT=${BO1_BI_RC_OUTPUT}"
            "-DBO1_BI_RC_TEMPLATE=${BO1_BI_RC_TEMPLATE}"
            "-DBO1_BI_CONFIG=$<CONFIG>"
            "-DBO1_BI_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DBO1_BI_GIT=${BO1_GIT_RESOLVED}"
            "-DBO1_BI_ARCH=${BO1_BI_ARCH}"
            "-DBO1_BI_COMPILER=${BO1_BI_COMPILER}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/build_info.cmake"
        COMMENT "Refreshing generated BO1 build info (git SHA/date)"
        VERBATIM)
endif()
