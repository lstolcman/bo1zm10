// Task 92: usable console overlay during a headed client map load.
//
// The main thread is blocked in CL_InitCGame/DB_LoadXAssets, so normal console drawing (which is a
// renderer command and needs a Present) cannot run. The render thread's loading pump already runs
// every ~16 ms without touching D3D (commit 1); this file adds a GDI child window over the game
// client that draws the existing console output buffer and input/history/scroll state read under
// CRITSECT_CONSOLE. No D3D device / Present / SCR_UpdateScreen / cgame/UI path is called here.
//
// Commands typed during the load are echoed immediately with Com_Printf(0, "]%s\n", cmd) and
// queued in a loading-side FIFO under CRITSECT_CONSOLE. The main thread flushes them into Cbuf
// with Con_Restricted_AddBuf on the first normal frame after the load, so they execute on the main
// thread in order once the main loop resumes. "quit" / "/quit" instead takes the immediate
// Sys_LoadingPumpCloseNow path from commit 1.
//
// If the overlay is still open when the load ends, the main thread sets the normal console
// key-catcher bit (Key_AddCatcher(0, 1)) and the render thread destroys the GDI child on its next
// RB_SwapBuffers before Present: the normal in-game console then draws the same output/input/
// scroll state, with no stuck keys or duplicate console.

#include "win_loading_console.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <qcommon/common.h>
#include <qcommon/threads.h>
#include <client/cl_console.h>
#include <client/cl_keys.h>
#include <win32/win_wndproc.h>
#include <win32/win_main.h>
#include <win32/win_shared.h>
#include <win32/win_common.h>

#define LC_MAX_ROWS 64
#define LC_LINE_BYTES 480
#define LC_PENDING_MAX 64
#define LC_PENDING_LEN 256

struct LoadingConsoleFrame
{
    int rowCount;
    char rows[LC_MAX_ROWS][LC_LINE_BYTES];
    char input[256];
    int inputCursor;
    int visibleLineCount;
    int displayLineOffset;
    int activeLineCount;
};

static HWND s_overlayHwnd;
static bool s_consoleOpen;
static bool s_overlayVisible;
static bool s_swallowToggleChar;
static int s_historyLine;
static int s_nextHistoryLine;
static int s_dirty = 1;
static int s_lastPaintMs;
static char s_lastTitle[512];

// Cross-thread handoff state. The render thread sets s_loadingConsoleUsed when the overlay is
// opened or a command is queued; the main thread drains s_pendingCmds and, if s_consoleOpenAtomic
// is set, opens the normal console and asks the render thread to destroy the overlay child.
static volatile LONG s_loadingConsoleUsed;
static volatile LONG s_consoleOpenAtomic;
static volatile LONG s_consoleCleanupPending;

static char s_pendingCmds[LC_PENDING_MAX][LC_PENDING_LEN];
static int s_pendingHead;
static int s_pendingCount;

// GDI resources (render thread only, cleaned up on overlay destroy / handoff frame)
static HFONT s_font;
static int s_fontH;
static int s_charW;
static HDC s_memDC;
static HBITMAP s_memBmp;
static HGDIOBJ s_memOldBmp;
static int s_memW;
static int s_memH;

static void LcFreeGdi()
{
    if ( s_memDC )
    {
        if ( s_memOldBmp )
            SelectObject(s_memDC, s_memOldBmp);
        DeleteDC(s_memDC);
        s_memDC = NULL;
    }
    if ( s_memBmp )
    {
        DeleteObject(s_memBmp);
        s_memBmp = NULL;
    }
    s_memOldBmp = NULL;
    s_memW = 0;
    s_memH = 0;
    if ( s_font )
    {
        DeleteObject(s_font);
        s_font = NULL;
    }
    s_fontH = 0;
    s_charW = 0;
}

static COLORREF LcColorFor(char code)
{
    switch ( code )
    {
        case '1': return RGB(255, 95, 95);
        case '2': return RGB(105, 255, 105);
        case '3': return RGB(255, 240, 95);
        case '4': return RGB(110, 150, 255);
        case '5': return RGB(90, 240, 255);
        case '6': return RGB(255, 105, 235);
        case '7': return RGB(235, 235, 235);
        case '8': return RGB(180, 180, 180);
        case '9': return RGB(255, 170, 80);
        case '0':
        default:  return RGB(190, 195, 200);
    }
}

