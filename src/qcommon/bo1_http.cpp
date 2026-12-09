// Issue #21: non-blocking HTTPS client. See bo1_http.h for the contract.
//
// One fixed slot pool is shared by both directions:
//   main thread: FREE -> PENDING (BO1_Http_Get/Post)
//   worker:      PENDING -> RUNNING -> DONE
//   main thread: DONE -> CALLBACK -> FREE (BO1_Http_Poll)
// All state changes happen under s_lock. The worker is the only thread that
// touches libcurl (except curl_global_init and curl_version in Init).

#include "bo1_http.h"

#include <Windows.h>
#ifdef BO1_LINUX
// Task 70: the engine compiles with WIN32/_WIN32 defined for the Win32 source
// paths, but libcurl's Linux headers must see a POSIX host or curl.h pulls in
// ws2tcpip.h. Hide the Windows macros only around the curl header.
#undef WIN32
#undef _WIN32
#include <curl/curl.h>
#define WIN32 1
#define _WIN32 1
#else
#include <curl/curl.h>
#endif

#include <qcommon/common.h>
#include <qcommon/cmd.h>
#include <qcommon/threads.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BO1_HTTP_QUEUE_SIZE 16
#define BO1_HTTP_ERROR_LEN  256
// The engine names 15 thread contexts and Sys_CreateThread asserts that a
// context is used once. TITLE_SERVER (12) is not created by this build, so it
// is the free slot for the HTTP worker.
#define BO1_HTTP_THREAD_CONTEXT THREAD_CONTEXT_TITLE_SERVER

enum Bo1HttpState
{
    BO1_HTTP_FREE = 0,
    BO1_HTTP_PENDING,
    BO1_HTTP_RUNNING,
    BO1_HTTP_DONE,
    BO1_HTTP_CALLBACK
};

typedef struct bo1HttpRequest_s
{
    LONG state;
    bool post;
    char url[BO1_HTTP_MAX_URL];
    char *postBody;
    int postBodyLen;
    char *body; // BO1_HTTP_MAX_BODY + 1, always NUL-terminated
    int bodyLen;
    bool truncated;
    long statusCode;
    char error[BO1_HTTP_ERROR_LEN];
    bo1HttpDoneFn done;
    void *userData;
} bo1HttpRequest;

static CRITICAL_SECTION s_lock;
static bo1HttpRequest s_requests[BO1_HTTP_QUEUE_SIZE];
static volatile LONG s_completedCount;
static HANDLE s_wakeEvent;
static bool s_initialized;
static bool s_globalInitOk;
static bool s_readyLogged;
static cmd_function_s s_testCommand;

static void __cdecl Bo1_Http_Test_f();
static void __cdecl Bo1_Http_Worker(unsigned int threadContext);

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static const char *Bo1_Http_Reason(long status)
{
    switch (status)
    {
    case 300: return "Multiple Choices";
    case 301: return "Moved Permanently";
    case 302: return "Found";
    case 303: return "See Other";
    case 304: return "Not Modified";
    case 307: return "Temporary Redirect";
    case 308: return "Permanent Redirect";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 408: return "Request Timeout";
    case 409: return "Conflict";
    case 410: return "Gone";
    case 413: return "Content Too Large";
    case 415: return "Unsupported Media Type";
    case 418: return "I'm a Teapot";
    case 422: return "Unprocessable Content";
    case 425: return "Too Early";
    case 429: return "Too Many Requests";
    case 500: return "Internal Server Error";
    case 501: return "Not Implemented";
    case 502: return "Bad Gateway";
    case 503: return "Service Unavailable";
    case 504: return "Gateway Timeout";
    default: return "";
    }
}

// libcurl write callback: keep up to BO1_HTTP_MAX_BODY bytes and report the
// whole chunk as consumed, so an oversized answer is truncated, not failed.
static size_t Bo1_Http_Write(char *ptr, size_t size, size_t nmemb, void *userData)
{
    bo1HttpRequest *req = (bo1HttpRequest *)userData;
    size_t bytes = size * nmemb;
    size_t space = (size_t)BO1_HTTP_MAX_BODY - (size_t)req->bodyLen;
    size_t copy = bytes < space ? bytes : space;

    if (copy)
    {
        memcpy(req->body + req->bodyLen, ptr, copy);
        req->bodyLen += (int)copy;
    }
    if (copy < bytes)
        req->truncated = true;

    return bytes;
}

