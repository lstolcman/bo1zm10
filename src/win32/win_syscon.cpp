#include "win_syscon.h"
#include "win_common.h"
#include <stdio.h>
#include <string.h>
#include <universal/q_shared.h>
#include <universal/com_buildinfo.h>
#include <qcommon/common.h>
#include "win_main.h"
#include <client/cl_console.h>
#include <qcommon/threads.h>
#include <universal/dvar.h>

WinConData s_wcd;
unsigned int s_totalChars;

// Task 68: keep the boot/startup lines in the console window much longer. The old 0x4000 (16 KB) wipe dropped
// them as soon as the server finished loading. Keep 128 KB of text and give the edit control 256 KB of headroom.
#define CONBUF_SCROLLBACK_BYTES (128 * 1024)
#define CONBUF_EDIT_LIMIT (256 * 1024)

// Dedicated console font. ET:Legacy is a console-subsystem program, so Windows opens it in the normal
// console host and uses the console host's user settings. This window is a custom edit control, so copy
// those settings: HKCU\Console FaceName, FontSize (logical-pixel cell height, default 16) and FontWeight.
// 16 px cell height at 96 DPI scales with the monitor DPI like conhost; bo1_console_font_pt (0 = use
// Windows console settings, 6..48 = point-size override) is re-read live in Sys_ConsoleInput.
#define CONSOLE_FONT_PT_AUTO 0
#define CONSOLE_FONT_PT_MIN 6
#define CONSOLE_FONT_PT_MAX 48
#define CONSOLE_CELL_HEIGHT_DEFAULT 16
#define CONSOLE_FACE_DEFAULT "Consolas"
#define CONSOLE_TOP_MARGIN 70

static int s_consoleDpi = 96;
static int s_consoleFontPt = CONSOLE_FONT_PT_AUTO;
static int s_consoleLineHeight = 16;

static int Sys_ConsoleFontPointSize()
{
    const int pt = Dvar_GetInt("bo1_console_font_pt");
    if ( pt <= 0 )
        return CONSOLE_FONT_PT_AUTO;
    if ( pt < CONSOLE_FONT_PT_MIN )
        return CONSOLE_FONT_PT_MIN;
    if ( pt > CONSOLE_FONT_PT_MAX )
        return CONSOLE_FONT_PT_MAX;
    return pt;
}

static void Sys_ConsoleSystemFont(char *face, size_t faceSize, int *cellHeight, int *weight)
{
    char regFace[64];
    DWORD size;
    DWORD type;
    DWORD value;

    strncpy(face, CONSOLE_FACE_DEFAULT, faceSize - 1);
    face[faceSize - 1] = 0;
    *cellHeight = CONSOLE_CELL_HEIGHT_DEFAULT;
    *weight = 400;

    size = sizeof(regFace);
    type = 0;
    regFace[0] = 0;
    if ( RegGetValueA(HKEY_CURRENT_USER, "Console", "FaceName", RRF_RT_REG_SZ, &type, regFace, &size) == ERROR_SUCCESS
        && regFace[0]
        && I_stricmp(regFace, "__DefaultTTFont__") != 0 )
    {
        strncpy(face, regFace, faceSize - 1);
        face[faceSize - 1] = 0;
    }
    size = sizeof(value);
    type = 0;
    if ( RegGetValueA(HKEY_CURRENT_USER, "Console", "FontSize", RRF_RT_REG_DWORD, &type, &value, &size) == ERROR_SUCCESS )
    {
        const int h = (int)((value >> 16) & 0xFFFF);
        if ( h >= 6 && h <= 72 )
            *cellHeight = h;
    }
    size = sizeof(value);
    type = 0;
    if ( RegGetValueA(HKEY_CURRENT_USER, "Console", "FontWeight", RRF_RT_REG_DWORD, &type, &value, &size) == ERROR_SUCCESS )
    {
        if ( value >= 100 && value <= 900 )
            *weight = (int)value;
    }
}

static int Sys_ConsoleMeasureLineHeight(const char *face, int weight, int lfHeight)
{
    HDC hdc = GetDC(0);
    HFONT__ *font;
    int lineHeight = -lfHeight;

    if ( !hdc )
        return lineHeight;
    font = CreateFontA(lfHeight, 0, 0, 0, weight, 0, 0, 0, 1u, 0, 0, 0, 0x31u, face);
    if ( font )
    {
        HFONT__ *prevFont = (HFONT__ *)SelectObject(hdc, font);
        TEXTMETRICA tm;
        if ( GetTextMetricsA(hdc, &tm) )
            lineHeight = tm.tmHeight + tm.tmExternalLeading;
        if ( prevFont )
            SelectObject(hdc, prevFont);
        DeleteObject(font);
    }
    ReleaseDC(0, hdc);
    return lineHeight;
}

static int Sys_ConsoleLfHeightForCell(const char *face, int weight, int targetCell)
{
    int bestHeight = -targetCell;
    int bestDiff = 0x7FFFFFFF;
    int bestLine = 0x7FFFFFFF;
    int h;

    if ( targetCell < 6 )
        targetCell = 6;
    for ( h = 1; h <= 96; ++h )
    {
        const int line = Sys_ConsoleMeasureLineHeight(face, weight, -h);
        const int diff = line > targetCell ? line - targetCell : targetCell - line;
        if ( diff < bestDiff || (diff == bestDiff && line < bestLine) )
        {
            bestDiff = diff;
            bestLine = line;
            bestHeight = -h;
        }
        if ( diff == 0 )
            break;
    }
    return bestHeight;
}

static int Sys_ConsoleInputHeight()
{
    int height = s_consoleLineHeight + 8;
    if ( height < 20 )
        height = 20;
    return height;
}

