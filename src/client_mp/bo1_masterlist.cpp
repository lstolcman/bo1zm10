// Issue #21, subtask 4: fetch, parse, merge and print the shared master list.
//
// The master protocol is the classic UDP OOB protocol (ET:Legacy / CoDUO:MP
// style). A refresh resolves each non-empty bo1_master1..4 (hostname or IPv4
// with an optional :port, default 20900) and sends this from the local client
// network socket:
//
//   getservers 1044
//
// The master answers with one or more OOB packets, each starting with 4 bytes
// 0xFF followed by:
//
//   getserversResponse\n
//   (\ + 4 IPv4 octets + 2-byte big-endian port)*   [\EOT\0\0\0]
//
// Only the final packet carries \EOT. An empty list is the header followed by
// \EOT\0\0\0. The packets are raw binary, so the parser works on the data
// buffer and its length, not on a NUL-terminated string. Valid addresses are
// merged in master order, de-duplicated by IP:port and capped at the stock
// 20000-entry array. If no configured master answers, the previous
// cls.unrankedServers list is kept and an error is reported; if at least one
// master answers, its rows are installed.
//
// The entries are address-only (blank metadata, ping -1, dirty 1); the stock
// "needs a query" mark then lets LAN_UpdateDirtyPings / UI_BuildServerDisplayList
// send the normal UDP getinfo and fill the real ping.
//
// Issue #33 adds a client-side verifier on top of that: after a fetch installs
// the rows, the first 128 get a standard UDP getinfo. A valid infoResponse
// replaces the metadata with the game server's answer and fills the real ping.
// A row that does not answer after one retry is marked ping -2 and hidden by
// the browser unless bo1_master_show_offline is set. Nothing is reported back
// to the master.

#include "bo1_masterlist.h"

#include <qcommon/cmd.h>
#include <qcommon/com_clients.h>
#include <qcommon/common.h>
#include <qcommon/net_chan_mp.h>
#include <universal/q_shared.h>
#include <win32/win_shared.h>

#include "cl_main_mp.h"
#include "cl_main_pc_mp.h"
#include "cl_ui_pc_mp.h"

#include <stdlib.h>
#include <string.h>

#define BO1_MASTERLIST_MAX_MASTERS 4
#define BO1_MASTERLIST_DEFAULT_PORT 20900
#define BO1_MASTERLIST_CONFIG_LEN 256
#define BO1_MASTERLIST_ATTEMPT_TIMEOUT_MS 2000
#define BO1_MASTERLIST_MAX_ATTEMPTS 2
#define BO1_MASTERLIST_ERROR_LEN 256
// Issue #33 verification budget. Only the first 128 rows are checked; a
// response is expected within 750 ms and one retry is sent, then the row is
// marked failed (ping -2) and hidden by the browser.
#define BO1_MASTERLIST_VERIFY_MAX 128
#define BO1_MASTERLIST_VERIFY_TIMEOUT_MS 750
#define BO1_MASTERLIST_VERIFY_BATCH 4
#define BO1_MASTERLIST_VERIFY_PROTOCOL 1044

typedef struct bo1MasterSlot_s
{
    char config[BO1_MASTERLIST_CONFIG_LEN];
    netadr_t adr;
    bool resolved;
    bool done;
    bool answered;
    bool gotEot;
    int attempts;
    int packets;
    int entries;
    unsigned int sentTime;
    unsigned int nextActionTime;
} bo1MasterSlot;

typedef struct bo1MasterJob_s
{
    bool active;
    bool testMode;
    int slotCount;
    int completed;
    int answered;
    int failed;
    int mergedCount;
    bool capWarned;
    bo1MasterSlot slots[BO1_MASTERLIST_MAX_MASTERS];
    serverInfo_t *merged; // ARRAY_COUNT(cls.unrankedServers) entries
    char lastError[BO1_MASTERLIST_ERROR_LEN];
} bo1MasterJob;

static bo1MasterJob s_job;
static bool s_initialized;
static cmd_function_s s_masterTestCommand;
static cmd_function_s s_serverListCommand;

typedef struct bo1MasterVerify_s
{
    bool pending; // request sent, response not settled
    int row;      // index into cls.unrankedServers
    int attempts; // 1 = first request, 2 = retry
    unsigned int sentTime;
    unsigned int challenge;
} bo1MasterVerify;

