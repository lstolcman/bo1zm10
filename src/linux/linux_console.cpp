// Task 11c: stdin/stdout console for the Linux dedicated server.
#include <windows.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <unistd.h>

static char s_consoleLine[2048];
static char s_errorText[2048];

extern "C" void Sys_CreateConsole(HINSTANCE__ *) {}
extern "C" void Sys_DestroyConsole() {}
extern "C" void Sys_ShowConsole() {}

extern "C" char *Sys_ConsoleInput()
{
    fd_set set;
    struct timeval tv;
    FD_ZERO(&set);
    FD_SET(STDIN_FILENO, &set);
    tv.tv_sec = 0;
    tv.tv_usec = 0;
    int rc = select(STDIN_FILENO + 1, &set, NULL, NULL, &tv);
    if (rc <= 0 || !FD_ISSET(STDIN_FILENO, &set))
        return NULL;

    if (!fgets(s_consoleLine, sizeof(s_consoleLine), stdin))
        return NULL;
    size_t n = strlen(s_consoleLine);
    while (n && (s_consoleLine[n - 1] == '\n' || s_consoleLine[n - 1] == '\r'))
        s_consoleLine[--n] = 0;
    if (!n)
        return NULL;
    return s_consoleLine;
}

extern "C" void Sys_SetErrorText(const char *buf)
{
    strncpy(s_errorText, buf ? buf : "", sizeof(s_errorText) - 1);
    s_errorText[sizeof(s_errorText) - 1] = 0;
    fputs(s_errorText, stderr);
    fputc('\n', stderr);
}
