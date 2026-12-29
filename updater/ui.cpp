// Small Win32 progress window for updater.exe --gui.
// Log box: read-only multiline edit. Below it: current stage text + progress bar.

#include "ui.h"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <commctrl.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static const wchar_t kUiClass[] = L"BO1ZombiesUpdaterWindow";
static const int kIdClose = 1001;

struct UpdaterUi {
  HWND hwnd = nullptr;
  HWND logEdit = nullptr;
  HWND stageLabel = nullptr;
  HWND progress = nullptr;
  HWND closeButton = nullptr;
  HFONT font = nullptr;
  std::wstring stage;
  int lastPercent = -1;
  bool finished = false;
  int exitCode = 0;
};

static void LayoutUi(UpdaterUi* ui) {
  if (!ui || !ui->hwnd || !ui->logEdit) return;
  RECT rc;
  GetClientRect(ui->hwnd, &rc);
  const int w = rc.right - rc.left;
  const int h = rc.bottom - rc.top;
  const int m = 12;
  const int gap = 8;
  const int statusH = 20;
  const int progH = 18;
  const int btnW = 92;
  const int btnH = 28;

  const int btnY = h - m - btnH;
  const int progY = btnY - gap - progH;
  const int statusY = progY - 2 - statusH;
  const int logH = statusY - gap - m;
  if (logH < 40) return;

  MoveWindow(ui->logEdit, m, m, w - 2 * m, logH, TRUE);
  MoveWindow(ui->stageLabel, m, m + logH + gap, w - 2 * m, statusH, TRUE);
  MoveWindow(ui->progress, m, statusY + statusH + 2, w - 2 * m, progH, TRUE);
  MoveWindow(ui->closeButton, w - m - btnW, btnY, btnW, btnH, TRUE);
}

static LRESULT CALLBACK UiWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  UpdaterUi* ui = reinterpret_cast<UpdaterUi*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_NCCREATE: {
      CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
      ui = reinterpret_cast<UpdaterUi*>(cs->lpCreateParams);
      SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(ui));
      if (ui) ui->hwnd = hwnd;
      return TRUE;
    }
    case WM_SIZE:
      LayoutUi(ui);
      return 0;
    case WM_GETMINMAXINFO: {
      MINMAXINFO* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
      mmi->ptMinTrackSize.x = 420;
      mmi->ptMinTrackSize.y = 280;
      return 0;
    }
    case WM_CTLCOLORSTATIC:
      if (ui && reinterpret_cast<HWND>(lParam) == ui->stageLabel) {
        SetBkMode(reinterpret_cast<HDC>(wParam), TRANSPARENT);
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
      }
      break;
    case WM_COMMAND:
      if (LOWORD(wParam) == kIdClose && HIWORD(wParam) == BN_CLICKED) {
        if (ui && ui->finished) PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return 0;
      }
      break;
    case WM_CLOSE:
      if (ui && !ui->finished) return 0; // do not close while updating
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool RegisterUiClass() {
  static bool registered = false;
  static bool ok = false;
  if (registered) return ok;
  registered = true;
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = UiWndProc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  wc.lpszClassName = kUiClass;
  ok = RegisterClassExW(&wc) != 0;
  return ok;
}