static bo1MasterVerify s_verify[BO1_MASTERLIST_VERIFY_MAX];
static int s_verifyCount;
static int s_verifyNext;
static bool s_verifyOpen;
static unsigned int s_verifyChallenge;
static int s_masterRevision;

static void __cdecl BO1_MasterListTest_f();
static void __cdecl BO1_ServerList_f();
static void BO1_MasterList_Finish(void);

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

static const char *BO1_MasterList_Dvar(int index)
{
    return va("bo1_master%d", index + 1);
}

// Parse bo1_masterN: "host", "host:port", or IPv4 with optional :port. The
// default port is 20900. IPv4 only (the engine's netadr_t path is IPv4).
static bool BO1_MasterList_ParseMaster(const char *value, netadr_t *out)
{
    char raw[BO1_MASTERLIST_CONFIG_LEN];
    char host[BO1_MASTERLIST_CONFIG_LEN];
    char target[BO1_MASTERLIST_CONFIG_LEN + 32];
    const char *start;
    const char *end;
    const char *colon;
    const char *p;
    int len;
    int hostLen;
    int port = BO1_MASTERLIST_DEFAULT_PORT;
    netadr_t adr;

    if (!value)
        return false;

    start = value;
    while (*start == ' ' || *start == '\t')
        ++start;
    end = start + strlen(start);
    while (end > start && (end[-1] == ' ' || end[-1] == '\t'))
        --end;
    len = (int)(end - start);
    if (len <= 0 || len >= (int)sizeof(raw))
        return false;
    memcpy(raw, start, (size_t)len);
    raw[len] = 0;

    if (strstr(raw, "://") || strchr(raw, '/'))
        return false;

    colon = strchr(raw, ':');
    if (colon)
    {
        int portValue = 0;
        int digits = 0;

        if (strchr(colon + 1, ':'))
            return false; // IPv6 is not supported
        for (p = colon + 1; *p; ++p)
        {
            if (*p < '0' || *p > '9')
                return false;
            portValue = portValue * 10 + (*p - '0');
            if (++digits > 5 || portValue > 65535)
                return false;
        }
        if (digits == 0 || portValue < 1)
            return false;
        port = portValue;
        hostLen = (int)(colon - raw);
    }
    else
    {
        hostLen = len;
    }

    if (hostLen <= 0 || hostLen >= (int)sizeof(host))
        return false;
    memcpy(host, raw, (size_t)hostLen);
    host[hostLen] = 0;
    if (!I_stricmp(host, "localhost"))
        strcpy(host, "127.0.0.1");

    Com_sprintf(target, sizeof(target), "%s:%d", host, port);
    memset(&adr, 0, sizeof(adr));
    if (!NET_StringToAdr(target, &adr))
        return false;
    if (adr.type != NA_IP)
        return false;
    if (adr.ip[0] == 0 && adr.ip[1] == 0 && adr.ip[2] == 0 && adr.ip[3] == 0)
        return false;
    *out = adr;
    return true;
}

static bool BO1_MasterList_HasAddress(const netadr_t *adr)
{
    int i;

    for (i = 0; i < s_job.mergedCount; ++i)
    {
        if (NET_CompareAdr(s_job.merged[i].adr, *adr))
            return true;
    }
    return false;
}

// Fill one address-only stock serverInfo_t. The getinfo verifier fills the
// metadata, password flag, client counts and ping after the row is installed.
static void BO1_MasterList_FillServer(serverInfo_t *server, netadr_t adr)
{
    memset(server, 0, sizeof(*server));
    server->adr = adr;

    server->clients = 0;
    server->maxClients = 0;
    server->bPassword = 0;

    // Not queried yet. The verifier sends getinfo and updates the row; a row
    // that does not answer is marked ping -2 later.
    server->ping = -1;
    server->dirty = 1;
    server->gotInfo = 0;
    server->pingedTime = 0;
    server->netType = 0;
    server->minPing = 0;
    server->maxPing = 0;
    server->licensetype = 0;
    server->region = 0;
    server->bdUserID = 0;
    server->city[0] = 0;
    server->countrycode[0] = 0;
    server->hostName[0] = 0;
    server->mapName[0] = 0;
    server->gameType[0] = 0;
}

