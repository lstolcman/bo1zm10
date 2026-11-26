// Task 18: Windows hardware identity (HWID) for persistent points.
//
// Sources, in order (see PLAN.md Task 18 and docs/task18-persist-points.md):
//   strong: SMBIOS Type 2 baseboard serial + Type 1 system UUID + system fixed disk
//           serial (IOCTL_STORAGE_QUERY_PROPERTY / STORAGE_DEVICE_DESCRIPTOR);
//   fallback: GetCurrentHwProfileW GUID -> MachineGuid -> volume serial ->
//           per-install local ID under fs_homepath.
// The normalized components are concatenated in a fixed order behind the
// "bo1hwid:v1:" domain tag and SHA-256 hashed with BCrypt. Only the digest is
// kept; the raw values never reach the log or the store.
//
// Everything is user mode and optional: a missing/blank/placeholder source is
// skipped and the chain continues. A failure never blocks startup or shows UAC.
// Forced-failure test dvars (all default 0):
//   bo1_hwid_disable_smbios, _disk, _hwprofile, _machineguid, _volume
// bo1_hwid_override replaces the computed key (needed when several local clients
// otherwise share this one PC's HWID). Logs show source, name and hash8 only.

#include "win_hwid.h"

#include <windows.h>
#include <sysinfoapi.h>
#include <winioctl.h>
#include <ntddstor.h>
#include <winreg.h>
#include <bcrypt.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <universal/com_files.h>
#include <universal/dvar.h>
#include <qcommon/common.h>

static const dvar_t *s_hwidOverride;
static const dvar_t *s_hwidDisableSmbios;
static const dvar_t *s_hwidDisableDisk;
static const dvar_t *s_hwidDisableHwProfile;
static const dvar_t *s_hwidDisableMachineGuid;
static const dvar_t *s_hwidDisableVolume;
static const dvar_t *s_hwidSource;
static const dvar_t *s_hwidHash8;

static char s_key[128];
static char s_source[32];
static char s_name[64];
static char s_hash8[9];
static char s_overrideUsed[64];
static bool s_computed;

static bool HWID_StartsWith(const char *s, const char *prefix)
{
    return strncmp(s, prefix, strlen(prefix)) == 0;
}

// Trim, collapse inner whitespace, uppercase (for firmware strings). Placeholder
// values become empty so the caller treats the source as absent.
static bool HWID_Placeholder(const char *s)
{
    static const char *const placeholders[] =
    {
        "TO BE FILLED BY O.E.M.",
        "TO BE FILLED BY OEM",
        "DEFAULT STRING",
        "NONE",
        "N/A",
        "NA",
        "NOT SPECIFIED",
        "NOT APPLICABLE",
        "SYSTEM SERIAL NUMBER",
        "UNKNOWN",
        "INVALID",
        "OEM",
        "0",
    };
    for (unsigned i = 0; i < sizeof(placeholders) / sizeof(placeholders[0]); ++i)
    {
        if (!_stricmp(s, placeholders[i]))
            return true;
    }
    return false;
}

static void HWID_Normalize(const char *in, char *out, int outSize)
{
    int n = 0;
    bool space = false;
    if (!in || !*in || outSize <= 1)
    {
        if (out && outSize > 0)
            out[0] = 0;
        return;
    }
    while (*in == ' ' || *in == '\t' || *in == '\r' || *in == '\n')
        ++in;
    for (; *in && n < outSize - 1; ++in)
    {
        unsigned char c = (unsigned char)*in;
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
        {
            space = n > 0;
            continue;
        }
        if (c < 0x20 || c > 0x7E)
            continue;
        if (space && n < outSize - 1)
        {
            out[n++] = ' ';
            space = false;
        }
        if (c >= 'a' && c <= 'z')
            c -= 'a' - 'A';
        out[n++] = (char)c;
    }
    while (n > 0 && out[n - 1] == ' ')
        --n;
    out[n] = 0;
    if (HWID_Placeholder(out))
        out[0] = 0;
}