static void Bo1_Http_Fail(bo1HttpRequest *req, const char *text)
{
    req->statusCode = 0;
    req->bodyLen = 0;
    req->body[0] = 0;
    _snprintf(req->error, sizeof(req->error), "%s", text ? text : "unknown error");
    req->error[sizeof(req->error) - 1] = 0;
}

// Runs on the worker thread only.
static void Bo1_Http_Perform(CURL *easy, struct curl_slist *postHeaders, bo1HttpRequest *req)
{
    CURLcode setoptRes = CURLE_OK;
    CURLcode res;
    long status = 0;
    const char *reason;
    char curlError[CURL_ERROR_SIZE];

    curl_easy_reset(easy);
    curlError[0] = 0;

#define BO1_CURL_SET(option, value) \
    do { if (setoptRes == CURLE_OK) setoptRes = curl_easy_setopt(easy, option, value); } while (0)

    BO1_CURL_SET(CURLOPT_URL, req->url);
    BO1_CURL_SET(CURLOPT_NOSIGNAL, 1L);
    // Issue #33: the master list is IPv4 only. Without this, a host that also
    // publishes AAAA records can answer over IPv6 and the stored client IP is
    // unusable to the game.
    BO1_CURL_SET(CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4);
    BO1_CURL_SET(CURLOPT_CONNECTTIMEOUT, 5L);
    BO1_CURL_SET(CURLOPT_TIMEOUT, 10L);
    BO1_CURL_SET(CURLOPT_FOLLOWLOCATION, 0L);
    BO1_CURL_SET(CURLOPT_SSL_VERIFYPEER, 1L);
    BO1_CURL_SET(CURLOPT_SSL_VERIFYHOST, 2L);
#ifdef BO1_LINUX
    // Task 71: belt and braces next to the baked-in CURL_CA_BUNDLE, so a libcurl
    // built without it still verifies. Windows keeps Schannel's system store.
    BO1_CURL_SET(CURLOPT_CAINFO, "/etc/ssl/certs/ca-certificates.crt");
#endif
    BO1_CURL_SET(CURLOPT_USERAGENT, "BO1Zombies/1.0 (+https://github.com/lstolcman/bo1zm)");
    BO1_CURL_SET(CURLOPT_PROTOCOLS_STR, "http,https");
    BO1_CURL_SET(CURLOPT_ACCEPT_ENCODING, "identity");
    BO1_CURL_SET(CURLOPT_WRITEFUNCTION, Bo1_Http_Write);
    BO1_CURL_SET(CURLOPT_WRITEDATA, req);
    BO1_CURL_SET(CURLOPT_ERRORBUFFER, curlError);

    if (req->post)
    {
        BO1_CURL_SET(CURLOPT_POST, 1L);
        BO1_CURL_SET(CURLOPT_POSTFIELDS, req->postBody);
        BO1_CURL_SET(CURLOPT_POSTFIELDSIZE, (long)req->postBodyLen);
        BO1_CURL_SET(CURLOPT_HTTPHEADER, postHeaders);
    }
    else
    {
        BO1_CURL_SET(CURLOPT_HTTPGET, 1L);
    }

#undef BO1_CURL_SET

    req->body[0] = 0;
    req->bodyLen = 0;
    req->truncated = false;
    req->statusCode = 0;
    req->error[0] = 0;

    if (setoptRes != CURLE_OK)
    {
        Bo1_Http_Fail(req, curl_easy_strerror(setoptRes));
        return;
    }
    if (req->post && !postHeaders)
    {
        Bo1_Http_Fail(req, "could not build the Content-Type header");
        return;
    }

    res = curl_easy_perform(easy);
    curl_easy_getinfo(easy, CURLINFO_RESPONSE_CODE, &status);
    req->statusCode = status;
    req->body[req->bodyLen] = 0;

    if (res != CURLE_OK)
    {
        if (curlError[0])
        {
            _snprintf(req->error, sizeof(req->error), "%s: %s",
                      curl_easy_strerror(res), curlError);
            req->error[sizeof(req->error) - 1] = 0;
        }
        else
        {
            Bo1_Http_Fail(req, curl_easy_strerror(res));
        }
    }
    else if (status < 200 || status > 299)
    {
        // Redirects are not followed, so a 3xx also lands here.
        reason = Bo1_Http_Reason(status);
        _snprintf(req->error, sizeof(req->error), "HTTP %ld%s%s",
                  status, reason[0] ? " " : "", reason);
        req->error[sizeof(req->error) - 1] = 0;
    }
}