static int BO1_MasterList_FindSlot(netadr_t from)
{
    int i;

    for (i = 0; i < s_job.slotCount; ++i)
    {
        const bo1MasterSlot *slot = &s_job.slots[i];

        if (slot->resolved && !slot->done && NET_CompareAdr(slot->adr, from))
            return i;
    }
    return -1;
}

static bool BO1_MasterList_SendQuery(int slotIndex)
{
    bo1MasterSlot *slot = &s_job.slots[slotIndex];

    if (!NET_OutOfBandPrint(Com_LocalClient_GetNetworkID(0), slot->adr, "getservers 1044"))
    {
        Com_PrintWarning(13, "bo1_master: could not send getservers to %s\n",
                         NET_AdrToString(slot->adr));
        return false;
    }
    if (s_job.testMode)
        Com_Printf(0, "bo1_master_test: getservers 1044 -> %s\n", NET_AdrToString(slot->adr));
    return true;
}

// ---------------------------------------------------------------------------
// Issue #33: getinfo verification of the installed master rows.
//
// Only the first 128 rows are queried. Each row gets one request and one retry
// 750 ms later; a row that still has no valid reply is marked ping -2.
// ui_server.cpp hides -2 rows unless bo1_master_show_offline is set.
// ---------------------------------------------------------------------------

static void BO1_MasterList_SendVerify(int slot, unsigned int now)
{
    bo1MasterVerify *verify = &s_verify[slot];
    serverInfo_t *server = &cls.unrankedServers[verify->row];

    ++s_verifyChallenge;
    if (s_verifyChallenge == 0)
        ++s_verifyChallenge;
    verify->challenge = s_verifyChallenge;
    verify->pending = true;
    verify->sentTime = now;
    ++verify->attempts;

    if (!NET_OutOfBandPrint(Com_LocalClient_GetNetworkID(0), server->adr,
                            va("getinfo %u", verify->challenge)))
    {
        Com_DPrintf(16, "bo1_master: could not queue getinfo to %s\n", NET_AdrToString(server->adr));
    }
}

static void BO1_MasterList_VerifyReset(void)
{
    int count = cls.numunrankedservers;
    int i;

    if (count > BO1_MASTERLIST_VERIFY_MAX)
        count = BO1_MASTERLIST_VERIFY_MAX;

    memset(s_verify, 0, sizeof(s_verify));
    s_verifyCount = count;
    s_verifyNext = 0;
    s_verifyOpen = count > 0;
    for (i = 0; i < count; ++i)
        s_verify[i].row = i;
    ++s_masterRevision;
}

void BO1_MasterList_VerifyFrame(void)
{
    static unsigned int s_lastFrameMs;
    static bool s_frameSeen;
    unsigned int now;
    int i;
    int sent = 0;
    int pending = 0;

    // Both CL_Frame and the open server browser call this; run the state
    // machines only once per frame/millisecond.
    now = Sys_Milliseconds();
    if (s_frameSeen && now == s_lastFrameMs)
        return;
    s_frameSeen = true;
    s_lastFrameMs = now;

    BO1_MasterList_Frame();

    if (!s_verifyOpen)
        return;

    // Timeouts and retries. The same four-packet budget as new requests keeps
    // a long frame from flushing every retry at once.
    for (i = 0; i < s_verifyCount; ++i)
    {
        bo1MasterVerify *verify = &s_verify[i];
        serverInfo_t *server;

        if (!verify->pending || (int)(now - verify->sentTime) < BO1_MASTERLIST_VERIFY_TIMEOUT_MS)
            continue;

        if (verify->attempts < 2)
        {
            if (sent < BO1_MASTERLIST_VERIFY_BATCH)
            {
                BO1_MasterList_SendVerify(i, now);
                ++sent;
            }
            continue;
        }

        verify->pending = false;
        server = &cls.unrankedServers[verify->row];
        server->ping = -2; // distinct from -1 ("not queried"); hidden by the browser
        server->dirty = 0;
        server->gotInfo = 0;
        ++s_masterRevision;
        Com_DPrintf(16, "bo1_master: %s did not answer getinfo, hiding it\n",
                    NET_AdrToString(server->adr));
    }

    while (s_verifyNext < s_verifyCount && sent < BO1_MASTERLIST_VERIFY_BATCH)
    {
        BO1_MasterList_SendVerify(s_verifyNext, now);
        ++s_verifyNext;
        ++sent;
    }

    for (i = 0; i < s_verifyCount; ++i)
    {
        if (s_verify[i].pending)
        {
            pending = 1;
            break;
        }
    }
    if (s_verifyNext >= s_verifyCount && !pending)
    {
        s_verifyOpen = false;
        Com_DPrintf(16, "bo1_master: getinfo verification finished (%d row(s))\n", s_verifyCount);
    }
}