static void LcEnsureFont(HDC hdc, int clientH)
{
    int desired = (clientH >= 900) ? 22 : 17;
    TEXTMETRICA tm;
    SIZE sz;

    if ( s_font && s_fontH == desired )
        return;
    if ( s_font )
    {
        DeleteObject(s_font);
        s_font = NULL;
    }
    s_fontH = desired;
    s_font = CreateFontA(
        -desired, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        FIXED_PITCH | FF_MODERN, "Consolas");
    if ( !s_font )
        s_font = (HFONT)GetStockObject(SYSTEM_FIXED_FONT);
    HGDIOBJ old = SelectObject(hdc, s_font);
    if ( GetTextMetricsA(hdc, &tm) )
        s_charW = tm.tmAveCharWidth > 0 ? tm.tmAveCharWidth : 8;
    else
        s_charW = 8;
    if ( s_charW < 4 )
        s_charW = 8;
    SelectObject(hdc, old);
}

static void LcBuildFrame(LoadingConsoleFrame *frame)
{
    memset(frame, 0, sizeof(*frame));
    Sys_EnterCriticalSection(CRITSECT_CONSOLE);
    MessageWindow *mw = &con.consoleWindow;
    int visible = con.visibleLineCount;
    int firstRow;
    int rowCount;

    if ( visible < 0 )
        visible = 0;
    frame->visibleLineCount = visible;
    frame->displayLineOffset = con.displayLineOffset;
    frame->activeLineCount = mw->activeLineCount;
    rowCount = visible;
    if ( rowCount > LC_MAX_ROWS )
        rowCount = LC_MAX_ROWS;
    firstRow = con.displayLineOffset - visible;
    if ( firstRow < 0 )
    {
        rowCount = con.displayLineOffset;
        firstRow = 0;
        if ( rowCount < 0 )
            rowCount = 0;
    }
    if ( rowCount > LC_MAX_ROWS )
        rowCount = LC_MAX_ROWS;
    if ( rowCount > mw->activeLineCount && mw->activeLineCount >= 0 )
        rowCount = mw->activeLineCount;
    frame->rowCount = rowCount;
    if ( rowCount > 0 && mw->lines && mw->circularTextBuffer && mw->textBufSize > 0 && mw->lineCount > 0 )
    {
        for ( int r = 0; r < rowCount; ++r )
        {
            int lineIndex = (r + firstRow + mw->firstLineIndex) % mw->lineCount;
            MessageLine *line;
            int len;
            if ( lineIndex < 0 || lineIndex >= mw->lineCount )
                continue;
            line = &mw->lines[lineIndex];
            if ( line->textBufSize <= 0 || line->textBufPos < 0 )
                continue;
            len = line->textBufSize;
            if ( len > LC_LINE_BYTES - 1 )
                len = LC_LINE_BYTES - 1;
            for ( int i = 0; i < len; ++i )
            {
                int p = (line->textBufPos + i) % mw->textBufSize;
                if ( p < 0 )
                    p = 0;
                frame->rows[r][i] = mw->circularTextBuffer[p];
            }
            frame->rows[r][len] = 0;
        }
    }
    {
        const char *src = g_consoleField.buffer;
        int len = 0;
        if ( src )
        {
            while ( len < 255 && src[len] )
                ++len;
            memcpy(frame->input, src, (size_t)len);
        }
        frame->input[len] = 0;
        int cursor = g_consoleField.cursor;
        if ( cursor < 0 )
            cursor = 0;
        if ( cursor > len )
            cursor = len;
        frame->inputCursor = cursor;
    }
    Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
}

static void LcDrawColored(HDC dc, int x, int y, const char *text, int maxWidth)
{
    int colorIdx = '7';
    char seg[LC_LINE_BYTES];
    int segLen = 0;
    int segX = x;
    SetBkMode(dc, TRANSPARENT);
    for ( const unsigned char *p = (const unsigned char *)text; *p; ++p )
    {
        if ( *p == '^' && p[1] )
        {
            if ( segLen > 0 )
            {
                SetTextColor(dc, LcColorFor((char)colorIdx));
                TextOutA(dc, segX, y, seg, segLen);
                segX += segLen * s_charW;
                segLen = 0;
                if ( segX - x >= maxWidth )
                    return;
            }
            ++p;
            colorIdx = (char)*p;
            continue;
        }
        if ( *p < 32 || *p == 127 )
            continue;
        if ( segX - x + (segLen + 1) * s_charW > maxWidth )
            break;
        seg[segLen++] = (char)*p;
    }
    if ( segLen > 0 )
    {
        SetTextColor(dc, LcColorFor((char)colorIdx));
        TextOutA(dc, segX, y, seg, segLen);
    }
}

