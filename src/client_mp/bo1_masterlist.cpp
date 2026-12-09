// Issue #21, subtask 4: fetch, parse, merge and print the shared master list.
//
// The master answers GET /servers with a stream of records. Each record is nine
// US-separated (0x1f) fields terminated by RS (0x1e), in this order:
//
//   ip^_port^_name^_map^_gametype^_clients^_maxclients^_password^_version^^
//
// A refresh queues one GET /servers per non-empty bo1_master_url1..4 (each dvar
// is a base URL; trailing slashes are stripped and an explicit /servers suffix
// is kept) and is all or nothing: if any URL fails the parsed result is thrown
// away and the previous cls.unrankedServers stays untouched. If all succeed the
// responses are merged in URL order with first-occurrence-wins by ip:port and
// copied over source 0.
// The entries are fresh (ping 0, dirty 1); the stock "needs a query" mark then
// lets LAN_UpdateDirtyPings / UI_BuildServerDisplayList send the normal UDP
// getinfo and fill the real ping. No ping is faked here.
//
// Issue #33 adds a client-side verifier on top of that: after a fetch installs
// the rows, the first 128 get a standard UDP getinfo. A valid infoResponse
// replaces the self-reported name, map, counts and password with the game
// server's answer and fills the real ping. A row that does not answer after one
// retry is marked ping -2 and hidden by the browser unless
// bo1_master_show_offline is set. Nothing is reported back to the master.

#include "bo1_masterlist.h"

#include <qcommon/bo1_http.h>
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

#define BO1_MASTERLIST_MAX_URLS 4
#define BO1_MASTERLIST_FIELDS   9
#define BO1_MASTERLIST_IP_LEN   64
#define BO1_MASTERLIST_TEXT_LEN 256
#define BO1_MASTERLIST_ERROR_LEN 256
// Issue #33 verification budget. Only the first 128 rows are checked; a
// response is expected within 750 ms and one retry is sent, then the row is
// marked failed (ping -2) and hidden by the browser.
#define BO1_MASTERLIST_VERIFY_MAX 128
#define BO1_MASTERLIST_VERIFY_TIMEOUT_MS 750
#define BO1_MASTERLIST_VERIFY_BATCH 4
#define BO1_MASTERLIST_VERIFY_PROTOCOL 1044

#define BO1_US 0x1f // field separator
#define BO1_RS 0x1e // record terminator

typedef struct bo1MasterField_s
{
    const unsigned char *text;
    int len;
} bo1MasterField;

