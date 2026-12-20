#include "win_wndproc.h"
#include <client/client.h>
#include <gfx_d3d/r_init.h>
#include "win_main.h"
#include "win_input.h"
#include "win_loading_console.h" // Task 92: loading console overlay
#include <gfx_d3d/r_dvars.h>
#include <client/cl_keys.h>
#include <universal/com_memory.h>
#include <cgame_mp/cg_newDraw_mp.h>
#include <gfx_d3d/rb_backend.h>
#include <qcommon/threads.h>
#include <win32/win_shared.h>

// Task 27: true between WM_ENTERSIZEMOVE and WM_EXITSIZEMOVE, i.e. while the user drags the frame or
// the title bar of the normal windowed frame. WM_SIZE is then ignored and the client rect is applied
// once when the drag ends (win_wndproc.cpp, case 0x232).
static bool s_bo1InSizeMove;

unsigned __int8 virtualKeyConvert[146][2] =
{
  { 0u, 0u },
  { 200u, 200u },
  { 201u, 201u },
  { 0u, 0u },
  { 202u, 202u },
  { 203u, 203u },
  { 204u, 204u },
  { 0u, 0u },
  { 127u, 127u },
  { 9u, 9u },
  { 0u, 0u },
  { 0u, 0u },
  { 186u, 0u },
  { 13u, 191u },
  { 0u, 0u },
  { 0u, 0u },
  { 160u, 160u },
  { 159u, 159u },
  { 158u, 158u },
  { 153u, 153u },
  { 151u, 151u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 27u, 27u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 32u, 32u },
  { 184u, 164u },
  { 190u, 163u },
  { 188u, 166u },
  { 182u, 165u },
  { 185u, 156u },
  { 183u, 154u },
  { 187u, 157u },
  { 189u, 155u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 192u, 161u },
  { 193u, 162u },
  { 0u, 0u },
  { 48u, 48u },
  { 49u, 49u },
  { 50u, 50u },
  { 51u, 51u },
  { 52u, 52u },
  { 53u, 53u },
  { 54u, 54u },
  { 55u, 55u },
  { 56u, 56u },
  { 57u, 57u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 97u, 65u },
  { 98u, 66u },
  { 99u, 67u },
  { 100u, 68u },
  { 101u, 69u },
  { 102u, 70u },
  { 103u, 71u },
  { 104u, 72u },
  { 105u, 73u },
  { 106u, 74u },
  { 107u, 75u },
  { 108u, 76u },
  { 109u, 77u },
  { 110u, 78u },
  { 111u, 79u },
  { 112u, 80u },
  { 113u, 81u },
  { 114u, 82u },
  { 115u, 83u },
  { 116u, 84u },
  { 117u, 85u },
  { 118u, 86u },
  { 119u, 87u },
  { 120u, 88u },
  { 121u, 89u },
  { 122u, 90u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 192u, 192u },
  { 188u, 188u },
  { 189u, 189u },
  { 190u, 190u },
  { 185u, 185u },
  { 186u, 186u },
  { 187u, 187u },
  { 182u, 182u },
  { 183u, 183u },
  { 184u, 184u },
  { 198u, 198u },
  { 196u, 196u },
  { 0u, 0u },
  { 195u, 195u },
  { 193u, 193u },
  { 194u, 194u },
  { 167u, 167u },
  { 168u, 168u },
  { 169u, 169u },
  { 170u, 170u },
  { 171u, 171u },
  { 172u, 172u },
  { 173u, 173u },
  { 174u, 174u },
  { 175u, 175u },
  { 176u, 176u },
  { 177u, 177u },
  { 178u, 178u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 0u, 0u },
  { 197u, 197u },
  { 0u, 0u }
};


unsigned __int8 extendedVirtualKeyConvert[21][2] =
{
  { 181u, 128u },
  { 191u, 129u },
  { 223u, 130u },
  { 224u, 131u },
  { 225u, 132u },
  { 228u, 133u },
  { 229u, 134u },
  { 230u, 135u },
  { 231u, 136u },
  { 232u, 137u },
  { 233u, 138u },
  { 236u, 139u },
  { 241u, 140u },
  { 242u, 141u },
  { 243u, 142u },
  { 246u, 143u },
  { 248u, 144u },
  { 249u, 145u },
  { 250u, 146u },
  { 252u, 147u },
  { 0u, 0u }
};


WinVars_t g_wv;
int g_blockHook;
unsigned int MSH_MOUSEWHEEL;

const dvar_t *r_autopriority;

