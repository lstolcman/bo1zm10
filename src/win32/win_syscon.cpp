#include "win_syscon.h"
#include "win_common.h"
#include <universal/q_shared.h>
#include "win_main.h"
#include <client/cl_console.h>
#include <qcommon/threads.h>
#include <deque>
#include <mutex>
#include <string>

WinConData s_wcd;
unsigned int s_totalChars;

// Task 68: the console keeps a rolling 128 KB of cleaned text in this translation unit instead of wiping the
// whole edit control every 16 KB. EM_SETLIMITTEXT gets the same cap so the edit control never truncates what
// this buffer already holds. Only the UI thread touches these.
#define CONBUF_MAX_TEXT (128 * 1024)
// Task 68: once the buffer is full, drop a whole chunk of old lines at once instead of rebuilding the edit
// control on every new line. 16 KB keeps the front-delete cost amortized over a few hundred lines.
#define CONBUF_TRIM_CHUNK (16 * 1024)
static char s_conbufText[CONBUF_MAX_TEXT + 1];
static int s_conbufLen;

// Task 68: prints from threads other than the UI thread are copied here and drained once per frame from
// Win_GetEvent (win_main.cpp). The queue is bounded so a chatty non-main thread cannot grow it forever.
static std::mutex s_pendingTextMutex;
static std::deque<std::string> s_pendingText;
static size_t s_pendingTextBytes;
static const size_t CONBUF_PENDING_MAX_BYTES = 256 * 1024;

// Task 68: append one command to the history, oldest first. Blank lines are skipped, a consecutive duplicate
// is ignored and a full history drops its oldest entry. UI thread only.
static void Conbuf_HistoryAdd(const char *line)
{
    int i;

    if ( !line || !line[0] )
        return;
    for ( i = 0; line[i]; ++i )
    {
        if ( line[i] != ' ' && line[i] != '\t' && line[i] != '\r' && line[i] != '\n' )
            break;
    }
    if ( !line[i] )
        return;
    if ( s_wcd.cmdHistoryCount > 0
        && !strcmp(s_wcd.cmdHistory[s_wcd.cmdHistoryCount - 1], line) )
        return;
    if ( s_wcd.cmdHistoryCount >= 128 )
    {
        memmove(s_wcd.cmdHistory[0], s_wcd.cmdHistory[1], 127 * 512);
        s_wcd.cmdHistoryCount = 127;
    }
    I_strncpyz(s_wcd.cmdHistory[s_wcd.cmdHistoryCount], line, 512);
    ++s_wcd.cmdHistoryCount;
    s_wcd.cmdHistoryPos = 0;
    s_wcd.cmdHistoryDraft[0] = 0;
}

// Task 68: Up/Down on the input line. Returns true when the key was consumed, false to let the edit control
// handle it (Down on the newest entry). UI thread only.
static bool Conbuf_HistoryNavigate(bool up)
{
    const char *next;

    if ( s_wcd.cmdHistoryCount <= 0 )
        return false;
    if ( up )
    {
        if ( s_wcd.cmdHistoryPos >= s_wcd.cmdHistoryCount )
            return true; // already showing the oldest entry, keep the caret where it is
        if ( s_wcd.cmdHistoryPos == 0 )
            GetWindowTextA(s_wcd.hwndInputLine, s_wcd.cmdHistoryDraft, sizeof(s_wcd.cmdHistoryDraft));
        ++s_wcd.cmdHistoryPos;
        next = s_wcd.cmdHistory[s_wcd.cmdHistoryCount - s_wcd.cmdHistoryPos];
    }
    else
    {
        if ( s_wcd.cmdHistoryPos <= 0 )
            return false; // newest entry, editor holds the draft again
        --s_wcd.cmdHistoryPos;
        if ( s_wcd.cmdHistoryPos == 0 )
            next = s_wcd.cmdHistoryDraft;
        else
            next = s_wcd.cmdHistory[s_wcd.cmdHistoryCount - s_wcd.cmdHistoryPos];
    }
    SetWindowTextA(s_wcd.hwndInputLine, next);
    SendMessageA(s_wcd.hwndInputLine, 0xB1u, (WPARAM)-1, (LPARAM)-1); // EM_SETSEL: caret at the end
    return true;
}

