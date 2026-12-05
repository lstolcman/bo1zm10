// Task 70: stdin/stdout console for the Linux dedicated server.
//
// Sys_ConsoleInput() is the same boundary the Windows dedicated build uses for a
// redirected stdin pipe/file: read one complete line, never block, and stop
// polling after EOF so a closed pipe cannot spin the frame loop.
#include <windows.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <unistd.h>

static char s_consoleLine[2048];
static char s_errorText[2048];
static bool s_stdinEof;

void Sys_CreateConsole(HINSTANCE__ *) {}
void Sys_DestroyConsole() {}
void Sys_ShowConsole() {}

char *Sys_ConsoleInput()
{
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