// Called from CL_ConnectionlessPacket after the OOB header and string line
// were read. Returns true when the packet belongs to an active verification.
bool BO1_MasterList_HandleInfoResponse(netadr_t from, const char *line)
{
    const char *p;
    unsigned int challenge = 0;
    int digits = 0;
    int i;
    bo1MasterVerify *verify = NULL;
    serverInfo_t *server;
    const char *value;
    int protocol;
    int ping;
    int maxClients;

    if (!line || I_strnicmp(line, "infoResponse ", 13))
        return false;

    p = line + 13;
    while (*p >= '0' && *p <= '9' && digits < 10)
    {
        challenge = challenge * 10 + (unsigned int)(*p - '0');
        ++p;
        ++digits;
    }
    if (digits == 0 || *p != ' ')
        return false;
    while (*p == ' ')
        ++p;

    for (i = 0; i < s_verifyCount; ++i)
    {
        if (s_verify[i].pending && s_verify[i].challenge == challenge
            && NET_CompareAdr(cls.unrankedServers[s_verify[i].row].adr, from))
        {
            verify = &s_verify[i];
            break;
        }
    }
    if (!verify)
        return false;

    protocol = atoi(Info_ValueForKey((char *)p, "protocol"));
    if (protocol != BO1_MASTERLIST_VERIFY_PROTOCOL)
    {
        // Consume it (the challenge is ours) but keep the entry pending so the
        // normal timeout/retry path runs.
        Com_DPrintf(16, "bo1_master: %s answered with protocol %d, ignoring\n",
                    NET_AdrToString(from), protocol);
        return true;
    }

    ping = (int)(Sys_Milliseconds() - verify->sentTime);
    if (ping <= 0)
        ping = 1;
    if (ping > 32767)
        ping = 32767;

    server = &cls.unrankedServers[verify->row];
    CL_SetServerInfo(server, (char *)p, (__int16)ping);

    value = Info_ValueForKey((char *)p, "hostname");
    if (value[0])
        I_strncpyz(server->hostName, value, sizeof(server->hostName));
    value = Info_ValueForKey((char *)p, "mapname");
    if (value[0])
        I_strncpyz(server->mapName, value, sizeof(server->mapName));
    value = Info_ValueForKey((char *)p, "gametype");
    if (value[0])
        I_strncpyz(server->gameType, value, sizeof(server->gameType));

    maxClients = atoi(Info_ValueForKey((char *)p, "sv_maxclients"));
    if (maxClients < 1)
        maxClients = 1;
    if (maxClients > 255)
        maxClients = 255;
    server->maxClients = (unsigned __int8)maxClients;
    if (server->clients > server->maxClients)
        server->clients = server->maxClients;

    server->dirty = 0;
    server->pingedTime = 0;
    ++s_masterRevision;

    verify->pending = false;
    Com_DPrintf(16, "bo1_master: %s verified '%s' '%s' '%s' %d/%d, %d ms\n",
                NET_AdrToString(server->adr), server->hostName, server->mapName,
                server->gameType, server->clients, server->maxClients, ping);
    return true;
}

int BO1_MasterList_Revision(void)
{
    return s_masterRevision;
}

static void BO1_MasterList_FreeJob(void)
{
    free(s_job.merged);
    s_job.merged = NULL;
    s_job.active = false;
    s_job.testMode = false;
    s_job.slotCount = 0;
    s_job.completed = 0;
    s_job.answered = 0;
    s_job.failed = 0;
    s_job.mergedCount = 0;
    s_job.capWarned = false;
    memset(s_job.slots, 0, sizeof(s_job.slots));
}

