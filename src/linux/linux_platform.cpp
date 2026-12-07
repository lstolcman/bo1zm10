// Task 70: POSIX implementation of the small Win32 surface used by the Linux
// dedicated server. This file is Linux-only; the Windows build uses the SDK.
//
// Every function here is reached through the shim headers in src/linux/include.
// The policy for paths is the one in docs/task70-linux-dedicated.md: backslashes
// are translated to slashes at the syscall boundary (here and in the file
// wrappers), names on disk are used as the directory scan returns them, and there
// is no global case-repair cache.
#include <windows.h>
#include <winsock2.h>
#include <psapi.h>
#include <wincrypt.h>

#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <limits.h>
#include <pthread.h>
#include <sched.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <sys/time.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <dirent.h>
#include <malloc.h>

// This file implements the fopen wrapper below; keep the C library's name.
#undef fopen

// ---------------------------------------------------------------------------
// Basic process/time/memory
// ---------------------------------------------------------------------------
static DWORD g_lastError;
static uint64_t g_startMs;

static uint64_t monotonic_ms()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

extern "C" void Sleep(DWORD ms)
{
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR)
        ;
}

extern "C" DWORD timeGetTime(void) { return GetTickCount(); }

extern "C" DWORD GetTickCount(void)
{
    if (!g_startMs)
        g_startMs = monotonic_ms();
    return (DWORD)(monotonic_ms() - g_startMs);
}

extern "C" DWORD GetCurrentThreadId(void)
{
    return (DWORD)(uintptr_t)pthread_self();
}

extern "C" HANDLE GetCurrentThread(void)
{
    static int pseudo;
    return (HANDLE)&pseudo;
}

extern "C" void GetSystemInfo(SYSTEM_INFO *si)
{
    memset(si, 0, sizeof(*si));
    si->dwPageSize = 4096;
    si->dwNumberOfProcessors = (DWORD)sysconf(_SC_NPROCESSORS_ONLN);
    si->dwAllocationGranularity = 65536;
    si->lpMinimumApplicationAddress = (LPVOID)0x10000;
    si->lpMaximumApplicationAddress = (LPVOID)(intptr_t)0x7fffffff;
}

// VirtualFree(ptr, 0, MEM_RELEASE) on Windows releases the whole reservation.
// mmap needs the length, and the engine's hunk code calls VirtualFree with 0, so
// the length is remembered for every successful VirtualAlloc.
namespace {
struct AllocEntry { void *base; size_t size; };
constexpr int kAllocSlots = 16384;
AllocEntry g_allocs[kAllocSlots];
pthread_mutex_t g_allocLock = PTHREAD_MUTEX_INITIALIZER;

void alloc_remember(void *base, size_t size)
{
    pthread_mutex_lock(&g_allocLock);
    for (int i = 0; i < kAllocSlots; ++i)
    {
        if (!g_allocs[i].base)
        {
            g_allocs[i].base = base;
            g_allocs[i].size = size;
            break;
        }
    }
    pthread_mutex_unlock(&g_allocLock);
}

size_t alloc_forget(void *base)
{
    size_t size = 0;
    pthread_mutex_lock(&g_allocLock);
    for (int i = 0; i < kAllocSlots; ++i)
    {
        if (g_allocs[i].base == base)
        {
            size = g_allocs[i].size;
            g_allocs[i].base = NULL;
            g_allocs[i].size = 0;
            break;
        }
    }
    pthread_mutex_unlock(&g_allocLock);
    return size;
}

bool alloc_contains(const void *addr, size_t size)
{
    bool inside = false;
    pthread_mutex_lock(&g_allocLock);
    for (int i = 0; i < kAllocSlots; ++i)
    {
        if (!g_allocs[i].base)
            continue;
        const char *base = (const char *)g_allocs[i].base;
        if ((const char *)addr >= base && (const char *)addr + size <= base + g_allocs[i].size)
        {
            inside = true;
            break;
        }
    }
    pthread_mutex_unlock(&g_allocLock);
    return inside;
}

void *alloc_base_for(const void *addr, size_t *size)
{
    void *base = NULL;
    pthread_mutex_lock(&g_allocLock);
    for (int i = 0; i < kAllocSlots; ++i)
    {
        if (!g_allocs[i].base)
            continue;
        if ((const char *)addr >= (const char *)g_allocs[i].base &&
            (const char *)addr < (const char *)g_allocs[i].base + g_allocs[i].size)
        {
            base = g_allocs[i].base;
            if (size)
                *size = g_allocs[i].size;
            break;
        }
    }
    pthread_mutex_unlock(&g_allocLock);
    return base;
}
}

extern "C" void *VirtualAlloc(void *addr, size_t size, DWORD type, DWORD protect)
{
    int prot = PROT_READ | PROT_WRITE;
    if (protect == PAGE_NOACCESS)
        prot = PROT_NONE;
    if ((type & MEM_RESERVE) && !(type & MEM_COMMIT))
        prot = PROT_NONE;
    size_t mapSize = size;
    if (mapSize < 4096)
        mapSize = 4096;

    // Z_VirtualReserve reserves PROT_NONE at an arbitrary address and
    // Z_VirtualCommit commits a subrange of it with VirtualAlloc(ptr, ...).
    // A plain mmap(addr, ...) would treat addr as a hint and allocate a new
    // mapping, leaving the reserved pages PROT_NONE (the first memset then
    // faults). Commit in place with MAP_FIXED, page-aligning the start.
    if (addr && (type & MEM_COMMIT) && alloc_contains(addr, mapSize))
    {
        uintptr_t page = (uintptr_t)addr & ~(uintptr_t)4095;
        size_t head = (uintptr_t)addr - page;
        void *p = mmap((void *)page, head + mapSize, prot, MAP_FIXED | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (p == MAP_FAILED)
        {
            g_lastError = errno;
            return NULL;
        }
        return addr;
    }

    void *p = mmap(addr, mapSize, prot, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED)
    {
        g_lastError = errno;
        return NULL;
    }
    alloc_remember(p, mapSize);
    return p;
}

extern "C" BOOL VirtualFree(void *addr, size_t size, DWORD type)
{
    if (!addr)
        return TRUE;
    if (type == MEM_DECOMMIT)
    {
        // Keep the reservation; make the pages inaccessible again.
        uintptr_t page = (uintptr_t)addr & ~(uintptr_t)4095;
        size_t head = (uintptr_t)addr - page;
        return mprotect((void *)page, head + (size ? size : 1), PROT_NONE) == 0;
    }
    size_t mapSize = alloc_forget(addr);
    if (mapSize == 0)
        mapSize = size;
    if (mapSize == 0)
        return TRUE;
    return munmap(addr, mapSize) == 0;
}

extern "C" size_t VirtualQuery(const void *addr, MEMORY_BASIC_INFORMATION *mbi, size_t)
{
    if (!mbi)
        return 0;
    memset(mbi, 0, sizeof(*mbi));
    size_t allocSize = 0;
    void *allocBase = alloc_base_for(addr, &allocSize);
    mbi->BaseAddress = (LPVOID)addr;
    mbi->AllocationBase = allocBase ? allocBase : (LPVOID)addr;
    mbi->RegionSize = allocSize ? allocSize : 4096;
    mbi->State = MEM_COMMIT;
    mbi->Protect = PAGE_READWRITE;
    mbi->Type = MEM_PRIVATE;
    return sizeof(*mbi);
}

extern "C" BOOL QueryPerformanceCounter(LARGE_INTEGER *v)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    v->QuadPart = (LONGLONG)ts.tv_sec * 1000000000LL + ts.tv_nsec;
    return TRUE;
}

