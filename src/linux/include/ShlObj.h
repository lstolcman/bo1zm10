#pragma once
// Win32 shell helper surface used by universal/com_files.cpp on the Linux build.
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
