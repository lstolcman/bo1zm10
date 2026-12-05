// Task 70: native Linux dedicated-server entry point.
//
// It mirrors the dedicated part of src/win32/win_main.cpp without the window,
// renderer, input, sound, Steam or Windows crash-handler layers. The command
// line is rebuilt from argv (quotes restored for arguments that contain spaces)
// so Com_Init sees the same "+set name value" stream as the Windows exe.
#include <windows.h>

#include <stdarg.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysinfo.h>
#include <unistd.h>

#include <qcommon/common.h>
#include <qcommon/cmd.h>
#include <qcommon/threads.h>
#include <qcommon/tl_support.h>
#include <qcommon/mem_track.h>
#include <qcommon/bo1_http.h>
#include <client/cl_console.h>
#include <game_mp/g_main_mp.h>
#include <server_mp/sv_main_mp.h>
#include <universal/com_buildinfo.h>
#include <universal/com_memory.h>
#include <universal/dvar.h>
#include <universal/physicalmemory.h>
#include <universal/q_parse.h>
#include <universal/timing.h>
#include <win32/win_common.h>
#include <win32/win_configure.h>
#include <win32/win_localize.h>
#include <win32/win_main.h>
#include <win32/win_net.h>
#include <win32/win_shared.h>
#include <win32/win_syscon.h>

SysInfo sys_info;
char sys_cmdline[8192];
bool g_allowMature = true;
int s_nosnd = 1;

const dvar_t *sys_configureGHz;
const dvar_t *sys_sysMB;
const dvar_t *sys_gpu;
const dvar_t *sys_configSum;
const dvar_t *sys_SSE;

static const dvar_t *bo1_autoquit;
static bool s_quitRequested;
static unsigned int s_autoquitStartMs;

bool __cdecl Sys_IsHeadless() { return true; }
bool __cdecl Sys_IsHeadlessClient() { return false; }

void __cdecl Sys_SetQuitRequested() { s_quitRequested = true; }
bool __cdecl Sys_IsQuitRequested() { return s_quitRequested; }
void __cdecl Sys_QuitWithLostDevice(int) { s_quitRequested = true; }

void __cdecl Sys_HeadlessLogAssert(const char *filename, int line, const char *message)
{
    fprintf(stderr, "BO1_HEADLESS ASSERT: %s(%d): %s\n", filename ? filename : "", line, message ? message : "");
    fflush(stderr);
}

unsigned int __cdecl Sys_FramePerfHitchMs() { return 0; }
unsigned int __cdecl Sys_HitchWatchBegin() { return 0; }
void __cdecl Sys_HitchWatchEnd() {}
void __cdecl Sys_HeadlessNoteHud(int, bool) {}
void __cdecl Sys_HeadlessTimeline(const char *what)
{
    if (what)
        Com_Printf(16, "bo1_timeline: %s\n", what);
}
void __cdecl Sys_HeadlessLevelNotify(const char *) {}

void __cdecl Sys_Print(char *msg)
{
    if (!msg)
        return;
    fputs(msg, stdout);
    fflush(stdout);
}

void Sys_Error(char *error, ...)
{
    char buf[4096];
    va_list ap;
    va_start(ap, error);
    vsnprintf(buf, sizeof(buf), error ? error : "", ap);
    va_end(ap);
    fprintf(stderr, "\n****** Sys_Error: %s\n", buf);
    fflush(stderr);
    Com_PrintStackTrace();
    _exit(2);
}

void __cdecl Sys_Quit()
{
    fflush(stdout);
    fflush(stderr);
    _exit(0);
}