extern "C" BOOL QueryPerformanceFrequency(LARGE_INTEGER *v)
{
    v->QuadPart = 1000000000LL;
    return TRUE;
}

extern "C" void OutputDebugStringA(const char *s)
{
    fputs(s, stderr);
}

extern "C" DWORD GetLastError(void) { return g_lastError; }
extern "C" void SetLastError(DWORD e) { g_lastError = e; }

extern "C" void *_aligned_malloc(size_t size, size_t alignment)
{
    return memalign(alignment, size);
}
extern "C" void _aligned_free(void *p) { free(p); }
extern "C" void *_aligned_realloc(void *p, size_t size, size_t) { return realloc(p, size); }

// ---------------------------------------------------------------------------
// CRT helpers
// ---------------------------------------------------------------------------
extern "C" char *_ui64toa(unsigned long long v, char *buf, int radix)
{
    if (radix == 16) sprintf(buf, "%llx", v);
    else if (radix == 8) sprintf(buf, "%llo", v);
    else sprintf(buf, "%llu", v);
    return buf;
}
extern "C" char *_itoa(int v, char *buf, int radix)
{
    if (radix == 16) sprintf(buf, "%x", v);
    else if (radix == 8) sprintf(buf, "%o", v);
    else sprintf(buf, "%d", v);
    return buf;
}
extern "C" char *_ltoa(long v, char *buf, int radix) { return _itoa((int)v, buf, radix); }
extern "C" char *_ultoa(unsigned long v, char *buf, int radix) { return _ui64toa(v, buf, radix); }

extern "C" struct tm *_localtime64(const long long *t)
{
    time_t tt = (time_t)*t;
    static __thread struct tm out;
    return localtime_r(&tt, &out);
}
extern "C" struct tm *_gmtime64(const long long *t)
{
    time_t tt = (time_t)*t;
    static __thread struct tm out;
    return gmtime_r(&tt, &out);
}

extern "C" int sprintf_s(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}
extern "C" int vsprintf_s(char *buf, size_t size, const char *fmt, va_list ap)
{
    return vsnprintf(buf, size, fmt, ap);
}
extern "C" int strcpy_s(char *dst, size_t size, const char *src)
{
    if (!src) { if (size) dst[0] = 0; return EINVAL; }
    if (size == 0) return EINVAL;
    strncpy(dst, src, size - 1);
    dst[size - 1] = 0;
    return 0;
}
extern "C" int strncpy_s(char *dst, size_t size, const char *src, size_t count)
{
    if (!src) { if (size) dst[0] = 0; return EINVAL; }
    if (size == 0) return EINVAL;
    if (count >= size) count = size - 1;
    strncpy(dst, src, count);
    dst[count] = 0;
    return 0;
}
extern "C" int strcat_s(char *dst, size_t size, const char *src)
{
    size_t n = strlen(dst);
    if (n + 1 >= size) return EINVAL;
    strncat(dst, src, size - n - 1);
    return 0;
}
extern "C" int memcpy_s(void *dst, size_t size, const void *src, size_t count)
{
    if (count > size) return EINVAL;
    memcpy(dst, src, count);
    return 0;
}
extern "C" int fopen_s(FILE **fp, const char *name, const char *mode)
{
    *fp = fopen(name, mode);
    return *fp ? 0 : errno;
}

extern "C" char *bo1_strlwr(char *s)
{
    for (char *p = s; p && *p; ++p) *p = (char)tolower((unsigned char)*p);
    return s;
}
extern "C" char *bo1_strupr(char *s)
{
    for (char *p = s; p && *p; ++p) *p = (char)toupper((unsigned char)*p);
    return s;
}

// ---------------------------------------------------------------------------
// setjmp buffer mapping (engine uses MSVC's int[16], glibc's is larger)
// ---------------------------------------------------------------------------
struct __jmp_buf_tag;
namespace {
struct JmpSlot { int *key; jmp_buf env; };
constexpr int kJmpSlots = 512;
thread_local JmpSlot g_jmpSlots[kJmpSlots];
thread_local int g_jmpCount;
}
extern "C" struct __jmp_buf_tag *bo1_jmpbuf_for(int *key)
{
    for (int i = 0; i < g_jmpCount; ++i)
        if (g_jmpSlots[i].key == key)
            return g_jmpSlots[i].env;
    if (g_jmpCount >= kJmpSlots)
        g_jmpCount = 0; // extremely unlikely; reuse from the start
    JmpSlot &s = g_jmpSlots[g_jmpCount++];
    s.key = key;
    memset(&s.env, 0, sizeof(s.env));
    return s.env;
}

