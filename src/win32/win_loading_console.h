#pragma once

#include <Windows.h>

// Task 92: loading-time GDI console overlay. The render thread's loading pump calls the tick and
// routes keyboard/wheel/window messages here while the main thread is inside a map load. The
// overlay is a WS_CHILD GDI window over the game client; it never calls D3D/SCR_UpdateScreen or
// Present. Output/input/scroll are the existing console state under CRITSECT_CONSOLE. Typed
// commands are logged immediately and queued in a loading-side pending list; the main thread
// flushes them into Cbuf (Con_Restricted_AddBuf) once the load ends, and an open overlay hands off
// to the normal in-game console (keyCatchers bit 1) on that frame.
void __cdecl Sys_LoadingConsoleTick();
bool __cdecl Sys_LoadingConsoleKeyDown(WPARAM vk, bool shift, bool ctrl, bool alt, bool repeat);
void __cdecl Sys_LoadingConsoleChar(int ch);
bool __cdecl Sys_LoadingConsoleWheel(int delta);
void __cdecl Sys_LoadingConsoleOwnerMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
void __cdecl Sys_LoadingConsoleOnMainFrame();
void __cdecl Sys_LoadingConsoleRenderThreadFrame();
bool __cdecl Sys_LoadingConsoleIsOpen();
