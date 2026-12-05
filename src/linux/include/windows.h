#pragma once
// Task 70: minimal Win32 type/API surface for the Linux 32-bit dedicated server.
//
// This file is only on the include path of the Linux target (target_include_directories
// BEFORE ... src/linux/include). The Windows client and the Windows dedicated target
// keep the real Windows SDK. The declarations here are the exact subset the
// server-side translation units use; the implementations live in
// src/linux/linux_platform.cpp, linux_console.cpp and linux_main.cpp.
//
// No renderer type is implemented here. The D3D pointer/enum types that shared
// headers mention come from bo1_d3d_types.h (see docs/task70-linux-dedicated.md).

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <malloc.h>

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef ARRAYSIZE
#define ARRAYSIZE(a) (sizeof(a) / sizeof((a)[0]))
#endif
#ifndef _countof
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#endif
#ifndef _errno
#define _errno errno
#endif

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned int DWORD;
typedef unsigned int UINT;
typedef int INT;
typedef long LONG;
typedef unsigned long ULONG;
typedef unsigned long long ULONGLONG;
typedef long long LONGLONG;
typedef void *LPVOID;
typedef const void *LPCVOID;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef DWORD *LPDWORD;
typedef void *HANDLE;
typedef void *HMODULE;
struct HWND__;
struct HINSTANCE__;
struct HDC__;
struct HMONITOR__;
struct HFONT__;
struct HBRUSH__;
struct HICON__;
struct HCURSOR__;
struct HMENU__;
typedef struct HWND__ *HWND;
typedef struct HINSTANCE__ *HINSTANCE;
typedef struct HDC__ *HDC;
typedef struct HMONITOR__ *HMONITOR;
typedef struct HFONT__ *HFONT;
typedef struct HBRUSH__ *HBRUSH;
typedef struct HICON__ *HICON;
typedef struct HCURSOR__ *HCURSOR;
typedef struct HMENU__ *HMENU;
typedef size_t SIZE_T;
typedef intptr_t INT_PTR;
typedef uintptr_t UINT_PTR;
typedef intptr_t LONG_PTR;
typedef uintptr_t ULONG_PTR;
typedef unsigned char byte;
typedef unsigned short word;
typedef FILE _iobuf;
typedef long HRESULT_FROM_WIN32_TYPE;

#define WINAPI
#define CALLBACK
#define MAX_PATH 260
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define INVALID_SOCKET (~0u)
#define SOCKET_ERROR (-1)
#define INFINITE 0xFFFFFFFF
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258
#define WAIT_ABANDONED 128
#define MAXIMUM_WAIT_OBJECTS 64
#define THREAD_SUSPEND_RESUME 0x0002
#define THREAD_GET_CONTEXT 0x0008
#define CONTEXT_CONTROL 0x00010001
#define CONTEXT_INTEGER 0x00010002
#define CONTEXT_SEGMENTS 0x00010004
#define CONTEXT_FLOATING_POINT 0x00010008
#define CONTEXT_DEBUG_REGISTERS 0x00010010
#define CONTEXT_FULL (CONTEXT_CONTROL | CONTEXT_INTEGER | CONTEXT_FLOATING_POINT)
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define SERVICE_WIN32_OWN_PROCESS 0x10
#define S_OK 0
#define E_FAIL ((HRESULT)0x80004005)
#define E_INVALIDARG ((HRESULT)0x80070057)
#define E_NOTIMPL ((HRESULT)0x80004001)
#define SUCCEEDED(hr) ((HRESULT)(hr) >= 0)
#define FAILED(hr) ((HRESULT)(hr) < 0)