static void BO1_MasterList_Finish(void)
{
    int i;
    bool testMode = s_job.testMode;

    if (s_job.answered == 0)
    {
        if (!s_job.lastError[0])
            Com_sprintf(s_job.lastError, sizeof(s_job.lastError), "no master answered");
        if (testMode)
            Com_Printf(0, "bo1_master_test: refresh failed (%s), keeping the previous list (%d servers)\n",
                       s_job.lastError, cls.numunrankedservers);
        else
            Com_Printf(0, "bo1_master: refresh failed (%s), keeping the previous list (%d servers)\n",
                       s_job.lastError, cls.numunrankedservers);
        BO1_MasterList_FreeJob();
        return;
    }

    if (s_job.failed > 0)
        Com_PrintWarning(13, "bo1_master: %d master(s) did not answer\n", s_job.failed);

    // Install the merged rows. At least one master answered, so the answered
    // rows replace the previous source-0 list (an answered empty list clears it).
    if (s_job.mergedCount > 0)
        memcpy(cls.unrankedServers, s_job.merged, (size_t)s_job.mergedCount * sizeof(serverInfo_t));
    cls.numunrankedservers = s_job.mergedCount;

    // Stock "needs a query" state: dirty rows with ping -1 are what
    // CL_UpdateDirtyPings refreshes over UDP.
    LAN_MarkServerDirty(0, -1, 1);
    LAN_ResetPings(0);

    // Issue #33: start the bounded getinfo verification of the new rows.
    BO1_MasterList_VerifyReset();

    if (testMode)
        Com_Printf(0, "bo1_master_test: done, %d unique servers from %d of %d master(s)\n",
                   s_job.mergedCount, s_job.answered, s_job.slotCount);
    else
        Com_Printf(0, "bo1_master: %d servers from %d of %d master(s)\n",
                   s_job.mergedCount, s_job.answered, s_job.slotCount);

    s_job.lastError[0] = 0;
    BO1_MasterList_FreeJob();
}

// Called from CL_ConnectionlessPacket with the raw OOB packet (including the
// four 0xFF bytes) and its full length. The payload is binary, so no string
// truncation is used.
bool BO1_MasterList_HandleServersResponse(netadr_t from, const unsigned char *data, int len)
{
    static const char header[] = "getserversResponse\n";
    const int headerLen = (int)sizeof(header) - 1;
    int slotIndex;
    bo1MasterSlot *slot;
    int pos;
    int records = 0;
    int valid = 0;
    int added = 0;
    int cap = (int)ARRAY_COUNT(cls.unrankedServers);

    if (!data || len < 4 + headerLen)
        return false;
    if (data[0] != 0xFF || data[1] != 0xFF || data[2] != 0xFF || data[3] != 0xFF)
        return false;
    if (memcmp(data + 4, header, (size_t)headerLen) != 0)
        return false;

    if (!s_job.active)
        return true;
    slotIndex = BO1_MasterList_FindSlot(from);
    if (slotIndex < 0)
        return true; // recognized packet, but not from an active configured master
    slot = &s_job.slots[slotIndex];

    if (!slot->answered)
    {
        slot->answered = true;
        ++s_job.answered;
    }
    ++slot->packets;

    pos = 4 + headerLen;
    while (pos < len)
    {
        unsigned char ip0;
        unsigned char ip1;
        unsigned char ip2;
        unsigned char ip3;
        int portValue;
        netadr_t adr;
        serverInfo_t server;

        if (data[pos] != '\\')
        {
            if (s_job.testMode)
                Com_PrintWarning(13, "bo1_master_test: %s packet: invalid byte 0x%02x at offset %d\n",
                                 NET_AdrToString(from), data[pos], pos);
            break;
        }
        if (pos + 4 <= len && data[pos + 1] == 'E' && data[pos + 2] == 'O' && data[pos + 3] == 'T')
        {
            slot->gotEot = true;
            break;
        }
        if (pos + 7 > len)
        {
            if (s_job.testMode)
                Com_PrintWarning(13, "bo1_master_test: %s packet: truncated entry at offset %d\n",
                                 NET_AdrToString(from), pos);
            break;
        }

        ip0 = data[pos + 1];
        ip1 = data[pos + 2];
        ip2 = data[pos + 3];
        ip3 = data[pos + 4];
        portValue = ((int)data[pos + 5] << 8) | (int)data[pos + 6];
        pos += 7;
        ++records;

        if (portValue == 0
            || (ip0 == 0 && ip1 == 0 && ip2 == 0 && ip3 == 0)
            || (ip0 == 255 && ip1 == 255 && ip2 == 255 && ip3 == 255))
        {
            if (s_job.testMode)
                Com_PrintWarning(13, "bo1_master_test: %s entry %d: invalid %u.%u.%u.%u:%d\n",
                                 NET_AdrToString(from), records - 1, ip0, ip1, ip2, ip3, portValue);
            continue;
        }

        memset(&adr, 0, sizeof(adr));
        adr.type = NA_IP;
        adr.ip[0] = ip0;
        adr.ip[1] = ip1;
        adr.ip[2] = ip2;
        adr.ip[3] = ip3;
        adr.port = (unsigned short)BigShort((short)portValue);
        adr.addrHandleIndex = 0;
        ++valid;

        if (s_job.mergedCount >= cap)
        {
            if (!s_job.capWarned)
            {
                s_job.capWarned = true;
                Com_PrintWarning(13, "bo1_master: server list full, dropping entries past the %d cap\n", cap);
            }
            continue;
        }
        if (BO1_MasterList_HasAddress(&adr))
            continue;

        BO1_MasterList_FillServer(&server, adr);
        s_job.merged[s_job.mergedCount++] = server;
        ++added;
    }
    slot->entries += added;

    if (s_job.testMode)
        Com_Printf(0, "bo1_master_test: %s packet %d: %d bytes, %d entries, %d new%s\n",
                   NET_AdrToString(from), slot->packets, len, (int)records, added,
                   slot->gotEot ? ", EOT" : "");

    if (slot->gotEot && !slot->done)
    {
        slot->done = true;
        ++s_job.completed;
        for (int i = 0; i < s_job.slotCount; ++i)
        {
            if (!s_job.slots[i].done)
                return true;
        }
        BO1_MasterList_Finish();
    }
    return true;
}

