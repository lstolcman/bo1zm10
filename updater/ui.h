#pragma once

#include <string>

struct UpdaterUi;

// Small Win32 progress window used by the launchers (`--gui`).
// The log box is read-only; the progress bar shows the current stage 0..100%.
UpdaterUi* UpdaterUi_Create(const std::wstring& title);
void UpdaterUi_Destroy(UpdaterUi* ui);
void UpdaterUi_Log(UpdaterUi* ui, const std::wstring& line);
void UpdaterUi_Stage(UpdaterUi* ui, const std::wstring& stage);
void UpdaterUi_Progress(UpdaterUi* ui, int percent);
void UpdaterUi_Pump(UpdaterUi* ui);
void UpdaterUi_Finish(UpdaterUi* ui, int exitCode);
void UpdaterUi_WaitForClose(UpdaterUi* ui);

// Hides a console window that belongs only to this process (e.g. HTA launch
// with SW_HIDE or a double-click), without touching an existing user terminal.
void UpdaterUi_HideOwnConsole();
