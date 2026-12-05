// Task 70: Linux-only typed definitions for Windows subsystems that are absent
// from the dedicated server and have no shared home in src/dedicated/.
//
// Rule: real implementation first, then this file, and only for a symbol the
// linker actually reports. Every definition below is a deliberate no-op with a
// comment saying why the subsystem cannot exist on the Linux dedicated server.
// There is no assembly weak-stub block and no catch-all definition.
#include <windows.h>

#include <win32/win_crashdump.h>
#include <win32/win_wndproc.h>
#include <physics/phys_broad_phase.h>

// Task 70: win_wndproc.cpp is not compiled (it needs the game window). The only
// caller is Com_Frame_Try_Block_Function; a dedicated server has no window and no
// fullscreen state, so the Windows "block system hotkeys while fullscreen"
// feature is correctly a no-op.
void __cdecl Sys_UpdateHotkeyBlock() {}

// phys_broad_phase.h declares broad_phase_terrain_query_callback::query as a
// virtual interface method (the decompiled header lost the "= 0"). Every live
// object is a standard_query, which overrides it; GCC still needs the base
// definition for the vtable/typeinfo that standard_query's RTTI references.
void broad_phase_terrain_query_callback::query(
    const broad_phase_environment_query_input *,
    broad_phase_environement_query_results *)
{
}

// Task 16b/task67 crash bundle: the Windows reporter writes a minidump, reads the
// registry/event log and uploads through the task67 Worker. The Linux build has
// no minidump API and its crash evidence is the kernel core (`ulimit -c unlimited`
// + coredumpctl, documented in dist/linux/README.txt). These are the five entry
// points Com_Init/Com_Error/Assert_MyHandler call; they cannot do anything here.
void Sys_CrashDump_Register() {}
void Sys_CrashDump_StartPendingUploads() {}
void Sys_CrashDump_AfterStartupVariables() {}
void Sys_CrashDump_NoteAssert(const char *filename, int line, const char *message)
{
    (void)filename;
    (void)line;
    (void)message;
}
int Sys_CrashDump_HandleFatal(const char *reason, const char *message)
{
    (void)reason;
    (void)message;
    return 0;
}
const char *Sys_CrashDump_LastFolder() { return ""; }
bool Sys_CrashDump_HasReport() { return false; }