void __cdecl Sys_SetBlockSystemHotkeys(int block)
{
    HINSTANCE__ *module; // [esp+0h] [ebp-4h]

#ifdef BO1_PURE // This hook lags the entire systemwide keyboard for Windows whenever the application is paused/debugging. HORRIBLE
    if ( !g_wv.sysMsgTime )
    {
        module = GetModuleHandleA(0);
        g_wv.sysMsgTime = (unsigned int)SetWindowsHookExA(13, (HOOKPROC)LowLevelKeyboardProc, module, 0);
    }
#endif
    g_blockHook = block;
}

LRESULT __stdcall LowLevelKeyboardProc(int nCode, WPARAM wParam, unsigned int *lParam)
{
    bool isControlKeyDown; // [esp+7h] [ebp-1h]

    if ( nCode || !g_blockHook )
        return CallNextHookEx(0, nCode, wParam, (LPARAM)lParam);
    isControlKeyDown = GetAsyncKeyState(17) >> 15 != 0;
    if ( *lParam == 27 && isControlKeyDown )
        return 1;
    if ( *lParam == 9 && (lParam[2] & 0x20) != 0 )
        return 1;
    if ( *lParam == 13 && (lParam[2] & 0x20) != 0 )
        return 1;
    if ( *lParam == 91 || *lParam == 92 )
        return 1;
    else
        return CallNextHookEx(0, nCode, wParam, (LPARAM)lParam);
}

bool __cdecl Sys_AllowVidRestart()
{
    return CL_GetLocalClientConnectionState(0) == 0;
}

void __cdecl Sys_UpdateHotkeyBlock()
{
    bool block; // [esp+3h] [ebp-1h]

    block = g_wv.activeApp != 0;
    if ( Sys_AllowVidRestart() )
        block = 0;
    if ( !vidConfig.isFullscreen )
        block = 0;
    Sys_SetBlockSystemHotkeys(block);
}

// Task 92: explicit loading-pump state. The render thread's remote-update loop sets this while it runs
// the static loading pump (bo1_remote_render 0, no Present). MainWndProc then only services safe
// window-management messages; gameplay input is discarded (or handled by the loading console in the
// later step), resize/vid_restart work is deferred to the main thread, and WM_CLOSE exits immediately.
// A normal window resize / maximize or WM_EXITSIZEMOVE during the load records the request here and
// Sys_LoadingPumpDeferredWork (main thread, next frame) applies it and queues vid_restart safely.
static volatile LONG s_bo1LoadingPumpActive;
static HWND s_bo1LoadingPumpDeferredSizeHwnd;
static int s_bo1LoadingPumpDeferredSizeType = -1;
static volatile LONG s_bo1LoadingPumpDeferredExitSizeMove;
// Task 92: the static loading frame lives only in the D3D9 presentation surface; minimizing the
// window discards it, and with bo1_remote_render 0 no Present runs while the load continues, so a
// restored window would be black (or show the desktop for the borderless WS_POPUP window). At the
// start of the loading pump (while the loading art is on screen and the window is foreground) a GDI
// screen copy of the client area is kept and painted back in WM_PAINT while loading is active. This
// is GDI only: no D3D device / Present / SCR_UpdateScreen work is added to the loading path.
static HBITMAP s_bo1LoadingPumpSnapBitmap;
static HGDIOBJ s_bo1LoadingPumpSnapOldBitmap;
static HDC s_bo1LoadingPumpSnapDC;
static int s_bo1LoadingPumpSnapW;
static int s_bo1LoadingPumpSnapH;
static bool s_bo1LoadingPumpSnapValid;
static int s_bo1LoadingPumpSnapLastMs;
static int s_bo1LoadingPumpLastEndMs;
static bool s_bo1LoadingPumpLogActive;

static void Sys_LoadingPumpFreeSnapshot()
{
    if ( s_bo1LoadingPumpSnapDC )
    {
        if ( s_bo1LoadingPumpSnapOldBitmap )
            SelectObject(s_bo1LoadingPumpSnapDC, s_bo1LoadingPumpSnapOldBitmap);
        DeleteDC(s_bo1LoadingPumpSnapDC);
        s_bo1LoadingPumpSnapDC = NULL;
    }
    if ( s_bo1LoadingPumpSnapBitmap )
    {
        DeleteObject(s_bo1LoadingPumpSnapBitmap);
        s_bo1LoadingPumpSnapBitmap = NULL;
    }
    s_bo1LoadingPumpSnapOldBitmap = NULL;
    s_bo1LoadingPumpSnapW = 0;
    s_bo1LoadingPumpSnapH = 0;
    s_bo1LoadingPumpSnapValid = false;
}

