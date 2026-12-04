// Task 16b: one readable crash-report bundle for every fatal end of the process.
//
// The handler is deliberately raw Win32: fixed buffers, no C++ iostream/string, no
// engine locks in the crash path (Dvar_FindVar/Dvar_ForEach only read the dvar pool),
// and a single InterlockedCompareExchange guard. A crash while writing the report
// cannot start a second report or loop.

#include "win_crashdump.h"

#include <windows.h>
#include <commctrl.h>
#include <dbghelp.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <psapi.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <exception>

#include <zlib/zlib.h>

#include <curl/curl.h>

#include <universal/com_buildinfo.h>
#include "bo1_build_time.h" // generated wall-clock (types in com_buildinfo.h)
#include <universal/assertive.h>
#include <universal/dvar.h>
#include <qcommon/bo1_http.h>
#include <qcommon/cmd.h>
#include <qcommon/common.h>
#include <win32/win_main.h>
#include <gfx_d3d/r_init.h>
#include <game_mp/g_main_mp.h>
#include <server_mp/sv_main_mp.h>

#ifndef ERROR_ALREADY_EXISTS
#define ERROR_ALREADY_EXISTS 183L
#endif

// Defined in win_main.cpp.
extern SysInfo sys_info;
// Defined in win_main.cpp (Task 16b: last-resort log line, emergency log/stderr).
void __cdecl Sys_CrashEmergencyLine(const char *line);

// ---------------------------------------------------------------------------
// deterministic buffers (BSS; no allocation in the crash path)
// ---------------------------------------------------------------------------
#define CRASH_MAX_LINE 4096
#define CRASH_REPORT_BUF  (192 * 1024)
#define CRASH_SYSTEM_BUF  ( 32 * 1024)
#define CRASH_TEXTLINE_BUF ( 32 * 1024)
#define CRASH_MODULE_BUF  ( 48 * 1024)
#define CRASH_DVAR_BUF    ( 96 * 1024)
#define CRASH_MODS_BUF    (  8 * 1024)
#define CRASH_LOGTAIL_BUF ( 96 * 1024)
#define CRASH_HANDOFF_BUF ( 16 * 1024)
#define CRASH_MD_BUF      (512 * 1024)
#define CRASH_PATH        1024

// Task 23: crash report upload. The default URL is the public R2 endpoint; the
// path segment keeps blind scanners out but is not authentication (the exe and
// this source are public). The Worker enforces the real limits.
#define CRASH_UPLOAD_DEFAULT_URL "https://crash.bo1zm.one.pl/upload/30eddde5e110bfb433d25954fce6ddd7"
#define CRASH_UPLOAD_MAX_MB 20
#define CRASH_UPLOAD_TIMEOUT_MS 60000
#define CRASH_UPLOAD_ATTEMPTS 3
#define CRASH_UPLOAD_PENDING_DIR ".bo1-upload-pending"
#define CRASH_UPLOAD_THREAD_DELAY_MS 10000

static char s_reportBody[CRASH_REPORT_BUF];
static char s_systemText[CRASH_SYSTEM_BUF];
static char s_exceptionText[CRASH_TEXTLINE_BUF];
static char s_moduleText[CRASH_MODULE_BUF];
static char s_dvarText[CRASH_DVAR_BUF];
static char s_modsText[CRASH_MODS_BUF];
static char s_logTailText[CRASH_LOGTAIL_BUF];
static char s_handoffText[CRASH_HANDOFF_BUF];
static char s_markdownText[CRASH_MD_BUF];

// ---------------------------------------------------------------------------
// state
// ---------------------------------------------------------------------------
static volatile LONG s_crashEntered;       // the one-report guard
static volatile LONG s_reportWritten;      // report folder was created
static bool s_cvarsRegistered;
static bool s_secondEntryLogged;

static const dvar_t *s_dvDump;
static const dvar_t *s_dvDumpDir;
static const dvar_t *s_dvDumpFull;
static const dvar_t *s_dvZip;
static const dvar_t *s_dvZipMaxMb;
static const dvar_t *s_dvKeepReports;
static const dvar_t *s_dvKeepMb;
static const dvar_t *s_dvDialog;
static const dvar_t *s_dvTestAfterMs;
static const dvar_t *s_dvTestDumpFail;
static const dvar_t *s_dvTestZipFail;
static const dvar_t *s_dvUpload;
static const dvar_t *s_dvUploadUrl;
static const dvar_t *s_dvUploadMaxMb;
static const dvar_t *s_dvUploadTest;

static char s_exePath[MAX_PATH];
static char s_exeDir[MAX_PATH];
static char s_pdbPath[MAX_PATH];
static char s_lastFolder[CRASH_PATH];
static char s_commandLine[4096];
static bool s_pathsReady;

static char s_assertFile[260];
static char s_assertText[1024];
static int s_assertLine;
static volatile LONG s_assertSet;
static volatile LONG s_isTestCrash;

struct CrashDumpInfo
{
    bool enabled;
    bool written;
    unsigned long long size;
    char magic[8];
    char error[512];
    DWORD flags;
    bool simulatedFailure;
};

struct CrashReport
{
    _EXCEPTION_POINTERS *exInfo;
    EXCEPTION_POINTERS fatalEx;
    EXCEPTION_RECORD fatalRec;
    CONTEXT fatalCtx;

    char reason[80];
    char copyMessage[2048];
    char mode[80];
    char role[160];
    char roleSuffix[16];
    char map[160];
    char gametype[80];
    int players;
    int maxPlayers;
    int serverTimeMs;
    int levelTimeMs;

    char localTime[64];
    char utcTime[64];
    char folder[CRASH_PATH];
    char dumpPath[CRASH_PATH];
    char zipPath[CRASH_PATH];
    char zipName[300];
    CrashDumpInfo dump;

    bool zipEnabled;
    int zipMaxMb;
    bool zipWritten;
    int zipEntries;       // Task 26: entries written and verified in the report zip
    bool dumpInZip;       // the dump fit under bo1_crash_zip_max_mb (planned layout)
    bool dumpAddedToZip;  // the dump was actually copied into the verified zip
    bool zipOnly;         // Task 26: the folder now holds only the report zip
    bool dumpKeptBeside;  // oversize dump left next to the zip
    int stagedRemoved;    // Task 26: staging files removed after a verified zip
    char layoutNote[192];
    char zipError[512];

    int keepReports;
    int keepMb;
    int prunedCount;
    char pruneLog[4096];

    bool uploadOffered;
    bool uploadAttempted;
    bool uploaded;
    bool uploadTooBig;
    char uploadNote[256];
};

static CrashReport s_report;

// ---------------------------------------------------------------------------
// small text buffer
// ---------------------------------------------------------------------------
struct CrashBuf
{
    char *p;
    size_t cap;
    size_t len;
};

static void CBInit(CrashBuf *b, char *mem, size_t cap)
{
    b->p = mem;
    b->cap = cap;
    b->len = 0;
    if (cap)
        mem[0] = 0;
}

static void CBAdd(CrashBuf *b, const char *s)
{
    if (!b->cap)
        return;
    if (!s)
        s = "";
    size_t n = strlen(s);
    if (b->len + n >= b->cap)
        n = b->cap - 1 - b->len;
    if (n)
    {
        memcpy(b->p + b->len, s, n);
        b->len += n;
        b->p[b->len] = 0;
    }
}

static void CBAddf(CrashBuf *b, const char *fmt, ...)
{
    char tmp[CRASH_MAX_LINE];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(tmp, sizeof(tmp) - 1, fmt, ap);
    va_end(ap);
    tmp[sizeof(tmp) - 1] = 0;
    CBAdd(b, tmp);
}

static void CrashLogLine(const char *fmt, ...)
{
    char msg[2048];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(msg, sizeof(msg) - 1, fmt, ap);
    va_end(ap);
    msg[sizeof(msg) - 1] = 0;

    OutputDebugStringA(msg);
    char path[MAX_PATH + 32];
    _snprintf(path, sizeof(path) - 1, "%s\\main\\bo1_crashdump.log", s_exeDir);
    path[sizeof(path) - 1] = 0;
    HANDLE h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        DWORD written = 0;
        WriteFile(h, msg, (DWORD)strlen(msg), &written, NULL);
        CloseHandle(h);
    }
}

// ---------------------------------------------------------------------------
// paths / files
// ---------------------------------------------------------------------------
static const char *CrashName(const char *path)
{
    if (!path)
        return "";
    const char *slash = strrchr(path, '\\');
    const char *slash2 = strrchr(path, '/');
    if (slash2 && (!slash || slash2 > slash))
        slash = slash2;
    return slash ? slash + 1 : path;
}

// Task 23: the report zip is named after its own folder, so the file a player
// sees is meaningful and the upload key needs no translation.
static void CrashZipNameForFolder(const char *folder, char *out, size_t cap)
{
    if (!cap)
        return;
    _snprintf(out, cap - 1, "%s.zip", CrashName(folder));
    out[cap - 1] = 0;
}

static bool CrashIsReportZip(const char *folder, const char *fileName)
{
    char zip[300];
    CrashZipNameForFolder(folder, zip, sizeof(zip));
    // Accept the pre-Task-23 name too, so old zip-only folders still count for
    // retention and the *open* command finds them.
    return fileName && (!_stricmp(fileName, zip) || !_stricmp(fileName, "crash-report.zip"));
}

static void CrashJoin(char *out, size_t cap, const char *a, const char *b)
{
    if (!cap)
        return;
    if (!a)
        a = "";
    if (!b)
        b = "";
    size_t la = strlen(a);
    if (la && (a[la - 1] == '\\' || a[la - 1] == '/'))
        _snprintf(out, cap - 1, "%s%s", a, b);
    else
        _snprintf(out, cap - 1, "%s\\%s", a, b);
    out[cap - 1] = 0;
}

static void CrashDirName(const char *path, char *out, size_t cap)
{
    if (!cap)
        return;
    _snprintf(out, cap - 1, "%s", path ? path : "");
    out[cap - 1] = 0;
    char *slash = strrchr(out, '\\');
    char *slash2 = strrchr(out, '/');
    if (slash2 && (!slash || slash2 > slash))
        slash = slash2;
    if (slash)
        *slash = 0;
}

static bool CrashFileExists(const char *path)
{
    DWORD attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

static bool CrashDirExists(const char *path)
{
    DWORD attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) && !(attr & FILE_ATTRIBUTE_REPARSE_POINT);
}

static void CrashPreparePaths()
{
    if (s_pathsReady)
        return;
    s_pathsReady = true;
    s_exePath[0] = 0;
    GetModuleFileNameA(NULL, s_exePath, sizeof(s_exePath) - 1);
    s_exePath[sizeof(s_exePath) - 1] = 0;
    CrashDirName(s_exePath, s_exeDir, sizeof(s_exeDir));
    _snprintf(s_pdbPath, sizeof(s_pdbPath) - 1, "%s\\BO1Zombies.pdb", s_exeDir);
    s_pdbPath[sizeof(s_pdbPath) - 1] = 0;
    const char *cl = GetCommandLineA();
    _snprintf(s_commandLine, sizeof(s_commandLine) - 1, "%s", cl ? cl : "");
    s_commandLine[sizeof(s_commandLine) - 1] = 0;
}

static bool CrashEnsureDir(const char *path)
{
    if (!path || !path[0])
        return false;
    if (CrashDirExists(path))
        return true;
    int r = SHCreateDirectoryExA(NULL, path, NULL);
    if (r == ERROR_SUCCESS || r == ERROR_ALREADY_EXISTS || r == ERROR_FILE_EXISTS)
        return CrashDirExists(path);
    // one more try for a plain, already existing parent
    if (CreateDirectoryA(path, NULL))
        return true;
    DWORD err = GetLastError();
    return (err == ERROR_ALREADY_EXISTS) && CrashDirExists(path);
}

static bool CrashWriteWhole(const char *path, const void *data, size_t len)
{
    HANDLE h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    bool ok = true;
    size_t off = 0;
    while (off < len)
    {
        DWORD chunk = (DWORD)((len - off) > 0x100000 ? 0x100000 : (len - off));
        DWORD written = 0;
        if (!WriteFile(h, (const char *)data + off, chunk, &written, NULL) || written == 0)
        {
            ok = false;
            break;
        }
        off += written;
    }
    CloseHandle(h);
    return ok;
}

static bool CrashWriteText(const char *path, const char *text)
{
    return CrashWriteWhole(path, text, strlen(text));
}

static bool CrashAppendText(const char *path, const char *text)
{
    HANDLE h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, text, (DWORD)strlen(text), &written, NULL);
    CloseHandle(h);
    return ok != FALSE;
}

// Shared-read copy: console logs are usually still open for writing by the engine.
static bool CrashCopyShared(const char *src, const char *dst)
{
    HANDLE in = CreateFileA(src, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (in == INVALID_HANDLE_VALUE)
        return false;
    HANDLE out = CreateFileA(dst, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (out == INVALID_HANDLE_VALUE)
    {
        CloseHandle(in);
        return false;
    }
    static char copyBuf[64 * 1024];
    bool ok = true;
    for (;;)
    {
        DWORD got = 0;
        if (!ReadFile(in, copyBuf, sizeof(copyBuf), &got, NULL))
        {
            ok = false;
            break;
        }
        if (!got)
            break;
        DWORD off = 0;
        while (off < got)
        {
            DWORD wrote = 0;
            if (!WriteFile(out, copyBuf + off, got - off, &wrote, NULL) || !wrote)
            {
                ok = false;
                break;
            }
            off += wrote;
        }
        if (!ok)
            break;
    }
    CloseHandle(out);
    CloseHandle(in);
    return ok;
}

static bool CrashReadFileShared(const char *path, char *out, size_t cap, size_t *outLen)
{
    if (outLen)
        *outLen = 0;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size))
    {
        CloseHandle(h);
        return false;
    }
    unsigned long long want = (unsigned long long)size.QuadPart;
    if (want >= cap)
        want = cap ? cap - 1 : 0;
    LARGE_INTEGER start;
    start.QuadPart = size.QuadPart - (LONGLONG)want;
    if (!SetFilePointerEx(h, start, NULL, FILE_BEGIN))
    {
        CloseHandle(h);
        return false;
    }
    DWORD got = 0;
    BOOL ok = ReadFile(h, out, (DWORD)want, &got, NULL);
    CloseHandle(h);
    if (!ok)
        return false;
    out[got] = 0;
    if (outLen)
        *outLen = got;
    return true;
}

// last N newline-terminated lines of text
static void CrashLastLines(const char *text, int maxLines, char *out, size_t cap)
{
    if (!cap)
        return;
    out[0] = 0;
    if (!text || !text[0])
        return;
    size_t len = strlen(text);
    size_t pos = len;
    int lines = 0;
    while (pos > 0 && lines <= maxLines)
    {
        --pos;
        if (text[pos] == '\n')
            ++lines;
    }
    if (lines > maxLines)
        ++pos;
    _snprintf(out, cap - 1, "%s", text + pos);
    out[cap - 1] = 0;
}

static void CrashEnginePath(const char *name, char *out, size_t cap)
{
    _snprintf(out, cap - 1, "%s\\main\\%s", s_exeDir, name);
    out[cap - 1] = 0;
}

// ---------------------------------------------------------------------------
// dvars
// ---------------------------------------------------------------------------
static const dvar_t *CrashDvar(const char *name)
{
    if (!s_cvarsRegistered || !Dvar_IsSystemActive())
        return NULL;
    return Dvar_FindVar(name);
}

static const char *CrashDvarStr(const char *name, const char *fallback)
{
    const dvar_t *d = CrashDvar(name);
    if (d && d->type == DVAR_TYPE_STRING && d->current.string)
        return d->current.string;
    return fallback;
}

static int CrashDvarInt(const char *name, int fallback)
{
    const dvar_t *d = CrashDvar(name);
    if (!d)
        return fallback;
    if (d->type == DVAR_TYPE_INT || d->type == DVAR_TYPE_ENUM)
        return d->current.integer;
    if (d->type == DVAR_TYPE_BOOL)
        return d->current.enabled ? 1 : 0;
    return fallback;
}

static bool CrashDvarBool(const char *name, bool fallback)
{
    const dvar_t *d = CrashDvar(name);
    if (!d)
        return fallback;
    if (d->type == DVAR_TYPE_BOOL)
        return d->current.enabled;
    if (d->type == DVAR_TYPE_INT || d->type == DVAR_TYPE_ENUM)
        return d->current.integer != 0;
    return fallback;
}

static bool CrashEnabled(const dvar_t *d, bool fallback)
{
    if (!d)
        return fallback;
    return d->current.enabled;
}

static int CrashIntValue(const dvar_t *d, int fallback)
{
    if (!d)
        return fallback;
    return d->current.integer;
}

static const char *CrashStringValue(const dvar_t *d, const char *fallback)
{
    if (!d || d->type != DVAR_TYPE_STRING || !d->current.string)
        return fallback;
    return d->current.string;
}

// ---------------------------------------------------------------------------
// timestamps / OS / hardware
// ---------------------------------------------------------------------------
static void CrashFormatTime(const SYSTEMTIME *st, char *out, size_t cap, bool utc)
{
    _snprintf(out, cap - 1, "%04u-%02u-%02u %02u:%02u:%02u%s",
              st->wYear, st->wMonth, st->wDay, st->wHour, st->wMinute, st->wSecond,
              utc ? " UTC" : "");
    out[cap - 1] = 0;
}

static void CrashFolderStamp(char *out, size_t cap)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    _snprintf(out, cap - 1, "%04u%02u%02u-%02u%02u%02u",
              st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    out[cap - 1] = 0;
}

typedef struct BO1_RTL_OSVERSIONINFOW
{
    ULONG dwOSVersionInfoSize;
    ULONG dwMajorVersion;
    ULONG dwMinorVersion;
    ULONG dwBuildNumber;
    ULONG dwPlatformId;
    WCHAR szCSDVersion[128];
} BO1_RTL_OSVERSIONINFOW;

typedef LONG(WINAPI *RtlGetVersion_t)(BO1_RTL_OSVERSIONINFOW *);

static bool CrashRegStr(HKEY root, const char *subkey, const char *value, char *out, size_t cap)
{
    if (!out || !cap)
        return false;
    out[0] = 0;
    DWORD size = (DWORD)cap;
    DWORD type = 0;
    LONG r = RegGetValueA(root, subkey, value, RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, &type, out, &size);
    if (r != ERROR_SUCCESS || size == 0)
    {
        size = (DWORD)cap;
        r = RegGetValueA(root, subkey, value, RRF_RT_REG_SZ, &type, out, &size);
    }
    if (r != ERROR_SUCCESS)
    {
        out[0] = 0;
        return false;
    }
    out[cap - 1] = 0;
    return true;
}

static bool CrashRegDword(HKEY root, const char *subkey, const char *value, DWORD *out)
{
    DWORD data = 0;
    DWORD size = sizeof(data);
    DWORD type = 0;
    LONG r = RegGetValueA(root, subkey, value, RRF_RT_REG_DWORD | RRF_SUBKEY_WOW6464KEY, &type, &data, &size);
    if (r != ERROR_SUCCESS)
        r = RegGetValueA(root, subkey, value, RRF_RT_REG_DWORD, &type, &data, &size);
    if (r != ERROR_SUCCESS)
        return false;
    if (out)
        *out = data;
    return true;
}

static int CrashPhysicalCores()
{
    static SYSTEM_LOGICAL_PROCESSOR_INFORMATION info[128];
    DWORD len = 0;
    if (!GetLogicalProcessorInformation(info, &len) || len > sizeof(info))
        return 0;
    int cores = 0;
    const DWORD n = len / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION);
    for (DWORD i = 0; i < n; ++i)
    {
        if (info[i].Relationship == RelationProcessorCore)
            ++cores;
    }
    return cores;
}

static void CrashGpuNameFromRegistry(char *out, size_t cap)
{
    out[0] = 0;
    CrashRegStr(HKEY_LOCAL_MACHINE,
                "SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000",
                "DriverDesc", out, cap);
    if (!out[0])
    {
        CrashRegStr(HKEY_LOCAL_MACHINE,
                    "SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0001",
                    "DriverDesc", out, cap);
    }
}

// Best-effort VRAM through DXGI (D3D9 has no VRAM query; the adapter identifier does
// not carry it). The raw vtables avoid a dxgi.lib dependency.
struct BO1_DXGI_ADAPTER_DESC1
{
    WCHAR Description[128];
    UINT VendorId;
    UINT DeviceId;
    UINT SubSysId;
    UINT Revision;
    SIZE_T DedicatedVideoMemory;
    SIZE_T DedicatedSystemMemory;
    SIZE_T SharedSystemMemory;
    LUID AdapterLuid;
    UINT Flags;
};