static bool HWID_AllZeroOrFF(const unsigned char *data, int len)
{
    bool zero = true;
    bool ff = true;
    for (int i = 0; i < len; ++i)
    {
        if (data[i] != 0)
            zero = false;
        if (data[i] != 0xFF)
            ff = false;
    }
    return zero || ff;
}

static bool HWID_SHA256(const void *data, size_t len, unsigned char out[32])
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    PUCHAR object = NULL;
    DWORD objectLen = 0;
    DWORD cb = 0;
    bool ok = false;

    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0)))
        return false;
    if (!BCRYPT_SUCCESS(BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&objectLen, sizeof(objectLen), &cb, 0)))
        goto done;
    object = (PUCHAR)malloc(objectLen);
    if (!object)
        goto done;
    // Fresh handle per hash: BCRYPT_HASH_REUSABLE_FLAG is not supported on the Win7
    // research target (PLAN.md Task 18), so do not rely on it.
    if (!BCRYPT_SUCCESS(BCryptCreateHash(alg, &hash, object, objectLen, NULL, 0, 0)))
        goto done;
    if (!BCRYPT_SUCCESS(BCryptHashData(hash, (PUCHAR)data, (ULONG)len, 0)))
        goto done;
    if (!BCRYPT_SUCCESS(BCryptFinishHash(hash, out, 32, 0)))
        goto done;
    ok = true;

done:
    if (hash)
        BCryptDestroyHash(hash);
    if (object)
        free(object);
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

// Never fail: if BCrypt is unavailable use FNV-1a 64 (stable, weaker; logged as
// source=... name=fnv). This path is not expected on Win10/11.
static void HWID_Hash(const void *data, size_t len, unsigned char out[32], bool *sha256)
{
    *sha256 = HWID_SHA256(data, len, out);
    if (*sha256)
        return;
    unsigned __int64 h = 1469598103934665603ULL;
    const unsigned char *p = (const unsigned char *)data;
    for (size_t i = 0; i < len; ++i)
    {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    memset(out, 0, 32);
    memcpy(out, &h, 8);
}

static void HWID_Hex(const unsigned char *data, int len, char *out)
{
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < len; ++i)
    {
        out[i * 2] = hex[data[i] >> 4];
        out[i * 2 + 1] = hex[data[i] & 15];
    }
    out[len * 2] = 0;
}

static bool HWID_SmbiosString(const unsigned char *start, const unsigned char *end, int index, char *out, int outSize)
{
    const unsigned char *p = start;
    int i = 1;
    if (index <= 0)
        return false;
    while (p < end)
    {
        const unsigned char *e = p;
        while (e < end && *e)
            ++e;
        if (i == index)
        {
            int n = (int)(e - p);
            if (n > outSize - 1)
                n = outSize - 1;
            memcpy(out, p, n);
            out[n] = 0;
            return true;
        }
        if (e >= end)
            break;
        p = e + 1;
        if (p < end && *p == 0)
            break; // empty string terminates the set
        ++i;
    }
    out[0] = 0;
    return false;
}

static void HWID_ParseSmbios(char *board, int boardSize, char *uuid, int uuidSize)
{
    board[0] = 0;
    uuid[0] = 0;

    DWORD size = GetSystemFirmwareTable('RSMB', 0, NULL, 0);
    if (!size)
    {
        Com_Printf(16, "bo1_hwid: source smbios skipped (GetSystemFirmwareTable size, err=%lu)\n", GetLastError());
        return;
    }
    unsigned char *buf = (unsigned char *)malloc(size);
    if (!buf)
        return;
    DWORD got = GetSystemFirmwareTable('RSMB', 0, buf, size);
    if (got < 8)
    {
        Com_Printf(16, "bo1_hwid: source smbios skipped (short table %lu)\n", got);
        free(buf);
        return;
    }
    DWORD rawLen = *(DWORD *)(buf + 4);
    DWORD tableLen = rawLen;
    if (tableLen > got - 8)
        tableLen = got - 8;
    if (!tableLen)
    {
        free(buf);
        return;
    }
    const unsigned char *table = buf + 8;
    const unsigned char *end = table + tableLen;
    const unsigned char *p = table;

    while (p + 4 <= end)
    {
        unsigned char type = p[0];
        unsigned char len = p[1];
        if (len < 4 || p + len > end)
            break;

        const unsigned char *strings = p + len;
        const unsigned char *q = strings;
        while (q + 1 < end && !(q[0] == 0 && q[1] == 0))
            ++q;
        bool stringsEnded = q + 1 < end;

        if (type == 1 && len >= 0x19 && !uuid[0])
        {
            if (!HWID_AllZeroOrFF(p + 8, 16))
            {
                char raw[33];
                HWID_Hex(p + 8, 16, raw);
                HWID_Normalize(raw, uuid, uuidSize);
            }
        }
        else if (type == 2 && len >= 0x08 && !board[0])
        {
            char raw[64];
            raw[0] = 0;
            if (HWID_SmbiosString(strings, q, p[7], raw, sizeof(raw)))
                HWID_Normalize(raw, board, boardSize);
        }

        if (type == 0x7F || !stringsEnded)
            break;
        p = q + 2;
    }
    free(buf);
}

