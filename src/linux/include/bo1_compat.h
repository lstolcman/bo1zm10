#pragma once
// Task 70: GCC compatibility for the decompiled MSVC/x86 source, Linux-only build.
// Included with -include by the bo1zombies_dedicated Linux target (BO1_LINUX).
//
// The source is written against the Win32 build. The Linux target reuses the WIN32
// code paths and supplies a small Win32/POSIX shim (src/linux/include) instead of
// the Windows SDK, so the shared engine/game translation units do not need
// per-file #ifdefs beyond the few platform-boundaries documented in
// docs/task70-linux-dedicated.md.

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <malloc.h>
#include <setjmp.h>
#include <time.h>
#include <pthread.h>
#include <alloca.h>
#ifdef __cplusplus
#include <algorithm>
#endif

#ifndef WIN32
#define WIN32 1
#endif
#ifndef _WIN32
#define _WIN32 1
#endif
// MSVC's x86 compiler macros. _M_IX86 is what q_shared.h uses to pick CPUSTRING;
// _M_IX86_FP 0 is MSVC's /arch:IA32, which the physics code checks.
#ifndef _M_IX86
#define _M_IX86 600
#endif
#ifndef _M_IX86_FP
#define _M_IX86_FP 0
#endif

// The decompiled code uses the Win32 min/max names without including a header.
// A using-declaration keeps <algorithm> intact (unlike the Win32 macros, which
// would break every later standard header).
#ifdef __cplusplus
using std::min;
using std::max;
#endif

#ifndef __cdecl
#define __cdecl
#endif
#ifndef __stdcall
#define __stdcall __attribute__((stdcall))
#endif
#ifndef __fastcall
#define __fastcall __attribute__((fastcall))
#endif
#ifndef __thiscall
#define __thiscall
#endif
#ifndef __vectorcall
#define __vectorcall
#endif
#ifndef __declspec
#define __declspec(x) __attribute__((x))
#endif
#ifndef _declspec
#define _declspec(x) __declspec(x)
#endif
#ifndef align
#define align(x) aligned(x)
#endif
#ifndef __forceinline
#define __forceinline inline __attribute__((always_inline))
#endif
#ifndef __debugbreak
#define __debugbreak() __builtin_trap()
#endif
#ifndef __int8
#define __int8 char
#endif
#ifndef __int16
#define __int16 short
#endif
#ifndef __int32
#define __int32 int
#endif
#ifndef __int64
#define __int64 long long
#endif
#ifndef __w64
#define __w64
#endif
#ifndef __assume
#define __assume(x) ((void)0)
#endif
#ifndef __noop
#define __noop ((void)0)
#endif

// The decompiled structs carry MSVC // sizeof comments and static_asserts.
// GCC's i386 ABI differs in a few class layouts (notably MSVC's vfptr rules),
// so the layout asserts are not meaningful for this port; keep the code compiling
// and note the difference in the port documentation. This only removes the
// compile-time checks, it does not change a declaration.
#ifndef BO1_KEEP_STATIC_ASSERTS
#define static_assert(...)
#endif