static void LcUpdateTitle(const LoadingConsoleFrame *frame)
{
    char title[512];
    unsigned int hash = 2166136261u;
    for ( int r = 0; r < frame->rowCount; ++r )
    {
        for ( const unsigned char *p = (const unsigned char *)frame->rows[r]; *p; ++p )
            hash = (hash ^ *p) * 16777619u;
    }
    hash ^= (unsigned int)frame->displayLineOffset * 2654435761u;
    _snprintf(
        title,
        sizeof(title) - 1,
        "BO1LoadingConsole open=1 rows=%d scroll=%d visible=%d active=%d hash=%08x input=[%s] cursor=%d",
        frame->rowCount,
        frame->displayLineOffset,
        frame->visibleLineCount,
        frame->activeLineCount,
        hash,
        frame->input,
        frame->inputCursor);
    title[sizeof(title) - 1] = 0;
    if ( strcmp(title, s_lastTitle) != 0 )
    {
        strcpy(s_lastTitle, title);
        if ( s_overlayHwnd )
            SetWindowTextA(s_overlayHwnd, title);
    }
}

static void LcPaint(HWND hwnd, HDC hdcClient)
{
    RECT rc;
    int w;
    int h;
    LoadingConsoleFrame *frame;
    HGDIOBJ oldFont;
    int headerH;
    int inputBoxH;
    int rowH;
    int textX;
    int outTop;
    int outBottom;
    int maxRowsFit;
    int startRow;
    int saved;

    if ( !GetClientRect(hwnd, &rc) )
        return;
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
    if ( w < 32 || h < 32 )
        return;
    frame = (LoadingConsoleFrame *)malloc(sizeof(LoadingConsoleFrame));
    if ( !frame )
        return;
    LcBuildFrame(frame);
    LcEnsureFont(hdcClient, h);
    if ( !s_memDC || s_memW != w || s_memH != h )
    {
        if ( s_memDC )
        {
            if ( s_memOldBmp )
                SelectObject(s_memDC, s_memOldBmp);
            DeleteDC(s_memDC);
            s_memDC = NULL;
        }
        if ( s_memBmp )
        {
            DeleteObject(s_memBmp);
            s_memBmp = NULL;
        }
        s_memOldBmp = NULL;
        s_memDC = CreateCompatibleDC(hdcClient);
        if ( !s_memDC )
        {
            free(frame);
            return;
        }
        s_memBmp = CreateCompatibleBitmap(hdcClient, w, h);
        if ( !s_memBmp )
        {
            DeleteDC(s_memDC);
            s_memDC = NULL;
            free(frame);
            return;
        }
        s_memOldBmp = SelectObject(s_memDC, s_memBmp);
        s_memW = w;
        s_memH = h;
        oldFont = SelectObject(s_memDC, s_font);
    }

    HDC dc = s_memDC;
    HBRUSH bg = CreateSolidBrush(RGB(16, 18, 22));
    FillRect(dc, &rc, bg);
    DeleteObject(bg);

    headerH = s_fontH + 10;
    inputBoxH = s_fontH + 14;
    rowH = s_fontH + 2;
    textX = 12;
    outTop = headerH + 4;
    outBottom = h - inputBoxH - 4;
    maxRowsFit = (outBottom - outTop) / rowH;
    if ( maxRowsFit < 1 )
        maxRowsFit = 1;
    startRow = frame->rowCount > maxRowsFit ? frame->rowCount - maxRowsFit : 0;

    // header bar
    {
        HBRUSH hb = CreateSolidBrush(RGB(28, 33, 40));
        RECT hr = { 0, 0, w, headerH };
        FillRect(dc, &hr, hb);
        DeleteObject(hb);
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(150, 165, 180));
    {
        char header[256];
        int firstShown = frame->displayLineOffset - frame->visibleLineCount + 1;
        if ( firstShown < 1 )
            firstShown = 1;
        _snprintf(
            header,
            sizeof(header) - 1,
            "LOADING CONSOLE   ~/Esc close   PgUp/PgDn/Home/End/wheel scroll   lines %d-%d of %d",
            firstShown,
            frame->displayLineOffset,
            frame->activeLineCount);
        header[sizeof(header) - 1] = 0;
        TextOutA(dc, textX, 4, header, (int)strlen(header));
    }

    // output lines
    saved = SaveDC(dc);
    IntersectClipRect(dc, textX - 2, outTop, w - textX + 2, outBottom);
    for ( int r = startRow; r < frame->rowCount; ++r )
    {
        int y = outTop + (r - startRow) * rowH;
        LcDrawColored(dc, textX, y, frame->rows[r], w - textX * 2);
    }
    RestoreDC(dc, saved);

    // input box
    {
        HBRUSH hb = CreateSolidBrush(RGB(32, 36, 44));
        RECT br = { 0, h - inputBoxH, w, h };
        FillRect(dc, &br, hb);
        DeleteObject(hb);
        HBRUSH line = CreateSolidBrush(RGB(74, 84, 98));
        RECT lr = { 0, h - inputBoxH, w, h - inputBoxH + 1 };
        FillRect(dc, &lr, line);
        DeleteObject(line);
    }
    {
        int x0 = textX;
        int y0 = h - inputBoxH + 7;
        int maxChars;
        int inputLen = (int)strlen(frame->input);
        int start = 0;
        int cur = frame->inputCursor;
        char prompt = ']';
        int textStartX;

        SetTextColor(dc, RGB(120, 200, 255));
        TextOutA(dc, x0, y0, &prompt, 1);
        textStartX = x0 + s_charW * 2;
        maxChars = (w - textStartX - textX) / s_charW;
        if ( maxChars < 8 )
            maxChars = 8;
        if ( cur > maxChars - 1 )
            start = cur - (maxChars - 1);
        if ( start < 0 )
            start = 0;
        if ( start > inputLen )
            start = inputLen;
        {
            char tmp[256];
            int n = inputLen - start;
            if ( n > 255 )
                n = 255;
            memcpy(tmp, frame->input + start, (size_t)n);
            tmp[n] = 0;
            SetTextColor(dc, RGB(235, 240, 245));
            TextOutA(dc, textStartX, y0, tmp, n);
        }
        {
            int cx = textStartX + (cur - start) * s_charW;
            RECT cr = { cx, y0, cx + 2, y0 + s_fontH };
            HBRUSH cb = CreateSolidBrush(RGB(235, 240, 245));
            FillRect(dc, &cr, cb);
            DeleteObject(cb);
        }
    }

    SelectObject(dc, oldFont);
    BitBlt(hdcClient, 0, 0, w, h, dc, 0, 0, SRCCOPY);
    LcUpdateTitle(frame);
    free(frame);
}

