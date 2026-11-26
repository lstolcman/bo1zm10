// Task 18: server-side persistent points store.
//
// The store is a small text file under fs_homepath (the per-run build folder, never
// the game install). Every player identity that ever connected and had a score
// written by the kbcoop GSC gets one "key<TAB>points" line. The file is loaded once
// at server start, saved atomically (tmp + MoveFileEx, previous file kept as .bak)
// on a timer, on client drop, on map/level shutdown and on process shutdown.
//
// Cvars and commands are registered by SV_BO1Persist_Init; the GSC (mods/kbcoop)
// calls the bo1_persist_* builtins, which forward to SV_BO1Persist_Get/Set. The
// client cannot set a stored value directly: only the server-side game VM can.
//
// This is a persistence convenience keyed by a client-supplied HWID when no real
// Steam/XUID/GUID exists. It is spoofable and is not anti-cheat (see the doc).

#include "sv_persist.h"

#include <windows.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <qcommon/common.h>
#include <qcommon/cmd.h>
#include <universal/com_files.h>
#include <universal/dvar.h>
#include <win32/win_shared.h>
#include <server_mp/sv_main_mp.h>
#include <client_mp/sv_client_mp.h>
#include <win32/win_hwid.h>

#define BO1_PERSIST_MAX 256
#define BO1_PERSIST_KEY_MAX 128
#define BO1_PERSIST_FILE_MAX 96
#define BO1_PERSIST_MAGIC "bo1_points 1"

struct bo1PersistEntry
{
    char key[BO1_PERSIST_KEY_MAX];
    int points;
};

static bo1PersistEntry s_entries[BO1_PERSIST_MAX];
static int s_count;
static bool s_initialized;
static bool s_dirty;
static int s_lastSaveMs;

static const dvar_t *s_persistEnabled;
static const dvar_t *s_persistFile;
static const dvar_t *s_persistNewPoints;
static const dvar_t *s_persistSaveMs;
static cmd_function_s s_clearVar;
static cmd_function_s s_dumpVar;
static cmd_function_s s_saveVar;

static bool SV_BO1Persist_Enabled()
{
    return s_persistEnabled && s_persistEnabled->current.enabled;
}

static void SV_BO1Persist_Path(char *out, int outSize)
{
    const char *file = (s_persistFile && s_persistFile->current.string[0])
        ? s_persistFile->current.string : "bo1_points.dat";
    if (strstr(file, ".."))
    {
        Com_Printf(16, "bo1_persist: bo1_persist_points_file '%s' contains '..'; using bo1_points.dat\n", file);
        file = "bo1_points.dat";
    }
    bool absolute = (file[0] == '\\' || file[0] == '/') || (isalpha((unsigned char)file[0]) && file[1] == ':');
    const char *home = fs_homepath ? fs_homepath->current.string : "";
    if (!absolute && (!home || !*home))
    {
        out[0] = 0;
        return;
    }
    if (absolute)
        sprintf_s(out, outSize, "%s", file);
    else
        sprintf_s(out, outSize, "%s\\%s", home, file);
}

// Store keys are opaque but bounded: [A-Za-z0-9:_.-], spaces and other characters
// become '_'. This keeps the text file one record per line and a client's display
// name from injecting a tab/newline.
static bool SV_BO1Persist_SafeKey(const char *in, char *out, int outSize)
{
    if (!in)
        return false;
    int n = 0;
    while (*in == ' ' || *in == '\t' || *in == '\r' || *in == '\n')
        ++in;
    for (; *in && n < outSize - 1 && n < BO1_PERSIST_KEY_MAX - 1; ++in)
    {
        char c = *in;
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
            || c == ':' || c == '_' || c == '-' || c == '.'))
            c = '_';
        out[n++] = c;
    }
    while (n > 0 && out[n - 1] == '_')
        --n;
    out[n] = 0;
    return n > 0;
}

static int SV_BO1Persist_Find(const char *key)
{
    for (int i = 0; i < s_count; ++i)
    {
        if (!strcmp(s_entries[i].key, key))
            return i;
    }
    return -1;
}

int SV_BO1Persist_Get(const char *key)
{
    if (!s_initialized || !SV_BO1Persist_Enabled() || !key || !*key)
        return -1;
    int at = SV_BO1Persist_Find(key);
    return at >= 0 ? s_entries[at].points : -1;
}