typedef HRESULT(WINAPI *CreateDXGIFactory1_t)(REFIID, void **);

static unsigned long long CrashDxgiVramMb()
{
    static const GUID iidFactory1 = {0x770aae78, 0xf26f, 0x4dba, {0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87}};
    HMODULE dxgi = LoadLibraryA("dxgi.dll");
    if (!dxgi)
        return 0;
    CreateDXGIFactory1_t create = (CreateDXGIFactory1_t)GetProcAddress(dxgi, "CreateDXGIFactory1");
    if (!create)
    {
        FreeLibrary(dxgi);
        return 0;
    }
    unsigned long long mb = 0;
    __try
    {
        void *factory = NULL;
        if (SUCCEEDED(create(iidFactory1, &factory)) && factory)
        {
            typedef HRESULT(STDMETHODCALLTYPE * EnumAdapters1_t)(void *, UINT, void **);
            typedef HRESULT(STDMETHODCALLTYPE * GetDesc1_t)(void *, BO1_DXGI_ADAPTER_DESC1 *);
            typedef ULONG(STDMETHODCALLTYPE * Release_t)(void *);
            EnumAdapters1_t enumAdapters = (EnumAdapters1_t)(*(void ***)factory)[12];
            Release_t releaseFactory = (Release_t)(*(void ***)factory)[2];
            void *adapter = NULL;
            if (enumAdapters && SUCCEEDED(enumAdapters(factory, 0, &adapter)) && adapter)
            {
                GetDesc1_t getDesc = (GetDesc1_t)(*(void ***)adapter)[10];
                Release_t releaseAdapter = (Release_t)(*(void ***)adapter)[2];
                BO1_DXGI_ADAPTER_DESC1 desc;
                memset(&desc, 0, sizeof(desc));
                if (getDesc && SUCCEEDED(getDesc(adapter, &desc)))
                    mb = (unsigned long long)desc.DedicatedVideoMemory / (1024ULL * 1024ULL);
                if (releaseAdapter)
                    releaseAdapter(adapter);
            }
            if (releaseFactory)
                releaseFactory(factory);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        mb = 0;
    }
    FreeLibrary(dxgi);
    return mb;
}

static void CrashGpuInfo(char *name, size_t nameCap, unsigned *vendorId, unsigned *deviceId,
                         char *driver, size_t driverCap, unsigned long long *vramMb)
{
    name[0] = 0;
    driver[0] = 0;
    *vendorId = 0;
    *deviceId = 0;
    *vramMb = 0;

    __try
    {
        if (dx.d3d9)
        {
            D3DADAPTER_IDENTIFIER9 id;
            memset(&id, 0, sizeof(id));
            if (dx.d3d9->GetAdapterIdentifier(dx.adapterIndex, 0, &id) == D3D_OK)
            {
                _snprintf(name, nameCap - 1, "%s", id.Description);
                name[nameCap - 1] = 0;
                *vendorId = id.VendorId;
                *deviceId = id.DeviceId;
                const unsigned int hi = (unsigned int)(id.DriverVersion.HighPart & 0xFFFFFFFF);
                const unsigned int lo = (unsigned int)(id.DriverVersion.LowPart & 0xFFFFFFFF);
                _snprintf(driver, driverCap - 1, "%u.%u.%u.%u",
                          (hi >> 16) & 0xFFFF, hi & 0xFFFF, (lo >> 16) & 0xFFFF, lo & 0xFFFF);
                driver[driverCap - 1] = 0;
            }
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        name[0] = 0;
        driver[0] = 0;
    }

    if (!name[0])
    {
        if (sys_info.gpuDescription[0])
            _snprintf(name, nameCap - 1, "%s", sys_info.gpuDescription);
        else
            CrashGpuNameFromRegistry(name, nameCap);
        name[nameCap - 1] = 0;
    }
    if (!driver[0])
    {
        CrashRegStr(HKEY_LOCAL_MACHINE,
                    "SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000",
                    "DriverVersion", driver, driverCap);
        if (!driver[0])
        {
            CrashRegStr(HKEY_LOCAL_MACHINE,
                        "SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0001",
                        "DriverVersion", driver, driverCap);
        }
    }
    if (!name[0])
        _snprintf(name, nameCap - 1, "unknown (renderer not initialized)");
    name[nameCap - 1] = 0;
    if (!driver[0])
        _snprintf(driver, driverCap - 1, "unknown");
    driver[driverCap - 1] = 0;

    *vramMb = CrashDxgiVramMb();
    if (!*vramMb)
    {
        // GetAvailableTextureMem is not VRAM, but it is a useful order of magnitude
        // for a D3D9-only process and is labelled as such.
        __try
        {
            if (dx.device)
                *vramMb = (unsigned long long)dx.device->GetAvailableTextureMem() / (1024ULL * 1024ULL);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            *vramMb = 0;
        }
    }
}

static void CrashSystemInfo(CrashBuf *b)
{
    SYSTEMTIME lt, ut;
    GetLocalTime(&lt);
    GetSystemTime(&ut);
    char local[64], utc[64];
    CrashFormatTime(&lt, local, sizeof(local), false);
    CrashFormatTime(&ut, utc, sizeof(utc), true);
    _snprintf(s_report.localTime, sizeof(s_report.localTime) - 1, "%s", local);
    _snprintf(s_report.utcTime, sizeof(s_report.utcTime) - 1, "%s", utc);

    BO1_RTL_OSVERSIONINFOW osv;
    memset(&osv, 0, sizeof(osv));
    osv.dwOSVersionInfoSize = sizeof(osv);
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    RtlGetVersion_t rtlGetVersion = ntdll ? (RtlGetVersion_t)GetProcAddress(ntdll, "RtlGetVersion") : NULL;
    if (rtlGetVersion)
        rtlGetVersion(&osv);

    char product[160] = "";
    char display[80] = "";
    CrashRegStr(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "ProductName", product, sizeof(product));
    CrashRegStr(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "DisplayVersion", display, sizeof(display));
    if (!display[0])
    {
        CrashRegStr(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "ReleaseId", display, sizeof(display));
    }
    DWORD ubr = 0;
    CrashRegDword(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "UBR", &ubr);

    SYSTEM_INFO si;
    GetNativeSystemInfo(&si);
    const char *arch = "unknown";
    switch (si.wProcessorArchitecture)
    {
    case PROCESSOR_ARCHITECTURE_INTEL: arch = "x86"; break;
    case PROCESSOR_ARCHITECTURE_AMD64: arch = "x64"; break;
    case PROCESSOR_ARCHITECTURE_ARM: arch = "ARM"; break;
    case PROCESSOR_ARCHITECTURE_ARM64: arch = "ARM64"; break;
    default: break;
    }

    char cpuName[128] = "";
    char cpuVendor[32] = "";
    if (sys_info.cpuName[0])
        _snprintf(cpuName, sizeof(cpuName) - 1, "%s", sys_info.cpuName);
    if (!cpuName[0])
    {
        CrashRegStr(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                    "ProcessorNameString", cpuName, sizeof(cpuName));
    }
    if (sys_info.cpuVendor[0])
        _snprintf(cpuVendor, sizeof(cpuVendor) - 1, "%s", sys_info.cpuVendor);
    const int physical = CrashPhysicalCores();
    const int logical = sys_info.logicalCpuCount ? sys_info.logicalCpuCount
                                                 : (int)si.dwNumberOfProcessors;

    MEMORYSTATUSEX mem;
    memset(&mem, 0, sizeof(mem));
    mem.dwLength = sizeof(mem);
    GlobalMemoryStatusEx(&mem);
    const unsigned long long ramMb = (unsigned long long)(mem.ullTotalPhys / (1024ULL * 1024ULL));

    char gpu[512] = "";
    char driver[160] = "";
    unsigned gpuVendor = 0, gpuDevice = 0;
    unsigned long long vramMb = 0;
    CrashGpuInfo(gpu, sizeof(gpu), &gpuVendor, &gpuDevice, driver, sizeof(driver), &vramMb);

    const char *sound = CrashDvarStr("sd_xa2_device_name", "unknown");
    const char *soundGuid = CrashDvarStr("sd_xa2_device_guid", "unknown");

    CBAddf(b, "os_name: %s\n", product[0] ? product : "Windows");
    CBAddf(b, "os_version: %u.%u", (unsigned)osv.dwMajorVersion, (unsigned)osv.dwMinorVersion);
    if (display[0])
        CBAddf(b, " (%s)", display);
    CBAdd(b, "\n");
    CBAddf(b, "os_build: %u", (unsigned)osv.dwBuildNumber);
    if (ubr)
        CBAddf(b, ".%u", (unsigned)ubr);
    CBAdd(b, "\n");
    CBAddf(b, "os_arch: %s (process %s)\n", arch, BO1_BUILD_ARCH);
    CBAddf(b, "cpu: %s\n", cpuName[0] ? cpuName : "unknown");
    CBAddf(b, "cpu_vendor: %s\n", cpuVendor[0] ? cpuVendor : "unknown");
    CBAddf(b, "cpu_cores: %d physical, %d logical\n", physical > 0 ? physical : logical, logical);
    CBAddf(b, "ram_mb: %llu\n", ramMb);
    CBAddf(b, "gpu: %s\n", gpu);
    CBAddf(b, "gpu_vendor_id: 0x%04X\n", gpuVendor);
    CBAddf(b, "gpu_device_id: 0x%04X\n", gpuDevice);
    CBAddf(b, "gpu_driver: %s\n", driver);
    CBAddf(b, "gpu_vram_mb: %llu%s\n", vramMb,
           vramMb ? "" : " (best effort; D3D9 has no VRAM query, DXGI unavailable)");
    CBAddf(b, "sound_device: %s\n", sound);
    CBAddf(b, "sound_guid: %s\n", soundGuid);
    CBAddf(b, "process_arch: %s\n", BO1_BUILD_ARCH);
}

// ---------------------------------------------------------------------------
// game state
// ---------------------------------------------------------------------------
static void CrashGameInfo(CrashReport *r)
{
    r->mode[0] = 0;
    if (CrashDvarBool("bo1_zombies", false))
        _snprintf(r->mode, sizeof(r->mode) - 1, "zombies (Zombie mode)");
    else
        _snprintf(r->mode, sizeof(r->mode) - 1, "multiplayer");
    r->mode[sizeof(r->mode) - 1] = 0;

    const bool headless = Sys_IsHeadless();
    const bool headlessClient = Sys_IsHeadlessClient();
    const bool dedicated = IsDedicatedServer();
    const bool listen = CrashDvarBool("sv_running", false);

    if (headless)
    {
        if (headlessClient)
        {
            _snprintf(r->role, sizeof(r->role) - 1, "headless-client (listen server on the private desktop)");
            _snprintf(r->roleSuffix, sizeof(r->roleSuffix) - 1, "client");
        }
        else
        {
            _snprintf(r->role, sizeof(r->role) - 1, "headless-server (dedicated, windowless)");
            _snprintf(r->roleSuffix, sizeof(r->roleSuffix) - 1, "server");
        }
    }
    else if (dedicated)
    {
        _snprintf(r->role, sizeof(r->role) - 1, "dedicated-server");
        _snprintf(r->roleSuffix, sizeof(r->roleSuffix) - 1, "server");
    }
    else if (listen)
    {
        _snprintf(r->role, sizeof(r->role) - 1, "listen-server client");
        _snprintf(r->roleSuffix, sizeof(r->roleSuffix) - 1, "client");
    }
    else
    {
        _snprintf(r->role, sizeof(r->role) - 1, "client");
        _snprintf(r->roleSuffix, sizeof(r->roleSuffix) - 1, "client");
    }
    r->role[sizeof(r->role) - 1] = 0;
    r->roleSuffix[sizeof(r->roleSuffix) - 1] = 0;

    const char *map = CrashDvarStr("sv_mapname", "");
    if (!map[0])
        map = CrashDvarStr("mapname", "");
    _snprintf(r->map, sizeof(r->map) - 1, "%s", map[0] ? map : "unknown");
    r->map[sizeof(r->map) - 1] = 0;

    char gt[80] = "";
    if (sv.gametype[0])
        _snprintf(gt, sizeof(gt) - 1, "%s", sv.gametype);
    if (!gt[0])
        _snprintf(gt, sizeof(gt) - 1, "%s", CrashDvarStr("g_gametype", "unknown"));
    _snprintf(r->gametype, sizeof(r->gametype) - 1, "%s", gt);
    r->gametype[sizeof(r->gametype) - 1] = 0;

    r->players = 0;
    r->maxPlayers = CrashDvarInt("sv_maxclients", CrashDvarInt("com_maxclients", 0));
    if (svs.initialized && svs.clients)
    {
        int max = r->maxPlayers;
        if (max <= 0 || max > 64)
            max = 32;
        for (int i = 0; i < max; ++i)
        {
            if (svs.clients[i].header.state >= CS_CONNECTED && svs.clients[i].header.state <= CS_ACTIVE)
                ++r->players;
        }
        r->serverTimeMs = svs.time;
    }
    r->levelTimeMs = (listen || dedicated) ? level.time : 0;
}

// ---------------------------------------------------------------------------
// exception / stack
// ---------------------------------------------------------------------------
static const char *CrashExceptionName(unsigned int code)
{
    switch (code)
    {
    case 0xC0000005: return "EXCEPTION_ACCESS_VIOLATION";
    case 0xC0000006: return "EXCEPTION_IN_PAGE_ERROR";
    case 0xC000001D: return "EXCEPTION_ILLEGAL_INSTRUCTION";
    case 0xC0000025: return "EXCEPTION_NONCONTINUABLE_EXCEPTION";
    case 0xC0000026: return "EXCEPTION_INVALID_DISPOSITION";
    case 0xC000008C: return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
    case 0xC000008D: return "EXCEPTION_FLT_DENORMAL_OPERAND";
    case 0xC000008E: return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
    case 0xC0000090: return "EXCEPTION_FLT_INVALID_OPERATION";
    case 0xC0000094: return "EXCEPTION_INT_DIVIDE_BY_ZERO";
    case 0xC00000FD: return "EXCEPTION_STACK_OVERFLOW";
    case 0xC0000409: return "EXCEPTION_STACK_BUFFER_OVERRUN";
    case 0x80000003: return "EXCEPTION_BREAKPOINT (assert / __debugbreak)";
    case 0x80000004: return "EXCEPTION_SINGLE_STEP";
    case 0xE0000001: return "BO1_FATAL_ERROR (fatal Com_Error / Sys_Error)";
    default: return "UNKNOWN_EXCEPTION";
    }
}

static bool CrashModuleForAddress(DWORD addr, HMODULE *module, char *name, size_t nameCap, DWORD *offset)
{
    if (module)
        *module = NULL;
    if (name && nameCap)
        name[0] = 0;
    if (offset)
        *offset = 0;
    HMODULE mod = NULL;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCSTR)addr, &mod) || !mod)
        return false;
    char path[MAX_PATH] = "";
    GetModuleFileNameA(mod, path, sizeof(path));
    if (module)
        *module = mod;
    if (name && nameCap)
    {
        _snprintf(name, nameCap - 1, "%s", CrashName(path));
        name[nameCap - 1] = 0;
    }
    if (offset)
        *offset = addr - (DWORD)mod;
    return true;
}

static void CrashFormatAddress(DWORD addr, char *out, size_t cap)
{
    HMODULE mod = NULL;
    char name[260] = "";
    DWORD offset = 0;
    if (CrashModuleForAddress(addr, &mod, name, sizeof(name), &offset))
    {
        HMODULE exe = GetModuleHandleA(NULL);
        if (mod == exe)
            _snprintf(out, cap - 1, "%s+0x%X (RVA 0x%X, image base 0x%08X)", name, offset, offset, (unsigned)mod);
        else
            _snprintf(out, cap - 1, "%s+0x%X", name, offset);
    }
    else
        _snprintf(out, cap - 1, "0x%08X (no module)", addr);
    out[cap - 1] = 0;
}

// dbghelp for the stack: dynamically loaded, local PDB only. Best effort; any
// failure yields module+offset, which is the documented fallback.
typedef BOOL(WINAPI *SymInitialize_t)(HANDLE, PCSTR, BOOL);
typedef DWORD(WINAPI *SymSetOptions_t)(DWORD);
typedef DWORD64(WINAPI *SymLoadModuleEx_t)(HANDLE, HANDLE, PCSTR, PCSTR, DWORD64, DWORD, PMODLOAD_DATA, DWORD);
typedef BOOL(WINAPI *SymFromAddr_t)(HANDLE, DWORD64, PDWORD64, PSYMBOL_INFO);
typedef BOOL(WINAPI *SymGetLineFromAddr64_t)(HANDLE, DWORD64, PDWORD, PIMAGEHLP_LINE64);
typedef BOOL(WINAPI *SymCleanup_t)(HANDLE);

static HMODULE s_dbghelpForSymbols;
static SymInitialize_t s_pSymInitialize;
static SymSetOptions_t s_pSymSetOptions;
static SymLoadModuleEx_t s_pSymLoadModuleEx;
static SymFromAddr_t s_pSymFromAddr;
static SymGetLineFromAddr64_t s_pSymGetLineFromAddr64;
static bool s_symbolsTried;
static bool s_symbolsReady;

static void CrashEnableSymbols()
{
    if (s_symbolsTried)
        return;
    s_symbolsTried = true;
    s_dbghelpForSymbols = LoadLibraryA("dbghelp.dll");
    if (!s_dbghelpForSymbols)
        return;
    s_pSymInitialize = (SymInitialize_t)GetProcAddress(s_dbghelpForSymbols, "SymInitialize");
    s_pSymSetOptions = (SymSetOptions_t)GetProcAddress(s_dbghelpForSymbols, "SymSetOptions");
    s_pSymLoadModuleEx = (SymLoadModuleEx_t)GetProcAddress(s_dbghelpForSymbols, "SymLoadModuleEx");
    s_pSymFromAddr = (SymFromAddr_t)GetProcAddress(s_dbghelpForSymbols, "SymFromAddr");
    s_pSymGetLineFromAddr64 = (SymGetLineFromAddr64_t)GetProcAddress(s_dbghelpForSymbols, "SymGetLineFromAddr64");
    if (!s_pSymInitialize || !s_pSymLoadModuleEx || !s_pSymFromAddr)
        return;
    if (s_pSymSetOptions)
        s_pSymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_OMAP_FIND_NEAREST);
    if (!s_pSymInitialize(GetCurrentProcess(), s_exeDir, FALSE))
        return;
    HMODULE exe = GetModuleHandleA(NULL);
    if (!exe)
        return;
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)exe;
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)((const char *)exe + dos->e_lfanew);
    s_pSymLoadModuleEx(GetCurrentProcess(), NULL, s_exePath, NULL, (DWORD64)(DWORD_PTR)exe,
                       nt->OptionalHeader.SizeOfImage, NULL, 0);
    s_symbolsReady = true;
}

static bool CrashAddressInExe(DWORD addr)
{
    HMODULE exe = GetModuleHandleA(NULL);
    if (!exe)
        return false;
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)exe;
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)((const char *)exe + dos->e_lfanew);
    const DWORD base = (DWORD)(DWORD_PTR)exe;
    return addr >= base && addr < base + nt->OptionalHeader.SizeOfImage;
}

static void CrashFormatSymbol(DWORD addr, char *out, size_t cap)
{
    out[0] = 0;
    char fallback[512];
    CrashFormatAddress(addr, fallback, sizeof(fallback));
    if (!s_symbolsReady || !CrashAddressInExe(addr))
    {
        _snprintf(out, cap - 1, "%s", fallback);
        out[cap - 1] = 0;
        return;
    }
    char symBuf[sizeof(SYMBOL_INFO) + 512];
    SYMBOL_INFO *sym = (SYMBOL_INFO *)symBuf;
    memset(sym, 0, sizeof(symBuf));
    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
    sym->MaxNameLen = 500;
    DWORD64 displacement = 0;
    if (!s_pSymFromAddr(GetCurrentProcess(), (DWORD64)addr, &displacement, sym))
    {
        _snprintf(out, cap - 1, "%s", fallback);
        out[cap - 1] = 0;
        return;
    }
    char lineText[300] = "";
    if (s_pSymGetLineFromAddr64)
    {
        IMAGEHLP_LINE64 line;
        memset(&line, 0, sizeof(line));
        line.SizeOfStruct = sizeof(line);
        DWORD lineDisp = 0;
        if (s_pSymGetLineFromAddr64(GetCurrentProcess(), (DWORD64)addr, &lineDisp, &line) && line.FileName)
        {
            _snprintf(lineText, sizeof(lineText) - 1, " (%s:%lu)", CrashName(line.FileName),
                      (unsigned long)line.LineNumber);
            lineText[sizeof(lineText) - 1] = 0;
        }
    }
    _snprintf(out, cap - 1, "%s!%s+0x%llX%s", CrashName(s_exePath), sym->Name,
              (unsigned long long)displacement, lineText);
    out[cap - 1] = 0;
}