static LRESULT CALLBACK LcWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch ( uMsg )
    {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            LcPaint(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_SETCURSOR:
            SetCursor(LoadCursorA(NULL, (LPCSTR)IDC_ARROW));
            return TRUE;
        case WM_MOUSEWHEEL:
            Sys_LoadingConsoleWheel((short)HIWORD(wParam));
            return 0;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MOUSEMOVE:
            return 0;
        default:
            return DefWindowProcA(hwnd, uMsg, wParam, lParam);
    }
}

static void LcRegisterClass()
{
    static bool registered;
    WNDCLASSEXA wc;
    if ( registered )
        return;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = LcWndProc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
    wc.lpszClassName = "BO1LoadingConsoleOverlay";
    RegisterClassExA(&wc);
    registered = true;
}

static HWND LcCreateOverlay(HWND owner)
{
    RECT cr;
    HWND hwnd;
    if ( !owner )
        return NULL;
    LcRegisterClass();
    if ( !GetClientRect(owner, &cr) )
        return NULL;
    hwnd = CreateWindowExA(
        0,
        "BO1LoadingConsoleOverlay",
        "BO1LoadingConsole open=1",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        0,
        0,
        cr.right - cr.left,
        cr.bottom - cr.top,
        owner,
        NULL,
        GetModuleHandleA(NULL),
        NULL);
    return hwnd;
}

static void LcResizeOverlay(HWND owner)
{
    RECT cr;
    if ( !s_overlayHwnd || !owner || !GetClientRect(owner, &cr) )
        return;
    MoveWindow(s_overlayHwnd, 0, 0, cr.right - cr.left, cr.bottom - cr.top, FALSE);
    s_dirty = 1;
}