typedef struct bo1MasterJob_s
{
    bool active;
    bool testMode;
    int urlCount;
    int completed;
    int failed;
    int mergedCount;
    bool capWarned;
    char urls[BO1_MASTERLIST_MAX_URLS][BO1_HTTP_MAX_URL];
    unsigned char *bodies[BO1_MASTERLIST_MAX_URLS];
    int bodyLens[BO1_MASTERLIST_MAX_URLS];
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

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

static const char *BO1_MasterList_Url(int index)
{
    return va("bo1_master_url%d", index + 1);
}

// Copy one field into a NUL-terminated buffer. Too-long fields are rejected for
// the short fields (ip/port/numbers); text fields pass cut=1 and are truncated.
static bool BO1_FieldToText(const bo1MasterField *field, char *out, int outLen, bool cut)
{
    int copy = field->len;

    if (!cut && copy >= outLen)
        return false;
    if (copy > outLen - 1)
        copy = outLen - 1;

    memcpy(out, field->text, (size_t)copy);
    out[copy] = 0;
    return true;
}

static bool BO1_FieldIsClean(const bo1MasterField *field)
{
    int i;

    for (i = 0; i < field->len; ++i)
    {
        unsigned char c = field->text[i];

        if (c < 0x20 || c == 0x7f)
            return false;
    }
    return true;
}

static bool BO1_FieldToUInt(const bo1MasterField *field, int minValue, int maxValue, int *out)
{
    int value = 0;
    int i;

    if (field->len <= 0 || field->len > 10)
        return false;

    for (i = 0; i < field->len; ++i)
    {
        unsigned char c = field->text[i];

        if (c < '0' || c > '9')
            return false;
        value = value * 10 + (c - '0');
        if (value > maxValue)
            return false;
    }

    if (value < minValue)
        return false;

    *out = value;
    return true;
}

static int BO1_SplitFields(const unsigned char *record, int recordLen, bo1MasterField *fields, int maxFields)
{
    int count = 0;
    int start = 0;
    int i;

    for (i = 0; i <= recordLen; ++i)
    {
        if (i == recordLen || record[i] == BO1_US)
        {
            if (count < maxFields)
            {
                fields[count].text = record + start;
                fields[count].len = i - start;
            }
            ++count;
            start = i + 1;
        }
    }

    return count;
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

// Fill one stock serverInfo_t. The caller has already validated the numbers and
// the 9-field shape. Returns false only when the address does not resolve.
static bool BO1_MasterList_FillServer(serverInfo_t *server, const char *ip, const char *port,
                                      const char *name, const char *map, const char *gameType,
                                      int clients, int maxClients, int password)
{
    memset(server, 0, sizeof(*server));

    if (!NET_StringToAdr(va("%s:%s", ip, port), &server->adr))
        return false;

    // Raw bytes, no UTF-8 decode: our source is already a byte buffer and
    // I_strncpyz cuts at the destination size.
    I_strncpyz(server->hostName, name, sizeof(server->hostName));
    I_strncpyz(server->mapName, map, sizeof(server->mapName));
    I_strncpyz(server->gameType, gameType, sizeof(server->gameType));

    server->clients = (unsigned __int8)clients;
    server->maxClients = (unsigned __int8)maxClients;
    server->bPassword = password != 0;

    // No ping yet. The stock browser only sends its UDP getinfo for a dirty row
    // whose ping is -1, so the merged list is reset below; it never shows a
    // made-up positive ping.
    server->ping = 0;
    server->dirty = 1;
    server->netType = 0;
    server->minPing = 0;
    server->maxPing = 0;
    server->licensetype = 0;
    server->region = 0;
    server->bdUserID = 0;
    server->city[0] = 0;
    server->countrycode[0] = 0;
    return true;
}

// Print a record with the wire separators readable. Other control bytes are
// printed as \xNN so one record always stays on one line.
static void BO1_MasterList_PrintEscaped(const unsigned char *data, int len)
{
    char line[512];
    int used = 0;
    int i;

    for (i = 0; i < len; ++i)
    {
        const char *piece;
        char byte[8];

        switch (data[i])
        {
        case BO1_US:
            piece = "^_";
            break;
        case BO1_RS:
            piece = "^^";
            break;
        default:
            if (data[i] < 0x20 || data[i] == 0x7f)
            {
                Com_sprintf(byte, sizeof(byte), "\\x%02x", data[i]);
                piece = byte;
            }
            else
            {
                line[used++] = (char)data[i];
                if (used < (int)sizeof(line) - 8)
                    continue;
                line[used] = 0;
                Com_Printf(0, "%s", line);
                used = 0;
                continue;
            }
            break;
        }

        if (used + (int)strlen(piece) >= (int)sizeof(line) - 1)
        {
            line[used] = 0;
            Com_Printf(0, "%s", line);
            used = 0;
        }
        memcpy(line + used, piece, strlen(piece));
        used += (int)strlen(piece);
    }

    line[used] = 0;
    Com_Printf(0, "%s", line);
}

// Parse one response into s_job.merged. Valid records are appended in response
// order, de-duplicated by ip:port, and capped at the stock 20000-entry array.
// Prints a warning (with the record index) for every skipped record.
static void BO1_MasterList_ParseResponse(const unsigned char *body, int bodyLen, const char *url,
                                         bool printRaw, int *outRecords, int *outValid)
{
    int pos = 0;
    int recordIndex = 0;
    int valid = 0;
    int cap = (int)ARRAY_COUNT(cls.unrankedServers);

    *outRecords = 0;
    *outValid = 0;

    while (pos <= bodyLen)
    {
        bo1MasterField fields[BO1_MASTERLIST_FIELDS];
        int end = pos;
        int recordLen;
        int fieldCount;
        bool terminated;
        bool fieldClean = true;
        int i;

        while (end < bodyLen && body[end] != BO1_RS)
            ++end;

        recordLen = end - pos;
        terminated = end < bodyLen;

        if (!terminated && recordLen == 0)
            break; // normal end of the response

        ++recordIndex;

        if (printRaw)
        {
            Com_Printf(0, "bo1_master_test: rec %d: ", recordIndex - 1);
            BO1_MasterList_PrintEscaped(body + pos, recordLen);
            Com_Printf(0, terminated ? "^^\n" : "\n");
        }

        if (!terminated)
        {
            Com_PrintWarning(13, "bo1_master: %s record %d: missing RS terminator\n", url, recordIndex - 1);
            break;
        }

        if (recordLen == 0)
        {
            Com_PrintWarning(13, "bo1_master: %s record %d: empty record\n", url, recordIndex - 1);
            pos = end + 1;
            continue;
        }

        fieldCount = BO1_SplitFields(body + pos, recordLen, fields, BO1_MASTERLIST_FIELDS);
        if (fieldCount != BO1_MASTERLIST_FIELDS)
        {
            Com_PrintWarning(13, "bo1_master: %s record %d: expected %d fields, got %d\n",
                             url, recordIndex - 1, BO1_MASTERLIST_FIELDS, fieldCount);
            pos = end + 1;
            continue;
        }

        for (i = 0; i < BO1_MASTERLIST_FIELDS; ++i)
        {
            if (!BO1_FieldIsClean(&fields[i]))
            {
                Com_PrintWarning(13, "bo1_master: %s record %d: control byte in field %d\n",
                                 url, recordIndex - 1, i + 1);
                fieldClean = false;
                break;
            }
        }
        if (!fieldClean)
        {
            pos = end + 1;
            continue;
        }

        {
            char ip[BO1_MASTERLIST_IP_LEN];
            char port[8];
            char name[BO1_MASTERLIST_TEXT_LEN];
            char map[BO1_MASTERLIST_TEXT_LEN];
            char gameType[BO1_MASTERLIST_TEXT_LEN];
            int portValue;
            int clients;
            int maxClients;
            int password;
            netadr_t adr;
            serverInfo_t server;

            if (!BO1_FieldToText(&fields[0], ip, sizeof(ip), false) || !ip[0])
            {
                Com_PrintWarning(13, "bo1_master: %s record %d: missing server address\n",
                                 url, recordIndex - 1);
                pos = end + 1;
                continue;
            }
            if (strchr(ip, ':'))
            {
                // NET_StringToAdr splits at the first ':', so an IPv6 literal
                // cannot be represented through the stock netadr_t here.
                Com_PrintWarning(13, "bo1_master: %s record %d: unsupported address '%s'\n",
                                 url, recordIndex - 1, ip);
                pos = end + 1;
                continue;
            }
            if (!BO1_FieldToUInt(&fields[1], 1, 65535, &portValue))
            {
                Com_PrintWarning(13, "bo1_master: %s record %d: invalid port\n", url, recordIndex - 1);
                pos = end + 1;
                continue;
            }
            if (!BO1_FieldToUInt(&fields[5], 0, 255, &clients))
            {
                Com_PrintWarning(13, "bo1_master: %s record %d: invalid clients\n", url, recordIndex - 1);
                pos = end + 1;
                continue;
            }
            if (!BO1_FieldToUInt(&fields[6], 1, 255, &maxClients))
            {
                Com_PrintWarning(13, "bo1_master: %s record %d: invalid maxclients\n", url, recordIndex - 1);
                pos = end + 1;
                continue;
            }
            if (clients > maxClients)
            {
                Com_PrintWarning(13, "bo1_master: %s record %d: clients > maxclients\n",
                                 url, recordIndex - 1);
                pos = end + 1;
                continue;
            }
            if (!BO1_FieldToUInt(&fields[7], 0, 1, &password))
            {
                Com_PrintWarning(13, "bo1_master: %s record %d: invalid password flag\n",
                                 url, recordIndex - 1);
                pos = end + 1;
                continue;
            }

            BO1_FieldToText(&fields[0], ip, sizeof(ip), true);
            BO1_FieldToText(&fields[1], port, sizeof(port), true);
            BO1_FieldToText(&fields[2], name, sizeof(name), true);
            BO1_FieldToText(&fields[3], map, sizeof(map), true);
            BO1_FieldToText(&fields[4], gameType, sizeof(gameType), true);

            if (!NET_StringToAdr(va("%s:%s", ip, port), &adr))
            {
                Com_PrintWarning(13, "bo1_master: %s record %d: bad server address '%s:%s'\n",
                                 url, recordIndex - 1, ip, port);
                pos = end + 1;
                continue;
            }

            ++valid;

            if (s_job.mergedCount >= cap)
            {
                if (!s_job.capWarned)
                {
                    s_job.capWarned = true;
                    Com_PrintWarning(13, "bo1_master: server list full, dropping records past the %d cap\n", cap);
                }
            }
            else if (!BO1_MasterList_HasAddress(&adr))
            {
                if (BO1_MasterList_FillServer(&server, ip, port, name, map, gameType,
                                              clients, maxClients, password))
                {
                    s_job.merged[s_job.mergedCount++] = server;
                }
            }
        }

        pos = end + 1;
    }

    *outRecords = recordIndex;
    *outValid = valid;
}

static void BO1_MasterList_FreeJob(void)
{
    int i;

    for (i = 0; i < BO1_MASTERLIST_MAX_URLS; ++i)
    {
        free(s_job.bodies[i]);
        s_job.bodies[i] = NULL;
        s_job.bodyLens[i] = 0;
    }
    free(s_job.merged);
    s_job.merged = NULL;
    s_job.active = false;
    s_job.testMode = false;
    s_job.urlCount = 0;
    s_job.completed = 0;
    s_job.failed = 0;
    s_job.mergedCount = 0;
    s_job.capWarned = false;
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
    unsigned int now;
    int i;
    int sent = 0;
    int pending = 0;

    if (!s_verifyOpen)
        return;

    now = Sys_Milliseconds();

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

static void BO1_MasterList_Finish(void)
{
    int i;
    bool testMode = s_job.testMode;

    if (s_job.failed)
    {
        if (testMode)
            Com_Printf(0, "bo1_master_test: refresh failed, keeping the previous list (%d servers)\n",
                       cls.numunrankedservers);
        else
            Com_Printf(0, "bo1_master: refresh failed, keeping the previous list (%d servers)\n",
                       cls.numunrankedservers);
        BO1_MasterList_FreeJob();
        return;
    }

    for (i = 0; i < s_job.urlCount; ++i)
    {
        int records = 0;
        int valid = 0;

        BO1_MasterList_ParseResponse(s_job.bodies[i], s_job.bodyLens[i], s_job.urls[i], testMode,
                                     &records, &valid);

        if (testMode)
            Com_Printf(0, "bo1_master_test: %s %d bytes, %d records, %d valid\n",
                       s_job.urls[i], s_job.bodyLens[i], records, valid);
    }

    // Install the merged list. Nothing is copied until every URL succeeded, so
    // a failure above leaves the previous source-0 list exactly as it was.
    if (s_job.mergedCount > 0)
        memcpy(cls.unrankedServers, s_job.merged, (size_t)s_job.mergedCount * sizeof(serverInfo_t));
    cls.numunrankedservers = s_job.mergedCount;

    // Stock "needs a query" state: dirty rows with ping -1 are what
    // CL_UpdateDirtyPings refreshes over UDP. A fresh row has ping 0, which the
    // stock browser would skip (ui_server.cpp: ping > 0), so reset it here.
    LAN_MarkServerDirty(0, -1, 1);
    LAN_ResetPings(0);

    // Issue #33: start the bounded getinfo verification of the new rows.
    BO1_MasterList_VerifyReset();

    if (testMode)
        Com_Printf(0, "bo1_master_test: done, %d unique servers\n", s_job.mergedCount);
    else
        Com_Printf(0, "bo1_master: %d servers from %d url(s)\n", s_job.mergedCount, s_job.urlCount);

    BO1_MasterList_FreeJob();
}

// Runs on the main thread from BO1_Http_Poll(), one per queued GET.
static void BO1_MasterList_Done(long statusCode, const char *body, int bodyLen,
                                const char *error, void *userData)
{
    int index = (int)(size_t)userData - 1;

    (void)statusCode;

    if (!s_job.active || index < 0 || index >= s_job.urlCount)
        return;

    if (error)
    {
        s_job.failed++;
        Com_sprintf(s_job.lastError, sizeof(s_job.lastError), "%s", error);
        Com_Printf(0, "bo1_master: %s error: %s\n", s_job.urls[index], error);
    }
    else
    {
        s_job.bodies[index] = (unsigned char *)malloc(bodyLen > 0 ? (size_t)bodyLen : 1);
        if (!s_job.bodies[index])
        {
            s_job.failed++;
            Com_sprintf(s_job.lastError, sizeof(s_job.lastError), "out of memory");
            Com_Printf(0, "bo1_master: %s error: out of memory\n", s_job.urls[index]);
        }
        else
        {
            if (bodyLen > 0)
                memcpy(s_job.bodies[index], body, (size_t)bodyLen);
            s_job.bodyLens[index] = bodyLen;
        }
    }

    s_job.completed++;
    if (s_job.completed == s_job.urlCount)
        BO1_MasterList_Finish();
}

// Base URL -> GET target. This is the same base-URL contract subtask 3 uses
// for /heartbeat: "http://host:8789" and "http://host:8789/" both become
// "http://host:8789/servers", and a value that already ends in "/servers"
// (case-insensitive) is kept as it is. The copy is clipped to outSize so the
// BO1_HTTP_MAX_URL cap always holds.
static void BO1_MasterList_MakeUrl(const char *base, char *out, int outSize)
{
    int len = (int)strlen(base);

    while (len > 0 && base[len - 1] == '/')
        --len;

    if (len >= 8 && !I_strnicmp(base + len - 8, "/servers", 8))
    {
        if (len > outSize - 1)
            len = outSize - 1;
        memcpy(out, base, (size_t)len);
        out[len] = 0;
        return;
    }

    if (len > outSize - 9)
        len = outSize - 9;
    memcpy(out, base, (size_t)len);
    memcpy(out + len, "/servers", 9); // 8 chars + NUL
}

static void BO1_MasterList_Start(bool testMode)
{
    int count = 0;

    if (s_job.active)
    {
        Com_Printf(0, "bo1_master: a refresh is already running\n");
        return;
    }

    memset(&s_job, 0, sizeof(s_job));

    for (int i = 0; i < BO1_MASTERLIST_MAX_URLS; ++i)
    {
        const char *base = Dvar_GetString(BO1_MasterList_Url(i));
        char url[BO1_HTTP_MAX_URL];

        if (!base || !base[0])
            continue;

        if (strlen(base) >= BO1_HTTP_MAX_URL)
            Com_Printf(0, "bo1_master: %s too long, clipped to %d bytes\n",
                       BO1_MasterList_Url(i), BO1_HTTP_MAX_URL - 1);

        BO1_MasterList_MakeUrl(base, url, sizeof(url));
        strcpy(s_job.urls[count], url);
        ++count;
    }

    if (count == 0)
    {
        Com_Printf(0, "bo1_master: no master url set\n");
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
    s_job.urlCount = count;

    for (int i = 0; i < count; ++i)
    {
        if (BO1_Http_Get(s_job.urls[i], BO1_MasterList_Done, (void *)(size_t)(i + 1)))
            continue;

        ++s_job.failed;
        ++s_job.completed;
        Com_sprintf(s_job.lastError, sizeof(s_job.lastError), "could not queue GET");
        Com_Printf(0, "bo1_master: %s error: could not queue GET\n", s_job.urls[i]);
    }

    if (s_job.completed == s_job.urlCount)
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
        Com_sprintf(buf, (unsigned int)bufLen, "refreshing %d/%d", s_job.completed, s_job.urlCount);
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