// ---------------------------------------------------------------------------
// Threads, mutexes, events, critical sections
// ---------------------------------------------------------------------------
namespace {
enum Bo1HandleType { HT_THREAD, HT_MUTEX, HT_EVENT };
struct Bo1Handle
{
    int type;
    pthread_t thread;
    DWORD threadId;
    volatile DWORD exitCode;
    volatile bool finished;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    bool manual;
    bool signalled;
    // PulseEvent generation/waiters: Windows releases the threads that were
    // already waiting when the pulse happened, not the ones that arrive later.
    // A plain set-then-reset cannot express that with condition variables, so a
    // pulse bumps a counter that waiters captured before blocking.
    unsigned int pulse;
    int waiters;
    void (*start)(void *);
    void *arg;
    DWORD (*startDword)(void *);
};
}

extern "C" HANDLE CreateMutexA(LPSECURITY_ATTRIBUTES, BOOL, const char *)
{
    Bo1Handle *h = (Bo1Handle *)calloc(1, sizeof(Bo1Handle));
    h->type = HT_MUTEX;
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&h->mutex, &attr);
    pthread_mutexattr_destroy(&attr);
    return h;
}
extern "C" BOOL ReleaseMutex(HANDLE handle)
{
    Bo1Handle *h = (Bo1Handle *)handle;
    if (!h || h->type != HT_MUTEX) return FALSE;
    return pthread_mutex_unlock(&h->mutex) == 0;
}
extern "C" HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL manual, BOOL initial, const char *)
{
    Bo1Handle *h = (Bo1Handle *)calloc(1, sizeof(Bo1Handle));
    h->type = HT_EVENT;
    h->manual = manual != 0;
    h->signalled = initial != 0;
    pthread_mutex_init(&h->mutex, NULL);
    pthread_cond_init(&h->cond, NULL);
    return h;
}
extern "C" BOOL SetEvent(HANDLE handle)
{
    Bo1Handle *h = (Bo1Handle *)handle;
    if (!h || h->type != HT_EVENT) return FALSE;
    pthread_mutex_lock(&h->mutex);
    h->signalled = true;
    pthread_cond_broadcast(&h->cond);
    pthread_mutex_unlock(&h->mutex);
    return TRUE;
}
// Windows PulseEvent: set the event, release the threads that are waiting at
// that moment, then reset it. A manual-reset event releases all of them; an
// auto-reset event releases one. The previous shim was just SetEvent, which on
// a manual-reset event (jqNewJobAdded) left it signalled forever, so every
// jqWorkerSleep poll returned immediately and the two jobqueue workers spun at
// ~93% CPU each (task 78).
extern "C" BOOL PulseEvent(HANDLE handle)
{
    Bo1Handle *h = (Bo1Handle *)handle;
    if (!h || h->type != HT_EVENT) return FALSE;
    pthread_mutex_lock(&h->mutex);
    if (h->waiters > 0)
    {
        if (h->manual)
            ++h->pulse; // waiters compare this; h->signalled stays as it was
        else
            h->signalled = true; // the single waiter consumes it
        pthread_cond_broadcast(&h->cond);
    }
    pthread_mutex_unlock(&h->mutex);
    return TRUE;
}
extern "C" BOOL ResetEvent(HANDLE handle)
{
    Bo1Handle *h = (Bo1Handle *)handle;
    if (!h || h->type != HT_EVENT) return FALSE;
    pthread_mutex_lock(&h->mutex);
    h->signalled = false;
    pthread_mutex_unlock(&h->mutex);
    return TRUE;
}
static int bo1_fd(HANDLE h);
extern "C" BOOL CloseHandle(HANDLE handle)
{
    // File handles are encoded as fd+1 by CreateFileA; kernel-object handles are
    // Bo1Handle pointers. A file fd (3 -> 0x4) must not be dereferenced.
    int fd = bo1_fd(handle);
    if (fd >= 0)
        return close(fd) == 0;
    Bo1Handle *h = (Bo1Handle *)handle;
    if (!h) return FALSE;
    if (h->type == HT_THREAD)
    {
        if (h->thread) pthread_detach(h->thread);
        free(h);
        return TRUE;
    }
    if (h->type == HT_MUTEX)
        pthread_mutex_destroy(&h->mutex);
    else
    {
        pthread_mutex_destroy(&h->mutex);
        pthread_cond_destroy(&h->cond);
    }
    free(h);
    return TRUE;
}
extern "C" DWORD WaitForSingleObject(HANDLE handle, DWORD ms)
{
    Bo1Handle *h = (Bo1Handle *)handle;
    if (!h) return WAIT_OBJECT_0;
    if (h->type == HT_THREAD)
    {
        if (!h->thread) return WAIT_OBJECT_0;
        if (ms == INFINITE)
        {
            pthread_join(h->thread, NULL);
            h->thread = 0;
            return WAIT_OBJECT_0;
        }
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += ms / 1000;
        ts.tv_nsec += (long)(ms % 1000) * 1000000L;
        if (ts.tv_nsec >= 1000000000L) { ts.tv_sec++; ts.tv_nsec -= 1000000000L; }
        int rc = pthread_timedjoin_np(h->thread, NULL, &ts);
        if (rc == 0) { h->thread = 0; return WAIT_OBJECT_0; }
        return WAIT_TIMEOUT;
    }
    if (h->type == HT_MUTEX)
    {
        if (ms == INFINITE) return pthread_mutex_lock(&h->mutex) == 0 ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += ms / 1000;
        ts.tv_nsec += (long)(ms % 1000) * 1000000L;
        if (ts.tv_nsec >= 1000000000L) { ts.tv_sec++; ts.tv_nsec -= 1000000000L; }
        return pthread_mutex_timedlock(&h->mutex, &ts) == 0 ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
    }
    pthread_mutex_lock(&h->mutex);
    const unsigned int pulse0 = h->pulse;
    ++h->waiters;
    if (ms == INFINITE)
    {
        while (!h->signalled && h->pulse == pulse0) pthread_cond_wait(&h->cond, &h->mutex);
    }
    else
    {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += ms / 1000;
        ts.tv_nsec += (long)(ms % 1000) * 1000000L;
        if (ts.tv_nsec >= 1000000000L) { ts.tv_sec++; ts.tv_nsec -= 1000000000L; }
        while (!h->signalled && h->pulse == pulse0)
        {
            if (pthread_cond_timedwait(&h->cond, &h->mutex, &ts) != 0)
            {
                // A pulse can land at the deadline; treat that as signalled.
                if (h->pulse == pulse0)
                {
                    --h->waiters;
                    pthread_mutex_unlock(&h->mutex);
                    return WAIT_TIMEOUT;
                }
                break;
            }
        }
    }
    --h->waiters;
    // A pulse is consumed by the fact that the waiter observed the generation;
    // it must not clear a separate SetEvent that may also be pending.
    if (!h->manual && h->signalled) h->signalled = false;
    pthread_mutex_unlock(&h->mutex);
    return WAIT_OBJECT_0;
}
extern "C" DWORD WaitForMultipleObjects(DWORD count, const HANDLE *handles, BOOL, DWORD ms)
{
    // Poll; the server uses this rarely and mostly with INFINITE.
    DWORD start = GetTickCount();
    for (;;)
    {
        for (DWORD i = 0; i < count; ++i)
        {
            Bo1Handle *h = (Bo1Handle *)handles[i];
            if (h && h->type == HT_EVENT)
            {
                pthread_mutex_lock(&h->mutex);
                bool s = h->signalled;
                if (s && !h->manual) h->signalled = false;
                pthread_mutex_unlock(&h->mutex);
                if (s) return WAIT_OBJECT_0 + i;
            }
        }
        if (ms != INFINITE && GetTickCount() - start >= ms) return WAIT_TIMEOUT;
        Sleep(1);
    }
}