static void Sys_LoadingPumpCaptureSnapshot()
{
    HWND hwnd = g_wv.hWnd;
    RECT client;
    POINT origin;
    HDC screen;
    HDC mem;
    int w;
    int h;

    if ( !hwnd || !IsWindowVisible(hwnd) || IsIconic(hwnd) )
        return;
    if ( GetForegroundWindow() != hwnd )
        return; // only copy our own visible frame, never another application's window
    if ( !GetClientRect(hwnd, &client) )
        return;
    w = client.right - client.left;
    h = client.bottom - client.top;
    if ( w < 16 || h < 16 )
        return;
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(hwnd, &origin);
    screen = GetDC(NULL);
    if ( !screen )
        return;
    if ( !s_bo1LoadingPumpSnapBitmap || s_bo1LoadingPumpSnapW != w || s_bo1LoadingPumpSnapH != h )
    {
        HBITMAP bitmap;
        Sys_LoadingPumpFreeSnapshot();
        bitmap = CreateCompatibleBitmap(screen, w, h);
        if ( !bitmap )
        {
            ReleaseDC(NULL, screen);
            return;
        }
        mem = CreateCompatibleDC(screen);
        if ( !mem )
        {
            DeleteObject(bitmap);
            ReleaseDC(NULL, screen);
            return;
        }
        s_bo1LoadingPumpSnapBitmap = bitmap;
        s_bo1LoadingPumpSnapDC = mem;
        s_bo1LoadingPumpSnapW = w;
        s_bo1LoadingPumpSnapH = h;
        s_bo1LoadingPumpSnapOldBitmap = SelectObject(mem, bitmap);
    }
    {
        const bool wasValid = s_bo1LoadingPumpSnapValid;
        BitBlt(s_bo1LoadingPumpSnapDC, 0, 0, w, h, screen, origin.x, origin.y, SRCCOPY);
        s_bo1LoadingPumpSnapValid = true;
        if ( !wasValid )
            Com_Printf(8, "bo1_loadingpump: captured GDI loading-frame snapshot %ix%i for restore repaint\n", w, h);
    }
    s_bo1LoadingPumpSnapLastMs = Sys_Milliseconds();
    ReleaseDC(NULL, screen);
}

static void Sys_LoadingPumpInvalidateIfRestored(HWND hwnd)
{
    if ( hwnd && !IsIconic(hwnd) && s_bo1LoadingPumpSnapValid )
    {
        InvalidateRect(hwnd, NULL, FALSE);
        UpdateWindow(hwnd);
    }
}

bool __cdecl Sys_IsLoadingPumpActive()
{
    return s_bo1LoadingPumpActive != 0;
}

void __cdecl Sys_LoadingPumpBegin()
{
    if ( InterlockedExchange(&s_bo1LoadingPumpActive, 1) == 0 )
    {
        const int now = Sys_Milliseconds();
        // A new map load starts after the normal frame loop ran for a while; segments of the same load
        // follow each other closely (and must keep the snapshot captured before a minimize). Keep the
        // previous frame across short segment gaps; drop it only after a long normal-render gap.
        if ( !s_bo1LoadingPumpLastEndMs || now - s_bo1LoadingPumpLastEndMs > 750 )
            s_bo1LoadingPumpSnapValid = false;
        if ( !s_bo1LoadingPumpLogActive )
        {
            s_bo1LoadingPumpLogActive = true;
            Com_Printf(8, "bo1_loadingpump: active (render-thread Win32 message pump during static map load; no Present)\n");
        }
    }
    // Task 92: release capture/clip, stop recentering and show the normal Windows cursor; the hold
    // spans all segments of the load and is rested by IN_LoadingPumpFinished on the main thread.
    IN_LoadingPumpBegan();
}

void __cdecl Sys_LoadingPumpEnd()
{
    if ( InterlockedExchange(&s_bo1LoadingPumpActive, 0) != 0 )
    {
        const int now = Sys_Milliseconds();
        s_bo1LoadingPumpLastEndMs = now ? now : 1;
    }
}