UpdaterUi* UpdaterUi_Create(const std::wstring& title) {
  if (!RegisterUiClass()) return nullptr;
  INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_PROGRESS_CLASS};
  InitCommonControlsEx(&icc);

  UpdaterUi* ui = new UpdaterUi();
  ui->font = reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

  DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  int w = 680, h = 440;
  int sw = GetSystemMetrics(SM_CXSCREEN);
  int sh = GetSystemMetrics(SM_CYSCREEN);
  int x = (sw > w) ? (sw - w) / 2 : CW_USEDEFAULT;
  int y = (sh > h) ? (sh - h) / 2 : CW_USEDEFAULT;
  ui->hwnd = CreateWindowExW(0, kUiClass, title.c_str(), style, x, y, w, h,
                             nullptr, nullptr, GetModuleHandleW(nullptr), ui);
  if (!ui->hwnd) {
    delete ui;
    return nullptr;
  }

  ui->logEdit = CreateWindowExW(
      WS_EX_CLIENTEDGE, L"EDIT", L"",
      WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_NOHIDESEL,
      0, 0, 10, 10, ui->hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
  ui->stageLabel = CreateWindowExW(
      0, L"STATIC", L"Starting...",
      WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX,
      0, 0, 10, 10, ui->hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
  ui->progress = CreateWindowExW(
      0, PROGRESS_CLASSW, L"",
      WS_CHILD | WS_VISIBLE | PBS_SMOOTH,
      0, 0, 10, 10, ui->hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
  ui->closeButton = CreateWindowExW(
      0, L"BUTTON", L"Close",
      WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
      0, 0, 10, 10, ui->hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdClose)),
      GetModuleHandleW(nullptr), nullptr);

  if (ui->logEdit) SendMessageW(ui->logEdit, WM_SETFONT, reinterpret_cast<WPARAM>(ui->font), TRUE);
  if (ui->logEdit) SendMessageW(ui->logEdit, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
  if (ui->stageLabel) SendMessageW(ui->stageLabel, WM_SETFONT, reinterpret_cast<WPARAM>(ui->font), TRUE);
  if (ui->closeButton) SendMessageW(ui->closeButton, WM_SETFONT, reinterpret_cast<WPARAM>(ui->font), TRUE);
  if (ui->progress) SendMessageW(ui->progress, PBM_SETRANGE32, 0, 100);
  if (ui->closeButton) EnableWindow(ui->closeButton, FALSE);

  LayoutUi(ui);
  SetWindowTextW(ui->hwnd, title.c_str());
  // STARTUPINFO.wShowWindow (SW_HIDE when the HTA hides the console) overrides
  // the first ShowWindow call; show twice and force SWP_SHOWWINDOW.
  ShowWindow(ui->hwnd, SW_SHOWNORMAL);
  ShowWindow(ui->hwnd, SW_SHOW);
  SetWindowPos(ui->hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
  UpdateWindow(ui->hwnd);
  return ui;
}

void UpdaterUi_Destroy(UpdaterUi* ui) {
  if (!ui) return;
  if (ui->hwnd && IsWindow(ui->hwnd)) DestroyWindow(ui->hwnd);
  delete ui;
}

void UpdaterUi_Pump(UpdaterUi* ui) {
  (void)ui;
  MSG msg;
  while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
    if (msg.message == WM_QUIT) continue;
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
}

void UpdaterUi_Log(UpdaterUi* ui, const std::wstring& line) {
  if (!ui || !ui->logEdit) return;
  std::wstring text;
  text.reserve(line.size() + 2);
  for (wchar_t c : line) {
    if (c == L'\r') continue;
    if (c == L'\n') text += L"\r\n";
    else text.push_back(c);
  }
  text += L"\r\n";
  int len = GetWindowTextLengthW(ui->logEdit);
  SendMessageW(ui->logEdit, EM_SETSEL, len, len);
  SendMessageW(ui->logEdit, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
  SendMessageW(ui->logEdit, EM_SCROLLCARET, 0, 0);
  UpdaterUi_Pump(ui);
}

void UpdaterUi_Stage(UpdaterUi* ui, const std::wstring& stage) {
  if (!ui) return;
  ui->stage = stage;
  ui->lastPercent = -1;
  if (ui->progress) SendMessageW(ui->progress, PBM_SETPOS, 0, 0);
  if (ui->stageLabel) SetWindowTextW(ui->stageLabel, (stage + L"...").c_str());
  UpdaterUi_Pump(ui);
}

void UpdaterUi_Progress(UpdaterUi* ui, int percent) {
  if (!ui) return;
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  if (percent == ui->lastPercent) return;
  ui->lastPercent = percent;
  if (ui->progress) SendMessageW(ui->progress, PBM_SETPOS, percent, 0);
  if (ui->stageLabel) {
    std::wstring text = ui->stage + L" " + std::to_wstring(percent) + L"%";
    SetWindowTextW(ui->stageLabel, text.c_str());
  }
  UpdaterUi_Pump(ui);
}

void UpdaterUi_Finish(UpdaterUi* ui, int exitCode) {
  if (!ui) return;
  ui->finished = true;
  ui->exitCode = exitCode;
  std::wstring status;
  if (exitCode == 0) {
    status = L"Already up to date. Close this window.";
    UpdaterUi_Progress(ui, 100);
  } else if (exitCode == 1) {
    status = L"Update complete. Close this window.";
    UpdaterUi_Progress(ui, 100);
  } else {
    status = L"Update failed. Close this window.";
  }
  if (ui->stageLabel) SetWindowTextW(ui->stageLabel, status.c_str());
  if (ui->closeButton) EnableWindow(ui->closeButton, TRUE);
  if (ui->closeButton) SetFocus(ui->closeButton);
  UpdaterUi_Pump(ui);
}

void UpdaterUi_WaitForClose(UpdaterUi* ui) {
  if (!ui || !ui->hwnd) return;
  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
}

void UpdaterUi_HideOwnConsole() {
  HWND w = GetConsoleWindow();
  if (!w) return;
  DWORD pids[2] = {0, 0};
  DWORD count = GetConsoleProcessList(pids, 2);
  if (count <= 1) ShowWindow(w, SW_HIDE);
}