void SV_BO1Persist_Set(const char *key, int points)
{
    if (!s_initialized || !SV_BO1Persist_Enabled() || !key || !*key)
        return;
    if (points < 0)
        points = 0;
    if (points > 100000000)
        points = 100000000;
    int at = SV_BO1Persist_Find(key);
    if (at >= 0)
    {
        if (s_entries[at].points != points)
        {
            s_entries[at].points = points;
            s_dirty = true;
        }
        return;
    }
    if (s_count >= BO1_PERSIST_MAX)
    {
        Com_Printf(16, "bo1_persist: store is full (%d records); not adding '%s'\n", BO1_PERSIST_MAX, key);
        return;
    }
    strcpy_s(s_entries[s_count].key, sizeof(s_entries[s_count].key), key);
    s_entries[s_count].points = points;
    ++s_count;
    s_dirty = true;
}

static int __cdecl SV_BO1Persist_Compare(const void *a, const void *b)
{
    const bo1PersistEntry *ea = (const bo1PersistEntry *)a;
    const bo1PersistEntry *eb = (const bo1PersistEntry *)b;
    return strcmp(ea->key, eb->key);
}

static void SV_BO1Persist_KeepBak(const char *path)
{
    char bak[520];
    sprintf_s(bak, sizeof(bak), "%s.bak", path);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES)
        return;
    if (!CopyFileA(path, bak, FALSE))
        Com_Printf(16, "bo1_persist: could not keep '%s' as .bak (err=%lu)\n", path, GetLastError());
}

static bool SV_BO1Persist_Write()
{
    char path[520];
    SV_BO1Persist_Path(path, sizeof(path));
    if (!path[0])
    {
        Com_Printf(16, "bo1_persist: fs_homepath is not set; cannot save\n");
        return false;
    }

    qsort(s_entries, s_count, sizeof(s_entries[0]), SV_BO1Persist_Compare);

    // 256 records * (128 + 12) + header is comfortably below 64 KB.
    char *text = (char *)malloc(64 * 1024);
    if (!text)
        return false;
    int n = sprintf_s(text, 64 * 1024, "%s\n", BO1_PERSIST_MAGIC);
    for (int i = 0; i < s_count; ++i)
        n += sprintf_s(text + n, 64 * 1024 - n, "%s\t%d\n", s_entries[i].key, s_entries[i].points);

    char tmp[520];
    sprintf_s(tmp, sizeof(tmp), "%s.tmp", path);
    HANDLE h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        Com_Printf(16, "bo1_persist: cannot create '%s' (err=%lu)\n", tmp, GetLastError());
        free(text);
        return false;
    }
    DWORD written = 0;
    bool ok = WriteFile(h, text, (DWORD)n, &written, NULL) != 0 && written == (DWORD)n;
    FlushFileBuffers(h);
    CloseHandle(h);
    free(text);
    if (!ok)
    {
        Com_Printf(16, "bo1_persist: short write to '%s' (err=%lu)\n", tmp, GetLastError());
        return false;
    }

    SV_BO1Persist_KeepBak(path);
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        Com_Printf(16, "bo1_persist: rename '%s' -> '%s' failed (err=%lu); the .tmp is left in place\n",
            tmp, path, GetLastError());
        return false;
    }
    Com_Printf(16, "bo1_persist: saved %d records to '%s'\n", s_count, path);
    s_dirty = false;
    return true;
}

void SV_BO1Persist_Flush(bool force)
{
    if (!s_initialized)
        return;
    // An explicit save/clear (force) still works with the feature off; gameplay
    // writes never reach here when bo1_persist_points is 0.
    if (force || (SV_BO1Persist_Enabled() && s_dirty))
        SV_BO1Persist_Write();
    s_lastSaveMs = Sys_Milliseconds();
}