void __cdecl Sys_PumpWin32Messages()
{
    tagMSG msg;

    while ( PeekMessageA(&msg, 0, 0, 0, 0) )
    {
        if ( !GetMessageA(&msg, 0, 0, 0) )
            Sys_SetWin32QuitEvent();
        g_msgTime = msg.time;
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}

void __cdecl Sys_LoadingPumpTick()
{
    const int now = Sys_Milliseconds();
    IN_LoadingPumpTick();
#ifndef BO1_DEDICATED
    Sys_LoadingConsoleTick();
#endif
    if ( !s_bo1LoadingPumpSnapValid || now - s_bo1LoadingPumpSnapLastMs >= 500 )
        Sys_LoadingPumpCaptureSnapshot();
    Sys_PumpWin32Messages();
}

// Task 92: called from the main loop once the loading pump is no longer active. Applies a resize /
// maximize / WM_EXITSIZEMOVE the user performed during the load and queues vid_restart from the
// proper main thread (never from the render thread during the load).
void __cdecl Sys_LoadingPumpDeferredWork()
{
    HWND hwnd;
    int sizeType;
    bool exitSizeMove;
    bool restart;

    if ( Sys_IsLoadingPumpActive() )
        return;
    if ( s_bo1LoadingPumpLogActive )
    {
        s_bo1LoadingPumpLogActive = false;
        Com_Printf(8, "bo1_loadingpump: inactive (load ended; main thread frame loop running)\n");
    }
    // Task 92: main thread is running normal frames again. Restore mouse capture only when the window
    // is active and focused; if the load ended minimized/inactive keep it released/visible until the
    // normal later activation path recaptures.
    IN_LoadingPumpFinished();
#ifndef BO1_DEDICATED
    // Flush loading-console commands to Cbuf and hand off an open overlay to the normal console.
    Sys_LoadingConsoleOnMainFrame();
#endif
    hwnd = s_bo1LoadingPumpDeferredSizeHwnd;
    sizeType = s_bo1LoadingPumpDeferredSizeType;
    exitSizeMove = s_bo1LoadingPumpDeferredExitSizeMove != 0;
    if ( !hwnd || (sizeType < 0 && !exitSizeMove) )
        return;
    s_bo1LoadingPumpDeferredSizeHwnd = 0;
    s_bo1LoadingPumpDeferredSizeType = -1;
    InterlockedExchange(&s_bo1LoadingPumpDeferredExitSizeMove, 0);
    restart = exitSizeMove ? R_WindowOnSizeEnd(hwnd) : R_WindowOnSize(hwnd, sizeType);
    if ( restart )
        Cbuf_AddText(0, "vid_restart\n");
}

static LRESULT __stdcall MainWndProcLoading(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch ( uMsg )
    {
        case 0x0Fu: // WM_PAINT: repaint the captured loading frame (GDI) so a restored window is not black
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            RECT cr;
            GetClientRect(hWnd, &cr);
            if ( s_bo1LoadingPumpSnapValid && s_bo1LoadingPumpSnapDC )
            {
                if ( cr.right == s_bo1LoadingPumpSnapW && cr.bottom == s_bo1LoadingPumpSnapH )
                {
                    BitBlt(hdc, 0, 0, cr.right, cr.bottom, s_bo1LoadingPumpSnapDC, 0, 0, SRCCOPY);
                }
                else if ( cr.right > 0 && cr.bottom > 0 )
                {
                    SetStretchBltMode(hdc, HALFTONE);
                    StretchBlt(hdc, 0, 0, cr.right, cr.bottom, s_bo1LoadingPumpSnapDC, 0, 0,
                        s_bo1LoadingPumpSnapW, s_bo1LoadingPumpSnapH, SRCCOPY);
                }
            }
            else
            {
                HBRUSH brush = CreateSolidBrush(RGB(24, 24, 24));
                FillRect(hdc, &cr, brush);
                DeleteObject(brush);
            }
            EndPaint(hWnd, &ps);
            return 0;
        }
        case 0x10u: // WM_CLOSE
        case 0x16u: // WM_ENDSESSION
            if ( uMsg == 0x16u && lParam != 1 )
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            Sys_LoadingPumpCloseNow(hWnd);
            return 0;
        case 0x11u: // WM_QUERYENDSESSION
            return 1;
        case 0x14u: // WM_ERASEBKGND: class brush is black; never erase the loading art
            return 1;
        case 0x112u: // WM_SYSCOMMAND
        {
            const int sc = (int)(wParam & 0xFFF0);
            if ( sc == 0xF060 ) // SC_CLOSE: close button / Alt+F4
            {
                Sys_LoadingPumpCloseNow(hWnd);
                return 0;
            }
            if ( sc == 0xF100 ) // SC_KEYMENU: no blocking system menu during a load
                return 0;
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        }
        case 0x104u: // WM_SYSKEYDOWN: only let DefWindowProc turn Alt+F4 into SC_CLOSE
            if ( wParam == 0x73 && (lParam & (1 << 29)) != 0 )
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            return 0;
        case 0x100u: // WM_KEYDOWN
        {
#ifndef BO1_DEDICATED
            const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            const bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
            const bool repeat = (lParam & (1 << 30)) != 0;
            Sys_LoadingConsoleKeyDown(wParam, shift, ctrl, alt, repeat);
#endif
            return 0; // gameplay input discarded; loading console handles ~/editing when open
        }
        case 0x101u: // WM_KEYUP
        case 0x103u: // WM_DEADCHAR
        case 0x105u: // WM_SYSKEYUP
        case 0x106u: // WM_SYSCHAR
        case 0x107u: // WM_SYSDEADCHAR
        case 0x109u: // WM_UNICHAR
            return 0;
        case 0x102u: // WM_CHAR
#ifndef BO1_DEDICATED
            Sys_LoadingConsoleChar((int)wParam);
#endif
            return 0;
        case 5u: // WM_SIZE
            if ( wParam == 1u ) // SIZE_MINIMIZED
            {
                g_wv.isMinimized = 1;
                g_wv.activeApp = 0;
            }
            else
            {
                g_wv.isMinimized = 0;
                if ( !IsIconic(hWnd) )
                {
                    s_bo1LoadingPumpDeferredSizeHwnd = hWnd;
                    s_bo1LoadingPumpDeferredSizeType = (int)wParam;
                    Sys_LoadingPumpInvalidateIfRestored(hWnd); // repaint the static loading frame after restore
                }
            }
#ifndef BO1_DEDICATED
            Sys_LoadingConsoleOwnerMessage(hWnd, uMsg, wParam, lParam);
#endif
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        case 0x231u: // WM_ENTERSIZEMOVE
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        case 0x232u: // WM_EXITSIZEMOVE: defer vid_restart to the main thread
            s_bo1LoadingPumpDeferredSizeHwnd = hWnd;
            InterlockedExchange(&s_bo1LoadingPumpDeferredExitSizeMove, 1);
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        case 0x6u: // WM_ACTIVATE: update minimized/active state without input, capture or recenter
        {
            const int active = LOWORD(wParam) != 0;
            const int minimized = (HIWORD(wParam) != 0 || IsIconic(hWnd)) ? 1 : 0;
            g_wv.isMinimized = minimized;
            g_wv.activeApp = active && !minimized;
            if ( g_wv.activeApp )
                Sys_LoadingPumpInvalidateIfRestored(hWnd);
#ifndef BO1_DEDICATED
            Sys_LoadingConsoleOwnerMessage(hWnd, uMsg, wParam, lParam);
#endif
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        }
        case 0x1Cu: // WM_ACTIVATEAPP
            if ( wParam == 0 )
                g_wv.activeApp = 0;
            else
                g_wv.activeApp = (!g_wv.isMinimized && !IsIconic(hWnd)) ? 1 : 0;
#ifndef BO1_DEDICATED
            Sys_LoadingConsoleOwnerMessage(hWnd, uMsg, wParam, lParam);
#endif
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        case 3u: // WM_MOVE
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        case 7u: // WM_SETFOCUS
        case 8u: // WM_KILLFOCUS
        case 0x18u: // WM_SHOWWINDOW
#ifndef BO1_DEDICATED
            Sys_LoadingConsoleOwnerMessage(hWnd, uMsg, wParam, lParam);
#endif
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        case 0x20u: // WM_SETCURSOR
        case 0x24u: // WM_GETMINMAXINFO
        case 0x46u: // WM_WINDOWPOSCHANGING
        case 0x47u: // WM_WINDOWPOSCHANGED
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        case 0x20Au: // WM_MOUSEWHEEL
#ifndef BO1_DEDICATED
            Sys_LoadingConsoleWheel((short)HIWORD(wParam));
#endif
            return 0;
        default:
            break;
    }
    // Registered wheel message and other client mouse messages: only the loading console can use the wheel.
    if ( uMsg == MSH_MOUSEWHEEL )
    {
#ifndef BO1_DEDICATED
        Sys_LoadingConsoleWheel((short)wParam);
#endif
        return 0;
    }
    if ( uMsg >= 0x200u && uMsg <= 0x20Eu )
        return 0;
    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
}

