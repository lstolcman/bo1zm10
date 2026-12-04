#pragma once

// Task 16b: the one crash-report path.
//
// Every fatal end of this process goes through this module:
//   * an unhandled exception (SetUnhandledExceptionFilter -> the headless / logging /
//     miniDumper / PrivateUnhandledExceptionFilter filters),
//   * a fatal Com_Error or a direct Sys_Error,
//   * a fatal assert (Assert_MyHandler -> __debugbreak, after NoteAssert).
//
// The module writes one report per process under
//   <Documents>\BO1Zombies\crashdumps\<YYYYMMDD-HHMMSS>-<shortsha>[-dirty]-<client|server>\
// with a binary MiniDumpWriteDump crash.dmp, crash.txt, report.md, README.txt and
// <folder-name>.zip. A single InterlockedCompareExchange guard covers the whole path
// (report, dump, zip, dialog, upload, Com_Error and filter re-entry), so it cannot loop.
//
// Task 23: after the zip verifies, the headed client asks whether to upload it to
// the Cloudflare Worker (bo1_crash_upload_url); dedicated and headless upload without
// a dialog. A failed attempt leaves a retry marker outside the report folder.
//
// All crash-time data is raw Win32. The build identity comes from the Task 16c
// BO1_BUILD_* macros / Com_GetBO1BuildInfo(); git is never run at crash time.

#include <Windows.h>

// Writes the bundle once and ends the process (HeadlessExceptionFilter/Logging
// filters and the mini dumper call this). Returns 0 only when a report for this
// process already exists or the report was disabled; in that case the caller may
// chain to the previous filter.
int Sys_CrashDump_HandleException(_EXCEPTION_POINTERS *info, const char *reasonHint);

// Fatal Com_Error / Sys_Error: writes the same bundle (dump of the current process,
// reason and message in the header) and returns so the engine can exit as before.
// The guard prevents a second report when Sys_Error is reached after Com_Error.
int Sys_CrashDump_HandleFatal(const char *reason, const char *message);

// Assert_MyHandler calls this immediately before __debugbreak, so the report names
// the assert file/line/expression instead of only "breakpoint".
void Sys_CrashDump_NoteAssert(const char *filename, int line, const char *message);

// Registers the bo1_crash_* dvars and the bo1_crashreport_* / bo1_crash_test
// commands. Called from Com_Init after Cmd_Init (common.cpp).
void Sys_CrashDump_Register();

// Called once Com_StartupVariable has applied +set values (common.cpp), so the
// test-only '+set bo1_crash_test_after_ms <ms>' timer sees its value.
void Sys_CrashDump_AfterStartupVariables();

// Task 23: one-shot background thread that retries pending uploads left by a
// failed crash upload. Called from Com_Init after BO1_Http_Init() (libcurl ready).
void Sys_CrashDump_StartPendingUploads();

// Test-only deliberate access violation (bo1_crash_test and the timer thread).
void Sys_CrashDump_TestCrash_f();

// bo1_crashreport_open / bo1_crashreport_zip.
void Sys_CrashDump_OpenLatest_f();
void Sys_CrashDump_ZipLatest_f();

// Last report folder written by this process ("" before a report).
const char *Sys_CrashDump_LastFolder();

// True once this process wrote (or began writing) its one crash report.
bool Sys_CrashDump_HasReport();
