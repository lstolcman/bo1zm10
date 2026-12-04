#include "com_buildinfo.h"
#include "bo1_build_time.h" // generated: BO1_BUILD_DATE_UTC / _LOCAL / _TITLE
#include <stdio.h>
#include <win32/win_localize.h>
#include <string.h>
#include <qcommon/common.h>

char buf[128];
char *__cdecl Com_GetBuildVersion()
{
    if ( CHANGELIST_NUMBER )
        sprintf(buf, "%s.%s.%d CL(%d) %s %s", "7", "0", BUILD_NUMBER, CHANGELIST_NUMBER, BUILD_MACHINE, BUILD_TIME);
    else
        sprintf(buf, "%s.%s.%d %s %s", "7", "0", BUILD_NUMBER, BUILD_MACHINE, BUILD_TIME);
    return buf;
}

int __cdecl Com_GetBuildNumber()
{
    return BUILD_NUMBER;
}

const char *__cdecl Com_GetBuildDisplayName()
{
    return "Call of Duty Multiplayer - Release";
}

const char *__cdecl Com_GetBuildOfficialNameR()
{
    char *Language; // eax

    Language = Win_GetLanguage();
    // there is an if() here for japanese, but both branches return the same string
    //_stricmp(Language, "japanese");
    //return aCallOfDuty_1;
    return "Call of Duty";
}

const char *__cdecl Com_GetBuildDisplayNameR()
{
    char *Language; // eax

    Language = Win_GetLanguage();
    if ( !_stricmp(Language, "japanese") )
        return "Call of Duty(R) Multiplayer - Release";
    else
        return "Call of Duty(R) Multiplayer - Release";
}

const char *__cdecl Com_GetBuildName()
{
    return "COD_T5_R MP";
}

int __cdecl Com_GetChangelist()
{
    return CHANGELIST_NUMBER;
}

// Task 16c: the generated port identity. Com_GetBuildVersion() above stays the
// retail 7.0.61 / Nov 2010 string (compatibility); this is the actual build.
static char bo1BuildInfo[192];
static char bo1BuildLabel[64];
static char bo1WindowTitle[128];

const char *__cdecl Com_GetBO1BuildInfo()
{
    _snprintf(bo1BuildInfo, sizeof(bo1BuildInfo), "BO1 %s%s %s %s %s",
        BO1_BUILD_GIT_SHORT, BO1_BUILD_GIT_DIRTY ? "-dirty" : "",
        BO1_BUILD_DATE_UTC, BO1_BUILD_CONFIG, BO1_BUILD_ARCH);
    bo1BuildInfo[sizeof(bo1BuildInfo) - 1] = 0;
    return bo1BuildInfo;
}

const char *__cdecl Com_GetBO1BuildLabel()
{
    _snprintf(bo1BuildLabel, sizeof(bo1BuildLabel), "%s%s %.10s",
        BO1_BUILD_GIT_SHORT, BO1_BUILD_GIT_DIRTY ? "-dirty" : "", BO1_BUILD_DATE_UTC);
    bo1BuildLabel[sizeof(bo1BuildLabel) - 1] = 0;
    return bo1BuildLabel;
}

// Task 24: the game window / taskbar title, exactly
//   "BO1Zombies Build YYYY-MM-DD HH:MM:SS (<short>[-dirty])"
// where the time is the local build time (BO1_BUILD_DATE_TITLE, 24-hour clock)
// and -dirty appears only when tracked files were modified at build time.
// Com_GetBuildOfficialNameR() ("Call of Duty") stays untouched: it is the retail
// identity and is still available to any code that wants it.
const char *__cdecl Com_GetBO1WindowTitle()
{
    _snprintf(bo1WindowTitle, sizeof(bo1WindowTitle), "BO1Zombies Build %s (%s%s)",
        BO1_BUILD_DATE_TITLE, BO1_BUILD_GIT_SHORT, BO1_BUILD_GIT_DIRTY ? "-dirty" : "");
    bo1WindowTitle[sizeof(bo1WindowTitle) - 1] = 0;
    return bo1WindowTitle;
}

void __cdecl Com_BO1BuildInfo_f()
{
    Com_Printf(0, "bo1_buildinfo: %s\n", Com_GetBO1BuildInfo());
    Com_Printf(0, "  git sha:    %s\n", BO1_BUILD_GIT_SHA);
    Com_Printf(0, "  git short:  %s (%s)\n", BO1_BUILD_GIT_SHORT,
        BO1_BUILD_GIT_DIRTY ? "dirty: tracked files modified/staged" : "clean: no tracked modifications");
    Com_Printf(0, "  git branch: %s\n", BO1_BUILD_GIT_BRANCH);
    Com_Printf(0, "  git status: %s\n", BO1_BUILD_GIT_STATUS);
    Com_Printf(0, "  built utc:  %s\n", BO1_BUILD_DATE_UTC);
    Com_Printf(0, "  built local: %s\n", BO1_BUILD_DATE_LOCAL);
    Com_Printf(0, "  config:     %s\n", BO1_BUILD_CONFIG);
    Com_Printf(0, "  arch:       %s\n", BO1_BUILD_ARCH);
    Com_Printf(0, "  compiler:   %s\n", BO1_BUILD_COMPILER);
    Com_Printf(0, "  retail:     %s (fixed 2010 identity, not this port build)\n", Com_GetBuildVersion());
}

