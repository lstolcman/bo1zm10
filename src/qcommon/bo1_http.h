#ifndef BO1_HTTP_H
#define BO1_HTTP_H

#include <stdbool.h>

// Issue #21: non-blocking HTTPS client for the 32-bit engine.
//
// BO1_Http_Init() is called once from WinMain, before Win_InitLocalization, so a
// startup crash can still upload (Task 23). BO1_Http_Poll() every main-thread
// frame from Com_Frame. The Get/Post calls copy their input, queue a request and
// return at once; the worker thread does all network I/O. The done callback runs
// on the main thread exactly once, inside BO1_Http_Poll(), and the body pointer
// is only valid during the call.
//
// body is NUL-terminated, bodyLen excludes the terminator. Responses larger
// than BO1_HTTP_MAX_BODY are truncated. error is NULL for an HTTP 2xx answer;
// otherwise it is the curl_easy_strerror() text (transport/TLS errors) or an
// "HTTP <code> <reason>" string (non-2xx status).

#define BO1_HTTP_MAX_BODY 1048576
#define BO1_HTTP_MAX_URL  1024

typedef void (*bo1HttpDoneFn)(long statusCode, const char *body, int bodyLen,
                              const char *error, void *userData);

void BO1_Http_Init(void); /* Task 23: called from WinMain before Win_InitLocalization */
bool BO1_Http_Ready(void); /* Task 23: curl_global_init succeeded (crash upload) */
void BO1_Http_Poll(void); /* call every main-thread frame */
bool BO1_Http_Post(const char *url, const char *body, int bodyLen,
                   bo1HttpDoneFn done, void *userData);
bool BO1_Http_Get(const char *url, bo1HttpDoneFn done, void *userData);

#endif