namespace {
struct ThreadStart { DWORD (*fn)(void *); void *arg; Bo1Handle *handle; };
void *bo1_thread_tramp(void *p)
{
    ThreadStart *s = (ThreadStart *)p;
    DWORD r = s->fn ? s->fn(s->arg) : 0;
    Bo1Handle *h = s->handle;
    h->exitCode = r;
    h->finished = true;
    free(s);
    return (void *)(uintptr_t)r;
}
}
extern "C" HANDLE CreateThread(LPSECURITY_ATTRIBUTES, size_t, DWORD (*fn)(void *), void *arg, DWORD, DWORD *id)
{
    Bo1Handle *h = (Bo1Handle *)calloc(1, sizeof(Bo1Handle));
    h->type = HT_THREAD;
    h->exitCode = STILL_ACTIVE;
    ThreadStart *s = (ThreadStart *)calloc(1, sizeof(ThreadStart));
    s->fn = fn;
    s->arg = arg;
    s->handle = h;
    if (pthread_create(&h->thread, NULL, bo1_thread_tramp, s) != 0)
    {
        free(s);
        free(h);
        return NULL;
    }
    if (id) *id = (DWORD)(uintptr_t)h->thread;
    return h;
}
extern "C" BOOL SetThreadPriority(HANDLE, int) { return TRUE; }
extern "C" DWORD SetThreadIdealProcessor(HANDLE, DWORD) { return 0; }
extern "C" HANDLE OpenThread(DWORD, BOOL, DWORD) { return NULL; }
extern "C" DWORD SuspendThread(HANDLE) { return 0; }
extern "C" DWORD ResumeThread(HANDLE) { return 0; }
extern "C" BOOL GetExitCodeThread(HANDLE handle, DWORD *code)
{
    Bo1Handle *h = (Bo1Handle *)handle;
    if (!h || h->type != HT_THREAD) return FALSE;
    *code = h->finished ? h->exitCode : STILL_ACTIVE;
    return TRUE;
}
extern "C" BOOL DuplicateHandle(HANDLE, HANDLE src, HANDLE, HANDLE *dst, DWORD, BOOL, DWORD)
{
    if (dst) *dst = src;
    return TRUE;
}
extern "C" LONG ChangeDisplaySettingsA(void *, DWORD) { return 0; }
extern "C" BOOL EnumThreadWindows(DWORD, WNDENUMPROC, LPARAM) { return FALSE; }
extern "C" HWND GetDesktopWindow(void) { return NULL; }
extern "C" HWND GetActiveWindow(void) { return NULL; }
extern "C" HDC GetDC(HWND) { return NULL; }
extern "C" int ReleaseDC(HWND, HDC) { return 0; }
extern "C" BOOL SetDeviceGammaRamp(HDC, void *) { return FALSE; }
extern "C" int MessageBoxA(HWND, const char *, const char *, UINT) { return 0; }
extern "C" HGLOBAL GlobalAlloc(UINT, size_t size) { return calloc(1, size); }
extern "C" void *GlobalLock(HGLOBAL h) { return h; }
extern "C" BOOL GlobalUnlock(HGLOBAL) { return TRUE; }
extern "C" size_t GlobalSize(HGLOBAL h) { return h ? malloc_usable_size(h) : 0; }
extern "C" BOOL OpenClipboard(HWND) { return FALSE; }
extern "C" BOOL EmptyClipboard(void) { return FALSE; }
extern "C" HANDLE SetClipboardData(UINT, HANDLE) { return NULL; }
extern "C" BOOL CloseClipboard(void) { return FALSE; }
extern "C" int ShowCursor(BOOL) { return 0; }
extern "C" BOOL IsDebuggerPresent(void) { return FALSE; }
extern "C" void RaiseException(DWORD, DWORD, DWORD, const ULONG_PTR *) {}