// ---------------------------------------------------------------------------
// Worker
// ---------------------------------------------------------------------------

static void __cdecl Bo1_Http_Worker(unsigned int threadContext)
{
    CURL *easy;
    struct curl_slist *postHeaders;
    bo1HttpRequest *req;
    int index;
    int i;

    (void)threadContext;
    SetThreadName(GetCurrentThreadId(), "bo1_http");

    easy = curl_easy_init();
    postHeaders = easy ? curl_slist_append(NULL, "Content-Type: text/plain; charset=utf-8") : NULL;

    for (;;)
    {
        WaitForSingleObject(s_wakeEvent, INFINITE);

        for (;;)
        {
            req = NULL;
            index = -1;

            EnterCriticalSection(&s_lock);
            for (i = 0; i < BO1_HTTP_QUEUE_SIZE; ++i)
            {
                if (s_requests[i].state == BO1_HTTP_PENDING)
                {
                    s_requests[i].state = BO1_HTTP_RUNNING;
                    req = &s_requests[i];
                    index = i;
                    break;
                }
            }
            LeaveCriticalSection(&s_lock);

            if (!req)
                break;

            if (easy)
                Bo1_Http_Perform(easy, postHeaders, req);
            else
                Bo1_Http_Fail(req, "curl_easy_init failed");

            EnterCriticalSection(&s_lock);
            s_requests[index].state = BO1_HTTP_DONE;
            InterlockedIncrement(&s_completedCount);
            LeaveCriticalSection(&s_lock);
        }
    }
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

// Task 23: called from WinMain before Win_InitLocalization, so a startup crash
// (for example the localization assert) still has a working libcurl. The worker
// thread just waits on its event, and the command list is a plain linked list,
// so both are safe before Com_Init.
void BO1_Http_Init(void)
{
    if (s_initialized)
        return;

    InitializeCriticalSectionAndSpinCount(&s_lock, 0x400);
    memset(s_requests, 0, sizeof(s_requests));
    s_completedCount = 0;

    s_wakeEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!s_wakeEvent)
        return;

    s_globalInitOk = (curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK);
    s_initialized = true;

    Cmd_AddCommandInternal("bo1_http_test", Bo1_Http_Test_f, &s_testCommand);

    Sys_CreateThread(Bo1_Http_Worker, BO1_HTTP_THREAD_CONTEXT);
    Sys_ResumeThread(BO1_HTTP_THREAD_CONTEXT);
}

bool BO1_Http_Ready(void)
{
    return s_globalInitOk;
}