// Task 68 follow-up: closing the dedicated console hides the window at once and asks the main loop to run the
// normal shutdown. Com_Quit_f must not be called from the window procedure (locks/worker threads are live there).
static volatile LONG s_consoleQuitRequested;

void __cdecl Sys_RequestConsoleQuit()
{
    InterlockedExchange(&s_consoleQuitRequested, 1);
}

bool __cdecl Sys_ConsoleQuitRequested()
{
    return InterlockedCompareExchange(&s_consoleQuitRequested, 0, 0) != 0;
}

// Task 68 follow-up: the stock EDIT control does not implement Ctrl+A here, so the read-only log buffer gets a
// subclass that selects everything. Every other key and WM_COPY/WM_PASTE/WM_CUT/WM_UNDO reaches the default
// edit procedure untouched.
static WNDPROC s_bufferOldWndProc;

// Task 68 follow-up: Ctrl+A. GetAsyncKeyState is used instead of GetKeyState because synthetic Ctrl+A
// (keybd_event/SendInput) is not always reflected in the focused thread's keyboard state at the time the
// WM_KEYDOWN arrives. WM_CHAR 0x01 is the fallback for the same reason.
static bool Conbuf_CtrlDown()
{
    return (GetKeyState(VK_CONTROL) & 0x8000) != 0 || (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
}

static bool Conbuf_IsSelectAllKey(UINT uMsg, WPARAM wParam)
{
    if ( uMsg == WM_KEYDOWN && wParam == 'A' && Conbuf_CtrlDown() )
        return true;
    return uMsg == WM_CHAR && wParam == 1;
}

LRESULT __stdcall BufferWndProc(HWND__ *hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if ( Conbuf_IsSelectAllKey(uMsg, wParam) )
    {
        SendMessageA(hWnd, EM_SETSEL, 0, (LPARAM)-1);
        return 0;
    }
    return CallWindowProcA(s_bufferOldWndProc, hWnd, uMsg, wParam, lParam);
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
    else if ( Conbuf_IsSelectAllKey(uMsg, (WPARAM)wParam) )
    {
        // Task 68 follow-up: Ctrl+A selects the whole input line; the stock edit does not do it here.
        SendMessageA(hWnd, EM_SETSEL, 0, (LPARAM)-1);
        return 0;
    }
    else if ( uMsg == 256 && (wParam == (HWND__ *)0x26 || wParam == (HWND__ *)0x28) )
    {
        // Task 68: Up (0x26) / Down (0x28) walk the command history; swallow the key so the edit control
        // does not also move the caret.
        if ( Conbuf_HistoryNavigate(wParam == (HWND__ *)0x26) )
            return 0;
    }
    else if ( uMsg == 258 && wParam == (HWND__ *)13 )
    {
        GetWindowTextA(s_wcd.hwndInputLine, inputBuffer, 1024);
        Conbuf_HistoryAdd(inputBuffer);
        // Task 68: bound the queue explicitly. The old strncat size underflowed once consoleText exceeded
        // 507 bytes, which a burst of long commands (or a paste) could reach before the frame pump consumed it.
        {
            size_t used = strlen(s_wcd.consoleText);
            size_t inLen = strlen(inputBuffer);
            size_t capacity = sizeof(s_wcd.consoleText) - 1;

            if ( used >= capacity )
            {
                s_wcd.consoleText[0] = 0;
                used = 0;
            }
            if ( inLen > capacity - used - 1 )
                inLen = capacity - used - 1;
            if ( inLen > 0 )
            {
                memcpy(s_wcd.consoleText + used, inputBuffer, inLen);
                used += inLen;
            }
            if ( used < capacity )
                s_wcd.consoleText[used++] = '\n';
            s_wcd.consoleText[used] = 0;
        }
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
    int outerWidth;
    int outerHeight;
    char text[16388]; // [esp+4058h] [ebp-4008h] BYREF

    // Task 68: WS_THICKFRAME | WS_MAXIMIZEBOX | WS_MINIMIZEBOX so the console can be resized, maximized and
    // minimized. The base is the original 0x80C80000 (WS_POPUP | WS_CLIPCHILDREN | WS_CAPTION | WS_SYSMENU);
    // WS_MINIMIZEBOX must stay so the title bar keeps its working minimize dash.
    dwStyle = 0x80CF0000u;
    lpClassName = "CoD Black Ops WinConsole";
    lpWindowName = "CoD Black Ops Console";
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
        // Task 68: the client area stays 620x450; AdjustWindowRect turns it into the outer size for the final
        // (resizable) style. The old code added +1 to each dimension, which made the client one pixel larger.
        AdjustWindowRect(&Rect, dwStyle, 0);
        outerWidth = Rect.right - Rect.left;
        outerHeight = Rect.bottom - Rect.top;
        DesktopWindow = GetDesktopWindow();
        hdc = GetDC(DesktopWindow);
        DeviceCaps = GetDeviceCaps(hdc, 8);
        v7 = GetDeviceCaps(hdc, 10);
        v4 = hdc;
        v2 = GetDesktopWindow();
        ReleaseDC(v2, v4);
        s_wcd.windowWidth = outerWidth;
        s_wcd.windowHeight = outerHeight;
        s_wcd.hWnd = CreateWindowExA(
                                     0,
                                     lpClassName,
                                     lpWindowName,
                                     dwStyle,
                                     (DeviceCaps - 600) / 2,
                                     (v7 - 450) / 2,
                                     outerWidth,
                                     outerHeight,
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
                                                            5,
                                                            428,
                                                            605,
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
                                                     5,
                                                     70,
                                                     605,
                                                     350,
                                                     s_wcd.hWnd,
                                                     (HMENU)0x64,
                                                     hInstance,
                                                     0);
            SendMessageA(s_wcd.hwndBuffer, 0x30u, (WPARAM)s_wcd.hfBufferFont, 0);
            // Task 68: the edit control keeps up to 128 KB; the rolling buffer in this file enforces the same cap.
            SendMessageA(s_wcd.hwndBuffer, 0xC5u, CONBUF_MAX_TEXT, 0); // EM_SETLIMITTEXT
            // Task 68 follow-up: Ctrl+A in the read-only log buffer (see BufferWndProc).
            s_bufferOldWndProc = (WNDPROC)SetWindowLongA(s_wcd.hwndBuffer, -4, (LONG)BufferWndProc);
            s_wcd.SysInputLineWndProc = (int (__stdcall *)(HWND__ *, unsigned int, unsigned int, int))SetWindowLongA(
                                                                                                                                                                                                    s_wcd.hwndInputLine,
                                                                                                                                                                                                    -4,
                                                                                                                                                                                                    (int)InputLineWndProc);
            SendMessageA(s_wcd.hwndInputLine, 0x30u, (WPARAM)s_wcd.hfBufferFont, 0);
            SetFocus(s_wcd.hwndInputLine);
            Con_GetTextCopy(text, 0x4000);
            Conbuf_CleanText(text, target, 0x4000);
            // Task 68: the startup text must also end on its own line, or the first printed message would
            // continue its last row.
            {
                int targetLen = strlen(target);

                if ( targetLen > 0 && (targetLen < 2 || target[targetLen - 2] != 13 || target[targetLen - 1] != 10) )
                {
                    target[targetLen++] = 13;
                    target[targetLen++] = 10;
                    target[targetLen] = 0;
                }
            }
            SetWindowTextA(s_wcd.hwndBuffer, target);
            // Task 68: seed the rolling buffer with the same startup text so a later trim rebuild loses nothing.
            I_strncpyz(s_conbufText, target, sizeof(s_conbufText));
            s_conbufLen = strlen(s_conbufText);
            s_totalChars = (unsigned int)s_conbufLen;
        }
    }
    // Task 20: print a pending codlogo.bmp install-copy note (the localization note was printed by Com_Init)
    Sys_LooseFile_LogStartup();
}