void __cdecl Sys_NormalExit() {}
void __cdecl Sys_SpawnQuitProcess() {}
void __cdecl Sys_QuitAndStartProcess(const char *) { Sys_Quit(); }
void __cdecl Sys_OpenURL(const char *, int) {}
void __cdecl Sys_DirectXFatalError() { Sys_Error((char *)"DirectX is not available on the Linux dedicated server"); }
void __cdecl Sys_OutOfMemErrorInternal(const char *file, int line)
{
    Sys_Error((char *)"Out of memory at %s:%d", file ? file : "?", line);
}
char *__cdecl Sys_GetClipboardData() { return NULL; }
void __cdecl Sys_Mjpeg() {}
void __cdecl Sys_MjpegClose() {}
void __cdecl Sys_ShutdownEvents() {}

// ---------------------------------------------------------------------------
// Event queue
// ---------------------------------------------------------------------------
namespace {
constexpr int kEventCount = 256;
sysEvent_t g_events[kEventCount];
int g_eventHead;
int g_eventTail;
}

void __cdecl Sys_QueEvent(unsigned int time, sysEventType_t type, int value, int value2, int ptrLength, void *ptr)
{
    if (g_eventHead - g_eventTail >= kEventCount)
    {
        sysEvent_t &old = g_events[g_eventTail % kEventCount];
        if (old.evPtr)
            Com_FreeEvent((char *)old.evPtr);
        ++g_eventTail;
    }
    sysEvent_t &ev = g_events[g_eventHead % kEventCount];
    ev.evTime = time ? (int)time : (int)Sys_Milliseconds();
    ev.evType = type;
    ev.evValue = value;
    ev.evValue2 = value2;
    ev.evPtrLength = ptrLength;
    ev.evPtr = ptr;
    ++g_eventHead;
}

static sysEvent_t *Linux_GetEvent(sysEvent_t *result)
{
    if (g_eventHead == g_eventTail)
    {
        char *line = Sys_ConsoleInput();
        if (line && *line)
        {
            int n = (int)strlen(line);
            char *copy = (char *)Com_AllocEvent(n + 1);
            I_strncpyz(copy, line, n + 1);
            Sys_QueEvent(0, SE_CONSOLE, 0, 0, n + 1, copy);
        }
    }

    memset(result, 0, sizeof(*result));
    if (g_eventHead == g_eventTail)
    {
        result->evTime = (int)Sys_Milliseconds();
        result->evType = SE_NONE;
        return result;
    }
    *result = g_events[g_eventTail % kEventCount];
    memset(&g_events[g_eventTail % kEventCount], 0, sizeof(sysEvent_t));
    ++g_eventTail;
    return result;
}

sysEvent_t *__cdecl Win_GetEvent(sysEvent_t *result) { return Linux_GetEvent(result); }
sysEvent_t *__cdecl Sys_GetEvent(sysEvent_t *result) { return Linux_GetEvent(result); }

void __cdecl Sys_LoadingKeepAlive()
{
    sysEvent_t result;
    sysEvent_t ev;
    do
    {
        ev = *Linux_GetEvent(&result);
        // Task 69's dedicated branch: a piped console line must survive a map
        // load; everything else (keys/chars) is dropped.
        if (ev.evType == SE_CONSOLE && ev.evPtr)
        {
            Con_Restricted_AddBuf((char *)ev.evPtr);
            Com_FreeEvent((char *)ev.evPtr);
        }
    } while (ev.evType);
}

// ---------------------------------------------------------------------------
// System info / configuration
// ---------------------------------------------------------------------------
void __cdecl Sys_GetInfo(SysInfo *info)
{
    if (!info)
        return;
    *info = sys_info;
}

