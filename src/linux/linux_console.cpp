// Task 70: stdin/stdout console for the Linux dedicated server.
//
// Sys_ConsoleInput() is the same boundary the Windows dedicated build uses for a
// redirected stdin pipe/file: read one complete line, never block, and stop
// polling after EOF on a regular file so a closed file cannot spin the frame loop.
// A FIFO is different: read() returns 0 whenever no writer is open, which is a
// transient state for systemd's StandardInput=file:<fifo>. Latching that EOF
// silently ignored every later console command until the server was restarted.
#include <windows.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <unistd.h>

static char s_consoleLine[2048];
static char s_errorText[2048];
static bool s_stdinEof;
static bool s_stdinChecked;
static bool s_stdinFifo;

void Sys_CreateConsole(HINSTANCE__ *) {}
void Sys_DestroyConsole() {}
void Sys_ShowConsole() {}

// Ad-hoc task 17: the Linux dedicated server has no window to caption. The shared
// Com_BO1RefreshWindowTitle() still logs the dedicated title to console_mp.log; this
// hook just satisfies that call on this platform.
void Sys_SetConsoleTitle(const char *title) { (void)title; }
// The Linux build has no game window either (dedicated only); the client title helper is
// shared code, so it still needs this hook at link time.
void Sys_SetGameWindowTitle(const char *title) { (void)title; }

char *Sys_ConsoleInput()
{
    if (!s_stdinChecked)
    {
        struct stat st;
        s_stdinChecked = true;
        s_stdinFifo = fstat(STDIN_FILENO, &st) == 0 && S_ISFIFO(st.st_mode);
    }
    if (s_stdinEof)
        return NULL;

    fd_set set;
    struct timeval tv;
    FD_ZERO(&set);
    FD_SET(STDIN_FILENO, &set);
    tv.tv_sec = 0;
    tv.tv_usec = 0;
    int rc = select(STDIN_FILENO + 1, &set, NULL, NULL, &tv);
    if (rc <= 0 || !FD_ISSET(STDIN_FILENO, &set))
        return NULL;

    size_t length = 0;
    for (;;)
    {
        char ch;
        ssize_t n = read(STDIN_FILENO, &ch, 1);
        if (n == 1)
        {
            if (ch == '\n')
                break;
            if (ch != '\r' && length + 1 < sizeof(s_consoleLine))
                s_consoleLine[length++] = ch;
            continue;
        }
        if (n == 0)
        {
            // No writer on a FIFO right now, not a final EOF. Keep polling so a
            // later `printf ... > server.in` is still executed. Drop any partial
            // line: it was cut off by the writer closing, not by a newline.
            length = 0;
            if (!s_stdinFifo)
                s_stdinEof = true;
            break;
        }
        if (errno == EINTR)
            continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK)
            break;
        s_stdinEof = true;
        break;
    }
    s_consoleLine[length] = 0;
    if (!length)
        return NULL;
    return s_consoleLine;
}

void Sys_SetErrorText(const char *buf)
{
    strncpy(s_errorText, buf ? buf : "", sizeof(s_errorText) - 1);
    s_errorText[sizeof(s_errorText) - 1] = 0;
    fputs(s_errorText, stderr);
    fputc('\n', stderr);
    fflush(stderr);
}