static bool HWID_SystemDiskSerial(char *out, int outSize)
{
    out[0] = 0;
    char winDir[MAX_PATH];
    if (!GetWindowsDirectoryA(winDir, sizeof(winDir)))
        winDir[0] = 'C';
    char root = winDir[0];
    if (root < 'A' || root > 'Z')
        root = 'C';

    int disk = 0;
    char volume[16];
    sprintf_s(volume, sizeof(volume), "\\\\.\\%c:", root);
    HANDLE h = CreateFileA(volume, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        VOLUME_DISK_EXTENTS extents;
        memset(&extents, 0, sizeof(extents));
        DWORD bytes = 0;
        if (DeviceIoControl(h, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, NULL, 0,
            &extents, sizeof(extents), &bytes, NULL)
            && bytes >= sizeof(VOLUME_DISK_EXTENTS) && extents.NumberOfDiskExtents >= 1)
        {
            disk = (int)extents.Extents[0].DiskNumber;
        }
        CloseHandle(h);
    }

    for (int attempt = 0; attempt < 2; ++attempt)
    {
        char path[32];
        sprintf_s(path, sizeof(path), "\\\\.\\PhysicalDrive%d", disk);
        h = CreateFileA(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return false;

        STORAGE_PROPERTY_QUERY query;
        memset(&query, 0, sizeof(query));
        query.PropertyId = StorageDeviceProperty;
        query.QueryType = PropertyStandardQuery;
        unsigned char buf[1024];
        memset(buf, 0, sizeof(buf));
        DWORD bytes = 0;
        bool ok = DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query),
            buf, sizeof(buf), &bytes, NULL) != 0;
        CloseHandle(h);
        if (ok && bytes >= sizeof(STORAGE_DEVICE_DESCRIPTOR))
        {
            const STORAGE_DEVICE_DESCRIPTOR *d = (const STORAGE_DEVICE_DESCRIPTOR *)buf;
            if (d->Size >= sizeof(STORAGE_DEVICE_DESCRIPTOR) && d->Size <= bytes
                && d->SerialNumberOffset > 0 && d->SerialNumberOffset < d->Size)
            {
                const char *serial = (const char *)buf + d->SerialNumberOffset;
                size_t max = d->Size - d->SerialNumberOffset;
                size_t n = 0;
                while (n < max && serial[n])
                    ++n;
                if (n > 0 && n < max)
                {
                    char raw[128];
                    if (n > sizeof(raw) - 1)
                        n = sizeof(raw) - 1;
                    memcpy(raw, serial, n);
                    raw[n] = 0;
                    HWID_Normalize(raw, out, outSize);
                    if (out[0])
                        return true;
                }
            }
        }
        if (disk == 0)
            break;
        disk = 0; // the volume lookup may be blocked; PhysicalDrive0 is the documented fallback
    }
    return false;
}

static bool HWID_HwProfileGuid(char *out, int outSize)
{
    HW_PROFILE_INFOW info;
    memset(&info, 0, sizeof(info));
    if (!GetCurrentHwProfileW(&info))
        return false;
    char guid[64];
    int n = WideCharToMultiByte(CP_ACP, 0, info.szHwProfileGuid, -1, guid, sizeof(guid) - 1, NULL, NULL);
    if (n <= 0)
        return false;
    guid[n] = 0;
    HWID_Normalize(guid, out, outSize);
    return out[0] != 0;
}