static void LcShowOverlay(bool show)
{
    if ( !s_overlayHwnd )
        return;
    if ( show == s_overlayVisible )
    {
        if ( show )
            s_dirty = 1;
        return;
    }
    s_overlayVisible = show;
    ShowWindow(s_overlayHwnd, show ? SW_SHOWNA : SW_HIDE);
    if ( show )
    {
        s_dirty = 1;
        InvalidateRect(s_overlayHwnd, NULL, FALSE);
        UpdateWindow(s_overlayHwnd);
    }
}

static void LcDestroyOverlay()
{
    if ( s_overlayHwnd )
    {
        DestroyWindow(s_overlayHwnd);
        s_overlayHwnd = NULL;
    }
    s_overlayVisible = false;
    s_lastTitle[0] = 0;
    LcFreeGdi();
}

static void LcRequestRepaint(bool immediate)
{
    s_dirty = 1;
    if ( !s_overlayHwnd || !s_overlayVisible )
        return;
    if ( immediate )
    {
        InvalidateRect(s_overlayHwnd, NULL, FALSE);
        UpdateWindow(s_overlayHwnd);
    }
}

static bool LcOwnerActive(HWND owner)
{
    return owner && g_wv.activeApp && !g_wv.isMinimized && IsWindowVisible(owner) && !IsIconic(owner);
}

static void LcOpenConsole()
{
    HWND owner = g_wv.hWnd;
    if ( s_consoleOpen )
        return;
    s_consoleOpen = true;
    s_historyLine = 0;
    s_nextHistoryLine = 0;
    Sys_EnterCriticalSection(CRITSECT_CONSOLE);
    Field_Clear(&g_consoleField);
    g_consoleField.widthInPixels = g_console_field_width;
    g_consoleField.charHeight = g_console_char_height;
    g_consoleField.fixedSize = 1;
    con.displayLineOffset = con.consoleWindow.activeLineCount;
    Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
    if ( !s_overlayHwnd && owner )
        s_overlayHwnd = LcCreateOverlay(owner);
    if ( s_overlayHwnd )
    {
        LcResizeOverlay(owner);
        s_overlayVisible = true;
        ShowWindow(s_overlayHwnd, SW_SHOWNA);
        LcRequestRepaint(true);
    }
    InterlockedExchange(&s_consoleOpenAtomic, 1);
    InterlockedExchange(&s_loadingConsoleUsed, 1);
}

static void LcCloseConsole(bool restoreLoadingFrame)
{
    if ( !s_consoleOpen && !s_overlayHwnd )
        return;
    s_consoleOpen = false;
    InterlockedExchange(&s_consoleOpenAtomic, 0);
    LcDestroyOverlay();
    if ( restoreLoadingFrame && g_wv.hWnd )
    {
        InvalidateRect(g_wv.hWnd, NULL, FALSE);
        UpdateWindow(g_wv.hWnd);
    }
}

bool __cdecl Sys_LoadingConsoleIsOpen()
{
    return s_consoleOpen;
}

static bool LcSubmitLine()
{
    char raw[256];
    char cmd[256];
    bool immediateQuit = false;
    bool hasText = false;
    HWND owner;

    Sys_EnterCriticalSection(CRITSECT_CONSOLE);
    memcpy(raw, g_consoleField.buffer, sizeof(raw));
    raw[255] = 0;
    if ( raw[0] )
    {
        memcpy(&historyEditLines[s_nextHistoryLine % 32], &g_consoleField, sizeof(field_t));
        s_historyLine = ++s_nextHistoryLine;
    }
    Field_Clear(&g_consoleField);
    g_consoleField.widthInPixels = g_console_field_width;
    g_consoleField.charHeight = g_console_char_height;
    g_consoleField.fixedSize = 1;
    Sys_LeaveCriticalSection(CRITSECT_CONSOLE);

    // normal console strips a leading slash/backslash for commands
    if ( (raw[0] == '/' || raw[0] == '\\') && raw[1] )
        I_strncpyz(cmd, raw + 1, sizeof(cmd));
    else
        I_strncpyz(cmd, raw, sizeof(cmd));
    hasText = raw[0] != 0;

    // echo immediately in the console output/log
    Com_Printf(0, "]%s\n", raw);
    s_dirty = 1;

    // quit / /quit exits through the commit 1 loading close path
    if ( cmd[0] && !I_stricmp(cmd, "quit") )
        immediateQuit = true;

    owner = g_wv.hWnd;
    if ( immediateQuit )
    {
        if ( owner )
            Sys_LoadingPumpCloseNow(owner);
        return true;
    }

    if ( hasText && cmd[0] )
    {
        Sys_EnterCriticalSection(CRITSECT_CONSOLE);
        if ( s_pendingCount < LC_PENDING_MAX )
        {
            I_strncpyz(s_pendingCmds[(s_pendingHead + s_pendingCount) % LC_PENDING_MAX], cmd, LC_PENDING_LEN);
            ++s_pendingCount;
        }
        Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
        InterlockedExchange(&s_loadingConsoleUsed, 1);
    }
    return true;
}