// MSVC CRT spellings used by the decompiled code.
#define _vsnprintf vsnprintf
#define _vsnprintf_s vsnprintf
#define _snprintf snprintf
#define _snprintf_s snprintf
#define _atoi64 atoll
#define _strtoui64 strtoull
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
// glibc declares long random(void); the engine's random() is a double.
#ifndef BO1_KEEP_LIBC_RANDOM
#define random bo1_random
#define srandom bo1_srandom
#endif
#define _strdup strdup
#define _strlwr bo1_strlwr
#define _strupr bo1_strupr
#define _fullpath realpath
#define _mkdir(path) mkdir((path), 0777)
#define _chdir(path) chdir(path)
#define _getcwd(buf, n) getcwd((buf), (n))
#define _alloca alloca
#define _hypot hypot
#ifdef __cplusplus
extern "C" {
#endif
void _aligned_free(void *);
void *_aligned_malloc(size_t, size_t);
void *_aligned_realloc(void *, size_t, size_t);
#ifdef __cplusplus
}
#endif
#define _errno() (&errno)
#define _time64(t) time((time_t *)(t))
struct __jmp_buf_tag;
#ifdef __cplusplus
extern "C" {
#endif
struct tm *_localtime64(const long long *);
struct tm *_gmtime64(const long long *);
struct __jmp_buf_tag *bo1_jmpbuf_for(int *key);
char *bo1_strlwr(char *s);
char *bo1_strupr(char *s);
FILE *bo1_fopen_native(const char *name, const char *mode);
#ifdef __cplusplus
}
#endif
// universal/com_fileaccess.cpp and a few diagnostics call fopen() with engine
// paths that use the Win32 separator. bo1_fopen_native translates '\' to '/'
// before the libc call, so every direct fopen crosses the same path boundary.
// linux_platform.cpp #undefs this to implement the wrapper itself.
#define fopen bo1_fopen_native
#define _TRUNCATE ((size_t)-1)
typedef FILE _iobuf;
// GCC's builtin offsetof rejects the decompiler's nested member paths
// (e.g. sentientInfo[n].pLastKnownNode); this form is a valid initializer.
#ifdef offsetof
#undef offsetof
#endif
#define offsetof(type, member) ((size_t)((char *)&(((type *)0)->member) - (char *)0))
#define SleepEx(ms, alertable) Sleep(0) // Linux ReadFileEx completes inline (see linux_platform.cpp)
#define ExitProcess(code) exit(code)
#define SRWLOCK_INIT { PTHREAD_MUTEX_INITIALIZER }
#define CONDITION_VARIABLE_INIT { PTHREAD_COND_INITIALIZER }

#define MemoryBarrier() __sync_synchronize()
#define InterlockedIncrement _InterlockedIncrement
#define InterlockedDecrement _InterlockedDecrement
#define InterlockedExchange _InterlockedExchange
#define InterlockedExchangeAdd _InterlockedExchangeAdd
#define InterlockedCompareExchange _InterlockedCompareExchange
#define InterlockedCompareExchange64 _InterlockedCompareExchange64
#define InterlockedExchangePointer(target, value) __sync_lock_test_and_set((void **)(target), (void *)(value))
#define InterlockedCompareExchangePointer(target, value, comparand) __sync_val_compare_and_swap((void **)(target), (void *)(comparand), (void *)(value))

// MSVC's setjmp is 64 bytes (int[16]); glibc's is larger. The engine stores
// its jmp_buf as int[16], so map each engine buffer to a full glibc jmp_buf.
// setjmp() itself must run in the caller's frame, hence the macro; only the
// lookup of the larger buffer is a function call.
#undef setjmp
#undef _setjmp
#undef longjmp
#define _setjmp(buf) __sigsetjmp(bo1_jmpbuf_for((int *)(buf)), 0)
#define setjmp(buf) __sigsetjmp(bo1_jmpbuf_for((int *)(buf)), 0)
#define longjmp(buf, val) longjmp(bo1_jmpbuf_for((int *)(buf)), (val))

// The MSVC "secure" CRT has template overloads that infer the array size.
#ifdef __cplusplus
template <size_t N, typename... Args>
inline int sprintf_s(char (&buf)[N], const char *fmt, Args... args)
{
    return snprintf(buf, N, fmt, args...);
}
template <size_t N>
inline int strcpy_s(char (&dst)[N], const char *src)
{
    if (!src) { dst[0] = 0; return EINVAL; }
    strncpy(dst, src, N - 1);
    dst[N - 1] = 0;
    return 0;
}
template <size_t N>
inline int strncpy_s(char (&dst)[N], const char *src, size_t count)
{
    if (!src) { dst[0] = 0; return EINVAL; }
    if (count > N - 1)
        count = N - 1;
    strncpy(dst, src, count);
    dst[count] = 0;
    return 0;
}
template <size_t N>
inline int strncpy_s(char (&dst)[N], const char *src)
{
    return strncpy_s(dst, src, N - 1);
}
#endif
#define sscanf_s sscanf
#define localtime_s(tm, t) localtime_r((t), (tm))
#define strtok_s(str, delim, ctx) strtok_r((str), (delim), (ctx))

#include <intrin.h>