static bool HWID_MachineGuid(char *out, int outSize)
{
    char buf[128];
    DWORD size = sizeof(buf);
    memset(buf, 0, sizeof(buf));
    LONG r = RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography",
        L"MachineGuid", RRF_RT_REG_SZ, NULL, buf, &size);
    if (r != ERROR_SUCCESS)
        return false;
    buf[sizeof(buf) - 1] = 0;
    HWID_Normalize(buf, out, outSize);
    return out[0] != 0;
}

static bool HWID_VolumeSerial(char *out, int outSize)
{
    char winDir[MAX_PATH];
    if (!GetWindowsDirectoryA(winDir, sizeof(winDir)) || strlen(winDir) < 3)
        return false;
    char root[4] = { winDir[0], ':', '\\', 0 };
    DWORD serial = 0;
    if (!GetVolumeInformationA(root, NULL, 0, &serial, NULL, NULL, NULL, 0))
        return false;
    sprintf_s(out, outSize, "VOLUME-%08X", serial);
    return true;
}

static bool HWID_ReadLineFile(const char *path, char *out, int outSize)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD got = 0;
    char buf[128];
    memset(buf, 0, sizeof(buf));
    bool ok = ReadFile(h, buf, sizeof(buf) - 1, &got, NULL) != 0 && got > 0;
    CloseHandle(h);
    if (!ok)
        return false;
    buf[got] = 0;
    if (got >= 2 && buf[0] == 0xEF && buf[1] == 0xBB)
        memmove(buf, buf + 2, got - 1); // tolerate a BOM
    int n = 0;
    while (buf[n] && buf[n] != '\r' && buf[n] != '\n' && n < outSize - 1)
    {
        out[n] = buf[n];
        ++n;
    }
    out[n] = 0;
    return n > 0;
}

static bool HWID_LocalId(char *out, int outSize)
{
    const char *home = fs_homepath ? fs_homepath->current.string : NULL;
    if (!home || !*home)
        return false;

    char path[520];
    sprintf_s(path, sizeof(path), "%s\\bo1_hwid_local.dat", home);

    char existing[64];
    if (HWID_ReadLineFile(path, existing, sizeof(existing)))
    {
        bool hex = strlen(existing) == 32;
        for (int i = 0; hex && i < 32; ++i)
        {
            char c = existing[i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
                hex = false;
        }
        if (hex)
        {
            HWID_Normalize(existing, out, outSize);
            return out[0] != 0;
        }
        Com_Printf(16, "bo1_hwid: local id file has an invalid value; regenerating\n");
    }

    unsigned char random[16];
    memset(random, 0, sizeof(random));
    if (!BCRYPT_SUCCESS(BCryptGenRandom(NULL, random, sizeof(random), BCRYPT_USE_SYSTEM_PREFERRED_RNG)))
        return false;
    char hex[33];
    HWID_Hex(random, sizeof(random), hex);

    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        DWORD written = 0;
        WriteFile(h, hex, 32, &written, NULL);
        FlushFileBuffers(h);
        CloseHandle(h);
    }
    else
    {
        Com_Printf(16, "bo1_hwid: could not write %s (err=%lu); the local id will change on restart\n", path, GetLastError());
    }
    HWID_Normalize(hex, out, outSize);
    return out[0] != 0;
}

static void HWID_SanitizeOverride(const char *in, char *out, int outSize)
{
    int n = 0;
    if (!in || !*in || outSize <= 1)
    {
        out[0] = 0;
        return;
    }
    while (*in && n < outSize - 1 && n < 48)
    {
        char c = *in++;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
            || c == '_' || c == '-' || c == '.')
            out[n++] = c;
    }
    out[n] = 0;
}