void BO1_Http_Poll(void)
{
    // The ready line waits for the first frame: Com_Printf is not safe before
    // Com_Init, and Init now runs from WinMain.
    if (s_initialized && !s_readyLogged)
    {
        s_readyLogged = true;
        if (s_globalInitOk)
            Com_Printf(0, "bo1_http: %s ready (static)\n", curl_version());
        else
            Com_Printf(0, "bo1_http: curl_global_init failed\n");
    }

    int ready[BO1_HTTP_QUEUE_SIZE];
    int readyCount = 0;
    int i;

    if (!s_initialized || s_completedCount == 0)
        return;

    EnterCriticalSection(&s_lock);
    for (i = 0; i < BO1_HTTP_QUEUE_SIZE; ++i)
    {
        if (s_requests[i].state == BO1_HTTP_DONE)
        {
            s_requests[i].state = BO1_HTTP_CALLBACK;
            ready[readyCount++] = i;
        }
    }
    LeaveCriticalSection(&s_lock);

    for (i = 0; i < readyCount; ++i)
    {
        bo1HttpRequest *req = &s_requests[ready[i]];
        const char *error = req->error[0] ? req->error : NULL;

        req->done(req->statusCode, req->body, req->bodyLen, error, req->userData);

        free(req->body);
        free(req->postBody);
        req->body = NULL;
        req->postBody = NULL;
        req->done = NULL;
        req->userData = NULL;

        EnterCriticalSection(&s_lock);
        memset(req, 0, sizeof(*req)); // state 0 == BO1_HTTP_FREE
        InterlockedDecrement(&s_completedCount);
        LeaveCriticalSection(&s_lock);
    }
}

static bool Bo1_Http_Submit(bool post, const char *url, const char *body, int bodyLen,
                            bo1HttpDoneFn done, void *userData)
{
    bo1HttpRequest *req = NULL;
    int i;

    if (!s_initialized || !url || !url[0] || !done)
        return false;
    if (strlen(url) >= BO1_HTTP_MAX_URL)
        return false;
    if (bodyLen < 0)
        return false;
    if (bodyLen > 0 && !body)
        return false;

    EnterCriticalSection(&s_lock);
    for (i = 0; i < BO1_HTTP_QUEUE_SIZE; ++i)
    {
        if (s_requests[i].state == BO1_HTTP_FREE)
        {
            req = &s_requests[i];
            break;
        }
    }

    if (!req)
    {
        LeaveCriticalSection(&s_lock);
        return false;
    }

    memset(req, 0, sizeof(*req));
    req->post = post;
    strcpy(req->url, url);
    req->done = done;
    req->userData = userData;
    req->body = (char *)malloc(BO1_HTTP_MAX_BODY + 1);
    req->postBody = (char *)malloc((size_t)bodyLen + 1);

    if (!req->body || !req->postBody)
    {
        free(req->body);
        free(req->postBody);
        memset(req, 0, sizeof(*req));
        LeaveCriticalSection(&s_lock);
        return false;
    }

    if (bodyLen > 0)
        memcpy(req->postBody, body, (size_t)bodyLen);
    req->postBody[bodyLen] = 0;
    req->postBodyLen = bodyLen;
    req->state = BO1_HTTP_PENDING;
    LeaveCriticalSection(&s_lock);

    SetEvent(s_wakeEvent);
    return true;
}

bool BO1_Http_Get(const char *url, bo1HttpDoneFn done, void *userData)
{
    return Bo1_Http_Submit(false, url, NULL, 0, done, userData);
}

bool BO1_Http_Post(const char *url, const char *body, int bodyLen,
                   bo1HttpDoneFn done, void *userData)
{
    return Bo1_Http_Submit(true, url, body, bodyLen, done, userData);
}

// ---------------------------------------------------------------------------
// bo1_http_test <url> console command (does not block)
// ---------------------------------------------------------------------------

static void Bo1_Http_TestDone(long statusCode, const char *body, int bodyLen,
                              const char *error, void *userData)
{
    (void)userData;

    if (error)
    {
        Com_Printf(0, "bo1_http: error: %s\n", error);
        return;
    }

    Com_Printf(0, "bo1_http: HTTP %ld %d bytes\n", statusCode, bodyLen);
    Com_Printf(0, "%s\n", body);
}

static void __cdecl Bo1_Http_Test_f()
{
    const char *url;

    if (Cmd_Argc() != 2)
    {
        Com_Printf(0, "usage: bo1_http_test \"<url>\"  (quote it: the console treats // as a comment)\n");
        return;
    }

    url = Cmd_Argv(1);
    if (!BO1_Http_Get(url, Bo1_Http_TestDone, NULL))
    {
        Com_Printf(0, "bo1_http: could not queue GET %s\n", url);
        return;
    }

    Com_Printf(0, "bo1_http: GET %s started\n", url);
}