static void CrashBuildExceptionSection(CrashReport *r)
{
    CrashBuf b;
    CBInit(&b, s_exceptionText, sizeof(s_exceptionText));
    _EXCEPTION_POINTERS *info = r->exInfo;
    const EXCEPTION_RECORD *rec = info ? info->ExceptionRecord : NULL;
    const CONTEXT *ctx = info ? info->ContextRecord : NULL;

    CBAdd(&b, "--- Exception ---\n");
    if (!rec || !ctx)
    {
        CBAdd(&b, "no exception record (fatal error path)\n");
        return;
    }

    char addrText[512];
    CrashFormatAddress((DWORD)(DWORD_PTR)rec->ExceptionAddress, addrText, sizeof(addrText));
    CBAddf(&b, "code: 0x%08X (%s)\n", (unsigned)rec->ExceptionCode, CrashExceptionName(rec->ExceptionCode));
    CBAddf(&b, "address: 0x%08X\n", (unsigned)(DWORD_PTR)rec->ExceptionAddress);
    CBAddf(&b, "module: %s\n", addrText);
    CBAddf(&b, "thread_id: %u\n", (unsigned)GetCurrentThreadId());
    CBAddf(&b, "flags: 0x%08X\n", (unsigned)rec->ExceptionFlags);
    CBAddf(&b, "parameters: %u\n", (unsigned)rec->NumberParameters);
    if (rec->ExceptionCode == 0xC0000005 && rec->NumberParameters >= 2)
    {
        const char *kind = "unknown";
        if (rec->ExceptionInformation[0] == 0)
            kind = "read";
        else if (rec->ExceptionInformation[0] == 1)
            kind = "write";
        else if (rec->ExceptionInformation[0] == 8)
            kind = "execute";
        CBAddf(&b, "access: %s at 0x%08X\n", kind,
               (unsigned)(DWORD_PTR)rec->ExceptionInformation[1]);
    }
    for (DWORD i = 0; i < rec->NumberParameters && i < 15; ++i)
        CBAddf(&b, "param[%u]: 0x%08X\n", (unsigned)i, (unsigned)(DWORD_PTR)rec->ExceptionInformation[i]);

    CBAdd(&b, "\n--- Faulting thread context ---\n");
    CBAddf(&b, "EIP=%08X ESP=%08X EBP=%08X EFLAGS=%08X\n",
           (unsigned)ctx->Eip, (unsigned)ctx->Esp, (unsigned)ctx->Ebp, (unsigned)ctx->EFlags);
    CBAddf(&b, "EAX=%08X EBX=%08X ECX=%08X EDX=%08X\n",
           (unsigned)ctx->Eax, (unsigned)ctx->Ebx, (unsigned)ctx->Ecx, (unsigned)ctx->Edx);
    CBAddf(&b, "ESI=%08X EDI=%08X\n", (unsigned)ctx->Esi, (unsigned)ctx->Edi);
    CBAddf(&b, "CS=%04X SS=%04X DS=%04X ES=%04X FS=%04X GS=%04X\n",
           (unsigned)ctx->SegCs, (unsigned)ctx->SegSs, (unsigned)ctx->SegDs,
           (unsigned)ctx->SegEs, (unsigned)ctx->SegFs, (unsigned)ctx->SegGs);

    CBAdd(&b, "\n--- Symbolized stack (innermost first; local PDB when present) ---\n");
    char sym[700];
    CBAddf(&b, "fault    0x%08X  ", (unsigned)(DWORD_PTR)rec->ExceptionAddress);
    CrashFormatSymbol((DWORD)(DWORD_PTR)rec->ExceptionAddress, sym, sizeof(sym));
    CBAddf(&b, "%s\n", sym);

    // EBP chain: the exe keeps frame pointers, so this is the clean caller list.
    const DWORD esp = (DWORD)ctx->Esp;
    const DWORD *fp = (const DWORD *)(DWORD_PTR)ctx->Ebp;
    int frameNo = 0;
    for (int i = 0; i < 40 && fp; ++i)
    {
        if ((DWORD)(DWORD_PTR)fp < esp || ((DWORD)(DWORD_PTR)fp & 3) || IsBadReadPtr(fp, 8))
            break;
        const DWORD ret = fp[1];
        if (ret > 0x10000 && !IsBadReadPtr((const void *)(DWORD_PTR)ret, 1))
        {
            CrashFormatSymbol(ret, sym, sizeof(sym));
            CBAddf(&b, "frame %2d 0x%08X  %s\n", ++frameNo, (unsigned)ret, sym);
        }
        const DWORD next = fp[0];
        if (next <= (DWORD)(DWORD_PTR)fp)
            break;
        fp = (const DWORD *)(DWORD_PTR)next;
    }

    CBAdd(&b, "\n--- Raw stack return-address scan (module+offset fallback) ---\n");
    const DWORD *sp = (const DWORD *)(DWORD_PTR)ctx->Esp;
    int found = 0;
    DWORD last = 0;
    for (int i = 0; i < 4096 && found < 48; ++i)
    {
        if (IsBadReadPtr(sp + i, 4))
            break;
        const DWORD v = sp[i];
        if (v == last)
            continue;
        HMODULE mod = NULL;
        char modName[260];
        DWORD off = 0;
        if (v > 0x10000 && CrashModuleForAddress(v, &mod, modName, sizeof(modName), &off))
        {
            CBAddf(&b, "stack %2d 0x%08X  %s+0x%X\n", ++found, (unsigned)v, modName, off);
            last = v;
        }
    }
    if (!found)
        CBAdd(&b, "(no module return addresses found on the stack)\n");
}

// ---------------------------------------------------------------------------
// modules / dvars / mods / logs
// ---------------------------------------------------------------------------
static void CrashBuildModuleSection()
{
    CrashBuf b;
    CBInit(&b, s_moduleText, sizeof(s_moduleText));
    CBAdd(&b, "--- Loaded modules (base size path) ---\n");
    HMODULE mods[512];
    DWORD needed = 0;
    if (!EnumProcessModules(GetCurrentProcess(), mods, sizeof(mods), &needed))
    {
        CBAddf(&b, "EnumProcessModules failed (error %lu)\n", (unsigned long)GetLastError());
        return;
    }
    const int count = (int)(needed / sizeof(HMODULE));
    const int limit = count > 512 ? 512 : count;
    for (int i = 0; i < limit; ++i)
    {
        char path[MAX_PATH] = "";
        MODULEINFO mi;
        memset(&mi, 0, sizeof(mi));
        GetModuleFileNameExA(GetCurrentProcess(), mods[i], path, sizeof(path));
        GetModuleInformation(GetCurrentProcess(), mods[i], &mi, sizeof(mi));
        CBAddf(&b, "%08X %08X %s\n", (unsigned)(DWORD_PTR)mods[i], (unsigned)mi.SizeOfImage,
               path[0] ? path : "?");
    }
    if (count > limit)
        CBAddf(&b, "... %d more modules not listed\n", count - limit);
}

static CrashBuf *s_dvarOut;
static bool s_dvarHeaderWritten;

static bool CrashDvarNameMatches(const char *name)
{
    static const char *prefixes[] = {"bo1_", "task8", "task9", "task19", "task11", "task12", "task13"};
    if (!name)
        return false;
    for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i)
    {
        if (!_strnicmp(name, prefixes[i], (int)strlen(prefixes[i])))
            return true;
    }
    return false;
}

static void __cdecl CrashDvarCallback(const dvar_s *dvar, void *)
{
    if (!dvar || !dvar->name || !CrashDvarNameMatches(dvar->name))
        return;
    char value[512] = "";
    switch (dvar->type)
    {
    case DVAR_TYPE_BOOL:
        _snprintf(value, sizeof(value) - 1, "%d", dvar->current.enabled ? 1 : 0);
        break;
    case DVAR_TYPE_INT:
    case DVAR_TYPE_ENUM:
        _snprintf(value, sizeof(value) - 1, "%d", dvar->current.integer);
        break;
    case DVAR_TYPE_INT64:
        _snprintf(value, sizeof(value) - 1, "%lld", (long long)dvar->current.integer64);
        break;
    case DVAR_TYPE_FLOAT:
        _snprintf(value, sizeof(value) - 1, "%.6g", dvar->current.value);
        break;
    case DVAR_TYPE_FLOAT_2:
        _snprintf(value, sizeof(value) - 1, "%.6g %.6g", dvar->current.vector[0], dvar->current.vector[1]);
        break;
    case DVAR_TYPE_FLOAT_3:
        _snprintf(value, sizeof(value) - 1, "%.6g %.6g %.6g", dvar->current.vector[0], dvar->current.vector[1], dvar->current.vector[2]);
        break;
    case DVAR_TYPE_FLOAT_4:
        _snprintf(value, sizeof(value) - 1, "%.6g %.6g %.6g %.6g", dvar->current.vector[0], dvar->current.vector[1], dvar->current.vector[2], dvar->current.vector[3]);
        break;
    case DVAR_TYPE_STRING:
        _snprintf(value, sizeof(value) - 1, "\"%s\"", dvar->current.string ? dvar->current.string : "");
        break;
    default:
        _snprintf(value, sizeof(value) - 1, "(type %d)", (int)dvar->type);
        break;
    }
    value[sizeof(value) - 1] = 0;
    CBAddf(s_dvarOut, "%-40s %s\n", dvar->name, value);
}

static void CrashBuildDvarSection()
{
    CrashBuf b;
    CBInit(&b, s_dvarText, sizeof(s_dvarText));
    CBAdd(&b, "--- Key dvars ---\n");
    static const char *fixed[] = {
        "fs_mods", "fs_game", "fs_homepath", "fs_basepath", "mapname", "sv_mapname",
        "g_gametype", "dedicated", "sv_maxclients", "com_maxclients", "sv_fps", "sv_timeout",
        "g_inactivity", "sd_xa2_device_name", "sd_xa2_device_guid",
        "version", "bo1_version", "com_developer", "QuitOnError", "com_verbosity",
    };
    s_dvarOut = &b;
    for (size_t i = 0; i < sizeof(fixed) / sizeof(fixed[0]); ++i)
    {
        const dvar_t *d = CrashDvar(fixed[i]);
        if (!d)
            continue;
        if (d->type == DVAR_TYPE_STRING)
            CBAddf(&b, "%-40s \"%s\"\n", fixed[i], d->current.string ? d->current.string : "");
        else if (d->type == DVAR_TYPE_BOOL)
            CBAddf(&b, "%-40s %d\n", fixed[i], d->current.enabled ? 1 : 0);
        else if (d->type == DVAR_TYPE_INT || d->type == DVAR_TYPE_ENUM)
            CBAddf(&b, "%-40s %d\n", fixed[i], d->current.integer);
        else if (d->type == DVAR_TYPE_FLOAT)
            CBAddf(&b, "%-40s %.6g\n", fixed[i], d->current.value);
        else
            CBAddf(&b, "%-40s (type %d)\n", fixed[i], (int)d->type);
    }
    CBAdd(&b, "\n--- bo1_* / task dvars ---\n");
    if (Dvar_IsSystemActive())
        Dvar_ForEach(CrashDvarCallback, NULL);
    s_dvarOut = NULL;
}

static void CrashBuildModsSection()
{
    CrashBuf b;
    CBInit(&b, s_modsText, sizeof(s_modsText));
    CBAdd(&b, "--- Mods / filesystem ---\n");
    CBAddf(&b, "fs_mods: %s\n", CrashDvarStr("fs_mods", ""));
    CBAddf(&b, "fs_game: %s\n", CrashDvarStr("fs_game", ""));
    CBAddf(&b, "fs_homepath: %s\n", CrashDvarStr("fs_homepath", ""));
    CBAddf(&b, "fs_basepath: %s\n", CrashDvarStr("fs_basepath", ""));
    const char *mods = CrashDvarStr("fs_mods", "");
    if (mods[0])
    {
        char copy[512];
        _snprintf(copy, sizeof(copy) - 1, "%s", mods);
        copy[sizeof(copy) - 1] = 0;
        char *p = copy;
        while (p && *p)
        {
            while (*p == ' ' || *p == ',' || *p == ';' || *p == '\t')
                ++p;
            if (!*p)
                break;
            char *start = p;
            while (*p && *p != ' ' && *p != ',' && *p != ';' && *p != '\t')
                ++p;
            char saved = *p;
            *p = 0;
            char modPath[MAX_PATH];
            CrashJoin(modPath, sizeof(modPath), s_exeDir, start);
            CBAddf(&b, "mod: %s (%s)\n", start, CrashDirExists(modPath) ? "directory present" : "directory missing");
            *p = saved;
        }
    }
}

static void CrashBuildLogTailSection()
{
    CrashBuf b;
    CBInit(&b, s_logTailText, sizeof(s_logTailText));
    char path[MAX_PATH + 32];
    CrashEnginePath("console_mp.log", path, sizeof(path));
    static char tail[80 * 1024];
    size_t got = 0;
    CBAddf(&b, "--- Last console lines (source: %s) ---\n", path);
    if (CrashReadFileShared(path, tail, sizeof(tail), &got) && got)
    {
        static char lines[80 * 1024];
        CrashLastLines(tail, 200, lines, sizeof(lines));
        CBAdd(&b, lines);
        if (b.len && b.p[b.len - 1] != '\n')
            CBAdd(&b, "\n");
    }
    else
    {
        CBAdd(&b, "(console_mp.log not readable)\n");
    }
}