bool __cdecl Sys_HasConfigureChecksumChanged(int) { return false; }
bool __cdecl Sys_ShouldUpdateForConfigChange() { return false; }
void Sys_RegisterInfoDvars() {}
bool __cdecl Sys_HasInfoChanged() { return false; }
bool __cdecl Sys_ShouldUpdateForInfoChange() { return false; }
void __cdecl Sys_ArchiveInfo(int) {}
int __cdecl Sys_CheckCrashOrRerun() { return 0; }
int __cdecl Sys_IsGameProcess(unsigned int) { return 1; }
void Sys_NoFreeFilesError() { fprintf(stderr, "No free file handles\n"); }
int __cdecl PrivateUnhandledExceptionFilter(_EXCEPTION_POINTERS *) { return 0; }
void Win_RegisterClass() {}
void PrintWorkingDir()
{
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd)))
        Com_Printf(16, "Working directory: %s\n", cwd);
}
char __cdecl CheckRemoteSession() { return 0; }
bool __cdecl StartingDedicatedServer(char *) { return true; }
bool __cdecl PC_StartWithNoSounds() { return true; }
int Sys_GetSemaphoreFileName() { return 0; }

int __cdecl Sys_SystemMemoryMB()
{
    struct sysinfo si;
    if (sysinfo(&si) == 0)
        return (int)((unsigned long long)si.totalram * si.mem_unit / (1024 * 1024));
    return 4096;
}
bool __cdecl Sys_SupportsSSE() { return true; }
void __cdecl Sys_DetectVideoCard(int, char *name)
{
    if (name)
        strcpy(name, "Linux dedicated (no renderer)");
}
void __cdecl Sys_DetectCpuVendorAndName(char *vendor, char *name)
{
    if (vendor)
        strcpy(vendor, "GenuineIntel");
    if (name)
        strcpy(name, "Linux x86 dedicated");
}
void __cdecl Sys_SetAutoConfigureGHz(SysInfo *info)
{
    if (info)
        info->configureGHz = info->cpuGHz;
}
void __cdecl Sys_GetPhysicalCpuCount(SysInfo *info)
{
    if (info)
        info->physicalCpuCount = info->logicalCpuCount;
}
unsigned int __cdecl Sys_AddApicIdIfUnique(unsigned int, unsigned int *, unsigned int count) { return count; }
long double __cdecl Sys_BenchmarkGHz() { return 2.0L; }

void Sys_FindInfo()
{
    sys_info.logicalCpuCount = (int)Sys_GetCpuCount();
    sys_info.physicalCpuCount = sys_info.logicalCpuCount;
    sys_info.cpuGHz = 2.0L;
    sys_info.configureGHz = sys_info.cpuGHz;
    sys_info.sysMB = (int)Sys_SystemMemoryMB();
    sys_info.SSE = true;
    Sys_DetectVideoCard(512, sys_info.gpuDescription);
    Sys_DetectCpuVendorAndName(sys_info.cpuVendor, sys_info.cpuName);
}

// ---------------------------------------------------------------------------
// Startup / frame
// ---------------------------------------------------------------------------
void Sys_Net_Restart_f()
{
    NET_Restart();
}
static cmd_function_s Sys_Net_Restart_f_VAR;
static cmd_function_s Sys_Listen_f_VAR;
static cmd_function_s Sys_Connect_f_VAR;

void __cdecl Sys_Init()
{
    timeBeginPeriod(1u);
    bo1_autoquit = _Dvar_RegisterInt("bo1_autoquit", 0, 0, 0x7FFFFFFF, 0,
        "zombies: quit this many ms after init (0 = off); for headless test runs");
    _Dvar_RegisterBool("bo1_dvardump", false, 0, "print every dvar when bo1_autoquit fires");
    _Dvar_RegisterString("bo1_quitnotify", "", 0, "headless quit notify (unused on Linux)");
    _Dvar_RegisterString("bo1_clientCommands", "", 0, "headless client commands (unused on Linux)");
    Cmd_AddCommandInternal("net_restart", Sys_Net_Restart_f, &Sys_Net_Restart_f_VAR);
    Cmd_AddCommandInternal("net_listen", Sys_Listen_f, &Sys_Listen_f_VAR);
    Cmd_AddCommandInternal("net_connect", Sys_Connect_f, &Sys_Connect_f_VAR);

    Com_Printf(16, "CPU vendor is \"%s\"\n", sys_info.cpuVendor);
    Com_Printf(16, "CPU name is \"%s\"\n", sys_info.cpuName);
    Com_Printf(16, "%i logical CPU%s reported\n", sys_info.logicalCpuCount,
        sys_info.logicalCpuCount == 1 ? "" : "s");
    Com_Printf(16, "%i physical CPU%s detected\n", sys_info.physicalCpuCount,
        sys_info.physicalCpuCount == 1 ? "" : "s");
    Com_Printf(16, "Measured CPU speed is %.2lf GHz\n", (double)sys_info.cpuGHz);
    Com_Printf(16, "Total CPU performance is estimated as %.2lf GHz\n", (double)sys_info.configureGHz);
    Com_Printf(16, "System memory is %i MB (capped at 1 GB)\n", sys_info.sysMB);
    Com_Printf(16, "Video card is \"%s\"\n", sys_info.gpuDescription);
    Com_Printf(16, "Streaming SIMD Extensions (SSE) supported\n");
    Com_Printf(16, "\n");
}

