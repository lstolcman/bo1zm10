#include "com_buildinfo.h"
#include "bo1_build_time.h" // generated: BO1_BUILD_DATE_UTC / _LOCAL / _TITLE
#include <stdio.h>
#include <win32/win_localize.h>
#include <string.h>
#include <qcommon/common.h>
#include <universal/dvar.h>
#include <universal/q_shared.h>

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

// Task 24: the CLIENT game window / taskbar title, exactly
//   "BO1Zombies Build YYYY-MM-DD HH:MM:SS (<short>[-dirty])"
// where the time is the local build time (BO1_BUILD_DATE_TITLE, 24-hour clock)
// and -dirty appears only when tracked files were modified at build time.
// Com_GetBuildOfficialNameR() ("Call of Duty") stays untouched: it is the retail
// identity and is still available to any code that wants it.
//
// Ad-hoc task 17: a dedicated process gets its own title instead:
//   "BO1 Zombies Dedicated Server - <ip>:<port>"
// ET: Legacy / CoDUO:MP do the same: the dedicated console identifies itself as a
// server and carries the bind address, rather than reusing the client window name.
// The address is the socket's bind address, not the public/NAT one: net_ip is what
// NET_IPSocket binds, and "localhost" (the dvar default) is the 0.0.0.0 wildcard.
// net_port is read here (not cached) because NET_OpenIP may bump it to the first
// free port after NET_GetDvars registers it; a server bound to 29000 while the
// world dials 79.186.34.130 therefore truthfully shows 0.0.0.0:29000.
// Ad-hoc: the CLIENT caption also names the server it is attached to, e.g.
//   "BO1Zombies - 172.26.182.37:29000 (abc1234)"
// so a machine running several test servers (WSL, LXC, Windows LAN) answers "which one is
// this window on?" from the title bar. Empty when idle/disconnected: the retail build
// identity below is still the fallback. The dedicated branch is unaffected: its own
// bind address is already the caption (Com_BO1RefreshWindowTitle).
static char s_clientServerAddress[64];

const char *__cdecl Com_GetBO1WindowTitle()
{
    if ( IsDedicatedServer() )
    {
        const char *netIP = Dvar_GetString("net_ip");
        const char *boundIP = (netIP && *netIP && _stricmp(netIP, "localhost")) ? netIP : "0.0.0.0";
        _snprintf(bo1WindowTitle, sizeof(bo1WindowTitle), "BO1 Zombies Dedicated Server - %s:%d",
            boundIP, Dvar_GetInt("net_port"));
    }
    else if ( s_clientServerAddress[0] )
    {
        _snprintf(bo1WindowTitle, sizeof(bo1WindowTitle), "BO1Zombies - %s (%s%s)",
            s_clientServerAddress, BO1_BUILD_GIT_SHORT, BO1_BUILD_GIT_DIRTY ? "-dirty" : "");
    }
    else
    {
        _snprintf(bo1WindowTitle, sizeof(bo1WindowTitle), "BO1Zombies Build %s (%s%s)",
            BO1_BUILD_DATE_TITLE, BO1_BUILD_GIT_SHORT, BO1_BUILD_GIT_DIRTY ? "-dirty" : "");
    }
    bo1WindowTitle[sizeof(bo1WindowTitle) - 1] = 0;
    return bo1WindowTitle;
}

// Called on every connection-state edge (connect, disconnect, failed join) with the
// server's ip:port, or "" when there is no server. Only a real change touches the Win32
// caption; the title is not refreshed every frame. A dedicated process has no game window
// and ignores this.
void __cdecl Com_BO1SetClientServerAddress(const char *address)
{
    if ( IsDedicatedServer() )
        return;
    if ( !address )
        address = "";
    if ( !strcmp(s_clientServerAddress, address) )
        return;
    strncpy(s_clientServerAddress, address, sizeof(s_clientServerAddress) - 1);
    s_clientServerAddress[sizeof(s_clientServerAddress) - 1] = 0;
    Sys_SetGameWindowTitle(Com_GetBO1WindowTitle());
}

// The console window can be created before NET_OpenIP has registered/bound
// net_ip/net_port (or before "dedicated" is set on the stock exe). Calling this
// after the bind re-evaluates the title, logs it once and updates the Win32
// caption. On Linux there is no window, but the same log line is written to the
// dedicated console log, so a headless server still reports its identity.
static char s_appliedWindowTitle[128];

void __cdecl Com_BO1RefreshWindowTitle()
{
    const char *title = Com_GetBO1WindowTitle();

    if ( !IsDedicatedServer() || Dvar_GetInt("net_port") <= 0 )
        return;
    if ( !strcmp(s_appliedWindowTitle, title) )
        return;
    strcpy(s_appliedWindowTitle, title);
    Com_Printf(0, "bo1_windowtitle: \"%s\"\n", title);
    Sys_SetConsoleTitle(title);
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