// ---------------------------------------------------------------------------
// report / README / markdown
// ---------------------------------------------------------------------------
static void CrashBuildHeader(CrashBuf *b, CrashReport *r)
{
    const _EXCEPTION_POINTERS *info = r->exInfo;
    const EXCEPTION_RECORD *rec = info ? info->ExceptionRecord : NULL;
    SYSTEMTIME lt, ut;
    GetLocalTime(&lt);
    GetSystemTime(&ut);
    char local[64], utc[64];
    CrashFormatTime(&lt, local, sizeof(local), false);
    CrashFormatTime(&ut, utc, sizeof(utc), true);

    unsigned long long exeSize = 0;
    HANDLE exeFile = CreateFileA(s_exePath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                 NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (exeFile != INVALID_HANDLE_VALUE)
    {
        LARGE_INTEGER sz;
        if (GetFileSizeEx(exeFile, &sz))
            exeSize = (unsigned long long)sz.QuadPart;
        CloseHandle(exeFile);
    }

    char exeAddr[512] = "";
    if (rec)
        CrashFormatAddress((DWORD)(DWORD_PTR)rec->ExceptionAddress, exeAddr, sizeof(exeAddr));

    CBAddf(b, "report_format: 1\n");
    CBAddf(b, "report_kind: crash\n");
    CBAddf(b, "reason: %s\n", r->reason);
    if (s_assertSet)
        CBAddf(b, "assert: %s(%d): %s\n", s_assertFile, s_assertLine, s_assertText);
    if (r->copyMessage[0])
        CBAddf(b, "fatal_message: %s\n", r->copyMessage);
    CBAddf(b, "created_local: %s\ncreated_utc: %s\n", local, utc);

    CBAddf(b, "build_short: %s%s\n", BO1_BUILD_GIT_SHORT, BO1_BUILD_GIT_DIRTY ? "-dirty" : "");
    CBAddf(b, "build_sha: %s\n", BO1_BUILD_GIT_SHA);
    CBAddf(b, "build_dirty: %d\n", BO1_BUILD_GIT_DIRTY);
    CBAddf(b, "build_branch: %s\n", BO1_BUILD_GIT_BRANCH);
    CBAddf(b, "build_date_utc: %s\n", BO1_BUILD_DATE_UTC);
    CBAddf(b, "build_date_local: %s\n", BO1_BUILD_DATE_LOCAL);
    CBAddf(b, "build_config: %s\n", BO1_BUILD_CONFIG);
    CBAddf(b, "build_arch: %s\n", BO1_BUILD_ARCH);
    CBAddf(b, "build_compiler: %s\n", BO1_BUILD_COMPILER);
    CBAddf(b, "build_git_status: %s\n", BO1_BUILD_GIT_STATUS);
    CBAddf(b, "build_line: %s\n", Com_GetBO1BuildInfo());
    CBAddf(b, "product: Call of Duty: Black Ops - Zombies (BO1Zombies port)\n");
    CBAddf(b, "product_version: %s %s / %s\n", Com_GetBuildName(), Com_GetBuildVersion(), Com_GetBuildDisplayName());
    CBAddf(b, "exe_path: %s\n", s_exePath);
    CBAddf(b, "exe_size: %llu\n", exeSize);
    CBAddf(b, "pdb_path: %s%s\n", s_pdbPath, CrashFileExists(s_pdbPath) ? "" : " (not found next to the exe)");
    CBAddf(b, "command_line: %s\n", s_commandLine);
    CBAddf(b, "role: %s\n", r->role);
    CBAddf(b, "game_mode: %s\n", r->mode);
    CBAddf(b, "map: %s\n", r->map);
    CBAddf(b, "zone: %s\n", r->map);
    CBAddf(b, "gametype: %s\n", r->gametype);
    CBAddf(b, "players: %d\n", r->players);
    CBAddf(b, "max_players: %d\n", r->maxPlayers);
    CBAddf(b, "server_time_ms: %d\n", r->serverTimeMs);
    CBAddf(b, "level_time_ms: %d\n", r->levelTimeMs);
    CBAddf(b, "fs_mods: %s\n", CrashDvarStr("fs_mods", ""));

    if (rec)
    {
        CBAddf(b, "exception_code: 0x%08X\n", (unsigned)rec->ExceptionCode);
        CBAddf(b, "exception_name: %s\n", CrashExceptionName(rec->ExceptionCode));
        CBAddf(b, "exception_address: 0x%08X\n", (unsigned)(DWORD_PTR)rec->ExceptionAddress);
        CBAddf(b, "exception_module: %s\n", exeAddr);
        CBAddf(b, "exception_thread: %u\n", (unsigned)GetCurrentThreadId());
        if (rec->ExceptionCode == 0xC0000005 && rec->NumberParameters >= 2)
        {
            const char *kind = rec->ExceptionInformation[0] == 0 ? "read"
                             : rec->ExceptionInformation[0] == 1 ? "write"
                             : rec->ExceptionInformation[0] == 8 ? "execute" : "unknown";
            CBAddf(b, "exception_access: %s at 0x%08X\n", kind,
                   (unsigned)(DWORD_PTR)rec->ExceptionInformation[1]);
        }
    }
    else
    {
        CBAddf(b, "exception_code: 0xE0000001\n");
        CBAddf(b, "exception_name: BO1_FATAL_ERROR (no CPU exception; see reason)\n");
        CBAddf(b, "exception_address: unknown\n");
        CBAddf(b, "exception_module: unknown\n");
        CBAddf(b, "exception_thread: %u\n", (unsigned)GetCurrentThreadId());
    }

    CBAddf(b, "dump_file: %s\n", r->dump.written ? CrashName(r->dumpPath) : (r->dump.enabled ? "crash.dmp (not written)" : "(disabled by bo1_crash_dump 0)"));
    CBAddf(b, "dump_path: %s\n", r->dump.written ? r->dumpPath : "");
    CBAddf(b, "dump_size: %llu\n", r->dump.size);
    CBAddf(b, "dump_magic: %s\n", r->dump.magic[0] ? r->dump.magic : "(none)");
    CBAddf(b, "dump_flags: %s (0x%08lX)\n",
           (r->dump.flags & MiniDumpWithFullMemory) ? "MiniDumpWithFullMemory|FullMemoryInfo|ThreadInfo"
                                                    : "MiniDumpNormal",
           (unsigned long)r->dump.flags);
    CBAddf(b, "dump_error: %s\n", r->dump.error[0] ? r->dump.error : "(none)");
    CBAddf(b, "dump_sha256: not computed in-process; run: certutil -hashfile \"%s\" SHA256\n",
           r->dump.written ? r->dumpPath : "crash.dmp");
    CBAddf(b, "report_dir: %s\n", r->folder);
    CBAddf(b, "zip_file: %s\n", r->zipEnabled ? r->zipName : "(disabled by bo1_crash_zip 0)");
    CBAddf(b, "zip_max_mb: %d\n", r->zipMaxMb);
    CBAddf(b, "dump_in_zip: %s\n",
           r->dumpInZip ? "yes"
                        : (r->dump.written ? "no (over bo1_crash_zip_max_mb; the dump stays beside the zip)"
                                           : "no (no dump)"));
    // Task 26: the staged files are removed only after the zip verifies. The zip's own
    // README and report.md describe the same fallbacks.
    CBAddf(b, "zip_layout: %s\n",
           r->zipEnabled ? "zip-only if the report zip verifies (staging files removed; an over-cap dump stays beside it)"
                         : "folder only (zip disabled by bo1_crash_zip 0)");
    CBAddf(b, "keep_reports: %d\n", r->keepReports);
    CBAddf(b, "keep_mb: %d\n", r->keepMb);
    CBAddf(b, "privacy: the dump may contain parts of process memory, user names and file paths.\n");
    CBAddf(b, "how_to_send: send ONLY %s plus what you were doing; do not send the game folder.\n", r->zipName);
    CBAdd(b, "\n");
}

static void CrashBuildBody(CrashReport *r)
{
    CrashBuf b;
    CBInit(&b, s_reportBody, sizeof(s_reportBody));

    CBAdd(&b, "--- System ---\n");
    CBAdd(&b, s_systemText);
    CBAdd(&b, "\n");
    CBAdd(&b, s_exceptionText);
    CBAdd(&b, "\n");
    CBAdd(&b, s_moduleText);
    CBAdd(&b, "\n");
    CBAdd(&b, s_dvarText);
    CBAdd(&b, "\n");
    CBAdd(&b, s_modsText);
    CBAdd(&b, "\n");
    CBAdd(&b, s_logTailText);
    CBAdd(&b, "\n");

    CBAdd(&b, "--- START HERE (agent handoff) ---\n");
    CBAddf(&b, "This is a self-contained BO1Zombies crash report. The exact build is\n"
               "  %s (sha %s, branch %s, built %s, %s/%s, git: %s).\n",
           Com_GetBO1BuildInfo(), BO1_BUILD_GIT_SHA, BO1_BUILD_GIT_BRANCH, BO1_BUILD_DATE_UTC,
           BO1_BUILD_CONFIG, BO1_BUILD_ARCH, BO1_BUILD_GIT_STATUS);
    if (BO1_BUILD_GIT_DIRTY)
        CBAdd(&b, "WARNING: this is a -dirty build; it is not reproducible from the SHA alone.\n");
    CBAddf(&b, "Folder: %s\n", r->folder);
    CBAddf(&b, "Dump (binary, Windows minidump): %s\n", r->dump.written ? r->dumpPath : "(no dump)");
    CBAddf(&b, "Executable: %s\n", s_exePath);
    CBAddf(&b, "PDB: %s\n", s_pdbPath);
    CBAddf(&b, "Logs: %s\\main\\console_mp.log, %s\\main\\games_mp.log (shared-read copies are in this report bundle)\n", s_exeDir, s_exeDir);
    CBAdd(&b, "crash.txt / report.md / system.txt / dvars.txt / mods.txt / log-tail.txt are this report.\n");
    CBAdd(&b, "After a verified report zip the report folder holds only the zip (and an\n");
    CBAdd(&b, "over-cap crash.dmp beside it); if the zip is missing or failed, these files stay.\n");
    CBAdd(&b, "\nWhat happened:\n");
    CBAddf(&b, "  reason: %s\n", r->reason);
    if (s_assertSet)
        CBAddf(&b, "  assert: %s(%d): %s\n", s_assertFile, s_assertLine, s_assertText);
    if (r->exInfo && r->exInfo->ExceptionRecord)
    {
        CBAddf(&b, "  exception: 0x%08X %s at 0x%08X (%s), thread %u\n",
               (unsigned)r->exInfo->ExceptionRecord->ExceptionCode,
               CrashExceptionName(r->exInfo->ExceptionRecord->ExceptionCode),
               (unsigned)(DWORD_PTR)r->exInfo->ExceptionRecord->ExceptionAddress,
               r->dump.error[0] ? r->dump.error : "see header",
               (unsigned)GetCurrentThreadId());
    }
    if (r->copyMessage[0])
        CBAddf(&b, "  message: %s\n", r->copyMessage);
    CBAddf(&b, "  mode/role: %s / %s\n", r->mode, r->role);
    CBAddf(&b, "  map/gametype: %s / %s, players %d, server time %d ms, level time %d ms\n",
           r->map, r->gametype, r->players, r->serverTimeMs, r->levelTimeMs);
    if (s_isTestCrash)
        CBAdd(&b, "  reproduce: this one is deliberate: run the command_line above (bo1_crash_test or\n"
                  "  bo1_crash_test_after_ms) and the same null write faults in Sys_CrashDump_TestCrash_f.\n");
    else
        CBAdd(&b, "  reproduce: run the command_line above in the same role/map; the fault is the\n"
                  "  exception recorded in the header, not a generic test.\n");
    CBAdd(&b, "\nHow to symbolize:\n");
    if (r->dumpInZip)
        CBAddf(&b, "  (the dump is inside %s; extract it to the report folder first)\n", r->zipName);
    CBAdd(&b, "  cdb -z \"");
    CBAdd(&b, r->dump.written ? r->dumpPath : "<folder>\\crash.dmp");
    CBAdd(&b, "\" -y \"");
    CBAdd(&b, s_exeDir);
    CBAdd(&b, ";srv*C:\\symbols*https://msdl.microsoft.com/download/symbols\" -c \"!analyze -v; kb; lm; .ecxr; q\"\n");
    CBAdd(&b, "  (WinDbg/cdb from the Windows SDK; no debugger is needed to write the dump.)\n");
    CBAdd(&b, "\nHow to map the faulting address to source:\n");
    CBAddf(&b, "  Image base is 0x%08X (the exe is linked /DYNAMICBASE:NO).\n", (unsigned)(DWORD_PTR)GetModuleHandleA(NULL));
    CBAdd(&b, "  RVA = faulting_address - image_base; the report already prints RVA and\n");
    CBAdd(&b, "  module+offset for every stack frame, and the symbolized frames when the PDB\n");
    CBAdd(&b, "  next to the exe matches the binary.\n");
    CBAddf(&b, "  llvm-symbolizer --obj=\"%s\" 0x<faulting_address>\n", s_exePath);
    CBAdd(&b, "  or: cdb ... -c \".ecxr; u; kb; .lines\" (the PDB is found next to the exe).\n");
    CBAdd(&b, "\nFix/verify checklist:\n");
    CBAdd(&b, "  1. Open the crash.txt header and confirm build_short/build_sha and dirty.\n");
    CBAdd(&b, "  2. Run the cdb line above and read !analyze -v + the .ecxr registers.\n");
    CBAdd(&b, "  3. Symbolize the first exe frame; open the source file/line from the report.\n");
    CBAdd(&b, "  4. Add a regression note to the fix and rebuild; repeat the reproduce line.\n");
    CBAdd(&b, "  5. Run bo1_crash_test again; the new report must show a different reason/stack.\n");
    CBAdd(&b, "\nFill-in template:\n");
    CBAdd(&b, "  Symptom: <what the player saw / exact error line>\n");
    CBAdd(&b, "  Conditions: <map, players, round, timing, role, build_short>\n");
    CBAdd(&b, "  Root cause: <file:line and mechanism>\n");
    CBAdd(&b, "  Fix: <what changed and why>\n");
    CBAdd(&b, "  Validation: <runs, before/after, logs/JPGs>\n");
    CBAdd(&b, "  Limitations: <what is not covered>\n");
    CBAdd(&b, "--- END OF REPORT ---\n");
}

static void CrashBuildReadme(CrashReport *r, char *out, size_t cap)
{
    CrashBuf b;
    CBInit(&b, out, cap);
    CBAdd(&b, "BO1Zombies crash report\r\n");
    CBAdd(&b, "=====================\r\n\r\n");
    CBAddf(&b, "START HERE: send %s to the developer with a short note about\r\n", r->zipName);
    CBAdd(&b, "what you were doing. Details are below.\r\n\r\n");
    CBAddf(&b, "What happened: %s\r\n", r->reason);
    if (s_assertSet)
        CBAddf(&b, "Assert: %s(%d): %s\r\n", s_assertFile, s_assertLine, s_assertText);
    CBAddf(&b, "Saved to: %s\r\n", r->folder);
    CBAddf(&b, "Build: %s\r\n\r\n", Com_GetBO1BuildInfo());
    CBAddf(&b, "SEND ONLY %s to the developer (Discord, email or a GitHub issue).\r\n", r->zipName);
    CBAdd(&b, "Also write down what you were doing when the game crashed (map, players, round,\r\n");
    CBAdd(&b, "whether you had just loaded or joined). Do NOT send the whole game folder.\r\n\r\n");
    CBAddf(&b, "After a verified zip, the report folder contains ONLY %s:\r\n", r->zipName);
    CBAdd(&b, "crash.txt, report.md, system.txt, dvars.txt, mods.txt, log-tail.txt, the log\r\n");
    CBAdd(&b, "copies, this README and crash.dmp are all inside the zip.\r\n");
    CBAddf(&b, "If %s is missing (bo1_crash_zip 0) or the zip failed, the same\r\n", r->zipName);
    CBAdd(&b, "files stay in the report folder and are not lost; send crash.txt and report.md\r\n");
    CBAdd(&b, "instead.\r\n");
    CBAddf(&b, "If crash.dmp sits beside %s (it was larger than\r\n", r->zipName);
    CBAdd(&b, "bo1_crash_zip_max_mb), the text report is still complete; attach the dump only\r\n");
    CBAdd(&b, "if the developer asks for it.\r\n\r\n");
    CBAddf(&b, "Inside %s:\r\n", r->zipName);
    CBAdd(&b, "  crash.txt       plain-text header, exception, stack, system, dvars, log tail\r\n");
    CBAdd(&b, "  report.md       the same report in Markdown, with the handoff steps\r\n");
    CBAdd(&b, "  crash.dmp       binary Windows minidump (NOT a text file; open it in WinDbg/cdb)\r\n");
    CBAdd(&b, "  system.txt      OS/CPU/RAM/GPU/driver/sound details\r\n");
    CBAdd(&b, "  dvars.txt       key bo1_* / task dvars\r\n");
    CBAdd(&b, "  mods.txt        fs_mods / mod folders\r\n");
    CBAdd(&b, "  log-tail.txt    the last ~200 console lines\r\n");
    CBAdd(&b, "  console_mp.log, games_mp.log, bo1_emergency.log (copies when present)\r\n");
    CBAdd(&b, "  README.txt      this file\r\n\r\n");
    CBAdd(&b, "Privacy: crash.txt/report.md contain file paths (including your user name) and\r\n");
    CBAdd(&b, "the dump can contain parts of game memory, user names and paths. That is why\r\n");
    CBAdd(&b, "you send only the zip, to the developer, and not the folder to anyone else.\r\n\r\n");
    CBAdd(&b, "Developer / agent: read crash.txt first; it starts with report_format: 1 and\r\n");
    CBAdd(&b, "the exact build SHA. report.md repeats the start-here, symbolization and\r\n");
    CBAdd(&b, "fill-in template. The dump is a binary minidump (MDMP); symbolize it with the\r\n");
    CBAdd(&b, "PDB next to the exe or the command line in crash.txt.\r\n");
}

static void CrashBuildMarkdown(CrashReport *r)
{
    static char raw[400 * 1024];
    size_t got = 0;
    char crashPath[CRASH_PATH];
    CrashJoin(crashPath, sizeof(crashPath), r->folder, "crash.txt");
    if (!CrashReadFileShared(crashPath, raw, sizeof(raw), &got))
        _snprintf(raw, sizeof(raw) - 1, "(crash.txt could not be read)\n");
    raw[sizeof(raw) - 1] = 0;

    CrashBuf b;
    CBInit(&b, s_markdownText, sizeof(s_markdownText));
    CBAdd(&b, "# BO1Zombies crash report\n\n");
    CBAdd(&b, "**Start here.** This folder is one crash of the BO1Zombies port. Read the\n");
    CBAdd(&b, "machine-readable header at the top of the fenced report below, then the\n");
    CBAdd(&b, "handoff section at its end. The next agent does not need the chat history.\n\n");
    CBAddf(&b, "- Report folder: `%s`\n", r->folder);
    CBAddf(&b, "- Build: `%s`\n", Com_GetBO1BuildInfo());
    CBAddf(&b, "- SHA: `%s`%s\n", BO1_BUILD_GIT_SHA, BO1_BUILD_GIT_DIRTY ? " (**dirty build**)" : "");
    CBAddf(&b, "- Reason: `%s`\n", r->reason);
    CBAddf(&b, "- Map / role: `%s` / `%s`\n", r->map, r->role);
    CBAddf(&b, "- Dump: `%s` (%llu bytes, magic `%s`)\n", r->dump.written ? r->dumpPath : "(none)",
           r->dump.size, r->dump.magic[0] ? r->dump.magic : "none");
    CBAddf(&b, "- Zip: `%s`\n", r->zipEnabled ? r->zipName : "(disabled)");
    if (r->zipEnabled)
        CBAddf(&b, "- Folder layout: after a verified `%s`, the staged text files (and\n"
                   "  the dump, when it fits under `bo1_crash_zip_max_mb`) are removed and only the zip\n"
                   "  remains. An over-cap dump stays beside the zip. If the zip is missing or failed,\n"
                   "  every file stays in the folder.\n", r->zipName);
    CBAdd(&b, "\n## How to symbolize\n\n");
    if (r->dumpInZip)
        CBAddf(&b, "The dump is inside `%s`; extract the zip into the report folder first\n"
                   "(right-click > Extract All), then run:\n\n```\n", r->zipName);
    else
        CBAdd(&b, "```\n");
    CBAdd(&b, "cdb -z \"");
    CBAdd(&b, r->dump.written ? r->dumpPath : "<folder>\\crash.dmp");
    CBAdd(&b, "\" -y \"");
    CBAdd(&b, s_exeDir);
    CBAdd(&b, ";srv*C:\\symbols*https://msdl.microsoft.com/download/symbols\" -c \"!analyze -v; kb; lm; .ecxr; q\"\n");
    CBAdd(&b, "```\n\n");
    CBAddf(&b, "Image base: `0x%08X`; RVA = faulting address - image base; PDB: `%s`.\n\n",
           (unsigned)(DWORD_PTR)GetModuleHandleA(NULL), s_pdbPath);
    CBAdd(&b, "## Full report (also crash.txt)\n\n```text\n");
    CBAdd(&b, raw);
    if (got && raw[got - 1] != '\n')
        CBAdd(&b, "\n");
    CBAdd(&b, "```\n");
}

// ---------------------------------------------------------------------------
// ZIP (store-only, in-process; no PowerShell/7-Zip)
// ---------------------------------------------------------------------------
static unsigned long CrashCrc32(unsigned long crc, const void *data, size_t len)
{
    return (unsigned long)crc32(crc, (const Bytef *)data, (uInt)len);
}

static void CrashPut16(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)(v & 0xFF);
    p[1] = (unsigned char)((v >> 8) & 0xFF);
}

static void CrashPut32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)(v & 0xFF);
    p[1] = (unsigned char)((v >> 8) & 0xFF);
    p[2] = (unsigned char)((v >> 16) & 0xFF);
    p[3] = (unsigned char)((v >> 24) & 0xFF);
}

struct CrashZipEntry
{
    char name[80];
    unsigned long crc;
    unsigned long size;
    unsigned long localOffset;
    unsigned short dosTime;
    unsigned short dosDate;
};

static bool CrashZipAddFile(HANDLE zip, const char *folder, const char *name, CrashZipEntry *entry,
                            char *err, size_t errCap)
{
    char src[CRASH_PATH];
    CrashJoin(src, sizeof(src), folder, name);
    HANDLE in = CreateFileA(src, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (in == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(in, &sz) || sz.QuadPart < 0 || sz.QuadPart > 0x7FFFFFFF)
    {
        CloseHandle(in);
        _snprintf(err, errCap - 1, "file too large or unreadable: %s", name);
        err[errCap - 1] = 0;
        return false;
    }

    LARGE_INTEGER zero;
    zero.QuadPart = 0;
    LARGE_INTEGER localOff;
    localOff.QuadPart = 0;
    SetFilePointerEx(zip, zero, &localOff, FILE_CURRENT);

    SYSTEMTIME st;
    GetLocalTime(&st);
    const unsigned short dosTime = (unsigned short)((st.wHour << 11) | (st.wMinute << 5) | (st.wSecond / 2));
    const unsigned short dosDate = (unsigned short)(((st.wYear - 1980) << 9) | (st.wMonth << 5) | st.wDay);

    unsigned char hdr[30];
    memset(hdr, 0, sizeof(hdr));
    CrashPut32(hdr + 0, 0x04034b50);
    CrashPut16(hdr + 4, 20);
    CrashPut16(hdr + 6, 0x0800); // UTF-8 names (all names here are ASCII)
    CrashPut16(hdr + 8, 0);      // store
    CrashPut16(hdr + 10, dosTime);
    CrashPut16(hdr + 12, dosDate);
    CrashPut32(hdr + 14, 0); // crc, patched after the copy
    CrashPut32(hdr + 18, 0); // compressed size
    CrashPut32(hdr + 22, 0); // uncompressed size
    const size_t nameLen = strlen(name);
    CrashPut16(hdr + 26, (unsigned)nameLen);
    CrashPut16(hdr + 28, 0);
    DWORD wrote = 0;
    if (!WriteFile(zip, hdr, sizeof(hdr), &wrote, NULL) || wrote != sizeof(hdr) ||
        !WriteFile(zip, name, (DWORD)nameLen, &wrote, NULL) || wrote != nameLen)
    {
        CloseHandle(in);
        _snprintf(err, errCap - 1, "zip write failed for %s", name);
        err[errCap - 1] = 0;
        return false;
    }

    static char zipBuf[64 * 1024];
    unsigned long crc = CrashCrc32(0, NULL, 0);
    unsigned long total = 0;
    bool ok = true;
    for (;;)
    {
        DWORD got = 0;
        if (!ReadFile(in, zipBuf, sizeof(zipBuf), &got, NULL))
        {
            ok = false;
            break;
        }
        if (!got)
            break;
        crc = CrashCrc32(crc, zipBuf, got);
        if (!WriteFile(zip, zipBuf, got, &wrote, NULL) || wrote != got)
        {
            ok = false;
            break;
        }
        total += got;
    }
    CloseHandle(in);

    if (!ok)
    {
        _snprintf(err, errCap - 1, "zip copy failed for %s", name);
        err[errCap - 1] = 0;
        return false;
    }

    // Patch crc + sizes in the local header.
    LARGE_INTEGER patch;
    patch.QuadPart = localOff.QuadPart + 14;
    if (SetFilePointerEx(zip, patch, NULL, FILE_BEGIN))
    {
        unsigned char sizes[12];
        CrashPut32(sizes + 0, crc);
        CrashPut32(sizes + 4, total);
        CrashPut32(sizes + 8, total);
        WriteFile(zip, sizes, sizeof(sizes), &wrote, NULL);
    }
    LARGE_INTEGER end;
    end.QuadPart = 0;
    SetFilePointerEx(zip, end, NULL, FILE_END);

    _snprintf(entry->name, sizeof(entry->name) - 1, "%s", name);
    entry->name[sizeof(entry->name) - 1] = 0;
    entry->crc = crc;
    entry->size = total;
    entry->localOffset = (unsigned long)localOff.QuadPart;
    entry->dosTime = dosTime;
    entry->dosDate = dosDate;
    return true;
}

// Task 26: structural verification after the zip is closed. The writer computes each
// entry's CRC while it copies the bytes, so this pass only has to prove that the file
// it just closed has a readable directory and that every entry it claims is inside the
// file: EOCD signature, entry count, central-directory bounds, one local header per
// central-directory record. Nothing is re-read from the dump (a 200 MB cap is allowed).
static unsigned long CrashRead32(const unsigned char *p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) |
           ((unsigned long)p[3] << 24);
}

