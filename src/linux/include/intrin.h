#pragma once
// Task 70: MSVC intrinsic compatibility for GCC on Linux (x86-32).
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include <sched.h>
#include <xmmintrin.h>
#include <emmintrin.h>
#include <mmintrin.h>
#include <pmmintrin.h>
#include <tmmintrin.h>
#include <smmintrin.h>

static inline unsigned long long __rdtsc(void)
{
    unsigned int lo, hi;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((unsigned long long)hi << 32) | lo;
}

static inline void _ReadWriteBarrier(void) { __asm__ __volatile__("" ::: "memory"); }
static inline long _InterlockedIncrement(volatile long *p) { return __sync_add_and_fetch(p, 1); }
static inline long _InterlockedDecrement(volatile long *p) { return __sync_sub_and_fetch(p, 1); }
static inline long _InterlockedExchange(volatile long *p, long v) { return __sync_lock_test_and_set(p, v); }
static inline long _InterlockedExchangeAdd(volatile long *p, long v) { return __sync_fetch_and_add(p, v); }
static inline long _InterlockedCompareExchange(volatile long *p, long v, long c) { return __sync_val_compare_and_swap(p, c, v); }
static inline long _InterlockedOr(volatile long *p, long v) { return __sync_fetch_and_or(p, v); }
static inline long _InterlockedAnd(volatile long *p, long v) { return __sync_fetch_and_and(p, v); }
#ifdef __cplusplus
// C++ overloads; C has no overloading and the engine's C files do not use these.
static inline unsigned int _InterlockedIncrement(volatile unsigned int *p) { return __sync_add_and_fetch(p, 1); }
static inline unsigned int _InterlockedDecrement(volatile unsigned int *p) { return __sync_sub_and_fetch(p, 1); }
static inline unsigned long _InterlockedExchangeAdd(volatile unsigned long *p, unsigned long v) { return __sync_fetch_and_add(p, v); }
static inline unsigned int _InterlockedExchangeAdd(volatile unsigned int *p, unsigned int v) { return __sync_fetch_and_add(p, v); }
static inline unsigned long long _InterlockedExchangeAdd(volatile unsigned long long *p, unsigned int v) { return __sync_fetch_and_add(p, v); }
static inline unsigned long _InterlockedCompareExchange(volatile unsigned long *p, unsigned long v, unsigned long c) { return __sync_val_compare_and_swap(p, c, v); }
static inline unsigned int _InterlockedCompareExchange(volatile unsigned int *p, unsigned int v, unsigned int c) { return __sync_val_compare_and_swap(p, c, v); }
#endif
static inline long long _InterlockedCompareExchange64(volatile long long *p, long long v, long long c) { return __sync_val_compare_and_swap(p, c, v); }
static inline long long _InterlockedExchange64(volatile long long *p, long long v) { return __sync_lock_test_and_set(p, v); }
static inline long long InterlockedExchange64(volatile long long *p, long long v) { return __sync_lock_test_and_set(p, v); }
static inline unsigned char _BitScanForward(unsigned long *i, unsigned long m) { if (!m) return 0; *i = __builtin_ctzl(m); return 1; }
static inline unsigned char _BitScanReverse(unsigned long *i, unsigned long m) { if (!m) return 0; *i = 31 - __builtin_clzl(m); return 1; }
static inline void *_ReturnAddress(void) { return __builtin_return_address(0); }
static inline void SwitchToThread(void) { sched_yield(); }
// Windows keeps the current thread id at FS:[0x24]; the profile code only uses
// this to tell the main thread from worker threads, so the pthread id is enough.
static inline unsigned long __readfsdword(unsigned long off)
{
    if (off == 0x24)
        return (unsigned long)(uintptr_t)pthread_self();
    return 0;
}