extern "C" BOOL GetThreadContext(HANDLE, CONTEXT *ctx)
{
    if (ctx) memset(ctx, 0, sizeof(*ctx));
    return FALSE;
}
extern "C" BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX *m)
{
    if (!m) return FALSE;
    memset(m, 0, sizeof(*m));
    m->dwLength = sizeof(*m);
    struct sysinfo si;
    if (sysinfo(&si) == 0)
    {
        m->ullTotalPhys = (ULONGLONG)si.totalram * si.mem_unit;
        m->ullAvailPhys = (ULONGLONG)si.freeram * si.mem_unit;
        m->ullTotalVirtual = m->ullTotalPhys;
        m->ullAvailVirtual = m->ullAvailPhys;
    }
    return TRUE;
}
extern "C" void GlobalMemoryStatus(MEMORYSTATUS *m)
{
    if (!m) return;
    memset(m, 0, sizeof(*m));
    m->dwLength = sizeof(*m);
    struct sysinfo si;
    if (sysinfo(&si) == 0)
    {
        m->dwTotalPhys = (DWORD)((ULONGLONG)si.totalram * si.mem_unit);
        m->dwAvailPhys = (DWORD)((ULONGLONG)si.freeram * si.mem_unit);
        m->dwTotalVirtual = m->dwTotalPhys;
        m->dwAvailVirtual = m->dwAvailPhys;
    }
}
extern "C" DWORD GetCurrentProcessId(void) { return (DWORD)getpid(); }
extern "C" HANDLE OpenProcess(DWORD, BOOL, DWORD) { return GetCurrentProcess(); }
extern "C" BOOL GetProcessMemoryInfo(HANDLE h, PROCESS_MEMORY_COUNTERS *p, DWORD n) { return K32GetProcessMemoryInfo(h, p, n); }
extern "C" HMODULE LoadLibraryA(const char *) { return NULL; }
extern "C" void *GetProcAddress(HMODULE, const char *) { return NULL; }
extern "C" BOOL FreeLibrary(HMODULE) { return TRUE; }
extern "C" BOOL GetProcessAffinityMask(HANDLE, DWORD_PTR *proc, DWORD_PTR *sys)
{
    if (proc) *proc = 1;
    if (sys) *sys = 1;
    return TRUE;
}

extern "C" void InitializeCriticalSection(CRITICAL_SECTION *cs)
{
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&cs->m, &attr);
    pthread_mutexattr_destroy(&attr);
    cs->OwningThread = 0;
    cs->RecursionCount = 0;
}
extern "C" void InitializeCriticalSectionAndSpinCount(CRITICAL_SECTION *cs, DWORD) { InitializeCriticalSection(cs); }
extern "C" void DeleteCriticalSection(CRITICAL_SECTION *cs) { pthread_mutex_destroy(&cs->m); }
extern "C" void EnterCriticalSection(CRITICAL_SECTION *cs)
{
    pthread_mutex_lock(&cs->m);
    cs->OwningThread = (unsigned int)(uintptr_t)pthread_self();
    ++cs->RecursionCount;
}
extern "C" void LeaveCriticalSection(CRITICAL_SECTION *cs)
{
    if (cs->RecursionCount > 0)
        --cs->RecursionCount;
    if (cs->RecursionCount == 0)
        cs->OwningThread = 0;
    pthread_mutex_unlock(&cs->m);
}
extern "C" BOOL TryEnterCriticalSection(CRITICAL_SECTION *cs)
{
    if (pthread_mutex_trylock(&cs->m) != 0)
        return FALSE;
    cs->OwningThread = (unsigned int)(uintptr_t)pthread_self();
    ++cs->RecursionCount;
    return TRUE;
}
extern "C" void InitializeSRWLock(SRWLOCK *l) { pthread_mutex_init(&l->m, NULL); }
extern "C" void AcquireSRWLockExclusive(SRWLOCK *l) { pthread_mutex_lock(&l->m); }
extern "C" void ReleaseSRWLockExclusive(SRWLOCK *l) { pthread_mutex_unlock(&l->m); }
extern "C" void AcquireSRWLockShared(SRWLOCK *l) { pthread_mutex_lock(&l->m); }
extern "C" void ReleaseSRWLockShared(SRWLOCK *l) { pthread_mutex_unlock(&l->m); }
extern "C" void InitializeConditionVariable(CONDITION_VARIABLE *c) { pthread_cond_init(&c->c, NULL); }
extern "C" void WakeConditionVariable(CONDITION_VARIABLE *c) { pthread_cond_signal(&c->c); }
extern "C" void WakeAllConditionVariable(CONDITION_VARIABLE *c) { pthread_cond_broadcast(&c->c); }
extern "C" BOOL SleepConditionVariableCS(CONDITION_VARIABLE *c, CRITICAL_SECTION *cs, DWORD ms)
{
    if (ms == INFINITE) return pthread_cond_wait(&c->c, &cs->m) == 0;
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += ms / 1000;
    ts.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) { ts.tv_sec++; ts.tv_nsec -= 1000000000L; }
    return pthread_cond_timedwait(&c->c, &cs->m, &ts) == 0;
}

extern "C" void timeBeginPeriod(UINT) {}
extern "C" void timeEndPeriod(UINT) {}
extern "C" UINT SetErrorMode(UINT) { return 0; }
extern "C" LPTOP_LEVEL_EXCEPTION_FILTER SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f) { return f; }
extern "C" LONG UnhandledExceptionFilter(EXCEPTION_POINTERS *) { return 1; }

// ---------------------------------------------------------------------------
// File system
// ---------------------------------------------------------------------------
static void bo1_path(char *dst, size_t n, const char *src)
{
    size_t i = 0;
    for (; src && *src && i + 1 < n; ++src)
        dst[i++] = (*src == '\\') ? '/' : *src;
    dst[i] = 0;
}

// universal/com_fileaccess.cpp calls fopen() with engine paths that use the
// Win32 separator. bo1_compat.h maps fopen to this wrapper, so every direct
// fopen in the shared code crosses the same path boundary.
extern "C" FILE *bo1_fopen_native(const char *name, const char *mode)
{
    char p[PATH_MAX];
    bo1_path(p, sizeof(p), name);
    return fopen(p, mode);
}