static unsigned CrashRead16(const unsigned char *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

static bool CrashZipVerify(const char *zipPath, int expectedEntries, char *err, size_t errCap, int *entryCount)
{
    HANDLE h = CreateFileA(zipPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        _snprintf(err, errCap - 1, "verify: cannot reopen the zip (%lu)", (unsigned long)GetLastError());
        err[errCap - 1] = 0;
        return false;
    }

    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size) || size.QuadPart < 22)
    {
        CloseHandle(h);
        _snprintf(err, errCap - 1, "verify: zip is empty or unreadable");
        err[errCap - 1] = 0;
        return false;
    }

    unsigned char head[4];
    DWORD got = 0;
    bool ok = ReadFile(h, head, 4, &got, NULL) && got == 4 && CrashRead32(head) == 0x04034b50;
    if (!ok)
    {
        CloseHandle(h);
        _snprintf(err, errCap - 1, "verify: no local file header at offset 0");
        err[errCap - 1] = 0;
        return false;
    }

    // EOCD is at most 22 bytes + a 64 KB comment from the end.
    static unsigned char tail[65557];
    unsigned long long tailLen = (unsigned long long)size.QuadPart < sizeof(tail) ? (unsigned long long)size.QuadPart : sizeof(tail);
    LARGE_INTEGER from;
    from.QuadPart = size.QuadPart - (LONGLONG)tailLen;
    long eocd = -1;
    if (SetFilePointerEx(h, from, NULL, FILE_BEGIN) && ReadFile(h, tail, (DWORD)tailLen, &got, NULL) && got == tailLen)
    {
        for (long i = (long)tailLen - 22; i >= 0; --i)
        {
            if (CrashRead32(tail + i) == 0x06054b50)
            {
                eocd = i;
                break;
            }
        }
    }
    if (eocd < 0)
    {
        CloseHandle(h);
        _snprintf(err, errCap - 1, "verify: no end-of-central-directory record");
        err[errCap - 1] = 0;
        return false;
    }

    const unsigned entries = CrashRead16(tail + eocd + 10);
    const unsigned long cdSize = CrashRead32(tail + eocd + 12);
    const unsigned long cdOffset = CrashRead32(tail + eocd + 16);
    const unsigned long long eocdAbs = (unsigned long long)(from.QuadPart + eocd);
    if ((int)entries != expectedEntries || entries == 0)
    {
        CloseHandle(h);
        _snprintf(err, errCap - 1, "verify: %u entries in the zip, %d expected", entries, expectedEntries);
        err[errCap - 1] = 0;
        return false;
    }
    if ((unsigned long long)cdOffset + cdSize != eocdAbs || eocdAbs + 22 != (unsigned long long)size.QuadPart)
    {
        CloseHandle(h);
        _snprintf(err, errCap - 1, "verify: central directory bounds do not match the file size");
        err[errCap - 1] = 0;
        return false;
    }

    // Walk the central directory; every record must point at a local header.
    static unsigned char cd[64 * 1024];
    ok = false;
    if (cdSize <= sizeof(cd))
    {
        LARGE_INTEGER cdAt;
        cdAt.QuadPart = (LONGLONG)cdOffset;
        if (SetFilePointerEx(h, cdAt, NULL, FILE_BEGIN) && ReadFile(h, cd, cdSize, &got, NULL) && got == cdSize)
        {
            ok = true;
            unsigned long pos = 0;
            for (unsigned i = 0; i < entries && ok; ++i)
            {
                if (pos + 46 > cdSize || CrashRead32(cd + pos) != 0x02014b50)
                {
                    ok = false;
                    break;
                }
                const unsigned nameLen = CrashRead16(cd + pos + 28);
                const unsigned extraLen = CrashRead16(cd + pos + 30);
                const unsigned commentLen = CrashRead16(cd + pos + 32);
                const unsigned long localOffset = CrashRead32(cd + pos + 42);
                if (pos + 46 + nameLen + extraLen + commentLen > cdSize || localOffset + 30 > cdOffset)
                {
                    ok = false;
                    break;
                }
                unsigned char lh[4];
                LARGE_INTEGER at;
                at.QuadPart = (LONGLONG)localOffset;
                DWORD lgot = 0;
                if (!SetFilePointerEx(h, at, NULL, FILE_BEGIN) || !ReadFile(h, lh, 4, &lgot, NULL) || lgot != 4 ||
                    CrashRead32(lh) != 0x04034b50)
                {
                    ok = false;
                    break;
                }
                pos += 46 + nameLen + extraLen + commentLen;
            }
        }
    }
    CloseHandle(h);
    if (!ok)
    {
        _snprintf(err, errCap - 1, "verify: the central directory is not readable");
        err[errCap - 1] = 0;
        return false;
    }
    if (entryCount)
        *entryCount = (int)entries;
    return true;
}

static bool CrashZipReportFolder(CrashReport *r, char *err, size_t errCap, int *entryCount)
{
    err[0] = 0;
    if (entryCount)
        *entryCount = 0;
    r->dumpAddedToZip = false;
    char zipPath[CRASH_PATH];
    CrashJoin(zipPath, sizeof(zipPath), r->folder, r->zipName);
    HANDLE zip = CreateFileA(zipPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (zip == INVALID_HANDLE_VALUE)
    {
        _snprintf(err, errCap - 1, "CreateFile failed (%lu)", (unsigned long)GetLastError());
        err[errCap - 1] = 0;
        return false;
    }

    static const char *textFiles[] = {
        "crash.txt", "report.md", "system.txt", "dvars.txt", "mods.txt", "log-tail.txt", "README.txt",
    };
    static const char *logFiles[] = {
        "console_mp.log", "games_mp.log", "bo1_emergency.log", "bo1_threads.log",
    };
    static CrashZipEntry entries[32];
    int count = 0;
    bool any = false;
    for (size_t i = 0; i < sizeof(textFiles) / sizeof(textFiles[0]) && count < 32; ++i)
    {
        if (CrashZipAddFile(zip, r->folder, textFiles[i], &entries[count], err, errCap))
        {
            ++count;
            any = true;
        }
    }
    if (r->dump.written)
    {
        LARGE_INTEGER ds;
        ds.QuadPart = 0;
        HANDLE dh = CreateFileA(r->dumpPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (dh != INVALID_HANDLE_VALUE)
        {
            GetFileSizeEx(dh, &ds);
            CloseHandle(dh);
        }
        const unsigned long long capBytes = (unsigned long long)(r->zipMaxMb > 0 ? r->zipMaxMb : 0) * 1024ULL * 1024ULL;
        if (r->zipMaxMb > 0 && (unsigned long long)ds.QuadPart <= capBytes)
        {
            if (CrashZipAddFile(zip, r->folder, "crash.dmp", &entries[count], err, errCap))
            {
                ++count;
                any = true;
                r->dumpAddedToZip = true;
            }
        }
    }
    for (size_t i = 0; i < sizeof(logFiles) / sizeof(logFiles[0]) && count < 32; ++i)
    {
        if (CrashZipAddFile(zip, r->folder, logFiles[i], &entries[count], err, errCap))
        {
            ++count;
            any = true;
        }
    }

    if (!any)
    {
        CloseHandle(zip);
        _snprintf(err, errCap - 1, "no files could be added");
        err[errCap - 1] = 0;
        return false;
    }

    LARGE_INTEGER cdStart;
    cdStart.QuadPart = 0;
    SetFilePointerEx(zip, cdStart, &cdStart, FILE_CURRENT);
    for (int i = 0; i < count; ++i)
    {
        unsigned char cd[46];
        memset(cd, 0, sizeof(cd));
        CrashPut32(cd + 0, 0x02014b50);
        CrashPut16(cd + 4, 20);
        CrashPut16(cd + 6, 20);
        CrashPut16(cd + 8, 0x0800);
        CrashPut16(cd + 10, 0);
        CrashPut16(cd + 12, entries[i].dosTime);
        CrashPut16(cd + 14, entries[i].dosDate);
        CrashPut32(cd + 16, entries[i].crc);
        CrashPut32(cd + 20, entries[i].size);
        CrashPut32(cd + 24, entries[i].size);
        const size_t nameLen = strlen(entries[i].name);
        CrashPut16(cd + 28, (unsigned)nameLen);
        CrashPut16(cd + 30, 0);
        CrashPut16(cd + 32, 0);
        CrashPut16(cd + 34, 0);
        CrashPut16(cd + 36, 0);
        CrashPut32(cd + 38, 0);
        CrashPut32(cd + 42, entries[i].localOffset);
        DWORD wrote = 0;
        if (!WriteFile(zip, cd, sizeof(cd), &wrote, NULL) || !WriteFile(zip, entries[i].name, (DWORD)nameLen, &wrote, NULL))
        {
            CloseHandle(zip);
            _snprintf(err, errCap - 1, "central directory write failed");
            err[errCap - 1] = 0;
            return false;
        }
    }
    LARGE_INTEGER cdEnd;
    cdEnd.QuadPart = 0;
    SetFilePointerEx(zip, cdEnd, &cdEnd, FILE_CURRENT);
    const unsigned long cdSize = (unsigned long)(cdEnd.QuadPart - cdStart.QuadPart);

    unsigned char eocd[22];
    memset(eocd, 0, sizeof(eocd));
    CrashPut32(eocd + 0, 0x06054b50);
    CrashPut16(eocd + 4, 0);
    CrashPut16(eocd + 6, 0);
    CrashPut16(eocd + 8, (unsigned)count);
    CrashPut16(eocd + 10, (unsigned)count);
    CrashPut32(eocd + 12, cdSize);
    CrashPut32(eocd + 16, (unsigned long)cdStart.QuadPart);
    CrashPut16(eocd + 20, 0);
    DWORD wrote = 0;
    if (!WriteFile(zip, eocd, sizeof(eocd), &wrote, NULL))
    {
        CloseHandle(zip);
        _snprintf(err, errCap - 1, "end-of-central-directory write failed");
        err[errCap - 1] = 0;
        return false;
    }
    CloseHandle(zip);

    // Task 26: verify before the staging files may be removed. A zip that does not
    // verify is deleted (it is the file this call just wrote), the caller keeps the
    // folder and reports zip_status: failed.
    char verifyErr[512];
    int verified = 0;
    if (!CrashZipVerify(zipPath, count, verifyErr, sizeof(verifyErr), &verified))
    {
        DeleteFileA(zipPath);
        _snprintf(err, errCap - 1, "%s", verifyErr);
        err[errCap - 1] = 0;
        return false;
    }
    if (entryCount)
        *entryCount = verified;
    _snprintf(r->zipPath, sizeof(r->zipPath) - 1, "%s", zipPath);
    r->zipPath[sizeof(r->zipPath) - 1] = 0;
    return true;
}

// ---------------------------------------------------------------------------
// dump
// ---------------------------------------------------------------------------
typedef BOOL(WINAPI *MiniDumpWriteDump_t)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                          PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);

static void CrashWriteDump(CrashReport *r)
{
    CrashDumpInfo *di = &r->dump;
    di->enabled = CrashEnabled(s_dvDump, true);
    di->flags = CrashEnabled(s_dvDumpFull, false)
                    ? (MiniDumpWithFullMemory | MiniDumpWithFullMemoryInfo | MiniDumpWithThreadInfo)
                    : MiniDumpNormal;
    di->written = false;
    di->size = 0;
    di->magic[0] = 0;
    di->error[0] = 0;

    if (!di->enabled)
        return;
    if (CrashEnabled(s_dvTestDumpFail, false))
    {
        di->simulatedFailure = true;
        _snprintf(di->error, sizeof(di->error) - 1,
                  "simulated failure (bo1_crash_test_dump_fail 1): MiniDumpWriteDump was not called");
        di->error[sizeof(di->error) - 1] = 0;
        return;
    }

    char dumpPath[CRASH_PATH];
    CrashJoin(dumpPath, sizeof(dumpPath), r->folder, "crash.dmp");
    _snprintf(r->dumpPath, sizeof(r->dumpPath) - 1, "%s", dumpPath);
    r->dumpPath[sizeof(r->dumpPath) - 1] = 0;

    HMODULE dbghelp = LoadLibraryA("dbghelp.dll");
    if (!dbghelp)
    {
        _snprintf(di->error, sizeof(di->error) - 1, "LoadLibrary(dbghelp.dll) failed (%lu)",
                  (unsigned long)GetLastError());
        return;
    }
    MiniDumpWriteDump_t write = (MiniDumpWriteDump_t)GetProcAddress(dbghelp, "MiniDumpWriteDump");
    if (!write)
    {
        _snprintf(di->error, sizeof(di->error) - 1, "GetProcAddress(MiniDumpWriteDump) failed (%lu)",
                  (unsigned long)GetLastError());
        return;
    }

    HANDLE file = CreateFileA(dumpPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        _snprintf(di->error, sizeof(di->error) - 1, "CreateFile(crash.dmp) failed (%lu)",
                  (unsigned long)GetLastError());
        return;
    }

    MINIDUMP_EXCEPTION_INFORMATION mei;
    memset(&mei, 0, sizeof(mei));
    mei.ThreadId = GetCurrentThreadId();
    mei.ExceptionPointers = r->exInfo;
    mei.ClientPointers = FALSE;

    BOOL ok = write(GetCurrentProcess(), GetCurrentProcessId(), file, (MINIDUMP_TYPE)di->flags,
                    r->exInfo ? &mei : NULL, NULL, NULL);
    const DWORD writeError = ok ? 0 : GetLastError();
    CloseHandle(file);

    if (!ok)
    {
        _snprintf(di->error, sizeof(di->error) - 1, "MiniDumpWriteDump failed (error %lu)", (unsigned long)writeError);
        // remove the partial file: a zero-byte crash.dmp would be mistaken for a good dump
        DeleteFileA(dumpPath);
        return;
    }

    HANDLE check = CreateFileA(dumpPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL, NULL);
    if (check != INVALID_HANDLE_VALUE)
    {
        LARGE_INTEGER sz;
        if (GetFileSizeEx(check, &sz))
            di->size = (unsigned long long)sz.QuadPart;
        char magic[4] = {0, 0, 0, 0};
        DWORD got = 0;
        if (ReadFile(check, magic, 4, &got, NULL) && got == 4)
        {
            if (!memcmp(magic, "MDMP", 4))
                _snprintf(di->magic, sizeof(di->magic) - 1, "MDMP");
            else
                _snprintf(di->magic, sizeof(di->magic) - 1, "bad (%02X%02X%02X%02X)",
                          (unsigned char)magic[0], (unsigned char)magic[1], (unsigned char)magic[2], (unsigned char)magic[3]);
            di->magic[sizeof(di->magic) - 1] = 0;
        }
        CloseHandle(check);
    }
    di->written = true;
}

// ---------------------------------------------------------------------------
// retention
// ---------------------------------------------------------------------------
struct CrashReportDir
{
    char name[MAX_PATH];
    char path[CRASH_PATH];
    unsigned long long size;
    bool hasMarker;
};

static unsigned long long CrashFolderSizeNoReparse(const char *folder, int depth)
{
    if (depth > 8)
        return 0;
    unsigned long long total = 0;
    char pattern[CRASH_PATH];
    CrashJoin(pattern, sizeof(pattern), folder, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    do
    {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, ".."))
            continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
            continue;
        char child[CRASH_PATH];
        CrashJoin(child, sizeof(child), folder, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            total += CrashFolderSizeNoReparse(child, depth + 1);
        else
            total += ((unsigned long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return total;
}

static bool CrashPathStartsWith(const char *path, const char *root)
{
    size_t n = strlen(root);
    if (_strnicmp(path, root, (int)n) != 0)
        return false;
    return path[n] == 0 || path[n] == '\\' || path[n] == '/';
}

static void CrashDeleteTree(const char *path, const char *root, char *log, size_t logCap)
{
    if (!CrashPathStartsWith(path, root))
        return;
    char pattern[CRASH_PATH];
    CrashJoin(pattern, sizeof(pattern), path, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, ".."))
                continue;
            char child[CRASH_PATH];
            CrashJoin(child, sizeof(child), path, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
                continue; // never follow or remove a junction target
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                CrashDeleteTree(child, root, log, logCap);
            else
                DeleteFileA(child);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(path);
    if (log && logCap)
    {
        size_t used = strlen(log);
        _snprintf(log + used, logCap - used - 1, "pruned: %s\n", path);
        log[logCap - 1] = 0;
    }
}

static void CrashPruneReports(CrashReport *r, char *log, size_t logCap)
{
    if (log && logCap)
        log[0] = 0;
    if (!r->folder[0])
        return;
    char root[CRASH_PATH];
    CrashDirName(r->folder, root, sizeof(root));
    if (!root[0])
        return;

    int keepCount = r->keepReports > 0 ? r->keepReports : 20;
    unsigned long long keepBytes = (unsigned long long)(r->keepMb > 0 ? r->keepMb : 2048) * 1024ULL * 1024ULL;

    CrashReportDir dirs[256];
    int count = 0;
    unsigned long long total = 0;
    char pattern[CRASH_PATH];
    CrashJoin(pattern, sizeof(pattern), root, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do
    {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
            continue;
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, ".."))
            continue;
        if (count >= 256)
            break;
        CrashReportDir *d = &dirs[count];
        memset(d, 0, sizeof(*d));
        _snprintf(d->name, sizeof(d->name) - 1, "%s", fd.cFileName);
        d->name[sizeof(d->name) - 1] = 0;
        CrashJoin(d->path, sizeof(d->path), root, fd.cFileName);
        char marker[MAX_PATH + 64];
        CrashJoin(marker, sizeof(marker), d->path, ".bo1-crash-report");
        char zipFile[MAX_PATH + 64];
        CrashZipNameForFolder(d->path, zipFile, sizeof(zipFile));
        char oldZipFile[MAX_PATH + 64];
        CrashJoin(oldZipFile, sizeof(oldZipFile), d->path, "crash-report.zip");
        // Task 26: a zip-only report has no marker file; its own-name zip identifies it.
        // The old fixed name is accepted for folders written before Task 23.
        d->hasMarker = CrashFileExists(marker) || CrashFileExists(zipFile) || CrashFileExists(oldZipFile);
        if (!d->hasMarker)
            continue;
        d->size = CrashFolderSizeNoReparse(d->path, 0);
        total += d->size;
        ++count;
    } while (FindNextFileA(h, &fd));
    FindClose(h);

    // oldest first: the folder name starts with YYYYMMDD-HHMMSS
    for (int i = 1; i < count; ++i)
    {
        CrashReportDir key = dirs[i];
        int j = i - 1;
        while (j >= 0 && _stricmp(dirs[j].name, key.name) > 0)
        {
            dirs[j + 1] = dirs[j];
            --j;
        }
        dirs[j + 1] = key;
    }

    int remaining = count;
    for (int i = 0; i < count && (remaining > keepCount || total > keepBytes); ++i)
    {
        if (!_stricmp(dirs[i].path, r->folder))
            continue; // never the report being written
        if (log && logCap)
        {
            size_t used = strlen(log);
            _snprintf(log + used, logCap - used - 1, "retention: %s (%llu bytes), keep %d reports / %d MB\n",
                      dirs[i].path, dirs[i].size, keepCount, r->keepMb);
            log[logCap - 1] = 0;
        }
        CrashLogLine("retention: pruning %s (%llu bytes)\n", dirs[i].path, dirs[i].size);
        CrashDeleteTree(dirs[i].path, root, log, logCap);
        total -= dirs[i].size;
        --remaining;
        ++r->prunedCount;
    }
}

// ---------------------------------------------------------------------------
// Task 26: zip-only report folder (staging files are removed after a verified zip)
// ---------------------------------------------------------------------------
// Only exact, plain file names inside the report folder this handler just created.
// A drive letter, a separator, a "..", or a reparse point is refused; the zip itself
// is never a candidate.
static bool CrashRemoveStagedFile(CrashReport *r, const char *name)
{
    if (!name || !name[0])
        return false;
    if (strchr(name, '\\') || strchr(name, '/') || strstr(name, ".."))
        return false;
    char path[CRASH_PATH];
    CrashJoin(path, sizeof(path), r->folder, name);
    if (!CrashPathStartsWith(path, r->folder) || !_stricmp(path, r->zipPath))
        return false;
    DWORD attr = GetFileAttributesA(path);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY))
        return false;
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT)
    {
        CrashLogLine("zip-only: not removing reparse point %s\n", path);
        return false;
    }
    if (!DeleteFileA(path))
    {
        CrashLogLine("zip-only: could not remove %s (error %lu)\n", path, (unsigned long)GetLastError());
        return false;
    }
    ++r->stagedRemoved;
    return true;
}