int __stdcall MainWndProc(HWND__ *hWnd, UINT uMsg, signed int wParam, LPARAM lParam)
{
    int result; // eax
    HANDLE v5; // eax
    HANDLE CurrentProcess; // eax
    int buttons; // [esp+4h] [ebp-60h]
    HMONITOR__ *monitorHandle; // [esp+8h] [ebp-5Ch]
    tagMONITORINFO monitorInfo; // [esp+Ch] [ebp-58h] BYREF
    tagRECT rc; // [esp+34h] [ebp-30h] BYREF
    tagRECT r; // [esp+44h] [ebp-20h] BYREF
    int style; // [esp+54h] [ebp-10h]
    int yPos; // [esp+58h] [ebp-Ch]
    int xPos; // [esp+5Ch] [ebp-8h]
    unsigned __int8 code; // [esp+63h] [ebp-1h]

    if ( !Sys_IsHeadless() ) // zombies: a headless client never keeps the user's display awake (ES_DISPLAY_REQUIRED)
        SetThreadExecutionState(2u);
    // Task 92: while the render thread runs the static loading pump, only the safe window-management
    // path runs (WM_CREATE still goes through the normal handler so the window's globals are set up).
    if ( Sys_IsLoadingPumpActive() && uMsg != 1u )
        return MainWndProcLoading(hWnd, uMsg, wParam, lParam);
    if ( uMsg == MSH_MOUSEWHEEL )
    {
        if ( wParam <= 0 )
        {
            Sys_QueEvent(g_msgTime, SE_KEY, 205, 1, 0, 0);
            Sys_QueEvent(g_msgTime, SE_KEY, 205, 0, 0, 0);
        }
        else
        {
            Sys_QueEvent(g_msgTime, SE_KEY, 206, 1, 0, 0);
            Sys_QueEvent(g_msgTime, SE_KEY, 206, 0, 0, 0);
        }
        return DefWindowProcA(hWnd, uMsg, wParam, lParam);
    }
    else if ( uMsg > 0x100 )
    {
        if ( uMsg > 0x112 )
        {
            switch ( uMsg )
            {
                case 0x200u:
                case 0x201u:
                case 0x202u:
                case 0x204u:
                case 0x205u:
                case 0x207u:
                case 0x208u:
                case 0x20Bu:
                case 0x20Cu:
                    buttons = (wParam & 1) != 0;
                    if ( (wParam & 2) != 0 )
                        buttons |= 2u;
                    if ( (wParam & 0x10) != 0 )
                        buttons |= 4u;
                    if ( (wParam & 0x20) != 0 )
                        buttons |= 8u;
                    if ( (wParam & 0x40) != 0 )
                        buttons |= 0x10u;
                    IN_MouseEvent(buttons);
                    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
                case 0x20Au:
                    if ( SHIWORD(wParam) <= 0 )
                    {
                        Sys_QueEvent(g_msgTime, SE_KEY, 205, 1, 0, 0);
                        Sys_QueEvent(g_msgTime, SE_KEY, 205, 0, 0, 0);
                    }
                    else
                    {
                        Sys_QueEvent(g_msgTime, SE_KEY, 206, 1, 0, 0);
                        Sys_QueEvent(g_msgTime, SE_KEY, 206, 0, 0, 0);
                    }
                    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
                case 0x218u:
                    if ( (unsigned int)wParam > 1 )
                        return DefWindowProcA(hWnd, uMsg, wParam, lParam);
                    result = 1112363332;
                    break;
                case 0x231u: // Task 27: WM_ENTERSIZEMOVE - the user grabbed the frame/title bar; keep the old
                             // back buffer while dragging and apply the client rect in WM_EXITSIZEMOVE
                    s_bo1InSizeMove = 1;
                    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
                case 0x232u: // Task 27: WM_EXITSIZEMOVE - apply the client rect the drag ended on
                    s_bo1InSizeMove = 0;
                    if ( R_WindowOnSizeEnd(hWnd) )
                        Cbuf_AddText(0, "vid_restart\n");
                    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
                default:
                    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            }
        }
        else if ( uMsg == 274 )
        {
            if ( wParam == 61760 )
                return 0;
            else
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        }
        else
        {
            switch ( uMsg )
            {
                case 0x101u:
                case 0x105u:
                    code = MapKey(lParam, wParam);
                    if ( code )
                        Sys_QueEvent(g_msgTime, SE_KEY, code, 0, 0, 0);
                    result = 0;
                    break;
                case 0x102u:
                    Sys_QueEvent(g_msgTime, SE_CHAR, wParam, 0, 0, 0);
                    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
                case 0x104u:
                    // Alt+F4: the game takes every other WM_SYSKEYDOWN as a key and never lets DefWindowProc see it,
                    // so Windows never turned Alt+F4 into SC_CLOSE. DefWindowProc sends WM_SYSCOMMAND SC_CLOSE, then
                    // WM_CLOSE, which quits like the window's close button (case 0x10 below).
                    if ( wParam == VK_F4 && (lParam & (1 << 29)) != 0 )
                        return DefWindowProcA(hWnd, uMsg, wParam, lParam);
                    if ( wParam != 13 )
                        goto LABEL_60;
                    if ( CL_GetLocalClientConnectionState(0) == 8 )
                    {
                        result = 0;
                    }
                    else
                    {
                        if ( r_fullscreen && Dvar_GetInt("developer") )
                        {
                            Dvar_SetBool((dvar_s *)r_fullscreen, !r_fullscreen->current.enabled);
                            Cbuf_AddText(0, "vid_restart\n");
                        }
                        result = 0;
                    }
                    break;
                default:
                    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            }
        }
    }
    else if ( uMsg == 256 )
    {
LABEL_60:
        code = MapKey(lParam, wParam);
        if ( code )
            Sys_QueEvent(g_msgTime, SE_KEY, code, 1, 0, 0);
        return 0;
    }
    else
    {
        switch ( uMsg )
        {
            case 1u:
                g_wv.hWnd = hWnd;
                if ( !r_reflectionProbeGenerate
                    && !Assert_MyHandler(
                                "C:\\projects_pc\\cod\\codsrc\\src\\win32\\win_wndproc.cpp",
                                549,
                                0,
                                "%s",
                                "r_reflectionProbeGenerate") )
                {
                    __debugbreak();
                }
                if ( !r_fullscreen
                    && !Assert_MyHandler(
                                "C:\\projects_pc\\cod\\codsrc\\src\\win32\\win_wndproc.cpp",
                                550,
                                0,
                                "%s",
                                "r_fullscreen") )
                {
                    __debugbreak();
                }
                if ( r_reflectionProbeGenerate->current.enabled && r_fullscreen->current.enabled )
                {
                    Dvar_SetBool((dvar_s *)r_fullscreen, 0);
                    Cbuf_AddText(0, "vid_restart\n");
                }
                r_autopriority = _Dvar_RegisterBool(
                                                     "r_autopriority",
                                                     0,
                                                     1u,
                                                     "Automatically set the priority of the windows process when the game is minimized");
                MSH_MOUSEWHEEL = RegisterWindowMessageA("MSWHEEL_ROLLMSG");
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            case 2u:
                g_wv.hWnd = 0;
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            case 3u:
                if ( r_fullscreen->current.enabled )
                {
                    IN_ActivateMouse(0);
                }
                else
                {
                    xPos = (__int16)lParam;
                    yPos = SHIWORD(lParam);
                    r.left = 0;
                    r.top = 0;
                    r.right = 1;
                    r.bottom = 1;
                    style = GetWindowLongA(hWnd, -16);
                    AdjustWindowRect(&r, style, 0);
                    Dvar_SetInt((dvar_s *)vid_xpos, r.left + xPos);
                    Dvar_SetInt((dvar_s *)vid_ypos, r.top + yPos);
                    Dvar_ClearModified(vid_xpos);
                    Dvar_ClearModified(vid_ypos);
                    if ( g_wv.activeApp )
                        IN_Activate(1);
                }
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            case 5u: // Task 27: WM_SIZE - maximize/restore of the normal windowed frame
                // SIZE_MINIMIZED is ignored inside R_WindowOnSize; during a frame drag the size is only
                // applied when the drag ends (WM_EXITSIZEMOVE), so a drag does not restart one time per pixel.
                if ( !s_bo1InSizeMove && R_WindowOnSize(hWnd, (int)wParam) )
                    Cbuf_AddText(0, "vid_restart\n");
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            case 0x24u: // Task 27: WM_GETMINMAXINFO - keep a usable client for the mouse resize
            {
                // 640x480 is the smallest retail mode and the height the depth-of-field math needs; a
                // 320x240 client asserted in rb_postfx.cpp (0.68313, 1.09545, 6, 240). R_WindowRequest-
                // ClientResize clamps a programmatic SetWindowPos to the same floor.
                int minWidth = 640;
                int minHeight = 480;
                LRESULT defResult = DefWindowProcA(hWnd, uMsg, wParam, lParam);
                if ( lParam && R_WindowCanClientResize(hWnd) )
                {
                    tagRECT minRc;
                    minRc.left = 0;
                    minRc.top = 0;
                    minRc.right = minWidth;
                    minRc.bottom = minHeight;
                    AdjustWindowRectEx(&minRc, GetWindowLongA(hWnd, GWL_STYLE), 0, GetWindowLongA(hWnd, GWL_EXSTYLE));
                    ((tagMINMAXINFO *)lParam)->ptMinTrackSize.x = minRc.right - minRc.left;
                    ((tagMINMAXINFO *)lParam)->ptMinTrackSize.y = minRc.bottom - minRc.top;
                }
                return defResult;
            }
            case 6u:
                VID_AppActivate((unsigned __int16)wParam, HIWORD(wParam));
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            case 7u:
                if ( !r_autopriority->current.enabled )
                    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
                CurrentProcess = GetCurrentProcess();
                SetPriorityClass(CurrentProcess, 0x20u);
                result = 0;
                break;
            case 8u:
                if ( !r_autopriority->current.enabled )
                    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
                v5 = GetCurrentProcess();
                SetPriorityClass(v5, 0x40u);
                result = 0;
                break;
            case 0x10u:
                Sys_SetQuitRequested(); // L5: seen by the lost-device loop even when the main thread cannot run "quit"
                Cbuf_AddText(0, "quit\n");
                result = 0;
                break;
            case 0x11u:
                if ( lParam != 1 )
                    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
                result = 1;
                break;
            case 0x16u:
                if ( lParam == 1 )
                    Com_Quit_f();
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            case 0x7Eu:
                monitorHandle = MonitorFromWindow(hWnd, 2u);
                monitorInfo.cbSize = 40;
                GetMonitorInfoA(monitorHandle, &monitorInfo);
                GetWindowRect(hWnd, &rc);
                if ( rc.right - rc.left == monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left
                    && rc.bottom - rc.top == monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top )
                {
                    MoveWindow(
                        hWnd,
                        monitorInfo.rcMonitor.left,
                        monitorInfo.rcMonitor.top,
                        rc.right - rc.left,
                        rc.bottom - rc.top,
                        1);
                }
                IN_RecenterMouse();
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            default:
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        }
    }
    return result;
}

