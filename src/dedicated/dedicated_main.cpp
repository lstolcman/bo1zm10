// Task 69: entry point of bo1zombies_dedicated.
//
// The dedicated target is a console-subsystem executable (WIN32_EXECUTABLE FALSE),
// so the CRT looks for main() instead of WinMain(). The port's whole startup path
// lives in WinMain(win_main.cpp) and is shared with BO1Zombies.exe -dedicated, so
// this file only reconstructs the raw command-line tail and forwards it. WinMain is
// not refactored for the second target.

#include <Windows.h>
#include <stdio.h>

#include <universal/com_buildinfo.h>
#include <win32/win_main.h>

// The CRT's lpCmdLine is the command line after argv[0] and its following spaces/
// tabs, with the original quoting preserved. Rebuild it the same way from
// GetCommandLineA(): skip argv[0] (quoted or not), then skip the separator. This
// keeps '+set fs_basepath "C:/path with spaces"' byte-identical to the client's parsing.
static const char *Dedicated_CommandLineTail()
{
    const char *p = GetCommandLineA();

    if ( !p )
        return "";
    if ( *p == '"' )
    {
        ++p;
        while ( *p && *p != '"' )
            ++p;
        if ( *p )
            ++p;
    }
    else
    {
        while ( *p && *p != ' ' && *p != '\t' )
            ++p;
    }
    while ( *p == ' ' || *p == '\t' )
        ++p;
    return p;
}

int main()
{
    const char *cmdline = Dedicated_CommandLineTail();

    // One line, before any engine output, so a captured stdout log proves which
    // executable ran. Com_GetBO1BuildInfo is the generated <sha>[-dirty] <UTC>
    // <config> <arch> identity, the same string the client banner uses.
    printf("bo1zombies_dedicated: %s - dedicated server build (no renderer, no audio, no input, no DirectX)\n",
        Com_GetBO1BuildInfo());
    fflush(stdout);

    return WinMain(GetModuleHandleA(NULL), NULL, (char *)cmdline, SW_SHOW);
}