static void HWID_Compute()
{
    s_key[0] = 0;
    s_source[0] = 0;
    s_name[0] = 0;
    s_hash8[0] = 0;
    s_overrideUsed[0] = 0;
    s_computed = true;

    const char *override = s_hwidOverride ? s_hwidOverride->current.string : "";
    if (override && *override)
    {
        char clean[64];
        HWID_SanitizeOverride(override, clean, sizeof(clean));
        if (clean[0])
        {
            sprintf_s(s_key, sizeof(s_key), "hwid:v1:override:%s", clean);
            strcpy_s(s_source, sizeof(s_source), "override");
            strcpy_s(s_name, sizeof(s_name), clean);
            strcpy_s(s_overrideUsed, sizeof(s_overrideUsed), override);
            unsigned char digest[32];
            bool sha = false;
            HWID_Hash(s_key, strlen(s_key), digest, &sha);
            char hex[65];
            HWID_Hex(digest, 32, hex);
            memcpy(s_hash8, hex, 8);
            s_hash8[8] = 0;
            Com_Printf(16, "bo1_hwid: source=%s name=%s hash8=%s\n", s_source, s_name, s_hash8);
            if (s_hwidSource)
                Dvar_SetString((dvar_s *)s_hwidSource, s_source);
            if (s_hwidHash8)
                Dvar_SetString((dvar_s *)s_hwidHash8, s_hash8);
            return;
        }
        Com_Printf(16, "bo1_hwid: bo1_hwid_override had no usable characters; using the computed identity\n");
    }

    char board[96];
    char uuid[64];
    char disk[128];
    board[0] = uuid[0] = disk[0] = 0;

    if (!s_hwidDisableSmbios || !s_hwidDisableSmbios->current.enabled)
        HWID_ParseSmbios(board, sizeof(board), uuid, sizeof(uuid));
    else
        Com_Printf(16, "bo1_hwid: source smbios disabled by dvar\n");

    if (!s_hwidDisableDisk || !s_hwidDisableDisk->current.enabled)
    {
        if (!HWID_SystemDiskSerial(disk, sizeof(disk)))
            Com_Printf(16, "bo1_hwid: source disk skipped (no fixed-disk serial or access denied)\n");
    }
    else
    {
        Com_Printf(16, "bo1_hwid: source disk disabled by dvar\n");
    }

    // The strong input keeps a fixed order and a domain/version tag so a later
    // change of components cannot silently collide with an old record.
    char input[512];
    if (board[0] || uuid[0] || disk[0])
    {
        int n = sprintf_s(input, sizeof(input), "bo1hwid:v1");
        if (board[0])
            n += sprintf_s(input + n, sizeof(input) - n, "|smbios.board=%s", board);
        if (uuid[0])
            n += sprintf_s(input + n, sizeof(input) - n, "|smbios.uuid=%s", uuid);
        if (disk[0])
            n += sprintf_s(input + n, sizeof(input) - n, "|disk.serial=%s", disk);

        if (board[0] && disk[0])
            strcpy_s(s_name, sizeof(s_name), "smbios+disk");
        else if (board[0])
            strcpy_s(s_name, sizeof(s_name), "smbios.board");
        else if (uuid[0])
            strcpy_s(s_name, sizeof(s_name), "smbios.uuid");
        else
            strcpy_s(s_name, sizeof(s_name), "disk");
        strcpy_s(s_source, sizeof(s_source), "computed");
    }
    else
    {
        char fallback[160];
        fallback[0] = 0;
        const char *fallbackName = NULL;
        if ((!s_hwidDisableHwProfile || !s_hwidDisableHwProfile->current.enabled)
            && HWID_HwProfileGuid(fallback, sizeof(fallback)))
        {
            fallbackName = "hwprofile";
        }
        else if ((!s_hwidDisableMachineGuid || !s_hwidDisableMachineGuid->current.enabled)
            && HWID_MachineGuid(fallback, sizeof(fallback)))
        {
            fallbackName = "machineguid";
        }
        else if ((!s_hwidDisableVolume || !s_hwidDisableVolume->current.enabled)
            && HWID_VolumeSerial(fallback, sizeof(fallback)))
        {
            fallbackName = "volume";
        }
        else if (HWID_LocalId(fallback, sizeof(fallback)))
        {
            fallbackName = "local";
        }

        if (fallbackName)
        {
            sprintf_s(input, sizeof(input), "bo1hwid:v1|fallback.%s=%s", fallbackName, fallback);
            strcpy_s(s_name, sizeof(s_name), fallbackName);
            strcpy_s(s_source, sizeof(s_source), "fallback");
        }
        else
        {
            // Every source failed (or fs is not up yet): still produce a stable,
            // documented key instead of failing startup.
            strcpy_s(input, sizeof(input), "bo1hwid:v1|fallback.none");
            strcpy_s(s_name, sizeof(s_name), "none");
            strcpy_s(s_source, sizeof(s_source), "fallback");
        }
    }

    unsigned char digest[32];
    bool sha = false;
    HWID_Hash(input, strlen(input), digest, &sha);
    char hex[65];
    HWID_Hex(digest, 32, hex);
    sprintf_s(s_key, sizeof(s_key), "hwid:v1:%s", hex);
    memcpy(s_hash8, hex, 8);
    s_hash8[8] = 0;
    if (!sha)
        Com_Printf(16, "bo1_hwid: SHA-256 unavailable; using the FNV-1a fallback\n");

    Com_Printf(16, "bo1_hwid: source=%s name=%s hash8=%s\n", s_source, s_name, s_hash8);
    if (s_hwidSource)
        Dvar_SetString((dvar_s *)s_hwidSource, s_source);
    if (s_hwidHash8)
        Dvar_SetString((dvar_s *)s_hwidHash8, s_hash8);
}