void __cdecl VID_AppActivate(unsigned int activeState, int minimize)
{
    bool v2; // [esp+0h] [ebp-8h]

    g_wv.isMinimized = minimize;
    Key_ClearStates(0);
    v2 = activeState && !g_wv.isMinimized;
    g_wv.activeApp = v2;
    if ( v2 )
        Com_TouchMemory();
    IN_Activate(g_wv.activeApp);
    Sys_UpdateHotkeyBlock();
}

unsigned __int8 __cdecl MapKey(int key, unsigned int wParam)
{
    unsigned int result; // [esp+0h] [ebp-10h]
    int i; // [esp+Ch] [ebp-4h]

    if ( BYTE2(key) == 41 )
        return 126;
    result = 0;
    if ( wParam && wParam <= 0x91 )
        result = AdustKeyForNumericKeypad(virtualKeyConvert[wParam][(key >> 24) & 1], wParam, (key >> 24) & 1);
    if ( !result )
    {
        result = (unsigned __int8)MapVirtualKeyA(wParam, 2u);
        if ( result > 0x7F )
        {
            for ( i = 0; extendedVirtualKeyConvert[i][0]; ++i )
            {
                if ( result == extendedVirtualKeyConvert[i][0] )
                {
                    result = extendedVirtualKeyConvert[i][1];
                    break;
                }
            }
        }
    }
    if ( result >= 0x100
        && !Assert_MyHandler(
                    "C:\\projects_pc\\cod\\codsrc\\src\\win32\\win_wndproc.cpp",
                    485,
                    0,
                    "%s",
                    "(result >= 0) && (result < 256)") )
    {
        __debugbreak();
    }
    return result;
}

unsigned int __cdecl AdustKeyForNumericKeypad(unsigned int key, unsigned int wParam, unsigned int extended)
{
    if ( (CL_GetLocalClientUIGlobals(0)->keyCatchers & 0x11) == 0 )
        return key;
    if ( extended )
        return key;
    return !IsNumLockAffectedVK(wParam) ? key : 0;
}

bool __cdecl IsNumLockAffectedVK(unsigned int wParam)
{
    return wParam >= 0x60 && wParam <= 0x69 || wParam == 110;
}