static void SV_BO1Persist_Load()
{
    s_count = 0;
    s_dirty = false;

    char path[520];
    SV_BO1Persist_Path(path, sizeof(path));
    if (!path[0])
    {
        Com_Printf(16, "bo1_persist: fs_homepath is not set; starting empty\n");
        return;
    }
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        Com_Printf(16, "bo1_persist: no store file '%s'; starting empty\n", path);
        return;
    }
    DWORD size = GetFileSize(h, NULL);
    if (size == INVALID_FILE_SIZE || size > 1024 * 1024)
    {
        CloseHandle(h);
        Com_Printf(16, "bo1_persist: store '%s' has an invalid size; starting empty\n", path);
        SV_BO1Persist_KeepBak(path);
        return;
    }
    char *text = (char *)malloc(size + 1);
    if (!text)
    {
        CloseHandle(h);
        return;
    }
    DWORD got = 0;
    bool readOk = ReadFile(h, text, size, &got, NULL) != 0;
    CloseHandle(h);
    if (!readOk)
    {
        free(text);
        Com_Printf(16, "bo1_persist: could not read '%s' (err=%lu); starting empty\n", path, GetLastError());
        SV_BO1Persist_KeepBak(path);
        return;
    }
    text[got] = 0;

    char *line = text;
    bool header = false;
    int bad = 0;
    while (line && *line)
    {
        char *eol = strchr(line, '\n');
        if (eol)
            *eol = 0;
        if (line[0] && line[strlen(line) - 1] == '\r')
            line[strlen(line) - 1] = 0;

        if (!header)
        {
            header = true;
            if (strcmp(line, BO1_PERSIST_MAGIC) != 0)
            {
                Com_Printf(16, "bo1_persist: corrupt store '%s' (bad header); starting empty\n", path);
                SV_BO1Persist_KeepBak(path);
                free(text);
                return;
            }
        }
        else if (line[0] && line[0] != '#')
        {
            char *tab = strchr(line, '\t');
            if (tab)
            {
                *tab = 0;
                char key[BO1_PERSIST_KEY_MAX];
                if (SV_BO1Persist_SafeKey(line, key, sizeof(key)))
                {
                    int at = SV_BO1Persist_Find(key);
                    if (at >= 0)
                    {
                        // Duplicate key: the last line wins (documented).
                        s_entries[at].points = atoi(tab + 1);
                    }
                    else if (s_count < BO1_PERSIST_MAX)
                    {
                        strcpy_s(s_entries[s_count].key, sizeof(s_entries[s_count].key), key);
                        s_entries[s_count].points = atoi(tab + 1);
                        ++s_count;
                    }
                }
                else
                {
                    ++bad;
                }
            }
            else
            {
                ++bad;
            }
        }
        if (!eol)
            break;
        line = eol + 1;
    }
    free(text);
    Com_Printf(16, "bo1_persist: loaded %d records from '%s'%s\n", s_count, path,
        bad ? " (some malformed lines ignored)" : "");
}

static void SV_BO1Persist_Clear_f()
{
    int had = s_count;
    s_count = 0;
    s_dirty = true;
    SV_BO1Persist_Flush(true);
    Com_Printf(16, "bo1_persist: cleared %d records\n", had);
}

static void SV_BO1Persist_Dump_f()
{
    char path[520];
    SV_BO1Persist_Path(path, sizeof(path));
    Com_Printf(16, "bo1_persist: %d records, enabled=%d, file='%s'\n",
        s_count, SV_BO1Persist_Enabled() ? 1 : 0, path[0] ? path : "(none)");
    for (int i = 0; i < s_count; ++i)
    {
        char label[160];
        SV_BO1Persist_KeyLabel(s_entries[i].key, label, sizeof(label));
        Com_Printf(16, "  %s = %d\n", label, s_entries[i].points);
    }
}

static void SV_BO1Persist_Save_f()
{
    SV_BO1Persist_Flush(true);
}