void BO1Hwid_Init()
{
    if (s_hwidOverride)
        return;
    s_hwidOverride = _Dvar_RegisterString("bo1_hwid_override", "", 0,
        "Task 18: use this identity instead of the computed HWID (required for several local test clients)");
    s_hwidDisableSmbios = _Dvar_RegisterBool("bo1_hwid_disable_smbios", false, 0,
        "Task 18 test: skip the SMBIOS board serial / system UUID source");
    s_hwidDisableDisk = _Dvar_RegisterBool("bo1_hwid_disable_disk", false, 0,
        "Task 18 test: skip the system fixed-disk serial source");
    s_hwidDisableHwProfile = _Dvar_RegisterBool("bo1_hwid_disable_hwprofile", false, 0,
        "Task 18 test: skip the GetCurrentHwProfileW fallback");
    s_hwidDisableMachineGuid = _Dvar_RegisterBool("bo1_hwid_disable_machineguid", false, 0,
        "Task 18 test: skip the MachineGuid fallback");
    s_hwidDisableVolume = _Dvar_RegisterBool("bo1_hwid_disable_volume", false, 0,
        "Task 18 test: skip the volume-serial fallback");
    s_hwidSource = _Dvar_RegisterString("bo1_hwid_source", "", 0,
        "Task 18: which source produced the current HWID (computed/fallback/override)");
    s_hwidHash8 = _Dvar_RegisterString("bo1_hwid_hash8", "", 0,
        "Task 18: first 8 hex characters of the current HWID digest");
}

const char *BO1Hwid_GetClientKey()
{
    if (!s_computed)
    {
        HWID_Compute();
    }
    else
    {
        const char *override = s_hwidOverride ? s_hwidOverride->current.string : "";
        if (strcmp(override, s_overrideUsed) != 0)
            HWID_Compute();
    }
    return s_key;
}

void BO1Hwid_PrintIdentity()
{
    const char *key = BO1Hwid_GetClientKey();
    if (!key || !*key)
    {
        Com_Printf(16, "bo1_hwid: no identity (source=%s)\n", s_source);
        return;
    }
    Com_Printf(16, "bo1_hwid: identity source=%s name=%s hash8=%s\n", s_source, s_name, s_hash8);
}

bool BO1Hwid_KeyValid(const char *key)
{
    if (!key || !*key)
        return false;
    size_t len = strlen(key);
    if (len < 7 || len > 96)
        return false;
    if (strncmp(key, "hwid:", 5) != 0)
        return false;
    for (size_t i = 0; i < len; ++i)
    {
        char c = key[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
            || c == ':' || c == '_' || c == '-' || c == '.'))
            return false;
    }
    return true;
}