static void CrashRemoveStaging(CrashReport *r)
{
    if (!r->zipWritten)
        return; // zip disabled/failed: the folder is the report, keep every file
    static const char *staged[] = {
        "crash.txt",   "report.md",      "system.txt",      "dvars.txt",
        "mods.txt",    "log-tail.txt",   "README.txt",      "console_mp.log",
        "games_mp.log", "bo1_emergency.log", "bo1_threads.log",
    };
    for (size_t i = 0; i < sizeof(staged) / sizeof(staged[0]); ++i)
    {
        if (CrashRemoveStagedFile(r, staged[i]))
            CrashLogLine("zip-only: removed %s\\%s\n", r->folder, staged[i]);
    }
    // The dump is only removed when it is actually inside the verified zip. An oversize
    // or unreadable dump stays beside the zip on purpose (documented fallback).
    if (r->dumpAddedToZip && CrashRemoveStagedFile(r, "crash.dmp"))
        CrashLogLine("zip-only: removed %s\\crash.dmp\n", r->folder);
    // Retention and bo1_crashreport_open accept the folder-name zip as the marker now,
    // so the marker file is not needed in a zip-only folder.
    if (CrashRemoveStagedFile(r, ".bo1-crash-report"))
        CrashLogLine("zip-only: removed %s\\.bo1-crash-report\n", r->folder);
    CrashLogLine("zip-only: %d staged files removed from %s (zip %d entries, dump in zip: %s)\n",
                 r->stagedRemoved, r->folder, r->zipEntries,
                 r->dumpAddedToZip ? "yes" : (r->dump.written ? "no (kept beside the zip)" : "no (no dump)"));
}

// What is actually left in the folder, so the log and the docs can state the layout
// instead of assuming that every DeleteFile succeeded.
static void CrashNoteFolderLayout(CrashReport *r)
{
    r->zipOnly = false;
    r->dumpKeptBeside = false;
    bool haveZip = false, haveDump = false, haveOther = false;
    int files = 0;
    char pattern[CRASH_PATH];
    CrashJoin(pattern, sizeof(pattern), r->folder, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, ".."))
                continue;
            ++files;
            if (CrashIsReportZip(r->folder, fd.cFileName))
                haveZip = true;
            else if (!_stricmp(fd.cFileName, "crash.dmp"))
                haveDump = true;
            else
                haveOther = true;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    r->zipOnly = haveZip && !haveDump && !haveOther;
    r->dumpKeptBeside = haveZip && haveDump && !haveOther;
    if (r->zipOnly)
        _snprintf(r->layoutNote, sizeof(r->layoutNote) - 1, "zip-only (%d file)", files);
    else if (r->dumpKeptBeside)
        _snprintf(r->layoutNote, sizeof(r->layoutNote) - 1,
                  "zip + crash.dmp beside it (dump over bo1_crash_zip_max_mb)");
    else if (haveZip)
        _snprintf(r->layoutNote, sizeof(r->layoutNote) - 1, "zip + %d staged files (a removal failed; see the log)", files - 1);
    else
        _snprintf(r->layoutNote, sizeof(r->layoutNote) - 1, "folder, no zip (zip disabled or failed)");
    r->layoutNote[sizeof(r->layoutNote) - 1] = 0;
}

// ---------------------------------------------------------------------------
// folder / dialog
// ---------------------------------------------------------------------------
static bool CrashDocumentsCrashRoot(char *out, size_t cap)
{
    PWSTR wide = NULL;
    HRESULT hr = SHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_DEFAULT, NULL, &wide);
    bool ok = false;
    if (SUCCEEDED(hr) && wide)
    {
        char narrow[CRASH_PATH];
        int n = WideCharToMultiByte(CP_ACP, 0, wide, -1, narrow, sizeof(narrow), NULL, NULL);
        if (n > 0)
        {
            _snprintf(out, cap - 1, "%s\\BO1Zombies\\crashdumps", narrow);
            out[cap - 1] = 0;
            ok = true;
        }
    }
    if (wide)
        CoTaskMemFree(wide);
    return ok;
}

static bool CrashResolveRoot(char *out, size_t cap, char *note, size_t noteCap)
{
    if (note && noteCap)
        note[0] = 0;
    const char *overrideDir = CrashStringValue(s_dvDumpDir, "");
    if (overrideDir[0])
    {
        char candidate[CRASH_PATH];
        const bool absolute = (overrideDir[0] == '\\' || overrideDir[0] == '/' ||
                               (overrideDir[0] && overrideDir[1] == ':'));
        if (absolute)
            _snprintf(candidate, sizeof(candidate) - 1, "%s", overrideDir);
        else
        {
            const char *home = CrashDvarStr("fs_homepath", s_exeDir);
            CrashJoin(candidate, sizeof(candidate), home[0] ? home : s_exeDir, overrideDir);
        }
        candidate[sizeof(candidate) - 1] = 0;
        if (CrashEnsureDir(candidate))
        {
            _snprintf(out, cap - 1, "%s", candidate);
            out[cap - 1] = 0;
            return true;
        }
        if (note && noteCap)
        {
            _snprintf(note, noteCap - 1, "bo1_crash_dump_dir '%s' is not writable (%lu); using a fallback\n",
                      candidate, (unsigned long)GetLastError());
            note[noteCap - 1] = 0;
        }
    }

    char candidate[CRASH_PATH];
    if (CrashDocumentsCrashRoot(candidate, sizeof(candidate)) && CrashEnsureDir(candidate))
    {
        _snprintf(out, cap - 1, "%s", candidate);
        out[cap - 1] = 0;
        return true;
    }

    char env[CRASH_PATH];
    DWORD n = GetEnvironmentVariableA("USERPROFILE", env, sizeof(env));
    if (n > 0 && n < sizeof(env))
    {
        _snprintf(candidate, sizeof(candidate) - 1, "%s\\Documents\\BO1Zombies\\crashdumps", env);
        candidate[sizeof(candidate) - 1] = 0;
        if (CrashEnsureDir(candidate))
        {
            _snprintf(out, cap - 1, "%s", candidate);
            out[cap - 1] = 0;
            return true;
        }
    }

    n = GetEnvironmentVariableA("LOCALAPPDATA", env, sizeof(env));
    if (n > 0 && n < sizeof(env))
    {
        _snprintf(candidate, sizeof(candidate) - 1, "%s\\BO1Zombies\\crashdumps", env);
        candidate[sizeof(candidate) - 1] = 0;
        if (CrashEnsureDir(candidate))
        {
            _snprintf(out, cap - 1, "%s", candidate);
            out[cap - 1] = 0;
            return true;
        }
    }

    // last resort: next to the exe (never the primary path; only when every user
    // location failed)
    _snprintf(candidate, sizeof(candidate) - 1, "%s\\crashdumps", s_exeDir);
    candidate[sizeof(candidate) - 1] = 0;
    if (CrashEnsureDir(candidate))
    {
        _snprintf(out, cap - 1, "%s", candidate);
        out[cap - 1] = 0;
        return true;
    }
    return false;
}

static bool CrashCreateFolder(CrashReport *r)
{
    char root[CRASH_PATH];
    char note[512];
    if (!CrashResolveRoot(root, sizeof(root), note, sizeof(note)))
        return false;
    if (note[0])
        CrashLogLine("%s", note);

    char stamp[64];
    CrashFolderStamp(stamp, sizeof(stamp));
    char base[256];
    _snprintf(base, sizeof(base) - 1, "%s-%s%s-%s", stamp, BO1_BUILD_GIT_SHORT,
              BO1_BUILD_GIT_DIRTY ? "-dirty" : "", r->roleSuffix);
    base[sizeof(base) - 1] = 0;

    for (int n = 1; n <= 99; ++n)
    {
        char candidate[CRASH_PATH];
        if (n == 1)
            CrashJoin(candidate, sizeof(candidate), root, base);
        else
        {
            char name[300];
            _snprintf(name, sizeof(name) - 1, "%s-%d", base, n);
            name[sizeof(name) - 1] = 0;
            CrashJoin(candidate, sizeof(candidate), root, name);
        }
        if (CreateDirectoryA(candidate, NULL))
        {
            _snprintf(r->folder, sizeof(r->folder) - 1, "%s", candidate);
            r->folder[sizeof(r->folder) - 1] = 0;
            CrashZipNameForFolder(r->folder, r->zipName, sizeof(r->zipName));
            char marker[CRASH_PATH];
            CrashJoin(marker, sizeof(marker), candidate, ".bo1-crash-report");
            char markerText[256];
            _snprintf(markerText, sizeof(markerText) - 1,
                      "BO1Zombies crash report marker (Task 16b). Do not edit; retention only removes\n"
                      "directories inside the crashdumps root that carry this file.\n");
            markerText[sizeof(markerText) - 1] = 0;
            CrashWriteText(marker, markerText);
            _snprintf(s_lastFolder, sizeof(s_lastFolder) - 1, "%s", candidate);
            s_lastFolder[sizeof(s_lastFolder) - 1] = 0;
            return true;
        }
        if (GetLastError() != ERROR_ALREADY_EXISTS)
            return false;
    }
    return false;
}

static void CrashCopyToClipboard(const char *text)
{
    if (!text)
        return;
    if (!OpenClipboard(NULL))
        return;
    EmptyClipboard();
    const size_t len = strlen(text) + 1;
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, len);
    if (mem)
    {
        void *dst = GlobalLock(mem);
        if (dst)
        {
            memcpy(dst, text, len);
            GlobalUnlock(mem);
            SetClipboardData(CF_TEXT, mem);
            mem = NULL; // clipboard owns it
        }
        if (mem)
            GlobalFree(mem);
    }
    CloseClipboard();
}

static void CrashOpenFolder(const char *folder, const char *zip)
{
    char args[CRASH_PATH + 32];
    if (zip && CrashFileExists(zip))
        _snprintf(args, sizeof(args) - 1, "/select,\"%s\"", zip);
    else
        _snprintf(args, sizeof(args) - 1, "\"%s\"", folder);
    args[sizeof(args) - 1] = 0;
    ShellExecuteA(NULL, "open", "explorer.exe", args, NULL, SW_SHOWNORMAL);
}

// ---------------------------------------------------------------------------
// Task 23: upload the report zip to the Cloudflare Worker (Worker -> R2)
// ---------------------------------------------------------------------------
enum CrashUploadResult
{
    CRASH_UPLOAD_OK = 0,
    CRASH_UPLOAD_TOO_BIG,
    CRASH_UPLOAD_PERMANENT,
    CRASH_UPLOAD_RETRY
};

struct CrashUploadCtx
{
    HANDLE file;
    unsigned long long remaining;
    HWND progress;
    volatile LONG *cancel;
    unsigned long long total;
    char response[512];
    int responseLen;
};

static unsigned long long CrashFileSize(const char *path)
{
    if (!path || !path[0])
        return 0;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fad))
        return 0;
    if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        return 0;
    return ((unsigned long long)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
}

// One-line header value: drop CR/LF, replace control bytes, cap the length.
static void CrashHeaderValue(const char *in, char *out, size_t cap)
{
    size_t n = 0;
    if (!in)
        in = "";
    for (; *in && n + 1 < cap && n < 200; ++in)
    {
        unsigned char c = (unsigned char)*in;
        if (c == '\r' || c == '\n')
            continue;
        if (c < 0x20 || c == 0x7f)
            c = ' ';
        out[n++] = (char)c;
    }
    out[n] = 0;
}

static int CrashUploadProgress(void *p, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow)
{
    CrashUploadCtx *ctx = (CrashUploadCtx *)p;
    (void)dltotal;
    (void)dlnow;
    if (!ctx)
        return 0;
    if (ctx->cancel && *ctx->cancel)
        return 1;
    if (ctx->progress)
    {
        // Keep the Cancel button alive while curl is inside perform().
        MSG msg;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        int pct = 0;
        if (ultotal > 0)
            pct = (int)((ulnow * 100) / ultotal);
        if (pct < 0)
            pct = 0;
        if (pct > 100)
            pct = 100;
        PostMessageA(ctx->progress, WM_APP + 1, (WPARAM)pct, 0);
    }
    return 0;
}

static size_t CrashUploadRead(char *buf, size_t size, size_t nitems, void *p)
{
    CrashUploadCtx *ctx = (CrashUploadCtx *)p;
    size_t want = size * nitems;
    if (!ctx || !ctx->file || want == 0 || ctx->remaining == 0)
        return 0;
    if ((unsigned long long)want > ctx->remaining)
        want = (size_t)ctx->remaining;
    DWORD got = 0;
    if (!ReadFile(ctx->file, buf, (DWORD)want, &got, NULL))
        return CURL_READFUNC_ABORT;
    ctx->remaining -= got;
    return (size_t)got;
}

static size_t CrashUploadWrite(char *ptr, size_t size, size_t nmemb, void *p)
{
    CrashUploadCtx *ctx = (CrashUploadCtx *)p;
    size_t bytes = size * nmemb;
    if (ctx && ctx->responseLen >= 0 && ctx->responseLen < (int)sizeof(ctx->response) - 1)
    {
        size_t space = sizeof(ctx->response) - 1 - (size_t)ctx->responseLen;
        size_t copy = bytes < space ? bytes : space;
        memcpy(ctx->response + ctx->responseLen, ptr, copy);
        ctx->responseLen += (int)copy;
        ctx->response[ctx->responseLen] = 0;
    }
    return bytes;
}

static CrashUploadResult CrashUploadReport(const char *zipPath, const char *url, int maxMb,
                                           HWND progress, volatile LONG *cancel,
                                           const char *build, const char *reason,
                                           const char *role, const char *map)
{
    if (!zipPath || !zipPath[0] || !url || !url[0])
        return CRASH_UPLOAD_PERMANENT;
    const unsigned long long size = CrashFileSize(zipPath);
    if (size == 0)
        return CRASH_UPLOAD_PERMANENT;
    if (maxMb > 0 && size > (unsigned long long)maxMb * 1024ULL * 1024ULL)
        return CRASH_UPLOAD_TOO_BIG;
    if (!BO1_Http_Ready())
    {
        CrashLogLine("crash upload: libcurl is not ready; the report stays local\n");
        return CRASH_UPLOAD_RETRY;
    }

    CURL *curl = curl_easy_init();
    if (!curl)
        return CRASH_UPLOAD_RETRY;

    CrashUploadCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.file = CreateFileA(zipPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (ctx.file == INVALID_HANDLE_VALUE)
    {
        curl_easy_cleanup(curl);
        return CRASH_UPLOAD_PERMANENT;
    }
    ctx.remaining = size;
    ctx.total = size;
    ctx.progress = progress;
    ctx.cancel = cancel;

    char hName[400], hBuild[256], hReason[256], hRole[256], hMap[256];
    char nameValue[300], buildValue[128], reasonValue[128], roleValue[64], mapValue[128];
    CrashHeaderValue(CrashName(zipPath), nameValue, sizeof(nameValue));
    CrashHeaderValue(build, buildValue, sizeof(buildValue));
    CrashHeaderValue(reason, reasonValue, sizeof(reasonValue));
    CrashHeaderValue(role, roleValue, sizeof(roleValue));
    CrashHeaderValue(map, mapValue, sizeof(mapValue));
    _snprintf(hName, sizeof(hName) - 1, "X-BO1-Name: %s", nameValue);
    _snprintf(hBuild, sizeof(hBuild) - 1, "X-BO1-Build: %s", buildValue);
    _snprintf(hReason, sizeof(hReason) - 1, "X-BO1-Reason: %s", reasonValue);
    _snprintf(hRole, sizeof(hRole) - 1, "X-BO1-Role: %s", roleValue);
    _snprintf(hMap, sizeof(hMap) - 1, "X-BO1-Map: %s", mapValue);
    hName[sizeof(hName) - 1] = 0;
    hBuild[sizeof(hBuild) - 1] = 0;
    hReason[sizeof(hReason) - 1] = 0;
    hRole[sizeof(hRole) - 1] = 0;
    hMap[sizeof(hMap) - 1] = 0;

    struct curl_slist *headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/zip");
    headers = curl_slist_append(headers, "Expect:");
    headers = curl_slist_append(headers, hName);
    headers = curl_slist_append(headers, hBuild);
    headers = curl_slist_append(headers, hReason);
    headers = curl_slist_append(headers, hRole);
    headers = curl_slist_append(headers, hMap);

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)size);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, CrashUploadRead);
    curl_easy_setopt(curl, CURLOPT_READDATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CrashUploadWrite);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 10000L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, (long)CRASH_UPLOAD_TIMEOUT_MS);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, CrashUploadProgress);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "BO1Zombies-crash/1");

    const DWORD started = GetTickCount();
    const CURLcode rc = curl_easy_perform(curl);
    const DWORD elapsed = GetTickCount() - started;
    long code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    CloseHandle(ctx.file);
    ctx.file = NULL;

    CrashUploadResult result;
    if (rc == CURLE_OK && code >= 200 && code < 300)
        result = CRASH_UPLOAD_OK;
    else if (rc == CURLE_ABORTED_BY_CALLBACK || (cancel && *cancel))
        result = CRASH_UPLOAD_PERMANENT; // the player cancelled: no retry, no marker
    else if (rc != CURLE_OK)
        result = CRASH_UPLOAD_RETRY;
    else if (code == 408 || code == 425 || code == 429 || code >= 500)
        result = CRASH_UPLOAD_RETRY;
    else
        result = CRASH_UPLOAD_PERMANENT;

    CrashLogLine("crash upload: %s %llu bytes -> http %ld, %s, %lu ms%s%s\n",
                 nameValue[0] ? nameValue : "(no name)", size, code,
                 result == CRASH_UPLOAD_OK ? "ok" : (result == CRASH_UPLOAD_RETRY ? "retry" : "permanent"),
                 (unsigned long)elapsed,
                 rc != CURLE_OK ? " " : "",
                 rc != CURLE_OK ? curl_easy_strerror(rc) : "");
    return result;
}

