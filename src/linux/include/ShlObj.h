#pragma once
// Task 70: shell folder helper used by universal/com_files.cpp.
#include <windows.h>

#define CSIDL_PERSONAL 5
#define CSIDL_LOCAL_APPDATA 28
#define CSIDL_APPDATA 26
#define CSIDL_MYDOCUMENTS CSIDL_PERSONAL

#ifdef __cplusplus
extern "C" {
#endif
HRESULT SHGetFolderPathA(HWND hwnd, int csidl, HANDLE token, DWORD flags, char *path);
#ifdef __cplusplus
}
#endif