static void LcHistoryMove(int delta)
{
    Sys_EnterCriticalSection(CRITSECT_CONSOLE);
    if ( delta < 0 )
    {
        if ( s_nextHistoryLine - s_historyLine < 32 && s_historyLine > 0 )
        {
            --s_historyLine;
            memcpy(&g_consoleField, &historyEditLines[s_historyLine % 32], sizeof(field_t));
            g_consoleField.buffer[255] = 0;
            g_consoleField.cursor = (int)strlen(g_consoleField.buffer);
            if ( g_consoleField.cursor < 0 )
                g_consoleField.cursor = 0;
        }
    }
    else if ( delta > 0 )
    {
        if ( s_historyLine != s_nextHistoryLine )
        {
            ++s_historyLine;
            if ( s_historyLine == s_nextHistoryLine )
            {
                Field_Clear(&g_consoleField);
                g_consoleField.widthInPixels = g_console_field_width;
                g_consoleField.charHeight = g_console_char_height;
                g_consoleField.fixedSize = 1;
            }
            else
            {
                memcpy(&g_consoleField, &historyEditLines[s_historyLine % 32], sizeof(field_t));
                g_consoleField.buffer[255] = 0;
                g_consoleField.cursor = (int)strlen(g_consoleField.buffer);
            }
        }
    }
    Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
    s_dirty = 1;
}

static void LcInsertCharLocked(int ch)
{
    int len = (int)strlen(g_consoleField.buffer);
    int cursor = g_consoleField.cursor;
    if ( cursor < 0 )
        cursor = 0;
    if ( cursor > len )
        cursor = len;
    if ( len >= 255 )
        return;
    memmove(&g_consoleField.buffer[cursor + 1], &g_consoleField.buffer[cursor], (size_t)(len - cursor + 1));
    g_consoleField.buffer[cursor] = (char)ch;
    g_consoleField.cursor = cursor + 1;
}

static void LcPaste()
{
    char *cbd = Sys_GetClipboardData();
    if ( !cbd )
        return;
    Sys_EnterCriticalSection(CRITSECT_CONSOLE);
    for ( const char *p = cbd; *p; ++p )
    {
        unsigned char c = (unsigned char)*p;
        if ( c >= 32 && c != 127 )
            LcInsertCharLocked(c);
    }
    Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
    Com_FreeEvent(cbd);
    s_dirty = 1;
}

static int LcCharEvent(int ch)
{
    if ( !s_consoleOpen )
        return 0;
    // ` and ~ are the console toggle key, never typed text. On layouts where that key is a dead key
    // (for example Polish), the composed '~'/backtick can arrive much later (with the next key); drop
    // it instead of letting it appear in the input line. Clipboard paste inserts directly.
    if ( ch == '`' || ch == '~' )
        return 1;
    if ( s_swallowToggleChar )
        s_swallowToggleChar = false;
    if ( ch == 22 ) // Ctrl+V paste
    {
        LcPaste();
        return 1;
    }
    if ( ch == 8 ) // backspace
    {
        Sys_EnterCriticalSection(CRITSECT_CONSOLE);
        int len = (int)strlen(g_consoleField.buffer);
        int cursor = g_consoleField.cursor;
        if ( cursor < 0 )
            cursor = 0;
        if ( cursor > len )
            cursor = len;
        if ( cursor > 0 )
        {
            memmove(&g_consoleField.buffer[cursor - 1], &g_consoleField.buffer[cursor], (size_t)(len - cursor + 1));
            g_consoleField.cursor = cursor - 1;
        }
        Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
        s_dirty = 1;
        return 1;
    }
    if ( ch < 32 || ch == 127 )
        return 0;
    Sys_EnterCriticalSection(CRITSECT_CONSOLE);
    LcInsertCharLocked(ch);
    Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
    s_dirty = 1;
    return 1;
}