static void BO1_MasterList_Start(bool testMode)
{
    int count = 0;
    unsigned int now;
    int i;

    if (s_job.active)
    {
        Com_Printf(0, "bo1_master: a refresh is already running\n");
        return;
    }

    memset(&s_job, 0, sizeof(s_job));

    for (i = 0; i < BO1_MASTERLIST_MAX_MASTERS; ++i)
    {
        const char *base = Dvar_GetString(BO1_MasterList_Dvar(i));
        bo1MasterSlot *slot;

        if (!base || !base[0])
            continue;
        if (strlen(base) >= BO1_MASTERLIST_CONFIG_LEN)
            Com_Printf(0, "bo1_master: %s too long, clipped to %d bytes\n",
                       BO1_MasterList_Dvar(i), BO1_MASTERLIST_CONFIG_LEN - 1);
        slot = &s_job.slots[count];
        I_strncpyz(slot->config, base, (int)sizeof(slot->config));
        ++count;
    }

    if (count == 0)
    {
        Com_Printf(0, "bo1_master: no master server set\n");
        return;
    }

    s_job.merged = (serverInfo_t *)malloc((size_t)ARRAY_COUNT(cls.unrankedServers) * sizeof(serverInfo_t));
    if (!s_job.merged)
    {
        Com_Printf(0, "bo1_master: error: out of memory\n");
        return;
    }

    s_job.active = true;
    s_job.testMode = testMode;
    s_job.slotCount = count;

    now = (unsigned int)Sys_Milliseconds();
    for (i = 0; i < count; ++i)
    {
        bo1MasterSlot *slot = &s_job.slots[i];

        slot->attempts = 1;
        slot->nextActionTime = now + BO1_MASTERLIST_ATTEMPT_TIMEOUT_MS;
        if (BO1_MasterList_ParseMaster(slot->config, &slot->adr))
        {
            slot->resolved = true;
            if (BO1_MasterList_SendQuery(i))
                slot->sentTime = now;
        }
        else
        {
            slot->resolved = false;
            Com_PrintWarning(13, "bo1_master: could not resolve master '%s'\n", slot->config);
            if (!s_job.lastError[0])
                Com_sprintf(s_job.lastError, sizeof(s_job.lastError), "could not resolve %s", slot->config);
        }
    }
}