extern "C" BOOL CreateDirectoryA(const char *path, LPSECURITY_ATTRIBUTES)
{
    char p[PATH_MAX];
    bo1_path(p, sizeof(p), path);
    if (mkdir(p, 0777) == 0) return TRUE;
    return errno == EEXIST;
}
extern "C" HANDLE CreateFileA(const char *name, DWORD access, DWORD, LPSECURITY_ATTRIBUTES, DWORD disp, DWORD, HANDLE)
{
    char p[PATH_MAX];
    bo1_path(p, sizeof(p), name);
    int flags = 0;
    if ((access & GENERIC_READ) && (access & GENERIC_WRITE)) flags |= O_RDWR;
    else if (access & GENERIC_WRITE) flags |= O_WRONLY;
    else flags |= O_RDONLY;
    if (disp == CREATE_ALWAYS) flags |= O_CREAT | O_TRUNC;
    else if (disp == CREATE_NEW) flags |= O_CREAT | O_EXCL;
    else if (disp == OPEN_ALWAYS) flags |= O_CREAT;
    int fd = open(p, flags, 0666);
    if (fd < 0) { g_lastError = errno; return INVALID_HANDLE_VALUE; }
    return (HANDLE)(intptr_t)(fd + 1);
}
static int bo1_fd(HANDLE h)
{
    intptr_t v = (intptr_t)h;
    return (v > 0 && v < 1000000) ? (int)(v - 1) : -1;
}
extern "C" BOOL ReadFile(HANDLE h, void *buf, DWORD n, DWORD *got, LPOVERLAPPED)
{
    int fd = bo1_fd(h);
    ssize_t r = fd >= 0 ? read(fd, buf, n) : -1;
    if (r < 0) { g_lastError = errno; return FALSE; }
    if (got) *got = (DWORD)r;
    return TRUE;
}
extern "C" BOOL WriteFile(HANDLE h, const void *buf, DWORD n, DWORD *written, LPOVERLAPPED)
{
    int fd = bo1_fd(h);
    ssize_t r = fd >= 0 ? write(fd, buf, n) : -1;
    if (r < 0) { g_lastError = errno; return FALSE; }
    if (written) *written = (DWORD)r;
    return TRUE;
}
extern "C" DWORD SetFilePointer(HANDLE h, LONG dist, LONG *high, DWORD method)
{
    int fd = bo1_fd(h);
    if (fd < 0) return (DWORD)-1;
    off_t d = dist;
    if (high) d += ((off_t)*high << 32);
    int whence = method == FILE_BEGIN ? SEEK_SET : method == FILE_END ? SEEK_END : SEEK_CUR;
    off_t r = lseek(fd, d, whence);
    return (DWORD)r;
}
extern "C" BOOL SetEndOfFile(HANDLE h) { int fd = bo1_fd(h); return fd >= 0 && ftruncate(fd, lseek(fd, 0, SEEK_CUR)) == 0; }
extern "C" BOOL FlushFileBuffers(HANDLE h) { int fd = bo1_fd(h); return fd >= 0 && fsync(fd) == 0; }
extern "C" DWORD GetFileSize(HANDLE h, DWORD *high)
{
    int fd = bo1_fd(h);
    struct stat st;
    if (fd < 0 || fstat(fd, &st) != 0) return (DWORD)-1;
    if (high) *high = (DWORD)(st.st_size >> 32);
    return (DWORD)st.st_size;
}
extern "C" DWORD GetFileAttributesA(const char *path)
{
    char p[PATH_MAX];
    bo1_path(p, sizeof(p), path);
    struct stat st;
    if (stat(p, &st) != 0) return INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
extern "C" BOOL SetFileAttributesA(const char *, DWORD) { return TRUE; }
extern "C" BOOL DeleteFileA(const char *path)
{
    char p[PATH_MAX];
    bo1_path(p, sizeof(p), path);
    return unlink(p) == 0;
}
extern "C" BOOL MoveFileA(const char *from, const char *to)
{
    char a[PATH_MAX], b[PATH_MAX];
    bo1_path(a, sizeof(a), from);
    bo1_path(b, sizeof(b), to);
    return rename(a, b) == 0;
}
extern "C" BOOL MoveFileExA(const char *from, const char *to, DWORD)
{
    char a[PATH_MAX], b[PATH_MAX];
    bo1_path(a, sizeof(a), from);
    bo1_path(b, sizeof(b), to);
    return rename(a, b) == 0;
}
extern "C" BOOL CopyFileA(const char *from, const char *to, BOOL failIfExists)
{
    char a[PATH_MAX], b[PATH_MAX];
    bo1_path(a, sizeof(a), from);
    bo1_path(b, sizeof(b), to);
    int in = open(a, O_RDONLY);
    if (in < 0) return FALSE;
    int out = open(b, O_WRONLY | O_CREAT | (failIfExists ? O_EXCL : O_TRUNC), 0666);
    if (out < 0) { close(in); return FALSE; }
    char buf[65536];
    ssize_t n;
    while ((n = read(in, buf, sizeof(buf))) > 0)
        if (write(out, buf, n) != n) { close(in); close(out); return FALSE; }
    close(in); close(out);
    return n >= 0;
}

namespace {
struct FindHandle
{
    glob_t g;
    size_t index;
    bool first;
};
}
extern "C" HANDLE FindFirstFileA(const char *pattern, WIN32_FIND_DATAA *data)
{
    char p[PATH_MAX];
    bo1_path(p, sizeof(p), pattern);
    FindHandle *h = (FindHandle *)calloc(1, sizeof(FindHandle));
    if (glob(p, GLOB_NOSORT, NULL, &h->g) != 0)
    {
        free(h);
        return INVALID_HANDLE_VALUE;
    }
    h->index = 0;
    h->first = true;
    if (h->g.gl_pathc == 0) { globfree(&h->g); free(h); return INVALID_HANDLE_VALUE; }
    // Fill the first entry.
    const char *full = h->g.gl_pathv[0];
    const char *slash = strrchr(full, '/');
    memset(data, 0, sizeof(*data));
    strncpy(data->cFileName, slash ? slash + 1 : full, sizeof(data->cFileName) - 1);
    data->dwFileAttributes = GetFileAttributesA(full);
    return h;
}
extern "C" BOOL FindNextFileA(HANDLE handle, WIN32_FIND_DATAA *data)
{
    FindHandle *h = (FindHandle *)handle;
    if (!h || h->index + 1 >= h->g.gl_pathc) return FALSE;
    ++h->index;
    const char *full = h->g.gl_pathv[h->index];
    const char *slash = strrchr(full, '/');
    memset(data, 0, sizeof(*data));
    strncpy(data->cFileName, slash ? slash + 1 : full, sizeof(data->cFileName) - 1);
    data->dwFileAttributes = GetFileAttributesA(full);
    return TRUE;
}
extern "C" BOOL FindClose(HANDLE handle)
{
    FindHandle *h = (FindHandle *)handle;
    if (!h) return FALSE;
    globfree(&h->g);
    free(h);
    return TRUE;
}

// MSVC CRT _findfirst64i32 family, backed by glob().
namespace {
struct MsFind { glob_t g; size_t index; bool valid; };
MsFind g_msFind[128];
pthread_mutex_t g_msFindLock = PTHREAD_MUTEX_INITIALIZER;
void fill_find(MsFind &h, _finddata64i32_t *data)
{
    const char *full = h.g.gl_pathv[h.index];
    const char *slash = strrchr(full, '/');
    memset(data, 0, sizeof(*data));
    strncpy(data->name, slash ? slash + 1 : full, sizeof(data->name) - 1);
    DWORD a = GetFileAttributesA(full);
    data->attrib = (a == INVALID_FILE_ATTRIBUTES) ? 0 : (a == FILE_ATTRIBUTE_DIRECTORY ? 0x10 : 0);
}
}
extern "C" int _findfirst64i32(const char *pattern, _finddata64i32_t *data)
{
    char p[PATH_MAX];
    bo1_path(p, sizeof(p), pattern);
    pthread_mutex_lock(&g_msFindLock);
    int slot = -1;
    for (int i = 1; i < 128; ++i)
        if (!g_msFind[i].valid) { slot = i; break; }
    if (slot < 0) { pthread_mutex_unlock(&g_msFindLock); return -1; }
    MsFind &h = g_msFind[slot];
    memset(&h, 0, sizeof(h));
    if (glob(p, GLOB_NOSORT, NULL, &h.g) != 0 || h.g.gl_pathc == 0)
    {
        globfree(&h.g);
        pthread_mutex_unlock(&g_msFindLock);
        return -1;
    }
    h.valid = true;
    h.index = 0;
    fill_find(h, data);
    pthread_mutex_unlock(&g_msFindLock);
    return slot;
}
extern "C" int _findnext64i32(int handle, _finddata64i32_t *data)
{
    if (handle <= 0 || handle >= 128) return -1;
    pthread_mutex_lock(&g_msFindLock);
    MsFind &h = g_msFind[handle];
    if (!h.valid || h.index + 1 >= h.g.gl_pathc)
    {
        pthread_mutex_unlock(&g_msFindLock);
        return -1;
    }
    ++h.index;
    fill_find(h, data);
    pthread_mutex_unlock(&g_msFindLock);
    return 0;
}
extern "C" int _findclose(int handle)
{
    if (handle <= 0 || handle >= 128) return -1;
    pthread_mutex_lock(&g_msFindLock);
    MsFind &h = g_msFind[handle];
    if (h.valid) globfree(&h.g);
    memset(&h, 0, sizeof(h));
    pthread_mutex_unlock(&g_msFindLock);
    return 0;
}
extern "C" BOOL SystemParametersInfoA(UINT, UINT, void *, UINT) { return TRUE; }
extern "C" DWORD GetCurrentDirectoryA(DWORD n, char *buf)
{
    if (!getcwd(buf, n)) return 0;
    return (DWORD)strlen(buf);
}
extern "C" BOOL SetCurrentDirectoryA(const char *path)
{
    char p[PATH_MAX];
    bo1_path(p, sizeof(p), path);
    return chdir(p) == 0;
}
extern "C" DWORD GetModuleFileNameA(HMODULE, char *buf, DWORD n)
{
    ssize_t r = readlink("/proc/self/exe", buf, n - 1);
    if (r < 0) { strncpy(buf, "bo1zombies_dedicated", n); return (DWORD)strlen(buf); }
    buf[r] = 0;
    return (DWORD)r;
}
static char g_cmdline[8192];
extern "C" char *GetCommandLineA(void) { return g_cmdline; }
extern "C" void bo1_set_command_line(const char *s)
{
    strncpy(g_cmdline, s, sizeof(g_cmdline) - 1);
    g_cmdline[sizeof(g_cmdline) - 1] = 0;
}
extern "C" DWORD GetEnvironmentVariableA(const char *name, char *buf, DWORD n)
{
    const char *v = getenv(name);
    if (!v) return 0;
    strncpy(buf, v, n - 1);
    buf[n - 1] = 0;
    return (DWORD)strlen(buf);
}
extern "C" BOOL GetSystemTime(SYSTEMTIME *st)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    struct tm tmv;
    gmtime_r(&ts.tv_sec, &tmv);
    st->wYear = tmv.tm_year + 1900; st->wMonth = tmv.tm_mon + 1; st->wDayOfWeek = tmv.tm_wday;
    st->wDay = tmv.tm_mday; st->wHour = tmv.tm_hour; st->wMinute = tmv.tm_min; st->wSecond = tmv.tm_sec;
    st->wMilliseconds = ts.tv_nsec / 1000000;
    return TRUE;
}
extern "C" BOOL GetLocalTime(SYSTEMTIME *st)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    struct tm tmv;
    localtime_r(&ts.tv_sec, &tmv);
    st->wYear = tmv.tm_year + 1900; st->wMonth = tmv.tm_mon + 1; st->wDayOfWeek = tmv.tm_wday;
    st->wDay = tmv.tm_mday; st->wHour = tmv.tm_hour; st->wMinute = tmv.tm_min; st->wSecond = tmv.tm_sec;
    st->wMilliseconds = ts.tv_nsec / 1000000;
    return TRUE;
}