// Pending marker: <crashdumps root>\.bo1-upload-pending\<report folder>.txt.
// It lives outside the report folder, so the zip-only layout is untouched.
static bool CrashPendingMarkerPath(const char *folder, char *out, size_t cap)
{
    char root[CRASH_PATH];
    CrashDirName(folder, root, sizeof(root));
    if (!root[0])
        return false;
    char dir[CRASH_PATH];
    CrashJoin(dir, sizeof(dir), root, CRASH_UPLOAD_PENDING_DIR);
    if (!CrashDirExists(dir) && !CreateDirectoryA(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;
    char name[300];
    _snprintf(name, sizeof(name) - 1, "%s.txt", CrashName(folder));
    name[sizeof(name) - 1] = 0;
    CrashJoin(out, cap, dir, name);
    return true;
}

static void CrashWritePendingMarker(const char *folder, const char *zip, int attempts)
{
    char marker[CRASH_PATH];
    if (!CrashPendingMarkerPath(folder, marker, sizeof(marker)))
        return;
    char text[CRASH_PATH + 64];
    _snprintf(text, sizeof(text) - 1, "zip=%s\nattempts=%d\n", zip, attempts);
    text[sizeof(text) - 1] = 0;
    CrashWriteText(marker, text);
}

static void CrashRemovePendingMarker(const char *folder)
{
    char marker[CRASH_PATH];
    if (CrashPendingMarkerPath(folder, marker, sizeof(marker)))
        DeleteFileA(marker);
}

static void CrashPendingParse(const char *text, char *zip, size_t zipCap, int *attempts)
{
    zip[0] = 0;
    if (attempts)
        *attempts = 0;
    const char *p = text;
    while (p && *p)
    {
        if (!_strnicmp(p, "zip=", 4))
        {
            const char *nl = strchr(p, '\n');
            size_t n = nl ? (size_t)(nl - (p + 4)) : strlen(p + 4);
            if (n >= zipCap)
                n = zipCap - 1;
            memcpy(zip, p + 4, n);
            zip[n] = 0;
            while (n && (zip[n - 1] == '\r' || zip[n - 1] == '\n'))
                zip[--n] = 0;
        }
        else if (!_strnicmp(p, "attempts=", 9) && attempts)
        {
            *attempts = atoi(p + 9);
        }
        const char *nl = strchr(p, '\n');
        if (!nl)
            break;
        p = nl + 1;
    }
}

static const char *CrashUploadUrl()
{
    return CrashStringValue(s_dvUploadUrl, CRASH_UPLOAD_DEFAULT_URL);
}

static int CrashUploadMaxMb()
{
    return CrashIntValue(s_dvUploadMaxMb, CRASH_UPLOAD_MAX_MB);
}

static bool CrashUploadSkipReason(const char *reason)
{
    if (reason && strstr(reason, "test_crash"))
    {
        // Test crashes are skipped so a harness cannot pollute the bucket. A
        // test run can opt in with bo1_crash_upload_test 1.
        if (CrashEnabled(s_dvUploadTest, false))
            return false;
        CrashLogLine("crash upload: skipped a deliberate test crash (set bo1_crash_upload_test 1 to upload it)\n");
        return true;
    }
    return false;
}

// Dedicated server / headless: no dialog, no progress; one bounded attempt.
static void CrashUploadAuto(CrashReport *r)
{
    if (!CrashEnabled(s_dvUpload, true) || !r->zipWritten || !r->zipPath[0])
        return;
    if (CrashUploadSkipReason(r->reason))
        return;
    const int maxMb = CrashUploadMaxMb();
    const unsigned long long size = CrashFileSize(r->zipPath);
    if (maxMb > 0 && size > (unsigned long long)maxMb * 1024ULL * 1024ULL)
    {
        CrashLogLine("crash upload: skipped %s (%llu bytes, over %d MB)\n", r->zipName, size, maxMb);
        return;
    }
    CrashWritePendingMarker(r->folder, r->zipPath, 1);
    const CrashUploadResult res = CrashUploadReport(r->zipPath, CrashUploadUrl(), maxMb, NULL, NULL,
                                                    BO1_BUILD_GIT_SHORT, r->reason, r->roleSuffix, r->map);
    if (res == CRASH_UPLOAD_OK)
    {
        r->uploadAttempted = true;
        r->uploaded = true;
        CrashRemovePendingMarker(r->folder);
    }
    else if (res == CRASH_UPLOAD_TOO_BIG)
    {
        r->uploadAttempted = true;
        r->uploadTooBig = true;
        CrashRemovePendingMarker(r->folder);
    }
    else if (res == CRASH_UPLOAD_PERMANENT)
    {
        r->uploadAttempted = true;
        CrashRemovePendingMarker(r->folder);
    }
    else
    {
        r->uploadAttempted = true;
        CrashLogLine("crash upload: will retry on the next launch (%s)\n", r->zipName);
    }
}

// Progress window (plain Win32 paint: no comctl v6 manifest is needed here).
static volatile LONG s_uploadCancel;
static int s_uploadPercent;
static char s_uploadTitle[320];
static bool s_progressClassReady;

static LRESULT CALLBACK CrashProgressProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_COMMAND:
        if (LOWORD(wp) == 1)
            InterlockedExchange(&s_uploadCancel, 1);
        return 0;
    case WM_APP + 1:
        s_uploadPercent = (int)wp;
        InvalidateRect(h, NULL, TRUE);
        return 0;
    case WM_CLOSE:
        InterlockedExchange(&s_uploadCancel, 1);
        return 0;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT rc;
        GetClientRect(h, &rc);
        FillRect(dc, &rc, (HBRUSH)(COLOR_BTNFACE + 1));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
        RECT tr = {12, 10, rc.right - 12, 34};
        DrawTextA(dc, s_uploadTitle, -1, &tr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT bar = {12, 42, rc.right - 12, 64};
        FrameRect(dc, &bar, (HBRUSH)GetStockObject(GRAY_BRUSH));
        RECT fill = bar;
        fill.left += 1;
        fill.top += 1;
        fill.bottom -= 1;
        fill.right = fill.left + ((bar.right - bar.left - 2) * s_uploadPercent) / 100;
        if (fill.right > fill.left)
            FillRect(dc, &fill, (HBRUSH)GetStockObject(DKGRAY_BRUSH));
        char pct[32];
        _snprintf(pct, sizeof(pct) - 1, "%d%%", s_uploadPercent);
        pct[sizeof(pct) - 1] = 0;
        RECT pr = {12, 68, rc.right - 12, 90};
        DrawTextA(dc, pct, -1, &pr, DT_RIGHT | DT_SINGLELINE);
        RECT hr = {12, 92, rc.right - 12, rc.bottom - 12};
        DrawTextA(dc, "Cancel stops the upload. The crash folder opens either way.", -1, &hr,
                  DT_LEFT | DT_WORDBREAK);
        EndPaint(h, &ps);
        return 0;
    }
    default:
        break;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

static HWND CrashProgressCreate(const char *title)
{
    if (!s_progressClassReady)
    {
        WNDCLASSEXA wc;
        memset(&wc, 0, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = CrashProgressProc;
        wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = "BO1CrashUploadProgress";
        if (RegisterClassExA(&wc))
            s_progressClassReady = true;
    }
    _snprintf(s_uploadTitle, sizeof(s_uploadTitle) - 1, "%s", title ? title : "Uploading crash report");
    s_uploadTitle[sizeof(s_uploadTitle) - 1] = 0;
    s_uploadPercent = 0;
    InterlockedExchange(&s_uploadCancel, 0);

    const int w = 520, h = 190;
    const int sw = GetSystemMetrics(SM_CXSCREEN);
    const int sh = GetSystemMetrics(SM_CYSCREEN);
    HWND win = CreateWindowExA(WS_EX_TOPMOST, "BO1CrashUploadProgress", "BO1Zombies crash upload",
                               WS_POPUP | WS_CAPTION | WS_SYSMENU,
                               (sw - w) / 2, (sh - h) / 2, w, h, NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (!win)
        return NULL;
    CreateWindowExA(0, "BUTTON", "Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                    w - 110, h - 52, 90, 28, win, (HMENU)1, GetModuleHandleA(NULL), NULL);
    ShowWindow(win, SW_SHOW);
    UpdateWindow(win);
    return win;
}

// Headed client: ask, then upload with a progress window. Returns true when the
// player chose Yes (upload); the caller then leaves Explorer closed.
static bool CrashUploadInteractive(CrashReport *r)
{
    const int maxMb = CrashUploadMaxMb();
    const unsigned long long size = CrashFileSize(r->zipPath);
    if (maxMb > 0 && size > (unsigned long long)maxMb * 1024ULL * 1024ULL)
    {
        char text[512];
        _snprintf(text, sizeof(text) - 1,
                  "This crash report is %.1f MB, over the %d MB upload limit.\n"
                  "It was not uploaded. The local zip was kept.",
                  (double)size / (1024.0 * 1024.0), maxMb);
        text[sizeof(text) - 1] = 0;
        MessageBoxA(NULL, text, "BO1Zombies crash", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND | MB_TOPMOST);
        r->uploadAttempted = true;
        r->uploadTooBig = true;
        return false;
    }

    char text[1024];
    _snprintf(text, sizeof(text) - 1,
              "Crash report saved to:\n%s\n\n"
              "Upload this report to the developer?\n\n"
              "It can contain memory, user names and file paths.\n"
              "Yes = upload now. No = keep it local (the folder opens).",
              r->zipPath);
    text[sizeof(text) - 1] = 0;
    const int answer = MessageBoxA(NULL, text, "BO1Zombies crash",
                                   MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON1 | MB_SETFOREGROUND | MB_TOPMOST);
    r->uploadOffered = true;
    if (answer != IDYES)
        return false;

    HWND progress = CrashProgressCreate(r->zipPath);
    CrashWritePendingMarker(r->folder, r->zipPath, 1);
    r->uploadAttempted = true;
    const CrashUploadResult res = CrashUploadReport(r->zipPath, CrashUploadUrl(), maxMb, progress, &s_uploadCancel,
                                                    BO1_BUILD_GIT_SHORT, r->reason, r->roleSuffix, r->map);
    if (progress)
        DestroyWindow(progress);

    if (res == CRASH_UPLOAD_OK)
    {
        r->uploaded = true;
        CrashRemovePendingMarker(r->folder);
    }
    else if (res == CRASH_UPLOAD_PERMANENT)
    {
        CrashRemovePendingMarker(r->folder);
    }
    // RETRY: leave the marker, so the next two launches try again.
    return true;
}

static DWORD WINAPI CrashPendingThread(LPVOID param)
{
    (void)param;
    Sleep(CRASH_UPLOAD_THREAD_DELAY_MS);
    if (!CrashEnabled(s_dvUpload, true))
        return 0;
    CrashPreparePaths();
    char root[CRASH_PATH];
    char note[512];
    if (!CrashResolveRoot(root, sizeof(root), note, sizeof(note)))
        return 0;
    char dir[CRASH_PATH];
    CrashJoin(dir, sizeof(dir), root, CRASH_UPLOAD_PENDING_DIR);
    if (!CrashDirExists(dir))
        return 0;
    char pattern[CRASH_PATH];
    CrashJoin(pattern, sizeof(pattern), dir, "*.txt");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    do
    {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        char marker[CRASH_PATH];
        CrashJoin(marker, sizeof(marker), dir, fd.cFileName);
        char text[4096];
        size_t got = 0;
        if (!CrashReadFileShared(marker, text, sizeof(text), &got) || !got)
        {
            DeleteFileA(marker);
            continue;
        }
        char zip[CRASH_PATH];
        int attempts = 0;
        CrashPendingParse(text, zip, sizeof(zip), &attempts);
        if (!zip[0] || !CrashFileExists(zip))
        {
            DeleteFileA(marker);
            continue;
        }
        const int maxMb = CrashUploadMaxMb();
        const unsigned long long size = CrashFileSize(zip);
        if (maxMb > 0 && size > (unsigned long long)maxMb * 1024ULL * 1024ULL)
        {
            CrashLogLine("crash upload retry: dropped %s (over %d MB)\n", zip, maxMb);
            DeleteFileA(marker);
            continue;
        }
        ++attempts;
        if (attempts > CRASH_UPLOAD_ATTEMPTS)
        {
            CrashLogLine("crash upload retry: giving up on %s after %d attempts; the zip stays\n",
                         zip, CRASH_UPLOAD_ATTEMPTS);
            DeleteFileA(marker);
            continue;
        }
        CrashLogLine("crash upload retry: attempt %d/%d for %s\n", attempts, CRASH_UPLOAD_ATTEMPTS, zip);
        const CrashUploadResult res = CrashUploadReport(zip, CrashUploadUrl(), maxMb, NULL, NULL,
                                                        BO1_BUILD_GIT_SHORT, "", "", "");
        if (res == CRASH_UPLOAD_OK)
        {
            CrashLogLine("crash upload retry: uploaded %s\n", zip);
            DeleteFileA(marker);
        }
        else if (res == CRASH_UPLOAD_PERMANENT || res == CRASH_UPLOAD_TOO_BIG || attempts >= CRASH_UPLOAD_ATTEMPTS)
        {
            CrashLogLine("crash upload retry: giving up on %s (result %d)\n", zip, (int)res);
            DeleteFileA(marker);
        }
        else
        {
            char folder[CRASH_PATH];
            CrashDirName(zip, folder, sizeof(folder));
            CrashWritePendingMarker(folder, zip, attempts);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return 0;
}

void Sys_CrashDump_StartPendingUploads()
{
    static volatile LONG started;
    if (InterlockedCompareExchange(&started, 1, 0) != 0)
        return;
    HANDLE h = CreateThread(NULL, 0, CrashPendingThread, NULL, 0, NULL);
    if (h)
        CloseHandle(h);
}


struct CrashDialogArgs
{
    char folder[CRASH_PATH];
    char zip[CRASH_PATH];
    bool dumpBeside;
    bool canUpload;
    CrashReport *report;
};

static DWORD WINAPI CrashDialogThread(LPVOID param)
{
    CrashDialogArgs *a = (CrashDialogArgs *)param;

    // Task 23: a crash report that has a zip gets the upload question. The folder
    // opens on both answers (and on cancel, timeout or failure).
    if (a->canUpload && a->report)
    {
        // A Yes upload leaves Explorer closed; No, cancel and the over-size
        // message open the folder so the report is still easy to find.
        if (!CrashUploadInteractive(a->report))
            CrashOpenFolder(a->folder, a->zip);
        return 0;
    }

    char text[2048];
    if (a->zip[0] && a->dumpBeside)
        _snprintf(text, sizeof(text) - 1,
                  "Crash report saved to:\n%s\n\nSend ONLY this %s and say what you were doing.\n"
                  "The dump was too large for the zip and is in this folder too (crash.dmp); attach it only\n"
                  "if the developer asks for it.\n\nThe dump may contain memory, user names and paths.",
                  a->zip, CrashName(a->zip));
    else if (a->zip[0])
        _snprintf(text, sizeof(text) - 1,
                  "Crash report saved to:\n%s\n\nSend ONLY this %s and say what you were doing.\n"
                  "The report files are inside this zip.\n\nThe dump may contain memory, user names and paths.",
                  a->zip, CrashName(a->zip));
    else
        _snprintf(text, sizeof(text) - 1,
                  "Crash report saved to:\n%s\n\nThe zip is missing (disabled or failed): send crash.txt and report.md "
                  "instead, with a note about what you were doing.\n\nThe dump may contain memory, user names and paths.",
                  a->folder);
    text[sizeof(text) - 1] = 0;

    WCHAR wfolder[CRASH_PATH], wzip[CRASH_PATH];
    MultiByteToWideChar(CP_ACP, 0, a->folder, -1, wfolder, CRASH_PATH);
    MultiByteToWideChar(CP_ACP, 0, a->zip, -1, wzip, CRASH_PATH);

    HMODULE comctl = LoadLibraryA("comctl32.dll");
    typedef HRESULT(WINAPI * TaskDialogIndirect_t)(const TASKDIALOGCONFIG *, int *, int *, BOOL *);
    TaskDialogIndirect_t pTaskDialogIndirect = comctl ? (TaskDialogIndirect_t)GetProcAddress(comctl, "TaskDialogIndirect") : NULL;
    bool handled = false;
    if (pTaskDialogIndirect)
    {
        TASKDIALOG_BUTTON buttons[3];
        buttons[0].nButtonID = 1001;
        buttons[0].pszButtonText = L"Open folder";
        buttons[1].nButtonID = 1002;
        buttons[1].pszButtonText = L"Copy path";
        buttons[2].nButtonID = 1003;
        buttons[2].pszButtonText = L"Close";

        WCHAR wtext[2048];
        MultiByteToWideChar(CP_ACP, 0, text, -1, wtext, 2048);

        TASKDIALOGCONFIG cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.cbSize = sizeof(cfg);
        cfg.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        cfg.pszWindowTitle = L"BO1Zombies crash";
        cfg.pszMainIcon = TD_ERROR_ICON;
        cfg.pszMainInstruction = L"Crash report saved";
        cfg.pszContent = wtext;
        cfg.cButtons = 3;
        cfg.pButtons = buttons;
        cfg.nDefaultButton = 1003;
        cfg.dwCommonButtons = 0;
        int pressed = 0;
        HRESULT hr = pTaskDialogIndirect(&cfg, &pressed, NULL, NULL);
        if (SUCCEEDED(hr))
        {
            handled = true;
            if (pressed == 1001)
                CrashOpenFolder(a->folder, a->zip);
            else if (pressed == 1002)
                CrashCopyToClipboard(a->zip[0] ? a->zip : a->folder);
        }
    }
    if (!handled)
    {
        int r = MessageBoxA(NULL, text, "BO1Zombies crash",
                            MB_YESNO | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
        if (r == IDYES)
            CrashOpenFolder(a->folder, a->zip);
    }
    if (comctl)
        FreeLibrary(comctl);
    return 0;
}

static void CrashShowDialogBounded(CrashReport *r)
{
    if (Sys_IsHeadless() || IsDedicatedServer())
    {
        // Dedicated/headless must never block on a message box. Task 23: upload
        // silently instead, gated by bo1_crash_upload.
        CrashUploadAuto(r);
        return;
    }
    if (!CrashEnabled(s_dvDialog, true))
        return;
    static CrashDialogArgs args;
    memset(&args, 0, sizeof(args));
    _snprintf(args.folder, sizeof(args.folder) - 1, "%s", r->folder);
    _snprintf(args.zip, sizeof(args.zip) - 1, "%s", r->zipWritten ? r->zipPath : "");
    args.dumpBeside = r->dumpKeptBeside;
    args.canUpload = r->zipWritten && CrashEnabled(s_dvUpload, true) && !CrashUploadSkipReason(r->reason);
    args.report = r;
    args.folder[sizeof(args.folder) - 1] = 0;
    args.zip[sizeof(args.zip) - 1] = 0;
    HANDLE h = CreateThread(NULL, 0, CrashDialogThread, &args, 0, NULL);
    if (!h)
        return;
    // Room for the question plus the upload bound; the old info dialog keeps 60 s.
    WaitForSingleObject(h, args.canUpload ? 120000 : 60000);
    CloseHandle(h);
}

// ---------------------------------------------------------------------------
// main report writer
// ---------------------------------------------------------------------------
static int CrashWriteReport(CrashReport *r)
{
    CrashPreparePaths();

    r->dump.enabled = CrashEnabled(s_dvDump, true);
    r->zipEnabled = CrashEnabled(s_dvZip, true);
    r->zipMaxMb = CrashIntValue(s_dvZipMaxMb, 200);
    r->keepReports = CrashIntValue(s_dvKeepReports, 20);
    r->keepMb = CrashIntValue(s_dvKeepMb, 2048);

    // roleSuffix is part of the folder name, so collect the game state first
    CrashGameInfo(r);
    if (!CrashCreateFolder(r))
    {
        Sys_CrashEmergencyLine("BO1_CRASH: could not create a report folder; no crash report written\n");
        return 0;
    }
    InterlockedExchange(&s_reportWritten, 1);

    CrashWriteDump(r);
    // Task 26: decide the dump's fate before the header/README/report are built, so
    // every copy of the report says the same thing about the folder layout.
    {
        const unsigned long long capBytes = (unsigned long long)(r->zipMaxMb > 0 ? r->zipMaxMb : 0) * 1024ULL * 1024ULL;
        r->dumpInZip = r->dump.written && r->zipMaxMb > 0 && r->dump.size <= capBytes;
    }
    CrashEnableSymbols();
    CrashBuildExceptionSection(r);
    CrashBuildModuleSection();
    CrashBuildDvarSection();
    CrashBuildModsSection();
    CrashBuildLogTailSection();

    CrashBuf system;
    CBInit(&system, s_systemText, sizeof(s_systemText));
    CrashSystemInfo(&system);

    CrashBuf header;
    static char headerText[24 * 1024];
    CBInit(&header, headerText, sizeof(headerText));
    CrashBuildHeader(&header, r);

    CrashBuildBody(r);

    char crashPath[CRASH_PATH];
    CrashJoin(crashPath, sizeof(crashPath), r->folder, "crash.txt");
    // Build the report in one buffer first (the header, then the body), so a failure
    // in one section still leaves the earlier files on disk.
    static char full[CRASH_REPORT_BUF + 32 * 1024];
    _snprintf(full, sizeof(full) - 1, "%s%s", headerText, s_reportBody);
    full[sizeof(full) - 1] = 0;
    const bool crashOk = CrashWriteText(crashPath, full);
    if (!r->dumpPath[0])
        CrashJoin(r->dumpPath, sizeof(r->dumpPath), r->folder, "crash.dmp");
    CrashJoin(r->zipPath, sizeof(r->zipPath), r->folder, r->zipName);

    char systemPath[CRASH_PATH], dvarPath[CRASH_PATH], modsPath[CRASH_PATH], logPath[CRASH_PATH];
    CrashJoin(systemPath, sizeof(systemPath), r->folder, "system.txt");
    CrashJoin(dvarPath, sizeof(dvarPath), r->folder, "dvars.txt");
    CrashJoin(modsPath, sizeof(modsPath), r->folder, "mods.txt");
    CrashJoin(logPath, sizeof(logPath), r->folder, "log-tail.txt");
    CrashWriteText(systemPath, s_systemText);
    CrashWriteText(dvarPath, s_dvarText);
    CrashWriteText(modsPath, s_modsText);
    CrashWriteText(logPath, s_logTailText);

    // log copies
    char src[MAX_PATH + 32], dst[CRASH_PATH];
    CrashEnginePath("console_mp.log", src, sizeof(src));
    CrashJoin(dst, sizeof(dst), r->folder, "console_mp.log");
    CrashCopyShared(src, dst);
    CrashEnginePath("games_mp.log", src, sizeof(src));
    CrashJoin(dst, sizeof(dst), r->folder, "games_mp.log");
    CrashCopyShared(src, dst);
    CrashEnginePath("bo1_emergency.log", src, sizeof(src));
    CrashJoin(dst, sizeof(dst), r->folder, "bo1_emergency.log");
    CrashCopyShared(src, dst);
    CrashEnginePath("bo1_threads.log", src, sizeof(src));
    CrashJoin(dst, sizeof(dst), r->folder, "bo1_threads.log");
    CrashCopyShared(src, dst);

    static char readmeText[32 * 1024];
    CrashBuildReadme(r, readmeText, sizeof(readmeText));
    char readmePath[CRASH_PATH];
    CrashJoin(readmePath, sizeof(readmePath), r->folder, "README.txt");
    CrashWriteText(readmePath, readmeText);

    // retention before the zip: prune lines can go into the report, and the zip
    // then contains the final text
    static char pruneText[4096];
    CrashPruneReports(r, pruneText, sizeof(pruneText));
    if (pruneText[0] && crashOk)
    {
        CrashAppendText(crashPath, "\n--- Retention ---\n");
        CrashAppendText(crashPath, pruneText);
    }

    // Markdown copy: read the final crash.txt, wrap it with the start-here text.
    char mdPath[CRASH_PATH];
    CrashJoin(mdPath, sizeof(mdPath), r->folder, "report.md");
    CrashBuildMarkdown(r);
    CrashWriteText(mdPath, s_markdownText);

    if (r->zipEnabled)
    {
        if (CrashEnabled(s_dvTestZipFail, false))
        {
            _snprintf(r->zipError, sizeof(r->zipError) - 1,
                      "simulated failure (bo1_crash_test_zip_fail 1): the report zip was not written");
            r->zipError[sizeof(r->zipError) - 1] = 0;
        }
        else
        {
            char zipErr[512];
            int entries = 0;
            if (!CrashZipReportFolder(r, zipErr, sizeof(zipErr), &entries))
            {
                _snprintf(r->zipError, sizeof(r->zipError) - 1, "%s", zipErr);
                r->zipError[sizeof(r->zipError) - 1] = 0;
            }
            else
            {
                r->zipWritten = true;
                r->zipEntries = entries;
            }
        }
        char bundle[1024];
        _snprintf(bundle, sizeof(bundle) - 1,
                  "\n--- Bundle ---\nzip_file: %s\nzip_status: %s\nzip_entries: %d\nzip_error: %s\n"
                  "dump_in_zip: %s\n",
                  r->zipName,
                  r->zipWritten ? "ok (verified)" : "failed",
                  r->zipEntries,
                  r->zipError[0] ? r->zipError : "(none)",
                  r->dumpAddedToZip ? "yes" : "no (dump disabled, missing, unreadable, or over bo1_crash_zip_max_mb)");
        bundle[sizeof(bundle) - 1] = 0;
        if (crashOk)
            CrashAppendText(crashPath, bundle);
    }
    else
    {
        if (crashOk)
            CrashAppendText(crashPath, "\n--- Bundle ---\nzip_file: (disabled by bo1_crash_zip 0)\n");
    }

    // The first retention pass ran before report.md/zip existed. Run it again now
    // that the report's real size (including the report zip) is known, so
    // bo1_crash_keep_mb is enforced on the folder sizes actually left on disk.
    static char pruneText2[4096];
    CrashPruneReports(r, pruneText2, sizeof(pruneText2));
    if (pruneText2[0])
    {
        CrashLogLine("post-zip retention:\n%s", pruneText2);
        if (crashOk)
        {
            CrashAppendText(crashPath, "\n--- Retention (after zip) ---\n");
            CrashAppendText(crashPath, pruneText2);
        }
    }

    if (!crashOk)
        CrashLogLine("crash.txt could not be written to %s\n", crashPath);

    // Task 26: the verified zip is the report. Remove only the staging files this
    // handler just wrote in its own folder; a disabled/failed zip keeps all of them.
    if (r->zipWritten)
    {
        CrashRemoveStaging(r);
        CrashNoteFolderLayout(r);
        CrashLogLine("report layout: %s\n", r->layoutNote);
    }

    CrashLogLine("crash report: %s (dump %s, zip %s %d entries, layout %s)\n", r->folder,
                 r->dump.written ? "written" : "no", r->zipWritten ? "written" : "no", r->zipEntries,
                 r->layoutNote[0] ? r->layoutNote : "folder");
    return 1;
}

static int CrashHandle(_EXCEPTION_POINTERS *info, const char *reason, const char *message,
                       bool terminateAfter, bool syntheticFatal)
{
    CrashPreparePaths();

    if (InterlockedCompareExchange(&s_crashEntered, 1, 0) != 0)
    {
        if (!s_secondEntryLogged)
        {
            s_secondEntryLogged = true;
            if (terminateAfter)
                Sys_CrashEmergencyLine("BO1_CRASH: crash handler re-entered; one report per process, terminating\n");
            else
                Sys_CrashEmergencyLine("BO1_CRASH: report already written; continuing the normal fatal exit\n");
        }
        if (terminateAfter)
            TerminateProcess(GetCurrentProcess(), 3);
        return 0;
    }

    memset(&s_report, 0, sizeof(s_report));
    _snprintf(s_report.reason, sizeof(s_report.reason) - 1, "%s", reason ? reason : "unhandled_exception");
    s_report.reason[sizeof(s_report.reason) - 1] = 0;
    if (message)
        _snprintf(s_report.copyMessage, sizeof(s_report.copyMessage) - 1, "%s", message);
    if (syntheticFatal)
    {
        // A fatal Com_Error/Sys_Error has no CPU exception. Capture the current
        // context and give MiniDumpWriteDump a synthetic record, so the dump still
        // has every thread and the report has a real EIP/stack.
        CONTEXT ctx;
        memset(&ctx, 0, sizeof(ctx));
        ctx.ContextFlags = CONTEXT_FULL;
        RtlCaptureContext(&ctx);
        memset(&s_report.fatalRec, 0, sizeof(s_report.fatalRec));
        s_report.fatalRec.ExceptionCode = 0xE0000001;
        s_report.fatalRec.ExceptionAddress = (PVOID)(DWORD_PTR)ctx.Eip;
        s_report.fatalRec.NumberParameters = 0;
        s_report.fatalCtx = ctx;
        s_report.fatalEx.ExceptionRecord = &s_report.fatalRec;
        s_report.fatalEx.ContextRecord = &s_report.fatalCtx;
        s_report.exInfo = &s_report.fatalEx;
    }
    else
    {
        s_report.exInfo = info;
    }
    if (s_assertSet && s_report.exInfo && s_report.exInfo->ExceptionRecord &&
        s_report.exInfo->ExceptionRecord->ExceptionCode == 0x80000003)
    {
        _snprintf(s_report.reason, sizeof(s_report.reason) - 1, "assert");
    }
    if (s_isTestCrash)
        _snprintf(s_report.reason, sizeof(s_report.reason) - 1, "test_crash (deliberate access violation)");

    int wrote = 0;
    __try
    {
        wrote = CrashWriteReport(&s_report);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        Sys_CrashEmergencyLine("BO1_CRASH: the report writer faulted; a partial report may exist\n");
        wrote = 0;
    }

    if (!wrote)
    {
        Sys_CrashEmergencyLine("BO1_CRASH: report failed\n");
        if (terminateAfter)
            TerminateProcess(GetCurrentProcess(), 3);
        return 0;
    }

    if (terminateAfter)
    {
        CrashShowDialogBounded(&s_report);
        TerminateProcess(GetCurrentProcess(), 3);
    }
    return 1;
}

// ---------------------------------------------------------------------------
// public entry points
// ---------------------------------------------------------------------------
int Sys_CrashDump_HandleException(_EXCEPTION_POINTERS *info, const char *reasonHint)
{
    return CrashHandle(info, reasonHint ? reasonHint : "unhandled_exception", NULL, true, false);
}

int Sys_CrashDump_HandleFatal(const char *reason, const char *message)
{
    return CrashHandle(NULL, reason ? reason : "fatal_error", message, false, true);
}

void Sys_CrashDump_NoteAssert(const char *filename, int line, const char *message)
{
    _snprintf(s_assertFile, sizeof(s_assertFile) - 1, "%s", filename ? filename : "?");
    s_assertFile[sizeof(s_assertFile) - 1] = 0;
    _snprintf(s_assertText, sizeof(s_assertText) - 1, "%s", message ? message : "");
    s_assertText[sizeof(s_assertText) - 1] = 0;
    s_assertLine = line;
    InterlockedExchange(&s_assertSet, 1);
}

const char *Sys_CrashDump_LastFolder()
{
    return s_lastFolder;
}

bool Sys_CrashDump_HasReport()
{
    return s_reportWritten != 0;
}

void Sys_CrashDump_TestCrash_f()
{
    InterlockedExchange(&s_isTestCrash, 1);
    // A real access violation at a known place in this exe (not RaiseException):
    // the report's exception address and stack point at this function.
    volatile int *p = (volatile int *)0;
    *p = 0x16B;
}

static void __cdecl Sys_CrashTestFatalComError_f()
{
    Com_Error(ERR_FATAL, "Task 16b deliberate fatal Com_Error (bo1_crash_test_error)");
}

static void __cdecl Sys_CrashTestAssert_f()
{
    Assert_MyHandler("task16b/win_crashdump.cpp", 0, 0, "%s", "Task 16b deliberate test assert (bo1_crash_test_assert)");
}

// Coverage for process-wide CRT/C++ fatal paths that are not SEH exceptions in
// the normal sense. A report is written, then the process ends (the engine's
// default handler would abort or fast-fail without a readable bundle).
static void __cdecl Sys_CrashTerminateHandler()
{
    Sys_CrashDump_HandleFatal("std::terminate", "unhandled C++ exception / std::terminate");
    TerminateProcess(GetCurrentProcess(), 3);
}

static void __cdecl Sys_CrashPurecallHandler()
{
    Sys_CrashDump_HandleFatal("purecall", "pure virtual function call (_purecall)");
    TerminateProcess(GetCurrentProcess(), 3);
}

static void __cdecl Sys_CrashInvalidParameterHandler(const wchar_t *expression, const wchar_t *function,
                                                     const wchar_t *file, unsigned int line, uintptr_t)
{
    char msg[1024];
    _snprintf(msg, sizeof(msg) - 1, "invalid CRT parameter: file=%ls line=%u function=%ls expression=%ls",
              file ? file : L"(null)", line, function ? function : L"(null)",
              expression ? expression : L"(null)");
    msg[sizeof(msg) - 1] = 0;
    Sys_CrashDump_HandleFatal("invalid_parameter", msg);
    TerminateProcess(GetCurrentProcess(), 3);
}

static void __cdecl Sys_CrashTestTerminate_f()
{
    std::terminate();
}

static DWORD WINAPI CrashTestTimerThread(LPVOID param)
{
    const DWORD ms = (DWORD)(DWORD_PTR)param;
    Sleep(ms ? ms : 1);
    Sys_CrashDump_TestCrash_f();
    return 0;
}

void Sys_CrashDump_Register()
{
    if (s_cvarsRegistered)
        return;
    s_cvarsRegistered = true;

    s_dvDump = _Dvar_RegisterBool("bo1_crash_dump", true, 0x10,
        "Task 16b: write a binary crash.dmp for a crash (the text report is always written)");
    s_dvDumpDir = _Dvar_RegisterString("bo1_crash_dump_dir", "", 0x10,
        "Task 16b: crash report root (absolute, or relative to fs_homepath; empty = Documents\\BO1Zombies\\crashdumps)");
    s_dvDumpFull = _Dvar_RegisterBool("bo1_crash_dump_full", false, 0x10,
        "Task 16b: full-memory minidump (large; default MiniDumpNormal)");
    s_dvZip = _Dvar_RegisterBool("bo1_crash_zip", true, 0x10,
        "Task 16b/26: build the report zip; the staged files are removed only after it verifies (disabled/failed keeps the folder)");
    s_dvZipMaxMb = _Dvar_RegisterInt("bo1_crash_zip_max_mb", 200, 0, 4096, 0x10,
        "Task 16b/26: include crash.dmp in the zip only when it is at most this many MB (an over-cap dump stays beside the zip)");
    s_dvKeepReports = _Dvar_RegisterInt("bo1_crash_keep_reports", 20, 1, 1000, 0x10,
        "Task 16b: keep at most this many crash report folders (oldest first)");
    s_dvKeepMb = _Dvar_RegisterInt("bo1_crash_keep_mb", 2048, 0, 65536, 0x10,
        "Task 16b: keep at most this many MB of crash report folders");
    s_dvDialog = _Dvar_RegisterBool("bo1_crash_dialog", true, 0x10,
        "Task 16b: show the bounded 'Crash report saved' dialog on a normal launch (never headless/dedicated)");
    s_dvUpload = _Dvar_RegisterBool("bo1_crash_upload", true, 0x10,
        "Task 23: upload the report zip (headed client asks first; dedicated/headless upload automatically)");
    s_dvUploadUrl = _Dvar_RegisterString("bo1_crash_upload_url", (char *)CRASH_UPLOAD_DEFAULT_URL, 1u,
        "Task 23: crash report upload URL (Cloudflare Worker); empty = no upload");
    s_dvUploadMaxMb = _Dvar_RegisterInt("bo1_crash_upload_max_mb", CRASH_UPLOAD_MAX_MB, 1, CRASH_UPLOAD_MAX_MB, 0x10,
        "Task 23: maximum report zip size to upload in MB (larger reports stay local)");
    s_dvUploadTest = _Dvar_RegisterBool("bo1_crash_upload_test", false, 0x10,
        "Task 23 test-only: allow a deliberate test crash (bo1_crash_test / bo1_crash_test_after_ms) to upload");
    s_dvTestAfterMs = _Dvar_RegisterInt("bo1_crash_test_after_ms", 0, 0, 600000, 0x10,
        "Task 16b test-only: trigger bo1_crash_test this many ms after init (0 = off; command line)");
    s_dvTestDumpFail = _Dvar_RegisterBool("bo1_crash_test_dump_fail", false, 0x10,
        "Task 16b test-only: simulate a MiniDumpWriteDump failure (the text report must still exist)");
    s_dvTestZipFail = _Dvar_RegisterBool("bo1_crash_test_zip_fail", false, 0x10,
        "Task 16b test-only: simulate a zip failure (folder and README must still exist)");

    // CRT/C++ fatal paths: one bundle, then terminate instead of the default
    // abort/fast-fail (Task 16b trigger coverage).
    std::set_terminate(Sys_CrashTerminateHandler);
    _set_purecall_handler(Sys_CrashPurecallHandler);
    _set_invalid_parameter_handler(Sys_CrashInvalidParameterHandler);

    static cmd_function_s crashTestCmd;
    static cmd_function_s crashTestErrorCmd;
    static cmd_function_s crashTestAssertCmd;
    static cmd_function_s crashTestTerminateCmd;
    static cmd_function_s crashOpenCmd;
    static cmd_function_s crashZipCmd;
    Cmd_AddCommandInternal("bo1_crash_test", Sys_CrashDump_TestCrash_f, &crashTestCmd);
    Cmd_AddCommandInternal("bo1_crash_test_error", Sys_CrashTestFatalComError_f, &crashTestErrorCmd);
    Cmd_AddCommandInternal("bo1_crash_test_assert", Sys_CrashTestAssert_f, &crashTestAssertCmd);
    Cmd_AddCommandInternal("bo1_crash_test_terminate", Sys_CrashTestTerminate_f, &crashTestTerminateCmd);
    Cmd_AddCommandInternal("bo1_crashreport_open", Sys_CrashDump_OpenLatest_f, &crashOpenCmd);
    Cmd_AddCommandInternal("bo1_crashreport_zip", Sys_CrashDump_ZipLatest_f, &crashZipCmd);

    CrashPreparePaths();
}

void Sys_CrashDump_AfterStartupVariables()
{
    if (!s_cvarsRegistered)
        return;
    const int ms = CrashIntValue(s_dvTestAfterMs, 0);
    if (ms <= 0)
        return;
    CrashPreparePaths();
    HANDLE h = CreateThread(NULL, 0, CrashTestTimerThread, (LPVOID)(DWORD_PTR)ms, 0, NULL);
    if (h)
    {
        CloseHandle(h);
        CrashLogLine("bo1_crash_test_after_ms: deliberate crash in %d ms\n", ms);
    }
}

// ---------------------------------------------------------------------------
// commands: latest report open / zip
// ---------------------------------------------------------------------------
static bool CrashFindLatestReport(char *out, size_t cap)
{
    CrashPreparePaths();
    char root[CRASH_PATH];
    char note[512];
    if (!CrashResolveRoot(root, sizeof(root), note, sizeof(note)))
        return false;
    if (note[0])
        Com_Printf(0, "bo1_crashreport: %s", note);

    char pattern[CRASH_PATH];
    CrashJoin(pattern, sizeof(pattern), root, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    bool found = false;
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
                continue;
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, ".."))
                continue;
            char candidate[CRASH_PATH];
            CrashJoin(candidate, sizeof(candidate), root, fd.cFileName);
            char marker[MAX_PATH + 64];
            CrashJoin(marker, sizeof(marker), candidate, ".bo1-crash-report");
            char zipFile[MAX_PATH + 64];
            CrashZipNameForFolder(candidate, zipFile, sizeof(zipFile));
            // Task 26: a zip-only folder is identified by its own-name zip.
            if (!CrashFileExists(marker) && !CrashFileExists(zipFile))
                continue;
            if (!found || _stricmp(fd.cFileName, out) > 0)
            {
                _snprintf(out, cap - 1, "%s", fd.cFileName);
                out[cap - 1] = 0;
                found = true;
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    if (!found)
    {
        out[0] = 0;
        return false;
    }
    char folder[CRASH_PATH];
    CrashJoin(folder, sizeof(folder), root, out);
    _snprintf(out, cap - 1, "%s", folder);
    out[cap - 1] = 0;
    _snprintf(s_lastFolder, sizeof(s_lastFolder) - 1, "%s", folder);
    s_lastFolder[sizeof(s_lastFolder) - 1] = 0;
    return true;
}

void Sys_CrashDump_OpenLatest_f()
{
    char folder[CRASH_PATH];
    if (!CrashFindLatestReport(folder, sizeof(folder)))
    {
        Com_Printf(0, "bo1_crashreport_open: no crash report found\n");
        return;
    }
    char zip[CRASH_PATH];
    CrashZipNameForFolder(folder, zip, sizeof(zip));
    Com_Printf(0, "bo1_crashreport_open: %s\n", folder);
    CrashOpenFolder(folder, zip);
}

static int CrashFindLatestReportForZip(char *folder, size_t cap, CrashReport *r)
{
    if (!CrashFindLatestReport(folder, cap))
        return 0;
    memset(r, 0, sizeof(*r));
    _snprintf(r->folder, sizeof(r->folder) - 1, "%s", folder);
    r->folder[sizeof(r->folder) - 1] = 0;
    r->zipEnabled = true;
    r->zipMaxMb = CrashIntValue(s_dvZipMaxMb, 200);
    CrashZipNameForFolder(folder, r->zipName, sizeof(r->zipName));
    _snprintf(r->dumpPath, sizeof(r->dumpPath) - 1, "%s\\crash.dmp", folder);
    r->dumpPath[sizeof(r->dumpPath) - 1] = 0;
    r->dump.written = CrashFileExists(r->dumpPath);
    if (r->dump.written)
    {
        HANDLE dh = CreateFileA(r->dumpPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (dh != INVALID_HANDLE_VALUE)
        {
            LARGE_INTEGER sz;
            if (GetFileSizeEx(dh, &sz))
                r->dump.size = (unsigned long long)sz.QuadPart;
            CloseHandle(dh);
        }
    }
    return 1;
}

void Sys_CrashDump_ZipLatest_f()
{
    char folder[CRASH_PATH];
    static CrashReport report;
    if (!CrashFindLatestReportForZip(folder, sizeof(folder), &report))
    {
        Com_Printf(0, "bo1_crashreport_zip: no crash report found\n");
        return;
    }
    char staging[CRASH_PATH];
    CrashJoin(staging, sizeof(staging), folder, "crash.txt");
    char zipNow[CRASH_PATH];
    CrashZipNameForFolder(folder, zipNow, sizeof(zipNow));
    if (!CrashFileExists(staging) && CrashFileExists(zipNow))
    {
        // Task 26: a zip-only report keeps no staging files, so there is nothing to
        // rebuild. Re-crashing (bo1_crash_test) is the way to get a new zip.
        Com_Printf(0, "bo1_crashreport_zip: %s is zip-only (%s present, no staging files); nothing to rebuild\n",
                   folder, CrashName(zipNow));
        return;
    }
    char err[512];
    int entries = 0;
    if (!CrashZipReportFolder(&report, err, sizeof(err), &entries))
    {
        Com_Printf(0, "bo1_crashreport_zip: failed for %s: %s\n", folder, err);
        return;
    }
    Com_Printf(0, "bo1_crashreport_zip: rebuilt and verified %s (%d entries)\n", report.zipPath, entries);
}