static void Sys_ConsoleLayout(HWND__ *hWnd)
{
    tagRECT rc;
    int clientWidth;
    int clientHeight;
    int editWidth;
    int inputHeight;
    int inputY;
    int bufferHeight;

    if ( !hWnd )
        return;
    GetClientRect(hWnd, &rc);
    clientWidth = rc.right - rc.left;
    clientHeight = rc.bottom - rc.top;
    if ( clientWidth <= 0 || clientHeight <= 0 )
        return;
    editWidth = clientWidth - 15;
    if ( editWidth < 1 )
        editWidth = 1;
    inputHeight = Sys_ConsoleInputHeight();
    inputY = clientHeight - inputHeight - 5;
    if ( inputY < 1 )
        inputY = 1;
    bufferHeight = inputY - 5 - CONSOLE_TOP_MARGIN;
    if ( bufferHeight < 1 )
        bufferHeight = 1;
    if ( IsWindow(s_wcd.hwndBuffer) )
        MoveWindow(s_wcd.hwndBuffer, 5, CONSOLE_TOP_MARGIN, editWidth, bufferHeight, TRUE);
    if ( IsWindow(s_wcd.hwndInputLine) )
        MoveWindow(s_wcd.hwndInputLine, 5, inputY, editWidth, inputHeight, TRUE);
    s_wcd.windowWidth = clientWidth;
    s_wcd.windowHeight = clientHeight;
}

static void Sys_ConsoleApplyFont(int dpiY)
{
    HFONT__ *newFont;
    HFONT__ *oldFont;
    HDC hdc;
    char face[64];
    int cellHeight;
    int weight;
    int pointSize;
    int cHeight;
    int lineHeight = 16;

    if ( !s_wcd.hWnd )
        return;
    if ( dpiY <= 0 )
        dpiY = 96;
    s_consoleDpi = dpiY;
    Sys_ConsoleSystemFont(face, sizeof(face), &cellHeight, &weight);
    pointSize = Sys_ConsoleFontPointSize();
    s_consoleFontPt = pointSize;
    if ( pointSize > 0 )
        cHeight = -MulDiv(pointSize, dpiY, 72);
    else
        cHeight = Sys_ConsoleLfHeightForCell(face, weight, MulDiv(cellHeight, dpiY, 96));
    if ( cHeight >= 0 )
        cHeight = -16;
    newFont = CreateFontA(cHeight, 0, 0, 0, weight, 0, 0, 0, 1u, 0, 0, 0, 0x31u, face);
    if ( !newFont )
        return;
    hdc = GetDC(s_wcd.hWnd);
    if ( hdc )
    {
        TEXTMETRICA tm;
        HFONT__ *prevFont = (HFONT__ *)SelectObject(hdc, newFont);
        if ( GetTextMetricsA(hdc, &tm) )
            lineHeight = tm.tmHeight + tm.tmExternalLeading;
        if ( prevFont )
            SelectObject(hdc, prevFont);
        ReleaseDC(s_wcd.hWnd, hdc);
    }
    if ( lineHeight < 8 )
        lineHeight = 8;
    s_consoleLineHeight = lineHeight;
    oldFont = s_wcd.hfBufferFont;
    s_wcd.hfBufferFont = newFont;
    if ( s_wcd.hwndBuffer )
        SendMessageA(s_wcd.hwndBuffer, 0x30u, (WPARAM)newFont, TRUE); // WM_SETFONT
    if ( s_wcd.hwndInputLine )
        SendMessageA(s_wcd.hwndInputLine, 0x30u, (WPARAM)newFont, TRUE); // WM_SETFONT
    if ( oldFont )
        DeleteObject(oldFont);
    Sys_ConsoleLayout(s_wcd.hWnd);
}

LRESULT __stdcall InputLineWndProc(HWND__ *hWnd, UINT uMsg, HWND__ *wParam, LPARAM lParam)
{
    char displayBuffer[1024]; // [esp+20h] [ebp-808h] BYREF
    char inputBuffer[1028]; // [esp+420h] [ebp-408h] BYREF

    if ( uMsg == 8 )
    {
        if ( wParam == s_wcd.hWnd )
        {
            SetFocus(hWnd);
            return 0;
        }
    }
    else if ( uMsg == 258 && wParam == (HWND__ *)13 )
    {
        GetWindowTextA(s_wcd.hwndInputLine, inputBuffer, 1024);
        strncat(s_wcd.consoleText, inputBuffer, 512 - strlen(s_wcd.consoleText) - 5);
        strcat(s_wcd.consoleText, "\n");
        SetWindowTextA(s_wcd.hwndInputLine, "");
        Com_sprintf(displayBuffer, 0x400u, "]%s\n", inputBuffer);
        Sys_Print(displayBuffer);
        return 0;
    }
    return CallWindowProcA((WNDPROC)s_wcd.SysInputLineWndProc, hWnd, uMsg, (WPARAM)wParam, lParam);
}