extern "C" HMODULE GetModuleHandleA(const char *) { return NULL; }
extern "C" HANDLE GetCurrentProcess(void) { static int p; return (HANDLE)&p; }
extern "C" BOOL GetProcessTimes(HANDLE, FILETIME *c, FILETIME *, FILETIME *k, FILETIME *u)
{
    memset(c, 0, sizeof(*c)); memset(k, 0, sizeof(*k)); memset(u, 0, sizeof(*u));
    return TRUE;
}
extern "C" BOOL GetThreadTimes(HANDLE, FILETIME *c, FILETIME *, FILETIME *k, FILETIME *u)
{
    memset(c, 0, sizeof(*c)); memset(k, 0, sizeof(*k)); memset(u, 0, sizeof(*u));
    return TRUE;
}
extern "C" BOOL GetSystemTimes(FILETIME *idle, FILETIME *kernel, FILETIME *user)
{
    memset(idle, 0, sizeof(*idle)); memset(kernel, 0, sizeof(*kernel)); memset(user, 0, sizeof(*user));
    return TRUE;
}
extern "C" BOOL ReadFileEx(HANDLE h, void *buf, DWORD n, LPOVERLAPPED ov, void (*completion)(DWORD, DWORD, LPOVERLAPPED))
{
    // Task 70: the database loader issues an overlapped read at overlapped.Offset
    // and then waits with SleepEx(INFINITE, TRUE) for the completion routine.
    // POSIX has no APCs, so the read is performed synchronously here (pread at
    // the requested offset, looped to the full chunk) and the completion routine
    // (a dummy in db_file_load.cpp) is called before returning. SleepEx is a
    // yield on Linux; the data is already in the buffer.
    int fd = bo1_fd(h);
    if (fd < 0)
        return FALSE;
    off_t offset = ov ? ((off_t)ov->Offset | ((off_t)ov->OffsetHigh << 32)) : (off_t)-1;
    DWORD total = 0;
    while (total < n)
    {
        ssize_t r = offset >= 0
            ? pread(fd, (char *)buf + total, n - total, offset + total)
            : read(fd, (char *)buf + total, n - total);
        if (r < 0)
        {
            if (errno == EINTR)
                continue;
            return FALSE;
        }
        if (r == 0)
            break;
        total += (DWORD)r;
    }
    if (completion)
        completion(0, total, ov);
    return TRUE;
}
extern "C" int GetWindowTextA(HWND, char *buf, int n) { if (n) buf[0] = 0; return 0; }
extern "C" LONG GetWindowLongA(HWND, int) { return 0; }
extern "C" LONG SetWindowLongA(HWND, int, LONG v) { return v; }
extern "C" BOOL DestroyWindow(HWND) { return TRUE; }
extern "C" BOOL ShowWindow(HWND, int) { return TRUE; }