// Drives query retries, DNS re-resolution and the overall timeout. Safe to call
// every client frame; does nothing when no refresh is active.
void BO1_MasterList_Frame(void)
{
    unsigned int now;
    int i;

    if (!s_job.active)
        return;

    now = (unsigned int)Sys_Milliseconds();

    for (i = 0; i < s_job.slotCount; ++i)
    {
        bo1MasterSlot *slot = &s_job.slots[i];
        netadr_t adr;

        if (slot->done)
            continue;
        if ((int)(now - slot->nextActionTime) < 0)
            continue; // still waiting for packets or the retry deadline

        if (slot->attempts < BO1_MASTERLIST_MAX_ATTEMPTS)
        {
            ++slot->attempts;
            slot->nextActionTime = now + BO1_MASTERLIST_ATTEMPT_TIMEOUT_MS;
            if (BO1_MasterList_ParseMaster(slot->config, &adr))
            {
                if (!slot->resolved || !NET_CompareAdr(slot->adr, adr))
                {
                    if (s_job.testMode)
                        Com_Printf(0, "bo1_master_test: %s resolved to %s\n",
                                   slot->config, NET_AdrToString(adr));
                }
                slot->adr = adr;
                slot->resolved = true;
                if (BO1_MasterList_SendQuery(i))
                    slot->sentTime = now;
            }
            else
            {
                slot->resolved = false;
                Com_PrintWarning(13, "bo1_master: could not resolve master '%s'\n", slot->config);
                if (!s_job.lastError[0])
                    Com_sprintf(s_job.lastError, sizeof(s_job.lastError), "could not resolve %s", slot->config);
            }
            continue;
        }

        slot->done = true;
        ++s_job.completed;
        if (!slot->answered)
        {
            ++s_job.failed;
            if (!s_job.lastError[0])
                Com_sprintf(s_job.lastError, sizeof(s_job.lastError), "%s did not answer", slot->config);
            Com_PrintWarning(13, "bo1_master: %s did not answer\n", slot->config);
        }
        else if (!slot->gotEot)
        {
            Com_PrintWarning(13, "bo1_master: %s response ended without EOT\n", slot->config);
        }
    }

    for (i = 0; i < s_job.slotCount; ++i)
    {
        if (!s_job.slots[i].done)
            return;
    }
    BO1_MasterList_Finish();
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void BO1_MasterList_Init(void)
{
    if (s_initialized)
        return;
    s_initialized = true;

    Cmd_AddCommandInternal("bo1_master_test", BO1_MasterListTest_f, &s_masterTestCommand);
    Cmd_AddCommandInternal("bo1_serverlist", BO1_ServerList_f, &s_serverListCommand);
}

void BO1_MasterList_Refresh(void)
{
    BO1_MasterList_Start(false);
}

int BO1_MasterList_Count(void)
{
    return cls.numunrankedservers;
}

void BO1_MasterList_Status(char *buf, int bufLen)
{
    if (!buf || bufLen <= 0)
        return;

    if (s_job.active)
        Com_sprintf(buf, (unsigned int)bufLen, "querying %d/%d master(s), %d servers",
                    s_job.answered, s_job.slotCount, s_job.mergedCount);
    else if (s_job.lastError[0])
        Com_sprintf(buf, (unsigned int)bufLen, "error: %s", s_job.lastError);
    else
        Com_sprintf(buf, (unsigned int)bufLen, "%d servers", cls.numunrankedservers);
}

// ---------------------------------------------------------------------------
// Console commands
// ---------------------------------------------------------------------------

static void __cdecl BO1_MasterListTest_f()
{
    BO1_MasterList_Start(true);
}

static void __cdecl BO1_ServerList_f()
{
    int count = cls.numunrankedservers;
    int i;

    if (count <= 0)
    {
        Com_Printf(0, "bo1_serverlist: empty\n");
        return;
    }

    Com_Printf(0, "idx addr host map clients/max ping\n");
    for (i = 0; i < count; ++i)
    {
        const serverInfo_t *server = &cls.unrankedServers[i];
        char ping[12];

        if (server->ping > 0)
            Com_sprintf(ping, sizeof(ping), "%d", server->ping);
        else
            strcpy(ping, "--");

        Com_Printf(0, "%3d %-21s %-31s %-31s %3d/%-3d %s\n",
                   i,
                   NET_AdrToString(server->adr),
                   server->hostName,
                   server->mapName,
                   server->clients,
                   server->maxClients,
                   ping);
    }
}