void __cdecl Sys_CreateConsole(HINSTANCE__ *hInstance)
{
    HWND DesktopWindow; // eax
    HWND v2; // eax
    int v3; // eax
    HDC v4; // [esp-4h] [ebp-8064h]
    HANDLE lParam; // [esp+0h] [ebp-8060h]
    WNDCLASSA WndClass; // [esp+4h] [ebp-805Ch] BYREF
    int v7; // [esp+2Ch] [ebp-8034h]
    char target[16384]; // [esp+30h] [ebp-8030h] BYREF
    LPCSTR lpClassName; // [esp+4030h] [ebp-4030h]
    LPCSTR lpWindowName; // [esp+4034h] [ebp-402Ch]
    HDC hdc; // [esp+403Ch] [ebp-4024h]
    tagRECT Rect; // [esp+4040h] [ebp-4020h] BYREF
    int DeviceCaps; // [esp+4050h] [ebp-4010h]
    unsigned int dwStyle; // [esp+4054h] [ebp-400Ch]
    char text[16388]; // [esp+4058h] [ebp-4008h] BYREF

    // Task 68: WS_THICKFRAME and WS_MAXIMIZEBOX join the original WS_MINIMIZEBOX/WS_SYSMENU/CAPTION so the
    // console can be resized by mouse and maximized; the minimize dash stays. 0x80CF0000 is the same base as
    // the old 0x80CA0000 plus WS_THICKFRAME (0x40000) and WS_MAXIMIZEBOX (0x10000).
    dwStyle = 0x80CF0000u;
    lpClassName = "CoD Black Ops WinConsole";
    // Task 24 / ad-hoc task 17: the console title carries the same identity as the game window.
    // A client shows "BO1Zombies Build ..."; a dedicated process shows
    // "BO1 Zombies Dedicated Server - <ip>:<port>", so it cannot be mistaken for a client.
    // Com_BO1RefreshWindowTitle() updates it again once NET_OpenIP has bound the port.
    lpWindowName = Com_GetBO1WindowTitle();
    WndClass.style = 0;
    WndClass.lpfnWndProc = ConWndProc;
    WndClass.cbClsExtra = 0;
    WndClass.cbWndExtra = 0;
    WndClass.hInstance = hInstance;
    WndClass.hIcon = LoadIconA(hInstance, (LPCSTR)1);
    WndClass.hCursor = LoadCursorA(0, (LPCSTR)0x7F00);
    WndClass.hbrBackground = (HBRUSH__ *)5;
    WndClass.lpszMenuName = 0;
    WndClass.lpszClassName = "CoD Black Ops WinConsole";
    if ( RegisterClassA(&WndClass) )
    {
        DesktopWindow = GetDesktopWindow();
        hdc = GetDC(DesktopWindow);
        DeviceCaps = GetDeviceCaps(hdc, 8);
        v7 = GetDeviceCaps(hdc, 10);
        int desktopDpi = GetDeviceCaps(hdc, 88); // LOGPIXELSX
        v4 = hdc;
        v2 = GetDesktopWindow();
        ReleaseDC(v2, v4);
        if ( desktopDpi <= 0 )
            desktopDpi = 96;
        s_consoleDpi = desktopDpi;
        // Task 83 follow-up #4: match ET:Legacy's Windows dedicated console window geometry.
        // ET:Legacy's etlded.exe is a console-subsystem program (con_win32.c) and Windows opens it in the
        // default console host window: 1320x720 client / 1368x776 outer at 150% desktop scaling, i.e.
        // 912x517 DIPs outer. Scale that DIP geometry by the desktop DPI so the DPI-aware HTA launch of
        // dist\game\BO1Zombies.exe (the HIGHDPIAWARE compatibility layer) and a DPI-unaware run both
        // reach the same physical window size.
        tagRECT frameRect;
        frameRect.left = 0;
        frameRect.top = 0;
        frameRect.right = 0;
        frameRect.bottom = 0;
        AdjustWindowRect(&frameRect, dwStyle, 0);
        const int frameWidth = frameRect.right - frameRect.left;
        const int frameHeight = frameRect.bottom - frameRect.top;
        const int outerWidth = MulDiv(912, desktopDpi, 96);
        const int outerHeight = MulDiv(517, desktopDpi, 96);
        Rect.left = 0;
        // Keep the historic AdjustWindowRect +1 path, subtracting the frame so the created outer window
        // is exactly outerWidth x outerHeight.
        Rect.right = outerWidth - frameWidth - 1;
        Rect.top = 0;
        Rect.bottom = outerHeight - frameHeight - 1;
        AdjustWindowRect(&Rect, dwStyle, 0);
        s_wcd.windowWidth = Rect.right - Rect.left + 1;
        s_wcd.windowHeight = Rect.bottom - Rect.top + 1;
        s_wcd.hWnd = CreateWindowExA(
                                     0,
                                     lpClassName,
                                     lpWindowName,
                                     dwStyle,
                                     (DeviceCaps - s_wcd.windowWidth) / 2,
                                     (v7 - s_wcd.windowHeight) / 2,
                                     s_wcd.windowWidth,
                                     s_wcd.windowHeight,
                                     0,
                                     0,
                                     hInstance,
                                     0);
        if ( s_wcd.hWnd )
        {
            hdc = GetDC(s_wcd.hWnd);
            v3 = GetDeviceCaps(hdc, 90);
            if ( v3 <= 0 )
                v3 = s_consoleDpi;
            ReleaseDC(s_wcd.hWnd, hdc);
            // Task 20: codlogo.bmp is only the syscon icon and is optional. Read it from the working directory, then the
            // game install; LoadImageA returns 0 when neither has it and the console is simply created without a logo.
            char logoPath[260];
            Sys_ResolveLooseFile("codlogo.bmp", logoPath, sizeof(logoPath));
            lParam = LoadImageA(0, logoPath, 0, 0, 0, 0x10u);
            if ( lParam )
            {
                s_wcd.codLogo = CreateWindowExA(0, "Static", 0, 0x5000000Eu, 5, 5, 0, 0, s_wcd.hWnd, (HMENU)1, hInstance, 0);
                SendMessageA(s_wcd.codLogo, 0x172u, 0, (LPARAM)lParam);
            }
            s_wcd.hwndInputLine = CreateWindowExA(
                                                            0,
                                                            "edit",
                                                            0,
                                                            0x50800080u,
                                                            6,
                                                            400,
                                                            608,
                                                            20,
                                                            s_wcd.hWnd,
                                                            (HMENU)0x65,
                                                            hInstance,
                                                            0);
            s_wcd.hwndBuffer = CreateWindowExA(
                                                     0,
                                                     "edit",
                                                     0,
                                                     0x50A00844u,
                                                     6,
                                                     70,
                                                     606,
                                                     324,
                                                     s_wcd.hWnd,
                                                     (HMENU)0x64,
                                                     hInstance,
                                                     0);
            // Task 68: the edit control's default text limit is smaller than the 128 KB scrollback; raise it.
            SendMessageA(s_wcd.hwndBuffer, 0x00C5u, CONBUF_EDIT_LIMIT, 0); // EM_SETLIMITTEXT
            Sys_ConsoleApplyFont(v3);
            s_wcd.SysInputLineWndProc = (int (__stdcall *)(HWND__ *, unsigned int, unsigned int, int))SetWindowLongA(
                                                                                                                                                                                                    s_wcd.hwndInputLine,
                                                                                                                                                                                                    -4,
                                                                                                                                                                                                    (int)InputLineWndProc);
            SetFocus(s_wcd.hwndInputLine);
            Con_GetTextCopy(text, 0x4000);
            Conbuf_CleanText(text, target, 0x4000);
            SetWindowTextA(s_wcd.hwndBuffer, target);
            // Task 83 follow-up #3: lay the edit controls out for the initial (bigger) client size instead of
            // leaving them at the old fixed creation sizes until the first manual resize.
            Sys_ConsoleLayout(s_wcd.hWnd);
        }
    }
    // Task 20: print a pending codlogo.bmp install-copy note (the localization note was printed by Com_Init)
    Sys_LooseFile_LogStartup();
}