// psapi.h
extern "C" BOOL K32GetProcessMemoryInfo(HANDLE, PROCESS_MEMORY_COUNTERS *pmc, DWORD)
{
    memset(pmc, 0, sizeof(*pmc));
    FILE *f = fopen("/proc/self/statm", "r");
    if (f)
    {
        unsigned long total = 0, rss = 0;
        if (fscanf(f, "%lu %lu", &total, &rss) == 2)
        {
            long page = sysconf(_SC_PAGESIZE);
            pmc->WorkingSetSize = (SIZE_T)rss * page;
            pmc->PagefileUsage = (SIZE_T)total * page;
            pmc->PeakWorkingSetSize = pmc->WorkingSetSize;
        }
        fclose(f);
    }
    return TRUE;
}
extern "C" BOOL GetProcessHandleCount(HANDLE, DWORD *count)
{
    if (count) *count = 32;
    return TRUE;
}

// ShlObj.h
extern "C" HRESULT SHGetFolderPathA(HWND, int, HANDLE, DWORD, char *path)
{
    const char *home = getenv("HOME");
    if (!home) home = "/tmp";
    strncpy(path, home, MAX_PATH - 1);
    path[MAX_PATH - 1] = 0;
    return 0;
}

// CryptoAPI fallback (libtomcrypt prefers /dev/urandom on Linux).
extern "C" BOOL CryptAcquireContextA(HCRYPTPROV *, const char *, const char *, ALG_ID, DWORD) { return FALSE; }
extern "C" BOOL CryptGenRandom(HCRYPTPROV, DWORD, BYTE *) { return FALSE; }
extern "C" BOOL CryptReleaseContext(HCRYPTPROV, DWORD) { return TRUE; }

// Winsock helpers
extern "C" int WSAStartup(WORD, WSADATA *d)
{
    if (d) memset(d, 0, sizeof(*d));
    return 0;
}
extern "C" int WSACleanup(void) { return 0; }
extern "C" int WSAGetLastError(void)
{
    // Map the POSIX errno values to the Winsock codes the engine compares
    // against (10035 WSAEWOULDBLOCK is checked on every non-blocking recv).
    switch (errno)
    {
    case EAGAIN: return 10035;
    case EINPROGRESS: return 10036;
    case EALREADY: return 10037;
    case ENOTSOCK: return 10038;
    case EDESTADDRREQ: return 10039;
    case EMSGSIZE: return 10040;
    case EPROTOTYPE: return 10041;
    case ENOPROTOOPT: return 10042;
    case EPROTONOSUPPORT: return 10043;
    case EOPNOTSUPP: return 10045;
    case EAFNOSUPPORT: return 10047;
    case EADDRINUSE: return 10048;
    case EADDRNOTAVAIL: return 10049;
    case ENETDOWN: return 10050;
    case ENETUNREACH: return 10051;
    case ENETRESET: return 10052;
    case ECONNABORTED: return 10053;
    case ECONNRESET: return 10054;
    case ENOBUFS: return 10055;
    case EISCONN: return 10056;
    case ENOTCONN: return 10057;
    case ESHUTDOWN: return 10058;
    case ETIMEDOUT: return 10060;
    case ECONNREFUSED: return 10061;
    case ELOOP: return 10062;
    case ENAMETOOLONG: return 10063;
    case EHOSTDOWN: return 10064;
    case EHOSTUNREACH: return 10065;
    case EINTR: return 10004;
    case EACCES: return 10013;
    case EFAULT: return 10014;
    case EINVAL: return 10022;
    case EMFILE: return 10024;
    default: return errno;
    }
}
extern "C" void WSASetLastError(int e) { errno = e; }
extern "C" const char *WSAStrError(int e) { return strerror(e); }
extern "C" int closesocket(SOCKET s) { return close(s); }
extern "C" int ioctlsocket(SOCKET s, long cmd, u_long *arg)
{
#ifdef FIONBIO
    // The engine passes the Win32 FIONBIO value (0x8004667E) literally.
    if ((unsigned long)cmd == 0x8004667Eul)
        cmd = FIONBIO;
#endif
    return ioctl(s, cmd, arg);
}