typedef struct { DWORD dwLowDateTime; DWORD dwHighDateTime; } FILETIME;
typedef FILETIME _FILETIME;
typedef struct { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
typedef SYSTEMTIME _SYSTEMTIME;
typedef struct { DWORD LowPart; LONG HighPart; } LUID;
typedef struct { DWORD PrivilegeCount; LUID Luid; DWORD Attributes; } LUID_AND_ATTRIBUTES;
typedef struct { DWORD PrivilegeCount; LUID_AND_ATTRIBUTES Privileges[1]; } TOKEN_PRIVILEGES, _TOKEN_PRIVILEGES, *PTOKEN_PRIVILEGES;
typedef int HRESULT;
typedef intptr_t LRESULT;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef void VOID;
typedef struct _GUID { DWORD Data1; WORD Data2; WORD Data3; BYTE Data4[8]; } GUID, _GUID;
typedef const GUID *LPCGUID;
#ifdef __cplusplus
typedef const GUID &REFGUID;
typedef const GUID &REFIID;
#endif
typedef struct tagRECT { LONG left, top, right, bottom; } RECT, *LPRECT;
typedef struct tagPOINT { LONG x, y; } POINT, *LPPOINT;
typedef struct tagMSG { HWND hwnd; UINT message; UINT_PTR wParam; LONG_PTR lParam; DWORD time; POINT pt; } MSG, *LPMSG;
typedef BOOL (*WNDENUMPROC)(HWND, LPARAM);
typedef void *HGLOBAL;
typedef union _LARGE_INTEGER { struct { DWORD LowPart; LONG HighPart; }; LONGLONG QuadPart; } LARGE_INTEGER, *PLARGE_INTEGER;
typedef struct { DWORD dwFileAttributes; FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime; DWORD nFileSizeHigh, nFileSizeLow; DWORD dwReserved0, dwReserved1; char cFileName[260]; char cAlternateFileName[14]; } WIN32_FIND_DATAA, *LPWIN32_FIND_DATAA;
typedef WIN32_FIND_DATAA _WIN32_FIND_DATAA;
typedef struct { DWORD dwOemId; DWORD dwPageSize; LPVOID lpMinimumApplicationAddress; LPVOID lpMaximumApplicationAddress; DWORD dwActiveProcessorMask; DWORD dwNumberOfProcessors; DWORD dwProcessorType; DWORD dwAllocationGranularity; WORD wProcessorLevel; WORD wProcessorRevision; } SYSTEM_INFO, _SYSTEM_INFO;
typedef DWORD (*LPTHREAD_START_ROUTINE)(void *);
typedef struct _MEMORY_BASIC_INFORMATION { LPVOID BaseAddress; LPVOID AllocationBase; DWORD AllocationProtect; DWORD RegionSize; DWORD State; DWORD Protect; DWORD Type; } MEMORY_BASIC_INFORMATION, *PMEMORY_BASIC_INFORMATION;
// OwningThread/RecursionCount are the two Win32 fields universal/win_common.cpp reads
// for its leaked-critical-section diagnostic. The mutex itself is POSIX.
typedef struct { pthread_mutex_t m; volatile unsigned int OwningThread; volatile int RecursionCount; } CRITICAL_SECTION;
typedef CRITICAL_SECTION _RTL_CRITICAL_SECTION;
typedef CRITICAL_SECTION *LPCRITICAL_SECTION;
typedef struct { pthread_mutex_t m; } SRWLOCK, *PSRWLOCK;
typedef struct { pthread_cond_t c; } CONDITION_VARIABLE, *PCONDITION_VARIABLE;
typedef struct { void *Ptr; } INIT_ONCE;
typedef struct _EXCEPTION_POINTERS { void *ExceptionRecord; void *ContextRecord; } EXCEPTION_POINTERS, *PEXCEPTION_POINTERS;
typedef LONG (*LPTOP_LEVEL_EXCEPTION_FILTER)(EXCEPTION_POINTERS *);
typedef struct _CONTEXT { DWORD ContextFlags; DWORD Eip; DWORD Esp; DWORD Ebp; DWORD Ebx; DWORD Esi; DWORD Edi; } CONTEXT;
typedef struct _MEMORYSTATUS { DWORD dwLength; DWORD dwMemoryLoad; DWORD dwTotalPhys; DWORD dwAvailPhys; DWORD dwTotalPageFile; DWORD dwAvailPageFile; DWORD dwTotalVirtual; DWORD dwAvailVirtual; } MEMORYSTATUS, _MEMORYSTATUS;
typedef struct _MEMORYSTATUSEX { DWORD dwLength; DWORD dwMemoryLoad; ULONGLONG ullTotalPhys; ULONGLONG ullAvailPhys; ULONGLONG ullTotalPageFile; ULONGLONG ullAvailPageFile; ULONGLONG ullTotalVirtual; ULONGLONG ullAvailVirtual; ULONGLONG ullAvailExtendedVirtual; } MEMORYSTATUSEX;
typedef const char *PCSTR;
typedef unsigned long long DWORD64;
typedef unsigned long long ULONG64;
typedef unsigned long long *PDWORD64;
typedef struct _SYMBOL_INFO { ULONG SizeOfStruct; ULONG TypeIndex; ULONG64 Reserved[2]; ULONG Index; ULONG Size; ULONG64 ModBase; ULONG Flags; ULONG64 Value; ULONG64 Address; ULONG Register; ULONG Scope; ULONG Tag; ULONG NameLen; ULONG MaxNameLen; char Name[1]; } SYMBOL_INFO, *PSYMBOL_INFO;
typedef struct _IMAGEHLP_LINE64 { DWORD SizeOfStruct; void *Key; DWORD LineNumber; char *FileName; DWORD64 Address; } IMAGEHLP_LINE64;

typedef struct _finddata64i32_t
{
    unsigned int attrib;
    long long time_create;
    long long time_access;
    long long time_write;
    long long size;
    char name[260];
} _finddata64i32_t;
#ifdef __cplusplus
extern "C" {
#endif
int _findfirst64i32(const char *pattern, _finddata64i32_t *data);
int _findnext64i32(int handle, _finddata64i32_t *data);
int _findclose(int handle);
#ifdef __cplusplus
}
#endif
typedef void *PVOID;
typedef long long LONG64;
typedef uintptr_t DWORD_PTR;
typedef struct _SECURITY_ATTRIBUTES { DWORD nLength; LPVOID lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;
typedef struct _OVERLAPPED { ULONG_PTR Internal; ULONG_PTR InternalHigh; union { struct { DWORD Offset; DWORD OffsetHigh; }; PVOID Pointer; }; HANDLE hEvent; } OVERLAPPED, *LPOVERLAPPED;

#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_WRITECOPY 0x08
#define PAGE_EXECUTE 0x10
#define PAGE_EXECUTE_READ 0x20
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_EXECUTE_WRITECOPY 0x80
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_DECOMMIT 0x4000
#define MEM_RELEASE 0x8000
#define MEM_FREE 0x10000
#define MEM_PRIVATE 0x20000
#define MEM_MAPPED 0x40000
#define MEM_IMAGE 0x1000000
#define FILE_ATTRIBUTE_READONLY 0x1
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define GENERIC_READ 0x80000000
#define GENERIC_WRITE 0x40000000
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define CREATE_ALWAYS 2
#define CREATE_NEW 1
#define TRUNCATE_EXISTING 5
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define MOVEFILE_REPLACE_EXISTING 1
#define SEM_FAILCRITICALERRORS 1
#define SEM_NOOPENFILEERRORBOX 0x8000
#define EXCEPTION_EXECUTE_HANDLER 1
#define EXCEPTION_CONTINUE_SEARCH 0
#define EXCEPTION_CONTINUE_EXECUTION (-1)
#define THREAD_PRIORITY_LOWEST (-2)
#define THREAD_PRIORITY_BELOW_NORMAL (-1)
#define THREAD_PRIORITY_NORMAL 0
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_HIGHEST 2
#define CREATE_SUSPENDED 4
#define STILL_ACTIVE 259

#ifdef __cplusplus
extern "C" {
#endif
void bo1_set_command_line(const char *s);
void Sleep(DWORD ms);
DWORD GetTickCount(void);
DWORD timeGetTime(void);
DWORD GetCurrentThreadId(void);
void GetSystemInfo(SYSTEM_INFO *);
void *VirtualAlloc(void *, size_t, DWORD, DWORD);
BOOL VirtualFree(void *, size_t, DWORD);
size_t VirtualQuery(const void *, MEMORY_BASIC_INFORMATION *, size_t);
BOOL QueryPerformanceCounter(LARGE_INTEGER *);
BOOL QueryPerformanceFrequency(LARGE_INTEGER *);
void OutputDebugStringA(const char *);
DWORD GetLastError(void);
void SetLastError(DWORD);
void *malloc(size_t);
void free(void *);
char *_ui64toa(unsigned long long, char *, int);
char *_itoa(int, char *, int);
char *_ltoa(long, char *, int);
char *_ultoa(unsigned long, char *, int);
int sprintf_s(char *, size_t, const char *, ...);
int vsprintf_s(char *, size_t, const char *, __builtin_va_list);
int strcpy_s(char *, size_t, const char *);
int strncpy_s(char *, size_t, const char *, size_t);
int strcat_s(char *, size_t, const char *);
int memcpy_s(void *, size_t, const void *, size_t);
int fopen_s(FILE **, const char *, const char *);
BOOL CreateDirectoryA(const char *, LPSECURITY_ATTRIBUTES);
HANDLE CreateFileA(const char *, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
BOOL ReadFile(HANDLE, void *, DWORD, DWORD *, LPOVERLAPPED);
BOOL WriteFile(HANDLE, const void *, DWORD, DWORD *, LPOVERLAPPED);
DWORD SetFilePointer(HANDLE, LONG, LONG *, DWORD);
BOOL SetEndOfFile(HANDLE);
BOOL FlushFileBuffers(HANDLE);
DWORD GetFileSize(HANDLE, DWORD *);
DWORD GetFileAttributesA(const char *);
BOOL SetFileAttributesA(const char *, DWORD);
BOOL DeleteFileA(const char *);
BOOL MoveFileA(const char *, const char *);
BOOL MoveFileExA(const char *, const char *, DWORD);
BOOL CopyFileA(const char *, const char *, BOOL);
HANDLE FindFirstFileA(const char *, WIN32_FIND_DATAA *);
BOOL FindNextFileA(HANDLE, WIN32_FIND_DATAA *);
BOOL FindClose(HANDLE);
DWORD GetCurrentDirectoryA(DWORD, char *);
BOOL SetCurrentDirectoryA(const char *);
DWORD GetModuleFileNameA(HMODULE, char *, DWORD);
HMODULE GetModuleHandleA(const char *);
HMODULE LoadLibraryA(const char *);
void *GetProcAddress(HMODULE, const char *);
BOOL FreeLibrary(HMODULE);
HANDLE GetCurrentThread(void);
BOOL GetThreadContext(HANDLE, CONTEXT *);
LONG ChangeDisplaySettingsA(void *, DWORD);
BOOL EnumThreadWindows(DWORD, WNDENUMPROC, LPARAM);
HWND GetDesktopWindow(void);
HWND GetActiveWindow(void);
HDC GetDC(HWND);
int ReleaseDC(HWND, HDC);
BOOL SetDeviceGammaRamp(HDC, void *);
BOOL SystemParametersInfoA(UINT, UINT, void *, UINT);
int MessageBoxA(HWND, const char *, const char *, UINT);
HGLOBAL GlobalAlloc(UINT, size_t);
void *GlobalLock(HGLOBAL);
BOOL GlobalUnlock(HGLOBAL);
size_t GlobalSize(HGLOBAL);
BOOL OpenClipboard(HWND);
BOOL EmptyClipboard(void);
HANDLE SetClipboardData(UINT, HANDLE);
BOOL CloseClipboard(void);
int ShowCursor(BOOL);
BOOL IsDebuggerPresent(void);
void RaiseException(DWORD, DWORD, DWORD, const ULONG_PTR *);
BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX *);
void GlobalMemoryStatus(MEMORYSTATUS *);
DWORD GetCurrentProcessId(void);
HANDLE OpenProcess(DWORD, BOOL, DWORD);
DWORD SetThreadIdealProcessor(HANDLE, DWORD);
BOOL GetProcessAffinityMask(HANDLE, DWORD_PTR *, DWORD_PTR *);
LONG SetWindowLongA(HWND, int, LONG);
HANDLE OpenThread(DWORD, BOOL, DWORD);
BOOL GetSystemTimes(FILETIME *, FILETIME *, FILETIME *);
int GetWindowTextA(HWND, char *, int);
LONG GetWindowLongA(HWND, int);
BOOL DuplicateHandle(HANDLE, HANDLE, HANDLE, HANDLE *, DWORD, BOOL, DWORD);
BOOL GetThreadTimes(HANDLE, FILETIME *, FILETIME *, FILETIME *, FILETIME *);
BOOL ReadFileEx(HANDLE, void *, DWORD, LPOVERLAPPED, void (*)(DWORD, DWORD, LPOVERLAPPED));
char *GetCommandLineA(void);
DWORD GetEnvironmentVariableA(const char *, char *, DWORD);
BOOL GetSystemTime(SYSTEMTIME *);
BOOL GetLocalTime(SYSTEMTIME *);
HANDLE GetCurrentProcess(void);
BOOL GetProcessTimes(HANDLE, FILETIME *, FILETIME *, FILETIME *, FILETIME *);
HANDLE CreateMutexA(LPSECURITY_ATTRIBUTES, BOOL, const char *);
BOOL ReleaseMutex(HANDLE);
HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL, BOOL, const char *);
BOOL SetEvent(HANDLE);
BOOL ResetEvent(HANDLE);
BOOL PulseEvent(HANDLE);
BOOL CloseHandle(HANDLE);
DWORD WaitForSingleObject(HANDLE, DWORD);
DWORD WaitForMultipleObjects(DWORD, const HANDLE *, BOOL, DWORD);
HANDLE CreateThread(LPSECURITY_ATTRIBUTES, size_t, DWORD (*)(void *), void *, DWORD, DWORD *);
BOOL SetThreadPriority(HANDLE, int);
DWORD SuspendThread(HANDLE);
DWORD ResumeThread(HANDLE);
BOOL GetExitCodeThread(HANDLE, DWORD *);
void InitializeCriticalSection(CRITICAL_SECTION *);
void InitializeCriticalSectionAndSpinCount(CRITICAL_SECTION *, DWORD);
void DeleteCriticalSection(CRITICAL_SECTION *);
void EnterCriticalSection(CRITICAL_SECTION *);
void LeaveCriticalSection(CRITICAL_SECTION *);
BOOL TryEnterCriticalSection(CRITICAL_SECTION *);
void InitializeSRWLock(SRWLOCK *);
void AcquireSRWLockExclusive(SRWLOCK *);
void ReleaseSRWLockExclusive(SRWLOCK *);
void AcquireSRWLockShared(SRWLOCK *);
void ReleaseSRWLockShared(SRWLOCK *);
void InitializeConditionVariable(CONDITION_VARIABLE *);
void WakeConditionVariable(CONDITION_VARIABLE *);
void WakeAllConditionVariable(CONDITION_VARIABLE *);
BOOL SleepConditionVariableCS(CONDITION_VARIABLE *, CRITICAL_SECTION *, DWORD);
BOOL DestroyWindow(HWND);
BOOL ShowWindow(HWND, int);
void timeBeginPeriod(UINT);
void timeEndPeriod(UINT);
UINT SetErrorMode(UINT);
LPTOP_LEVEL_EXCEPTION_FILTER SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER);
LONG UnhandledExceptionFilter(EXCEPTION_POINTERS *);
#ifdef __cplusplus
}
#endif

// The engine expects the Winsock types from the Windows headers.
#include <winsock2.h>