void __cdecl Sys_LoadingConsoleChar(int ch)
{
    LcCharEvent(ch);
}

void __cdecl Sys_LoadingConsoleTick()
{
    int now = (int)Sys_Milliseconds();
    if ( !s_consoleOpen || !s_overlayHwnd || !s_overlayVisible )
        return;
    if ( s_dirty || now - s_lastPaintMs >= 100 )
    {
        s_dirty = 0;
        s_lastPaintMs = now;
        InvalidateRect(s_overlayHwnd, NULL, FALSE);
        UpdateWindow(s_overlayHwnd);
    }
}

bool __cdecl Sys_LoadingConsoleKeyDown(WPARAM vk, bool shift, bool ctrl, bool alt, bool repeat)
{
    (void)shift;
    (void)alt;
    s_swallowToggleChar = false;
    if ( vk == 0xC0 ) // ` / ~ (US keyboard VK_OEM_3)
    {
        if ( !repeat )
        {
            s_swallowToggleChar = true;
            if ( s_consoleOpen )
                LcCloseConsole(true);
            else
                LcOpenConsole();
        }
        return true;
    }
    if ( !s_consoleOpen )
        return false; // gameplay input discarded while loading; console closed
    if ( vk == 0x1B ) // Esc closes
    {
        LcCloseConsole(true);
        return true;
    }
    if ( vk == 0x0D || vk == 0x6F ) // Enter (main Enter or numpad Enter)
    {
        LcSubmitLine();
        return true;
    }
    if ( vk == 0x08 ) // Backspace handled by WM_CHAR 8 (avoid double delete)
        return true;
    if ( vk == 0x2E ) // Delete
    {
        Sys_EnterCriticalSection(CRITSECT_CONSOLE);
        int len = (int)strlen(g_consoleField.buffer);
        int cursor = g_consoleField.cursor;
        if ( cursor < 0 )
            cursor = 0;
        if ( cursor < len )
            memmove(&g_consoleField.buffer[cursor], &g_consoleField.buffer[cursor + 1], (size_t)(len - cursor));
        Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
        s_dirty = 1;
        return true;
    }
    if ( vk == 0x25 || vk == 0x27 ) // Left / Right
    {
        Sys_EnterCriticalSection(CRITSECT_CONSOLE);
        int len = (int)strlen(g_consoleField.buffer);
        int cursor = g_consoleField.cursor;
        if ( cursor < 0 )
            cursor = 0;
        if ( cursor > len )
            cursor = len;
        if ( vk == 0x25 )
        {
            if ( ctrl )
            {
                while ( cursor > 0 && !isalnum((unsigned char)g_consoleField.buffer[cursor - 1]) )
                    --cursor;
                while ( cursor > 0 && isalnum((unsigned char)g_consoleField.buffer[cursor - 1]) )
                    --cursor;
            }
            else if ( cursor > 0 )
                --cursor;
        }
        else
        {
            if ( ctrl )
            {
                while ( cursor < len && isalnum((unsigned char)g_consoleField.buffer[cursor]) )
                    ++cursor;
                while ( cursor < len && !isalnum((unsigned char)g_consoleField.buffer[cursor]) )
                    ++cursor;
            }
            else if ( cursor < len )
                ++cursor;
        }
        g_consoleField.cursor = cursor;
        Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
        s_dirty = 1;
        return true;
    }
    if ( vk == 0x26 ) // Up history
    {
        LcHistoryMove(-1);
        return true;
    }
    if ( vk == 0x28 ) // Down history
    {
        LcHistoryMove(1);
        return true;
    }
    if ( vk == 0x21 ) // Page Up
    {
        Sys_EnterCriticalSection(CRITSECT_CONSOLE);
        Con_PageUp();
        Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
        LcRequestRepaint(true);
        return true;
    }
    if ( vk == 0x22 ) // Page Down
    {
        Sys_EnterCriticalSection(CRITSECT_CONSOLE);
        Con_PageDown();
        Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
        LcRequestRepaint(true);
        return true;
    }
    if ( vk == 0x24 ) // Home -> top of console output (as normal console key 165)
    {
        Sys_EnterCriticalSection(CRITSECT_CONSOLE);
        Con_Top();
        Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
        LcRequestRepaint(true);
        return true;
    }
    if ( vk == 0x23 ) // End -> bottom of console output
    {
        Sys_EnterCriticalSection(CRITSECT_CONSOLE);
        Con_Bottom();
        Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
        LcRequestRepaint(true);
        return true;
    }
    if ( ctrl && (vk == 'A' || vk == 'a') )
    {
        Sys_EnterCriticalSection(CRITSECT_CONSOLE);
        g_consoleField.cursor = 0;
        Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
        s_dirty = 1;
        return true;
    }
    if ( ctrl && (vk == 'E' || vk == 'e') )
    {
        Sys_EnterCriticalSection(CRITSECT_CONSOLE);
        g_consoleField.cursor = (int)strlen(g_consoleField.buffer);
        Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
        s_dirty = 1;
        return true;
    }
    if ( vk == 0x09 ) // Tab ignored (no auto-complete expansion on render thread)
        return true;
    return true; // game keys never reach game input during load
}

