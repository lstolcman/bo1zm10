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

WinConData s_wcd;
unsigned int s_totalChars;

// Task 68: keep the boot/startup lines in the console window much longer. The old 0x4000 (16 KB) wipe dropped
// them as soon as the server finished loading. Keep 128 KB of text and give the edit control 256 KB of headroom.
#define CONBUF_SCROLLBACK_BYTES (128 * 1024)
#define CONBUF_EDIT_LIMIT (256 * 1024)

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
    int cHeight; // [esp+4038h] [ebp-4028h]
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
        Rect.left = 0;
        Rect.right = 620;
        Rect.top = 0;
        Rect.bottom = 450;
        AdjustWindowRect(&Rect, dwStyle, 0);
        DesktopWindow = GetDesktopWindow();
        hdc = GetDC(DesktopWindow);
        DeviceCaps = GetDeviceCaps(hdc, 8);
        v7 = GetDeviceCaps(hdc, 10);
        v4 = hdc;
        v2 = GetDesktopWindow();
        ReleaseDC(v2, v4);
        s_wcd.windowWidth = Rect.right - Rect.left + 1;
        s_wcd.windowHeight = Rect.bottom - Rect.top + 1;
        s_wcd.hWnd = CreateWindowExA(
                                     0,
                                     lpClassName,
                                     lpWindowName,
                                     dwStyle,
                                     (DeviceCaps - 600) / 2,
                                     (v7 - 450) / 2,
                                     Rect.right - Rect.left + 1,
                                     Rect.bottom - Rect.top + 1,
                                     0,
                                     0,
                                     hInstance,
                                     0);
        if ( s_wcd.hWnd )
        {
            hdc = GetDC(s_wcd.hWnd);
            v3 = GetDeviceCaps(hdc, 90);
            cHeight = -MulDiv(8, v3, 72);
            s_wcd.hfBufferFont = CreateFontA(cHeight, 0, 0, 0, 300, 0, 0, 0, 1u, 0, 0, 0, 0x31u, "Courier New");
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
            SendMessageA(s_wcd.hwndBuffer, 0x30u, (WPARAM)s_wcd.hfBufferFont, 0);
            s_wcd.SysInputLineWndProc = (int (__stdcall *)(HWND__ *, unsigned int, unsigned int, int))SetWindowLongA(
                                                                                                                                                                                                    s_wcd.hwndInputLine,
                                                                                                                                                                                                    -4,
                                                                                                                                                                                                    (int)InputLineWndProc);
            SendMessageA(s_wcd.hwndInputLine, 0x30u, (WPARAM)s_wcd.hfBufferFont, 0);
            SetFocus(s_wcd.hwndInputLine);
            Con_GetTextCopy(text, 0x4000);
            Conbuf_CleanText(text, target, 0x4000);
            SetWindowTextA(s_wcd.hwndBuffer, target);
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
            rc.right = 400;
            rc.bottom = 300;
            AdjustWindowRect(&rc, (DWORD)GetWindowLongA(hWnd, GWL_STYLE), 0);
            mmi->ptMinTrackSize.x = rc.right - rc.left;
            mmi->ptMinTrackSize.y = rc.bottom - rc.top;
            return 0;
        }
        case WM_SIZE:
        {
            // Task 68: WM_SIZE also arrives as SIZE_MINIMIZED, where the children must not move.
            int clientWidth = (unsigned __int16)lParam;
            int clientHeight = HIWORD(lParam);
            int editWidth;
            int editHeight;

            if ( clientWidth <= 0 || clientHeight <= 0 )
                return DefWindowProcA(hWnd, uMsg, wParam, lParam);
            editWidth = clientWidth - 15;
            if ( editWidth < 1 )
                editWidth = 1;
            editHeight = clientHeight - 100;
            if ( editHeight < 1 )
                editHeight = 1;
            if ( IsWindow(s_wcd.hwndBuffer) )
                MoveWindow(s_wcd.hwndBuffer, 5, 70, editWidth, editHeight, TRUE);
            if ( IsWindow(s_wcd.hwndInputLine) )
                MoveWindow(s_wcd.hwndInputLine, 5, clientHeight - 22, editWidth, 20, TRUE);
            s_wcd.windowWidth = clientWidth;
            s_wcd.windowHeight = clientHeight;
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
                // Task 68: hide the window at once so the X feels instant; the queued quit still runs the
                // normal shutdown on the main thread.
                ShowWindow(s_wcd.hWnd, SW_HIDE);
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

#ifdef BO1_DEDICATED
// Task 69: the console window fills s_wcd.consoleText from WM_CHAR (InputLineWndProc),
// which needs someone at the keyboard. A server started by a script has no one to type,
// so when stdin is a pipe or a redirected file, poll it here and return one line at a
// time. PeekNamedPipe keeps the poll non-blocking: a pipe with no data returns 0 and the
// server keeps running frames. A redirected file is read to EOF; a final line without a
// newline is returned too. Task68's window behaviour is unchanged when stdin is a console.
static HANDLE s_dedicatedStdin = INVALID_HANDLE_VALUE;
static bool s_dedicatedStdinChecked;
static bool s_dedicatedStdinEof;
static char s_dedicatedLine[512];
static int s_dedicatedLineLen;

static void Sys_ConsolePipeInit()
{
    if ( s_dedicatedStdinChecked )
        return;
    s_dedicatedStdinChecked = true;
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    if ( h && h != INVALID_HANDLE_VALUE )
    {
        DWORD type = GetFileType(h);
        if ( type == FILE_TYPE_PIPE || type == FILE_TYPE_DISK )
            s_dedicatedStdin = h;
    }
}

static bool Sys_ConsolePipeReadLine(char *out, int outSize)
{
    Sys_ConsolePipeInit();
    if ( s_dedicatedStdin == INVALID_HANDLE_VALUE || outSize <= 0 )
        return false;

    const DWORD type = GetFileType(s_dedicatedStdin);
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
            memcpy(out, s_dedicatedLine, len);
            out[len] = 0;
            const int rest = s_dedicatedLineLen - (newline + 1);
            if ( rest > 0 )
                memmove(s_dedicatedLine, s_dedicatedLine + newline + 1, rest);
            s_dedicatedLineLen = rest;
            return true;
        }
        if ( s_dedicatedLineLen >= (int)sizeof(s_dedicatedLine) - 1 )
        {
            // A command with no newline in a full buffer: return it as one line.
            int len = s_dedicatedLineLen;
            if ( len > outSize - 1 )
                len = outSize - 1;
            memcpy(out, s_dedicatedLine, len);
            out[len] = 0;
            s_dedicatedLineLen = 0;
            return true;
        }

        DWORD avail = (DWORD)(sizeof(s_dedicatedLine) - 1 - s_dedicatedLineLen);
        if ( type == FILE_TYPE_PIPE )
        {
            if ( !PeekNamedPipe(s_dedicatedStdin, NULL, 0, NULL, &avail, NULL) )
            {
                s_dedicatedStdinEof = true;
                break;
            }
            if ( avail == 0 )
                break; // no data now: keep the server frame going
            const DWORD room = (DWORD)(sizeof(s_dedicatedLine) - 1 - s_dedicatedLineLen);
            if ( avail > room )
                avail = room;
        }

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
        memcpy(out, s_dedicatedLine, len);
        out[len] = 0;
        s_dedicatedLineLen = 0;
        return true;
    }
    return false;
}
#endif

char *__cdecl Sys_ConsoleInput()
{
    char v1; // dl
    char *returnedText; // [esp+8h] [ebp-8h]
    char *consoleText; // [esp+Ch] [ebp-4h]

#ifdef BO1_DEDICATED
    if ( Sys_ConsolePipeReadLine(s_wcd.returnedText, sizeof(s_wcd.returnedText)) )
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
    if ( Sys_IsDedicatedRuntime() && !s_wcd.hWnd )
    {
        // A dedicated server may run without a usable desktop (Wine without X11/Xvfb, a service session), and there is no
        // one to dismiss a message box. Sys_Error already wrote the text to the emergency log and the engine log; repeat
        // it on stderr for a service or a redirected run. A dedicated server whose console window exists keeps the box
        // below, and a client is unchanged.
        fprintf(stderr, "Sys_SetErrorText: %s\n", buf);
        fflush(stderr);
        return;
    }
    DestroyWindow(s_wcd.hwndInputLine);
    s_wcd.hwndInputLine = 0;
    ActiveWindow = GetActiveWindow();
    MessageBoxA(ActiveWindow, buf, "Error", 0x10u);
}