LRESULT __stdcall ConWndProc(HWND__ *hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    char *cmdString; // [esp+18h] [ebp-20h]

    switch ( uMsg )
    {
        case WM_GETMINMAXINFO:
        {
            // Task 68: keep a usable client for the mouse resize. DefWindowProc fills the maximize size, so
            // only clamp the minimum tracking size here.
            MINMAXINFO *mmi = (MINMAXINFO *)lParam;
            tagRECT rc;

            DefWindowProcA(hWnd, uMsg, wParam, lParam);
            rc.left = 0;
            rc.top = 0;
            rc.right = MulDiv(400, s_consoleDpi, 96);
            rc.bottom = MulDiv(300, s_consoleDpi, 96);
            AdjustWindowRect(&rc, (DWORD)GetWindowLongA(hWnd, GWL_STYLE), 0);
            mmi->ptMinTrackSize.x = rc.right - rc.left;
            mmi->ptMinTrackSize.y = rc.bottom - rc.top;
            return 0;
        }
        case WM_DPICHANGED:
        {
            const int newDpi = HIWORD(wParam);
            const tagRECT *suggested = (const tagRECT *)lParam;

            if ( newDpi > 0 )
                Sys_ConsoleApplyFont(newDpi);
            if ( suggested )
                SetWindowPos(hWnd, 0, suggested->left, suggested->top,
                             suggested->right - suggested->left, suggested->bottom - suggested->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_SIZE:
        {
            // Task 68: WM_SIZE also arrives as SIZE_MINIMIZED, where the children must not move.
            if ( (unsigned __int16)lParam <= 0 || HIWORD(lParam) <= 0 )
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            Sys_ConsoleLayout(hWnd);
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        }
        case WM_ACTIVATE:
            if ( (_WORD)wParam )
            {
                // Task 68: a restore from the taskbar/minimize button re-activates the console; keep it on top
                // and put the caret back in the input line so it is ready to type.
                BringWindowToTop(hWnd);
                SetFocus(s_wcd.hwndInputLine);
            }
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        case WM_CLOSE:
            if (IsDedicatedServer())
            {
                // Queue the normal shutdown: the main thread runs "quit" on its next Cbuf_Execute (right
                // after an in-progress map load), and Com_Quit_f -> Sys_DestroyConsole closes the window.
                // Keep the window visible until then: hiding it here while a load was still running left
                // a stale hidden server process when the queued quit was dropped during the load.
                cmdString = (char *)Com_AllocEvent(5);
                strcpy(cmdString, "quit");
                Sys_QueEvent(0, SE_CONSOLE, 0, 0, strlen(cmdString) + 1, cmdString);
            }
            else
            {
                PostQuitMessage(0);
            }
            return 0;
        default:
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
    }
}

char *__cdecl Conbuf_CleanText(const char *source, char *target, int sizeofTarget)
{
    const char *start; // [esp+0h] [ebp-8h]
    const char *last; // [esp+4h] [ebp-4h]

    start = target;
    last = &target[sizeofTarget - 3];
    while ( *source && target <= last )
    {
        if ( *source == 10 && source[1] == 13 )
        {
            *target = 13;
            target[1] = 10;
            target += 2;
            source += 2;
        }
        else if ( *source == 13 )
        {
            *target = 13;
            target[1] = 10;
            target += 2;
            ++source;
        }
        else if ( *source == 10 )
        {
            *target = 13;
            target[1] = 10;
            target += 2;
            ++source;
        }
        else if ( source && *source == 94 && source[1] && source[1] != 94 && source[1] >= 48 && source[1] <= 64 )
        {
            source += 2;
        }
        else
        {
            *target++ = *source++;
        }
    }
    *target = 0;
    return (char *)(target - start);
}

void __cdecl Sys_DestroyConsole()
{
    if ( s_wcd.hWnd )
    {
        ShowWindow(s_wcd.hWnd, 0);
        CloseWindow(s_wcd.hWnd);
        DestroyWindow(s_wcd.hWnd);
        s_wcd.hWnd = 0;
    }
}

// Task 68: Windows blocks a background process from calling SetForegroundWindow, so the console opened behind
// the launcher and stayed unfocused. Attach to the current foreground thread for the duration of the call, which
// lets the freshly created console become the active window and puts the caret in the input line.
static void Sys_ForceConsoleForeground()
{
    HWND fg;
    DWORD fgThread;
    DWORD myThread;
    bool attached = false;

    fg = GetForegroundWindow();
    fgThread = fg ? GetWindowThreadProcessId(fg, 0) : 0;
    myThread = GetCurrentThreadId();
    if ( fgThread && fgThread != myThread )
        attached = AttachThreadInput(myThread, fgThread, TRUE) != 0;
    BringWindowToTop(s_wcd.hWnd);
    SetForegroundWindow(s_wcd.hWnd);
    SetActiveWindow(s_wcd.hWnd);
    SetFocus(s_wcd.hwndInputLine);
    if ( attached )
        AttachThreadInput(myThread, fgThread, FALSE);
}

// Ad-hoc task 17: the shared title refresh needs a way to update the Win32 caption after
// the socket has been bound (the window can be created before net_ip/net_port exist).
// No-op when there is no console window (headless) and on the Linux dedicated build.
void __cdecl Sys_SetConsoleTitle(const char *title)
{
    if ( s_wcd.hWnd && title )
        SetWindowTextA(s_wcd.hWnd, title);
}

void __cdecl Sys_ShowConsole()
{
    HMODULE ModuleHandleA; // eax

    if ( Sys_IsHeadless() ) // zombies: headless never creates or shows the console window
        return;
    if ( !s_wcd.hWnd )
    {
        ModuleHandleA = GetModuleHandleA(0);
        Sys_CreateConsole(ModuleHandleA);
        if ( !s_wcd.hWnd )
        {
            // A dedicated server may run without a usable desktop (Wine with no X11/Xvfb driver, a service session).
            // The Task 68 console window is optional there: Sys_Print mirrors every line to stdout, Com_LogPrintMessage
            // writes the log file, and Sys_ConsoleInput still runs commands queued by anything but the missing edit line.
            // Record the fallback once and keep serving; only a non-dedicated run keeps the old assert.
            if ( Sys_IsDedicatedRuntime() )
            {
                Com_Printf(16, "Sys_ShowConsole: dedicated server has no usable console window; continuing without one (log only)\n");
                return;
            }
            if ( !Assert_MyHandler("C:\\projects_pc\\cod\\codsrc\\src\\win32\\win_syscon.cpp", 379, 0, "%s", "s_wcd.hWnd") )
            {
                __debugbreak();
            }
        }
    }
    // Ad-hoc task 17: re-read the bound address now that the window exists. If the
    // dvar/port were already known at creation this is a no-op; otherwise the caption
    // changes from the early placeholder to the real "<ip>:<port>" here.
    Com_BO1RefreshWindowTitle();
    // Task 68: a dedicated console opens as a normal, focusable window: restore it if the launcher or the user
    // minimized it, raise it and put the caret in the input line. Headless returned above, so this never steals
    // focus there.
    ShowWindow(s_wcd.hWnd, SW_RESTORE);
    Sys_ForceConsoleForeground();
    SendMessageA(s_wcd.hwndBuffer, 0xB6u, 0, 0xFFFF);
}

// Task 69: the console window fills s_wcd.consoleText from WM_CHAR (InputLineWndProc),
// which needs someone at the keyboard. A server started by a script has no one to type,
// so when stdin is a pipe or a redirected file, read it here and return one line at a
// time. Task68's window behaviour is unchanged when stdin is a console.
//
// Iteration 2: the full exe run as a dedicated server without a console window
// ('+set dedicated 1' under Wine with no X11/Xvfb, a service session) compiles and calls
// this same reader at runtime (Sys_ConsoleInput gates it on Sys_IsDedicatedRuntime() &&
// !s_wcd.hWnd); the BO1_DEDICATED target keeps calling it unconditionally. A redirected
// stdin can be:
//   - a regular file (FILE_TYPE_DISK): ReadFile never waits for a writer, so the frame
//     thread reads it directly to EOF, as before;
//   - an anonymous pipe or a POSIX FIFO (both FILE_TYPE_PIPE under Windows and Wine;
//     Wine's GetFileSizeEx returns 0/success even for a pipe, so the file type is the
//     discriminator): ReadFile blocks while a writer is connected and idle, and a FIFO
//     can get new writers after its previous writer closed (Wine's ReadFile returns 0
//     bytes in between, not a permanent error). A small reader thread does the blocking
//     ReadFile and pushes complete lines into a bounded queue; Sys_ConsoleInput pops one
//     line per frame without ever blocking;
//   - /dev/null (StandardInput=null under Wine reports FILE_TYPE_CHAR) or a console:
//     ignored, no thread and no polling, a quiet no-op.
// Lines are bounded to the 511-byte s_wcd.returnedText capacity, split on '\n' with one
// trailing '\r' stripped (CRLF/LF), and an overlong line without a newline is returned as
// one line, matching the Task 69 reader. A final partial line at EOF is returned too.
#define CONSOLE_STREAM_QUEUE_LINES 32
#define CONSOLE_LINE_MAX 511

static HANDLE s_dedicatedStdin = INVALID_HANDLE_VALUE;
static bool s_dedicatedStdinChecked;
static bool s_dedicatedStdinEof;
static bool s_dedicatedStdinStream;
static char s_dedicatedLine[512];
static int s_dedicatedLineLen;

static char s_streamLine[512];
static int s_streamLineLen;
static char s_streamQueue[CONSOLE_STREAM_QUEUE_LINES][512];
static int s_streamQueueHead;
static int s_streamQueueTail;
static int s_streamQueueCount;
static CRITICAL_SECTION s_streamQueueCs;
static CONDITION_VARIABLE s_streamQueueNotFull;

static void Sys_ConsoleStreamPushLine(const char *text, int len)
{
    if ( len < 0 )
        len = 0;
    if ( len > CONSOLE_LINE_MAX )
        len = CONSOLE_LINE_MAX;

    EnterCriticalSection(&s_streamQueueCs);
    while ( s_streamQueueCount >= CONSOLE_STREAM_QUEUE_LINES )
        SleepConditionVariableCS(&s_streamQueueNotFull, &s_streamQueueCs, INFINITE);
    char *slot = s_streamQueue[s_streamQueueTail];
    memcpy(slot, text, (size_t)len);
    slot[len] = 0;
    s_streamQueueTail = (s_streamQueueTail + 1) % CONSOLE_STREAM_QUEUE_LINES;
    ++s_streamQueueCount;
    LeaveCriticalSection(&s_streamQueueCs);
}

static void Sys_ConsoleStreamFeed(const char *data, DWORD len)
{
    for ( DWORD i = 0; i < len; ++i )
    {
        const char c = data[i];
        if ( c == '\n' )
        {
            int lineLen = s_streamLineLen;
            if ( lineLen > 0 && s_streamLine[lineLen - 1] == '\r' )
                --lineLen;
            s_streamLine[lineLen] = 0;
            Sys_ConsoleStreamPushLine(s_streamLine, lineLen);
            s_streamLineLen = 0;
            continue;
        }
        s_streamLine[s_streamLineLen++] = c;
        if ( s_streamLineLen >= CONSOLE_LINE_MAX )
        {
            // A command with no newline in a full buffer: return it as one line.
            s_streamLine[s_streamLineLen] = 0;
            Sys_ConsoleStreamPushLine(s_streamLine, s_streamLineLen);
            s_streamLineLen = 0;
        }
    }
}

static void Sys_ConsoleStreamFlushPartial()
{
    if ( s_streamLineLen <= 0 )
        return;
    s_streamLine[s_streamLineLen] = 0;
    Sys_ConsoleStreamPushLine(s_streamLine, s_streamLineLen);
    s_streamLineLen = 0;
}

static DWORD WINAPI Sys_ConsoleStreamThread(LPVOID)
{
    char buf[256];
    DWORD idleRetryMs = 50;

    for ( ;; )
    {
        DWORD got = 0;
        if ( ReadFile(s_dedicatedStdin, buf, sizeof(buf), &got, NULL) && got > 0 )
        {
            Sys_ConsoleStreamFeed(buf, got);
            idleRetryMs = 50;
            continue;
        }
        // End of the current writer session (or EOF on an anonymous pipe): Wine returns
        // success with 0 bytes, Windows returns ERROR_BROKEN_PIPE. Return a final line
        // without a newline once, then sleep and try ReadFile again. Retrying is what
        // lets a FIFO accept a later writer (systemd StandardInput=file:<fifo>), and the
        // sleep keeps an anonymous pipe whose writer is gone from spinning; the frame
        // thread only pops the queue and never waits on this loop.
        Sys_ConsoleStreamFlushPartial();
        Sleep(idleRetryMs);
        if ( idleRetryMs < 500 )
            idleRetryMs *= 2;
    }
    return 0;
}

static bool Sys_ConsoleStreamPopLine(char *out, int outSize)
{
    bool haveLine = false;

    EnterCriticalSection(&s_streamQueueCs);
    if ( s_streamQueueCount > 0 )
    {
        const char *slot = s_streamQueue[s_streamQueueHead];
        int len = (int)strlen(slot);
        if ( len > outSize - 1 )
            len = outSize - 1;
        memcpy(out, slot, (size_t)len);
        out[len] = 0;
        s_streamQueueHead = (s_streamQueueHead + 1) % CONSOLE_STREAM_QUEUE_LINES;
        --s_streamQueueCount;
        WakeConditionVariable(&s_streamQueueNotFull);
        haveLine = true;
    }
    LeaveCriticalSection(&s_streamQueueCs);
    return haveLine;
}

static void Sys_ConsolePipeInit()
{
    if ( s_dedicatedStdinChecked )
        return;
    s_dedicatedStdinChecked = true;
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    if ( !h || h == INVALID_HANDLE_VALUE )
        return;

    const DWORD type = GetFileType(h);
    if ( type == FILE_TYPE_PIPE )
    {
        s_dedicatedStdin = h;
        InitializeCriticalSection(&s_streamQueueCs);
        InitializeConditionVariable(&s_streamQueueNotFull);
        HANDLE thread = CreateThread(NULL, 0, Sys_ConsoleStreamThread, NULL, 0, NULL);
        if ( thread )
        {
            CloseHandle(thread);
            s_dedicatedStdinStream = true;
        }
        else
        {
            // No thread means no safe non-blocking reader; leave input disabled
            // rather than falling back to a blocking ReadFile in the frame loop.
            s_dedicatedStdin = INVALID_HANDLE_VALUE;
        }
        return;
    }
    if ( type == FILE_TYPE_DISK )
    {
        // Regular redirected file: ReadFile in Sys_ConsoleInput is bounded and never waits for a writer.
        s_dedicatedStdin = h;
        return;
    }
    // FILE_TYPE_CHAR (console, /dev/null) or FILE_TYPE_UNKNOWN: quiet no-op.
}

static bool Sys_ConsoleFileReadLine(char *out, int outSize)
{
    if ( s_dedicatedStdin == INVALID_HANDLE_VALUE || outSize <= 0 )
        return false;

    while ( !s_dedicatedStdinEof )
    {
        int newline = -1;
        for ( int i = 0; i < s_dedicatedLineLen; ++i )
        {
            if ( s_dedicatedLine[i] == '\n' )
            {
                newline = i;
                break;
            }
        }
        if ( newline >= 0 )
        {
            int len = newline;
            if ( len > 0 && s_dedicatedLine[len - 1] == '\r' )
                --len;
            if ( len > outSize - 1 )
                len = outSize - 1;
            memcpy(out, s_dedicatedLine, (size_t)len);
            out[len] = 0;
            const int rest = s_dedicatedLineLen - (newline + 1);
            if ( rest > 0 )
                memmove(s_dedicatedLine, s_dedicatedLine + newline + 1, (size_t)rest);
            s_dedicatedLineLen = rest;
            return true;
        }
        if ( s_dedicatedLineLen >= (int)sizeof(s_dedicatedLine) - 1 )
        {
            // A command with no newline in a full buffer: return it as one line.
            int len = s_dedicatedLineLen;
            if ( len > outSize - 1 )
                len = outSize - 1;
            memcpy(out, s_dedicatedLine, (size_t)len);
            out[len] = 0;
            s_dedicatedLineLen = 0;
            return true;
        }

        DWORD avail = (DWORD)(sizeof(s_dedicatedLine) - 1 - s_dedicatedLineLen);
        DWORD got = 0;
        if ( !ReadFile(s_dedicatedStdin, s_dedicatedLine + s_dedicatedLineLen, avail, &got, NULL) || got == 0 )
        {
            s_dedicatedStdinEof = true;
            break;
        }
        s_dedicatedLineLen += (int)got;
    }

    if ( s_dedicatedStdinEof && s_dedicatedLineLen > 0 )
    {
        int len = s_dedicatedLineLen;
        if ( len > outSize - 1 )
            len = outSize - 1;
        memcpy(out, s_dedicatedLine, (size_t)len);
        out[len] = 0;
        s_dedicatedLineLen = 0;
        return true;
    }
    return false;
}

static bool Sys_ConsolePipeReadLine(char *out, int outSize)
{
    Sys_ConsolePipeInit();
    if ( outSize <= 0 )
        return false;
    if ( s_dedicatedStdinStream )
        return Sys_ConsoleStreamPopLine(out, outSize);
    return Sys_ConsoleFileReadLine(out, outSize);
}

char *__cdecl Sys_ConsoleInput()
{
    char v1; // dl
    char *returnedText; // [esp+8h] [ebp-8h]
    char *consoleText; // [esp+Ch] [ebp-4h]

    // bo1_console_font_pt can also be changed from the console while the server is running.
    if ( s_wcd.hWnd && Sys_ConsoleFontPointSize() != s_consoleFontPt )
        Sys_ConsoleApplyFont(s_consoleDpi);

#ifdef BO1_DEDICATED
    if ( Sys_ConsolePipeReadLine(s_wcd.returnedText, sizeof(s_wcd.returnedText)) )
        return s_wcd.returnedText;
#else
    // Iteration 2: full exe run as a windowless dedicated server. Runtime-gated so a headed
    // client never touches stdin (the console edit-control path below stays byte-identical)
    // and a dedicated server whose Task 68 console window exists keeps using that window.
    if ( Sys_IsDedicatedRuntime() && !s_wcd.hWnd && Sys_ConsolePipeReadLine(s_wcd.returnedText, sizeof(s_wcd.returnedText)) )
        return s_wcd.returnedText;
#endif
    if ( !s_wcd.consoleText[0] )
        return 0;
    consoleText = s_wcd.consoleText;
    returnedText = s_wcd.returnedText;
    do
    {
        v1 = *consoleText;
        *returnedText++ = *consoleText++;
    }
    while ( v1 );
    s_wcd.consoleText[0] = 0;
    return s_wcd.returnedText;
}

void __cdecl Conbuf_AppendText(char *pMsg)
{
    char target[32772]; // [esp+20h] [ebp-8010h] BYREF
    char *source; // [esp+8028h] [ebp-8h]
    char *v3; // [esp+802Ch] [ebp-4h]

    if ( !s_wcd.hwndBuffer )
    {
        // Windowless dedicated run: the Task 68 edit control does not exist, so there is nothing to append. Sys_Print
        // already mirrored the line to stdout and Com_LogPrintMessage wrote the log file. Every other run (a client's
        // error console, a console that failed halfway) keeps the old assert.
        if ( Sys_IsDedicatedRuntime() )
            return;
        if ( !Assert_MyHandler("C:\\projects_pc\\cod\\codsrc\\src\\win32\\win_syscon.cpp", 414, 0, "%s", "s_wcd.hwndBuffer") )
        {
            __debugbreak();
        }
    }
    if ( strlen(pMsg) <= 0x3FFF )
        source = pMsg;
    else
        source = &pMsg[strlen(pMsg) - 0x3FFF];
    v3 = Conbuf_CleanText(source, target, 0x8000);
    s_totalChars += (unsigned int)v3;
    if ( s_totalChars <= CONBUF_SCROLLBACK_BYTES )
    {
        // Task 68: (WPARAM)-1 is the end-of-text marker; 0xFFFF is a real character index once the buffer is
        // larger than 64 KB, which would insert the next message in the middle.
        SendMessageA(s_wcd.hwndBuffer, 0xB1u, (WPARAM)-1, (LPARAM)-1);
    }
    else
    {
        SendMessageA(s_wcd.hwndBuffer, 0xB1u, 0, -1);
        s_totalChars = (unsigned int)v3;
    }
    SendMessageA(s_wcd.hwndBuffer, 0xB6u, 0, 0xFFFF);
    SendMessageA(s_wcd.hwndBuffer, 0xB7u, 0, 0);
    SendMessageA(s_wcd.hwndBuffer, 0xC2u, 0, (LPARAM)target);
}

void __cdecl Conbuf_AppendTextInMainThread(char *msg)
{
    if ( s_wcd.hwndBuffer )
    {
        if ( Sys_IsMainThread() )
            Conbuf_AppendText(msg);
    }
}

void __cdecl Sys_SetErrorText(const char *buf)
{
    HWND ActiveWindow; // eax

    I_strncpyz(s_wcd.errorString, buf, 512);
    if ( Sys_IsHeadless() ) // zombies: no message box (Sys_Error ends headless runs before this anyway)
        return;
    if ( Sys_IsDedicatedRuntime() )
    {
        // A dedicated server may run without a usable desktop (Wine without X11/Xvfb, a service session) or with the
        // Task 68 console window, but there is never a user to dismiss a modal message box. Sys_Error already wrote the
        // text to the emergency log and the engine log; repeat it on stderr and let the caller terminate non-zero.
        // A non-dedicated client is unchanged.
        fprintf(stderr, "Sys_SetErrorText: %s\n", buf);
        fflush(stderr);
        return;
    }
    DestroyWindow(s_wcd.hwndInputLine);
    s_wcd.hwndInputLine = 0;
    ActiveWindow = GetActiveWindow();
    MessageBoxA(ActiveWindow, buf, "Error", 0x10u);
}

// Task 83 follow-up: a dedicated server launched from the Windows desktop (double-click, HTA launcher or a console)
// owns only the Task 68 console window, and Sys_Error used to terminate the process at once, so the window vanished
// before the player could read a fatal bind error. This helper keeps that window visible with a prominent error block
// and the normal steady title until the user explicitly closes the window (close button/X or Alt+F4 -> WM_CLOSE),
// then returns so Sys_Error still terminates 2. Ordinary keys, characters and mouse clicks are ignored.
//
// Interactive detection (no modal MessageBox, no hang in unattended runs):
//   - only the main thread, only with an existing Task 68 console HWND (s_wcd.hWnd);
//   - not Wine (ntdll!wine_get_version): Wine/Xvfb or a service session must stay non-interactive, exit 2;
//   - window station must be visible (WSF_VISIBLE), so session-0/service runs never wait;
//   - stdin/stdout/stderr must not be a pipe or a regular file. Redirected logs, FIFO/pipe runs and the
//     Task 83 automation harness are therefore non-interactive and terminate at once. Invalid/NULL or console
//     (FILE_TYPE_CHAR) handles are what Explorer/HTA/cmd launches of this GUI-subsystem exe have, so those wait.
// Headless runs never reach here (Sys_Error terminates headless before Sys_SetErrorText).
static bool Sys_DedicatedErrorIsWine()
{
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    return ntdll != 0 && GetProcAddress(ntdll, "wine_get_version") != 0;
}

static bool Sys_DedicatedErrorStdioRedirected()
{
    static const DWORD kHandles[3] = { STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE };
    for ( int i = 0; i < 3; ++i )
    {
        HANDLE h = GetStdHandle(kHandles[i]);
        if ( !h || h == INVALID_HANDLE_VALUE )
            continue;
        const DWORD type = GetFileType(h);
        if ( type == FILE_TYPE_PIPE || type == FILE_TYPE_DISK )
            return true;
    }
    return false;
}

static bool Sys_DedicatedErrorWindowStationVisible()
{
    HWINSTA station = GetProcessWindowStation();
    USEROBJECTFLAGS flags;
    DWORD needed = 0;

    if ( !station )
        return false;
    memset(&flags, 0, sizeof(flags));
    if ( !GetUserObjectInformationA(station, UOI_FLAGS, &flags, sizeof(flags), &needed) )
        return false;
    return (flags.dwFlags & WSF_VISIBLE) != 0;
}

static bool Sys_DedicatedErrorShouldWait()
{
    if ( Sys_IsHeadless() || !Sys_IsMainThread() )
        return false;
    if ( !s_wcd.hWnd || !IsWindow(s_wcd.hWnd) || !IsWindowVisible(s_wcd.hWnd) )
        return false;
    if ( Sys_DedicatedErrorIsWine() )
        return false;
    if ( !Sys_DedicatedErrorWindowStationVisible() )
        return false;
    if ( Sys_DedicatedErrorStdioRedirected() )
        return false;
    return true;
}

void __cdecl Sys_DedicatedErrorWait(const char *buf)
{
    char errorText[512];
    char block[1400];

    if ( !Sys_DedicatedErrorShouldWait() )
        return;

    I_strncpyz(errorText, buf ? buf : "", sizeof(errorText));

    // Bring the console back if it was minimized or covered by the launcher while the server was starting.
    ShowWindow(s_wcd.hWnd, SW_RESTORE);
    Sys_ForceConsoleForeground();

    // Append a clearly marked fatal block to the console edit control (Com_Error already printed the
    // "Com_ERROR: ..." line). Sys_Print/Conbuf keeps the engine log unchanged; this is console-only UI.
    // Do not touch the caption: the real title stays steady, and only an explicit window close (WM_CLOSE from
    // the X button / Alt+F4, WM_QUIT, or a hidden/destroyed window) ends the wait. Keys, characters and mouse
    // clicks inside the console are ignored so the error cannot be dismissed by accident.
    Com_sprintf(block, sizeof(block),
        "\n\n======================================================================\n"
        "  FATAL ERROR - DEDICATED SERVER STOPPED\n"
        "%s\n"
        "  Close this window with the close button (X) to exit.\n"
        "======================================================================\n",
        errorText);
    Conbuf_AppendText(block);
    SendMessageA(s_wcd.hwndBuffer, 0xB6u, 0, 0xFFFF); // EM_SCROLLCARET
    UpdateWindow(s_wcd.hwndBuffer);
    UpdateWindow(s_wcd.hWnd);

    for ( ;; )
    {
        if ( !IsWindow(s_wcd.hWnd) || !IsWindowVisible(s_wcd.hWnd) )
            break;

        bool dismiss = false;
        MSG msg;
        while ( PeekMessageA(&msg, 0, 0, 0, PM_REMOVE) )
        {
            if ( msg.message == WM_QUIT )
            {
                dismiss = true;
                break;
            }
            if ( msg.message == WM_CLOSE && msg.hwnd == s_wcd.hWnd )
            {
                dismiss = true;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if ( dismiss )
            break;

        Sleep(15);
    }
}