LRESULT __stdcall ConWndProc(HWND__ *hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    int clientWidth;
    int clientHeight;
    int editWidth;
    int editHeight;
    tagRECT minRect;

    switch ( uMsg )
    {
        case WM_GETMINMAXINFO:
            DefWindowProcA(hWnd, uMsg, wParam, lParam);
            // Task 68: never shrink below a 400x300 client area; DefWindowProc already filled in the
            // maximize position/size, so only the track minimum is clamped here.
            minRect.left = 0;
            minRect.top = 0;
            minRect.right = 400;
            minRect.bottom = 300;
            AdjustWindowRect(&minRect, (DWORD)GetWindowLongA(hWnd, -16), 0);
            ((MINMAXINFO *)lParam)->ptMinTrackSize.x = minRect.right - minRect.left;
            ((MINMAXINFO *)lParam)->ptMinTrackSize.y = minRect.bottom - minRect.top;
            return 0;
        case WM_SIZE:
            // Task 68: WM_SIZE also arrives as SIZE_MINIMIZED (0x0), where the children must not be moved.
            clientWidth = (unsigned __int16)lParam;
            clientHeight = HIWORD(lParam);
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
            if ( s_wcd.codLogo ) // the optional logo stays at its top-left spot, the layout leaves the strip free
                SetWindowPos(s_wcd.codLogo, 0, 5, 5, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            s_wcd.windowWidth = clientWidth;
            s_wcd.windowHeight = clientHeight;
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        case WM_ACTIVATE:
            if ( (_WORD)wParam )
                SetFocus(s_wcd.hwndInputLine);
            return DefWindowProcA(hWnd, uMsg, wParam, lParam);
        case WM_CLOSE:
            if (IsDedicatedServer())
            {
                // Task 68 follow-up: hide the window immediately so the X feels instant, then let the main
                // loop run the normal shutdown from Win_GetEvent (Com_Quit_f is not safe inside the window
                // procedure). No text is rebuilt here.
                ShowWindow(s_wcd.hWnd, SW_HIDE);
                Sys_RequestConsoleQuit();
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

int __cdecl Conbuf_CleanText(const char *source, char *target, int sizeofTarget)
{
    const char *start; // [esp+0h] [ebp-8h]
    const char *last; // [esp+4h] [ebp-4h]

    start = target;
    last = &target[sizeofTarget - 3];
    while ( *source && target <= last )
    {
        // Task 68: every line ending becomes exactly one CRLF. A CRLF (or LFCR) pair is consumed as a pair, so a
        // source line never produces two breaks; a lone CR or lone LF is still one break.
        if ( *source == 13 || *source == 10 )
        {
            char first = *source;

            *target = 13;
            target[1] = 10;
            target += 2;
            if ( (first == 13 && source[1] == 10) || (first == 10 && source[1] == 13) )
                source += 2;
            else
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
    return (int)(target - start);
}

void __cdecl Sys_DestroyConsole()
{
    if ( s_wcd.hWnd )
    {
        ShowWindow(s_wcd.hWnd, 0);
        CloseWindow(s_wcd.hWnd);
        DestroyWindow(s_wcd.hWnd);
        s_wcd.hWnd = 0;
        // Task 68: other threads may still be printing while shutdown runs; a stale handle would hit a dead
        // window. With these cleared Conbuf_AppendTextInMainThread drops the text (it is already in the log).
        s_wcd.hwndBuffer = 0;
        s_wcd.hwndInputLine = 0;
        s_wcd.codLogo = 0;
    }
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
        if ( !s_wcd.hWnd
            && !Assert_MyHandler("C:\\projects_pc\\cod\\codsrc\\src\\win32\\win_syscon.cpp", 379, 0, "%s", "s_wcd.hWnd") )
        {
            __debugbreak();
        }
    }
    // Task 68: a dedicated server's console is a normal, focusable window: restore it if it was minimized,
    // raise it and put the caret in the input line. Headless returned above, so this never steals focus there.
    ShowWindow(s_wcd.hWnd, SW_RESTORE);
    BringWindowToTop(s_wcd.hWnd);
    SetForegroundWindow(s_wcd.hWnd);
    SetFocus(s_wcd.hwndInputLine);
    SendMessageA(s_wcd.hwndBuffer, 0xB1u, (WPARAM)-1, (LPARAM)-1); // EM_SETSEL: caret at the end, never 0xFFFF
    SendMessageA(s_wcd.hwndBuffer, 0xB7u, 0, 0); // EM_SCROLLCARET
}

char *__cdecl Sys_ConsoleInput()
{
    if ( !s_wcd.consoleText[0] )
        return 0;
    I_strncpyz(s_wcd.returnedText, s_wcd.consoleText, sizeof(s_wcd.returnedText));
    s_wcd.consoleText[0] = 0;
    return s_wcd.returnedText;
}

// Task 68: true when the edit control is scrolled to its last line (the auto-follow case).
static bool Conbuf_IsPinnedToBottom(HWND hWnd)
{
    SCROLLINFO si;

    memset(&si, 0, sizeof(si));
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    if ( !GetScrollInfo(hWnd, SB_VERT, &si) )
        return true;
    if ( si.nMax <= si.nMin )
        return true;
    return si.nPos + (int)si.nPage >= si.nMax;
}

// Task 68: choose where the old prefix ends so the retained text starts on a complete line. Prefer the next
// command echo (a line that starts with ']'), because that skips a bare value from a multi-line dump such as
// the serverinfo output; fall back to the next line when no echo is close by.
static int Conbuf_TrimBoundary(const char *buf, int len, int cut)
{
    int lineStart;
    int scan;
    int limit;

    if ( cut <= 0 )
        return 0;
    if ( cut >= len )
        return len;
    lineStart = cut;
    while ( lineStart < len && buf[lineStart - 1] != '\n' )
        ++lineStart;
    if ( lineStart >= len )
        return len;
    scan = lineStart;
    limit = lineStart + 8192;
    if ( limit > len )
        limit = len;
    while ( scan < limit )
    {
        if ( buf[scan] == ']' )
            return scan;
        while ( scan < len && buf[scan] != '\n' )
            ++scan;
        if ( scan < len )
            ++scan;
    }
    return lineStart;
}

// Task 68: append already-cleaned text to the rolling buffer. New text always goes after the final line break
// and the old text is only ever dropped from the front as complete lines. The edit control keeps its text and
// scroll state: once the cap is reached the oldest lines are deleted from the front with EM_SETSEL + WM_CLEAR
// in 16 KB batches, never by rebuilding the whole control. The user's selection and first visible line are
// preserved unless the user is pinned to the bottom. UI thread only.
static void Conbuf_AppendRolling(const char *text, int len)
{
    bool hasSelection;
    bool pinned;
    bool bufferFocused;
    bool suppressRedraw;
    int projected;
    int cut;
    int i;
    int firstNow;
    int firstChar;
    int removedChars = 0;
    int removedLines = 0;
    DWORD selStart = 0;
    DWORD selEnd = 0;
    DWORD newStart;
    DWORD newEnd;

    if ( len <= 0 || !s_wcd.hwndBuffer )
        return;

    SendMessageA(s_wcd.hwndBuffer, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd);
    hasSelection = selStart != selEnd;
    bufferFocused = (GetFocus() == s_wcd.hwndBuffer);
    pinned = Conbuf_IsPinnedToBottom(s_wcd.hwndBuffer);
    firstNow = (int)SendMessageA(s_wcd.hwndBuffer, EM_GETFIRSTVISIBLELINE, 0, 0);
    firstChar = firstNow >= 0 ? (int)SendMessageA(s_wcd.hwndBuffer, EM_LINEINDEX, (WPARAM)firstNow, 0) : -1;

    // When the user is reading the log (not pinned at the bottom), do the delete/append/restore without
    // intermediate repaints so the view cannot visibly jump to the caret and back.
    suppressRedraw = !(pinned && !hasSelection);
    if ( suppressRedraw )
        SendMessageA(s_wcd.hwndBuffer, WM_SETREDRAW, FALSE, 0);

    // A single print bigger than the whole buffer: keep only its newest complete lines.
    if ( len > CONBUF_MAX_TEXT )
    {
        int skip = len - CONBUF_MAX_TEXT;

        while ( skip < len && text[skip] != '\n' )
            ++skip;
        if ( skip < len )
            ++skip;
        else
            skip = len;
        text += skip;
        len -= skip;
        for ( i = 0; i < s_conbufLen; ++i )
        {
            if ( s_conbufText[i] == '\n' )
                ++removedLines;
        }
        removedChars = s_conbufLen;
        s_conbufLen = 0;
        SendMessageA(s_wcd.hwndBuffer, EM_SETSEL, 0, (LPARAM)-1);
        // WM_CLEAR is ignored by a read-only edit control; EM_REPLACESEL with an empty string is the same
        // mechanism the append path uses and does remove the selection here.
        SendMessageA(s_wcd.hwndBuffer, EM_REPLACESEL, 0, (LPARAM)"");
    }

    projected = s_conbufLen + len;
    if ( projected > CONBUF_MAX_TEXT )
    {
        int target = CONBUF_MAX_TEXT - CONBUF_TRIM_CHUNK;

        if ( target < len )
            target = CONBUF_MAX_TEXT - len;
        if ( target < 0 )
            target = 0;
        cut = s_conbufLen - target;
        if ( cut < 1 )
            cut = 1;
        cut = Conbuf_TrimBoundary(s_conbufText, s_conbufLen, cut);
        if ( cut > s_conbufLen )
            cut = s_conbufLen;

        for ( i = 0; i < cut; ++i )
        {
            if ( s_conbufText[i] == '\n' )
                ++removedLines;
        }
        removedChars += cut;

        // Delete only the old prefix; the rest of the control keeps its text and scroll state. WM_CLEAR is
        // ignored by a read-only edit control, so delete the selection through EM_REPLACESEL instead.
        SendMessageA(s_wcd.hwndBuffer, EM_SETSEL, 0, (LPARAM)cut);
        SendMessageA(s_wcd.hwndBuffer, EM_REPLACESEL, 0, (LPARAM)"");

        memmove(s_conbufText, s_conbufText + cut, s_conbufLen - cut);
        s_conbufLen -= cut;
    }

    if ( s_conbufLen + len > CONBUF_MAX_TEXT ) // defensive: keep the buffer bounded no matter what
    {
        len = CONBUF_MAX_TEXT - s_conbufLen;
        if ( len < 0 )
            len = 0;
    }
    if ( len > 0 )
    {
        memcpy(s_conbufText + s_conbufLen, text, len);
        s_conbufLen += len;
        s_conbufText[s_conbufLen] = 0;
        s_totalChars = (unsigned int)s_conbufLen;

        // append strictly after the last character - never at the caret or selection the user left behind
        SendMessageA(s_wcd.hwndBuffer, EM_SETSEL, (WPARAM)-1, (LPARAM)-1);
        SendMessageA(s_wcd.hwndBuffer, EM_REPLACESEL, 0, (LPARAM)text);
    }

    if ( pinned && !hasSelection )
    {
        SendMessageA(s_wcd.hwndBuffer, EM_SCROLLCARET, 0, 0); // auto-follow
    }
    else
    {
        // Restore the selection only when the log had one or the log itself has focus. A stale caret left by an
        // old click must not drag the view somewhere else while the user is typing in the input line.
        if ( hasSelection || bufferFocused )
        {
            newStart = selStart > (DWORD)removedChars ? selStart - (DWORD)removedChars : 0;
            newEnd = selEnd > (DWORD)removedChars ? selEnd - (DWORD)removedChars : 0;
            SendMessageA(s_wcd.hwndBuffer, EM_SETSEL, newStart, newEnd);
        }

        // Restore the content that was at the top of the view by character anchor, which also survives word wrap.
        if ( firstChar >= removedChars )
        {
            int anchor = firstChar - removedChars;
            int lineNow = (int)SendMessageA(s_wcd.hwndBuffer, EM_LINEFROMCHAR, (WPARAM)anchor, 0);
            int curFirst = (int)SendMessageA(s_wcd.hwndBuffer, EM_GETFIRSTVISIBLELINE, 0, 0);
            if ( lineNow >= 0 && lineNow != curFirst )
                SendMessageA(s_wcd.hwndBuffer, EM_LINESCROLL, 0, lineNow - curFirst);
        }
        else if ( firstChar >= 0 )
        {
            int curFirst = (int)SendMessageA(s_wcd.hwndBuffer, EM_GETFIRSTVISIBLELINE, 0, 0);
            if ( curFirst > 0 )
                SendMessageA(s_wcd.hwndBuffer, EM_LINESCROLL, 0, -curFirst);
        }
    }

    if ( suppressRedraw )
    {
        SendMessageA(s_wcd.hwndBuffer, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(s_wcd.hwndBuffer, 0, TRUE);
    }
}

// Task 68: copy a print from a non-UI thread. Any console lock is not held here; the queue has its own mutex.
static void Conbuf_EnqueuePendingText(const char *msg)
{
    size_t len;

    if ( !msg )
        return;
    len = strlen(msg);
    if ( len == 0 )
        return;
    std::lock_guard<std::mutex> lock(s_pendingTextMutex);
    while ( !s_pendingText.empty() && s_pendingTextBytes + len > CONBUF_PENDING_MAX_BYTES )
    {
        s_pendingTextBytes -= s_pendingText.front().size();
        s_pendingText.pop_front();
    }
    s_pendingText.push_back(std::string(msg));
    s_pendingTextBytes += len;
}

void __cdecl Conbuf_AppendText(char *pMsg)
{
    char target[32772]; // [esp+20h] [ebp-8010h] BYREF
    const char *source; // [esp+8028h] [ebp-8h]
    int cleanedLen;

    if ( !s_wcd.hwndBuffer || !pMsg )
        return; // headless or no console window: the text already reached the console log
    if ( strlen(pMsg) <= 0x3FFF )
        source = pMsg;
    else
        source = &pMsg[strlen(pMsg) - 0x3FFF];
    cleanedLen = Conbuf_CleanText(source, target, 0x8000);
    // Task 68: a message that does not end in a line break must still finish its own line. Without this the
    // next message continued on the previous message's last (wrapped) visual row, which is the indentation
    // defect seen in the map-load profiler output.
    if ( cleanedLen > 0
        && !(cleanedLen >= 2 && target[cleanedLen - 2] == 13 && target[cleanedLen - 1] == 10) )
    {
        target[cleanedLen++] = 13;
        target[cleanedLen++] = 10;
        target[cleanedLen] = 0;
    }
    Conbuf_AppendRolling(target, cleanedLen);
}

void __cdecl Conbuf_AppendTextInMainThread(char *msg)
{
    if ( !s_wcd.hwndBuffer )
        return; // no console window (headless, or not created yet): the console text copy covers startup
    if ( Sys_IsMainThread() )
        Conbuf_AppendText(msg);
    else
        Conbuf_EnqueuePendingText(msg); // Task 68: dedicated servers print from the server thread
}

void __cdecl Conbuf_DrainPendingText()
{
    std::deque<std::string> pending;

    {
        std::lock_guard<std::mutex> lock(s_pendingTextMutex);
        if ( s_pendingText.empty() )
            return;
        pending.swap(s_pendingText);
        s_pendingTextBytes = 0;
    }
    if ( !s_wcd.hwndBuffer )
        return; // headless or no console yet; the text is in the console log already
    // the queued copies are drained outside the lock so the GUI calls never block a printing thread
    while ( !pending.empty() )
    {
        Conbuf_AppendText(const_cast<char *>(pending.front().c_str()));
        pending.pop_front();
    }
}

void __cdecl Sys_SetErrorText(const char *buf)
{
    HWND ActiveWindow; // eax

    I_strncpyz(s_wcd.errorString, buf, 512);
    if ( Sys_IsHeadless() ) // zombies: no message box (Sys_Error ends headless runs before this anyway)
        return;
    DestroyWindow(s_wcd.hwndInputLine);
    s_wcd.hwndInputLine = 0;
    ActiveWindow = GetActiveWindow();
    MessageBoxA(ActiveWindow, buf, "Error", 0x10u);
}