bool __cdecl Sys_LoadingConsoleWheel(int delta)
{
    if ( !s_consoleOpen )
        return false;
    Sys_EnterCriticalSection(CRITSECT_CONSOLE);
    if ( delta > 0 )
        Con_MouseWheelUp();
    else if ( delta < 0 )
        Con_MouseWheelDown();
    Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
    LcRequestRepaint(true);
    return true;
}

void __cdecl Sys_LoadingConsoleOwnerMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    HWND owner = hwnd ? hwnd : g_wv.hWnd;
    if ( !s_overlayHwnd )
        return;
    switch ( msg )
    {
        case 5u: // WM_SIZE
            if ( wParam == 1u ) // SIZE_MINIMIZED
            {
                LcShowOverlay(false);
            }
            else
            {
                LcResizeOverlay(owner);
                LcShowOverlay(s_consoleOpen && LcOwnerActive(owner));
            }
            break;
        case 6u: // WM_ACTIVATE
        case 0x1Cu: // WM_ACTIVATEAPP
        case 7u: // WM_SETFOCUS
        case 8u: // WM_KILLFOCUS
        case 0x18u: // WM_SHOWWINDOW
            LcShowOverlay(s_consoleOpen && LcOwnerActive(owner));
            break;
        default:
            break;
    }
}

void __cdecl Sys_LoadingConsoleOnMainFrame()
{
    // Drain commands queued during the load into the existing command buffer from the main thread.
    for ( ;; )
    {
        char cmd[LC_PENDING_LEN];
        bool have = false;
        Sys_EnterCriticalSection(CRITSECT_CONSOLE);
        if ( s_pendingCount > 0 )
        {
            I_strncpyz(cmd, s_pendingCmds[s_pendingHead], sizeof(cmd));
            s_pendingHead = (s_pendingHead + 1) % LC_PENDING_MAX;
            --s_pendingCount;
            if ( s_pendingCount == 0 )
                s_pendingHead = 0;
            have = true;
        }
        Sys_LeaveCriticalSection(CRITSECT_CONSOLE);
        if ( !have )
            break;
        Con_Restricted_AddBuf(cmd);
    }

    if ( InterlockedCompareExchange(&s_loadingConsoleUsed, 0, 0) == 0 )
        return;
    InterlockedExchange(&s_loadingConsoleUsed, 0);

    // If the overlay was still open when the load ended, hand off to the normal in-game console:
    // set the console key catcher on the main thread and let the render thread destroy the GDI
    // child before the next Present; the field/output/scroll already hold the shared console state.
    if ( InterlockedCompareExchange(&s_consoleOpenAtomic, 0, 1) == 1 )
        Key_AddCatcher(0, 1);
    InterlockedExchange(&s_consoleCleanupPending, 1);
}

void __cdecl Sys_LoadingConsoleRenderThreadFrame()
{
    if ( InterlockedExchange(&s_consoleCleanupPending, 0) != 0 )
    {
        s_consoleOpen = false;
        s_swallowToggleChar = false;
        s_historyLine = 0;
        s_nextHistoryLine = 0;
        s_overlayVisible = false;
        InterlockedExchange(&s_consoleOpenAtomic, 0);
        LcDestroyOverlay();
    }
}