static void Sys_AutoQuitFrame()
{
    if (!bo1_autoquit)
        return;
    int limit = bo1_autoquit->current.integer;
    if (limit <= 0)
        return;
    if (!s_autoquitStartMs)
        s_autoquitStartMs = Sys_Milliseconds();
    if ((int)(Sys_Milliseconds() - s_autoquitStartMs) < limit)
        return;
    Com_Printf(16, "bo1_autoquit: %d ms after init; sv_running %d, mapname '%s', level.time %d. Quitting.\n",
        limit, com_sv_running ? com_sv_running->current.enabled : 0,
        sv_mapname ? sv_mapname->current.string : "", level.time);
    Sys_Quit();
}

static void Sys_BuildCommandLine(int argc, char **argv, char *out, size_t outSize)
{
    out[0] = 0;
    size_t used = 0;
    for (int i = 1; i < argc; ++i)
    {
        const char *arg = argv[i];
        bool quote = strchr(arg, ' ') != NULL || strchr(arg, '\t') != NULL;
        size_t n = strlen(arg) + (quote ? 2 : 0);
        if (used + n + 2 >= outSize)
            break;
        if (used)
            out[used++] = ' ';
        if (quote)
            out[used++] = '"';
        memcpy(out + used, arg, strlen(arg));
        used += strlen(arg);
        if (quote)
            out[used++] = '"';
        out[used] = 0;
    }
}

int main(int argc, char **argv)
{
    signal(SIGPIPE, SIG_IGN);
    setvbuf(stdout, NULL, _IOLBF, 0);

    Sys_BuildCommandLine(argc, argv, sys_cmdline, sizeof(sys_cmdline));
    bo1_set_command_line(sys_cmdline);
    if (strstr(sys_cmdline, "bo1_assert_nonfatal"))
        g_bo1AssertNonFatal = 1;

    printf("bo1zombies_dedicated: %s - Linux 32-bit dedicated server build (no renderer, no audio, no input, no X11)\n",
        Com_GetBO1BuildInfo());
    fflush(stdout);

    PrintWorkingDir();
    Sys_InitializeCriticalSections();
    Sys_InitMainThread();
    PMem_Init();
    track_init();
    // Issue #21/Task 23: the HTTPS client is initialised before the first code that
    // can assert or fatal, so a startup crash could upload (the Linux build has no
    // crash upload, but the master heartbeat uses the same libcurl).
    BO1_Http_Init();
    Win_InitLocalization();

    Com_InitParse();
    Dvar_Init();
    InitTiming();
    Sys_FindInfo();
    Sys_SetupTLCallbacks(0x900000);

    Com_Printf(16, "command line: %s\n", sys_cmdline);

    Com_Init(sys_cmdline);
    s_autoquitStartMs = Sys_Milliseconds();

    while (!s_quitRequested)
    {
        Sleep(5);
        Com_Frame();
        Sys_AutoQuitFrame();
    }

    Sys_Quit();
    return 0;
}