void SV_BO1Persist_Init()
{
    if (s_initialized)
        return;
    s_persistEnabled = _Dvar_RegisterBool("bo1_persist_points", true, 0,
        "Task 18: remember player points across disconnect/rejoin (0 = pre-Task-18 behaviour, no store)");
    s_persistFile = _Dvar_RegisterString("bo1_persist_points_file", "bo1_points.dat", 0,
        "Task 18: points store file, relative to fs_homepath (never the game install)");
    s_persistNewPoints = _Dvar_RegisterInt("bo1_persist_new_points", 3200, 0, 1000000, 0,
        "Task 18: first-ever points for a late joiner with no record (0 = use the captured difficulty_init grant)");
    s_persistSaveMs = _Dvar_RegisterInt("bo1_persist_save_ms", 5000, 250, 600000, 0,
        "Task 18: periodic points-store flush interval in ms");

    Cmd_AddCommandInternal("bo1_persist_clear", SV_BO1Persist_Clear_f, &s_clearVar);
    Cmd_AddCommandInternal("bo1_persist_dump", SV_BO1Persist_Dump_f, &s_dumpVar);
    Cmd_AddCommandInternal("bo1_persist_save", SV_BO1Persist_Save_f, &s_saveVar);

    s_initialized = true;
    s_lastSaveMs = Sys_Milliseconds();
    if (SV_BO1Persist_Enabled())
        SV_BO1Persist_Load();
    else
        Com_Printf(16, "bo1_persist: disabled (bo1_persist_points 0); no points are collected or stored\n");
}

void SV_BO1Persist_Frame()
{
    if (!s_initialized || !SV_BO1Persist_Enabled() || !s_dirty)
        return;
    int interval = s_persistSaveMs ? s_persistSaveMs->current.integer : 5000;
    int now = Sys_Milliseconds();
    if (now - s_lastSaveMs >= interval)
        SV_BO1Persist_Flush(false);
}

bool SV_BO1Persist_ClientKey(int clientNum, char *out, int outSize)
{
    if (!out || outSize <= 0)
        return false;
    out[0] = 0;
    if (!s_initialized || clientNum < 0 || clientNum >= com_maxclients->current.integer)
        return false;
    client_t *cl = &svs.clients[clientNum];
    if (cl->header.state < CS_CONNECTED)
        return false;

    // Prefer a real server-side identity whenever one exists. In the no-Steam LAN
    // path these are all zero and the client's HWID userinfo is used.
    if (cl->steamID)
    {
        sprintf_s(out, outSize, "steam:%llu", cl->steamID);
        return true;
    }
    if (cl->xuid)
    {
        sprintf_s(out, outSize, "xuid:%llu", cl->xuid);
        return true;
    }
    if (cl->guid)
    {
        sprintf_s(out, outSize, "guid:%d", cl->guid);
        return true;
    }

    const char *hwid = Info_ValueForKey(cl->userinfo, "bo1_hwid");
    if (BO1Hwid_KeyValid(hwid))
    {
        sprintf_s(out, outSize, "%s", hwid);
        return true;
    }

    // Last resort (documented, spoofable/colliding): the cleaned display name.
    char name[BO1_PERSIST_KEY_MAX];
    const char *raw = Info_ValueForKey(cl->userinfo, "name");
    if (!raw || !*raw)
        raw = cl->name;
    sprintf_s(name, sizeof(name), "name:%s", raw ? raw : "UnnamedPlayer");
    return SV_BO1Persist_SafeKey(name, out, outSize);
}

void SV_BO1Persist_KeyLabel(const char *key, char *out, int outSize)
{
    if (!key || !*key)
    {
        if (out && outSize > 0)
            out[0] = 0;
        return;
    }
    // A computed HWID is "hwid:v1:<64 hex>"; show only the first 8 hex characters.
    if (strncmp(key, "hwid:v1:override:", 17) == 0)
    {
        sprintf_s(out, outSize, "hwid:override:%s", key + 17);
        return;
    }
    if (strncmp(key, "hwid:v1:", 8) == 0 && strlen(key) >= 16)
    {
        sprintf_s(out, outSize, "hwid:%.8s", key + 8);
        return;
    }
    sprintf_s(out, outSize, "%s", key);
}

void SV_BO1Persist_OnClientDrop(int clientNum)
{
    if (!s_initialized || !SV_BO1Persist_Enabled())
        return;
    char key[BO1_PERSIST_KEY_MAX];
    if (SV_BO1Persist_ClientKey(clientNum, key, sizeof(key)))
    {
        char label[160];
        SV_BO1Persist_KeyLabel(key, label, sizeof(label));
        int points = SV_BO1Persist_Get(key);
        Com_Printf(16, "bo1_persist: client %d left; record %s=%d\n",
            clientNum, label, points);
    }
    SV_BO1Persist_Flush(false);
}
