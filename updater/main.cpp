// BO1 Zombies standalone updater.
// Win32 console app: checks master /version, downloads a 7z release archive,
// verifies size/SHA-256, extracts it with the 7-Zip C decoder and swaps the
// install folder in place with rollback on failure.

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>

#include <string>
#include <vector>
#include <algorithm>
#include <cstring>
#include <cwchar>

#include "7z.h"
#include "7zAlloc.h"
#include "7zCrc.h"
#include "7zFile.h"

#include "bo1_build_info.h"
#include "bo1_build_time.h"
#include "ui.h"

static const wchar_t kDefaultVersionUrl[] = L"https://master.bo1zm.one.pl/version";
static const wchar_t kUpdateTag[] = L"bo1zm10-updater/1.0";

static const ISzAlloc g_Alloc = { SzAlloc, SzFree };
static UpdaterUi* g_ui = nullptr;

static void UiStage(const std::wstring& stage) {
  if (g_ui) UpdaterUi_Stage(g_ui, stage);
}

static void UiProgress(int percent) {
  if (g_ui) UpdaterUi_Progress(g_ui, percent);
}

static void UiProgressBytes(unsigned long long current, unsigned long long total) {
  if (!g_ui || total == 0) return;
  unsigned long long p = (current * 100) / total;
  if (p > 100) p = 100;
  UiProgress((int)p);
}

static void AppendAsciiWide(std::wstring& out, const char* s) {
  for (; s && *s; ++s) out.push_back((wchar_t)(unsigned char)*s);
}

// The updater's own build identity, from the same generated headers as
// BO1Zombies.exe: "BO1Zombies Updater Build YYYY-MM-DD HH:MM:SS (<short>-<config>[-dirty])".
static std::wstring UpdaterBuildTitle() {
  std::wstring title = L"BO1Zombies Updater Build ";
  AppendAsciiWide(title, BO1_BUILD_DATE_TITLE);
  title += L" (";
  AppendAsciiWide(title, BO1_BUILD_GIT_SHORT);
  const char* cfg = BO1_BUILD_CONFIG;
  if (!_stricmp(cfg, "Release")) title += L"-release";
  else if (!_stricmp(cfg, "Debug")) title += L"-debug";
  else if (!_stricmp(cfg, "Profile")) title += L"-profile";
#if BO1_BUILD_GIT_DIRTY
  title += L"-dirty";
#endif
  title += L")";
  return title;
}

static void SetUpdaterConsoleTitle() {
  SetConsoleTitleW(UpdaterBuildTitle().c_str());
}

// ---------------------------------------------------------------------------
// Console output (UTF-16 to console, UTF-8 when redirected)
// ---------------------------------------------------------------------------

static void WriteHandleText(HANDLE h, const std::wstring& s) {
  if (h == NULL || h == INVALID_HANDLE_VALUE) return;
  DWORD mode = 0;
  if (GetConsoleMode(h, &mode)) {
    DWORD done = 0;
    const wchar_t* p = s.c_str();
    size_t left = s.size();
    while (left > 0) {
      DWORD chunk = (DWORD)(left > 8192 ? 8192 : left);
      if (!WriteConsoleW(h, p, chunk, &done, nullptr) || done == 0) break;
      p += done;
      left -= done;
    }
    return;
  }
  if (s.empty()) return;
  int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
  if (n <= 0) return;
  std::string u((size_t)n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &u[0], n, nullptr, nullptr);
  const char* p = u.data();
  size_t left = u.size();
  while (left > 0) {
    DWORD wrote = 0;
    if (!WriteFile(h, p, (DWORD)left, &wrote, nullptr) || wrote == 0) break;
    p += wrote;
    left -= wrote;
  }
}

static void Out(const std::wstring& s) {
  HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
  WriteHandleText(h, s + L"\n");
  if (g_ui) UpdaterUi_Log(g_ui, s);
}

static void Err(const std::wstring& s) {
  HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
  WriteHandleText(h, L"error: " + s + L"\n");
  if (g_ui) UpdaterUi_Log(g_ui, L"error: " + s);
}

static void Warn(const std::wstring& s) {
  HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
  WriteHandleText(h, L"warning: " + s + L"\n");
  if (g_ui) UpdaterUi_Log(g_ui, L"warning: " + s);
}

// ---------------------------------------------------------------------------
// Small string / error helpers
// ---------------------------------------------------------------------------

static std::wstring WinErr(DWORD e) {
  const wchar_t* text = L"system error";
  switch (e) {
    case ERROR_FILE_NOT_FOUND: text = L"file not found"; break;
    case ERROR_PATH_NOT_FOUND: text = L"path not found"; break;
    case ERROR_ACCESS_DENIED: text = L"access denied"; break;
    case ERROR_SHARING_VIOLATION: text = L"sharing violation"; break;
    case ERROR_LOCK_VIOLATION: text = L"lock violation"; break;
    case ERROR_ALREADY_EXISTS: text = L"already exists"; break;
    case ERROR_FILE_EXISTS: text = L"file exists"; break;
    case ERROR_DISK_FULL: text = L"disk full"; break;
    case ERROR_INVALID_PARAMETER: text = L"invalid parameter"; break;
    case ERROR_NOT_ENOUGH_MEMORY: text = L"out of memory"; break;
    case ERROR_FILE_TOO_LARGE: text = L"file too large"; break;
    case ERROR_HANDLE_EOF: text = L"unexpected end of file"; break;
    case ERROR_INVALID_NAME: text = L"invalid name"; break;
    case ERROR_DIRECTORY: text = L"not a directory"; break;
    default: break;
  }
  return std::wstring(text) + L" (" + std::to_wstring((unsigned long)e) + L")";
}

static bool EqualsNoCase(const std::wstring& a, const std::wstring& b) {
  if (a.size() != b.size()) return false;
  if (a.empty()) return true;
  return CompareStringOrdinal(a.c_str(), (int)a.size(), b.c_str(), (int)b.size(), TRUE) == CSTR_EQUAL;
}

static std::wstring LowerAscii(std::wstring s) {
  for (wchar_t& c : s) {
    if (c >= L'A' && c <= L'Z') c = (wchar_t)(c + 32);
  }
  return s;
}

static std::wstring TrimWide(const std::wstring& s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) ++a;
  while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) --b;
  return s.substr(a, b - a);
}

static std::string TrimAscii(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
  return s.substr(a, b - a);
}

static bool StartsWithNoCase(const std::wstring& s, const wchar_t* prefix) {
  size_t n = wcslen(prefix);
  if (s.size() < n) return false;
  return EqualsNoCase(s.substr(0, n), std::wstring(prefix));
}

static bool EndsWithNoCase(const std::wstring& s, const wchar_t* suffix) {
  size_t n = wcslen(suffix);
  if (s.size() < n) return false;
  return EqualsNoCase(s.substr(s.size() - n), std::wstring(suffix));
}

static bool StartsWithAsciiCI(const std::string& s, const char* prefix) {
  size_t n = strlen(prefix);
  if (s.size() < n) return false;
  for (size_t i = 0; i < n; ++i) {
    char a = s[i], b = prefix[i];
    if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
    if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
    if (a != b) return false;
  }
  return true;
}

static bool EndsWithAsciiCI(const std::string& s, const char* suffix) {
  size_t n = strlen(suffix);
  if (s.size() < n) return false;
  return StartsWithAsciiCI(s.substr(s.size() - n), suffix);
}

static bool U82W(const std::string& s, std::wstring& out) {
  if (s.empty()) { out.clear(); return true; }
  int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), nullptr, 0);
  if (n <= 0) return false;
  out.resize((size_t)n);
  if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), &out[0], n) != n) return false;
  return true;
}

static std::wstring HexToWide(const std::string& hex) {
  std::wstring out;
  out.reserve(hex.size());
  for (char c : hex) out.push_back((wchar_t)(unsigned char)c);
  return out;
}

static std::wstring StripOuterQuotes(std::wstring s) {
  if (s.size() >= 2 && s.front() == L'"' && s.back() == L'"') {
    s = s.substr(1, s.size() - 2);
  }
  return s;
}

// ---------------------------------------------------------------------------
// Paths and file helpers
// ---------------------------------------------------------------------------

static std::wstring JoinPath(const std::wstring& a, const std::wstring& b) {
  if (a.empty()) return b;
  if (b.empty()) return a;
  if (a.back() == L'\\' || a.back() == L'/') return a + b;
  return a + L"\\" + b;
}

static bool NormalizeLocalPath(const std::wstring& input, std::wstring& out) {
  std::wstring s = StripOuterQuotes(input);
  if (s.empty()) return false;
  for (wchar_t& c : s) {
    if (c == L'/') c = L'\\';
  }
  DWORD need = GetFullPathNameW(s.c_str(), 0, nullptr, nullptr);
  if (need == 0) return false;
  std::vector<wchar_t> buf((size_t)need + 2, L'\0');
  DWORD got = GetFullPathNameW(s.c_str(), (DWORD)buf.size(), buf.data(), nullptr);
  if (got == 0 || got >= buf.size()) return false;
  std::wstring p(buf.data(), got);
  while (p.size() > 1 && p.back() == L'\\') {
    if (p.size() == 3 && p[1] == L':') break;
    p.pop_back();
  }
  if (p.empty()) return false;
  out = p;
  return true;
}

static bool IsFilesystemRoot(const std::wstring& path) {
  wchar_t buf[MAX_PATH + 1];
  DWORD n = GetVolumePathNameW(path.c_str(), buf, MAX_PATH + 1);
  if (n == 0) return false;
  std::wstring vol(buf, n);
  auto trim = [](std::wstring s) {
    while (s.size() > 1 && s.back() == L'\\') s.pop_back();
    return s;
  };
  return EqualsNoCase(trim(path), trim(vol));
}

static bool PathHasPrefix(const std::wstring& path, const std::wstring& prefix) {
  if (path.size() <= prefix.size()) return false;
  if (CompareStringOrdinal(path.c_str(), (int)prefix.size(), prefix.c_str(), (int)prefix.size(), TRUE) != CSTR_EQUAL) return false;
  return path[prefix.size()] == L'\\';
}

static DWORD PathAttrs(const std::wstring& path) {
  return GetFileAttributesW(path.c_str());
}

static bool PathExists(const std::wstring& path) {
  return PathAttrs(path) != INVALID_FILE_ATTRIBUTES;
}

static bool IsDirPath(const std::wstring& path) {
  DWORD a = PathAttrs(path);
  return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static bool IsFilePath(const std::wstring& path) {
  DWORD a = PathAttrs(path);
  return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static bool GetPathSize(const std::wstring& path, LARGE_INTEGER& size) {
  HANDLE h = CreateFileW(path.c_str(), GENERIC_READ,
                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) return false;
  bool ok = GetFileSizeEx(h, &size) != 0;
  CloseHandle(h);
  return ok;
}

static bool IsTransientError(DWORD e) {
  return e == ERROR_ACCESS_DENIED || e == ERROR_SHARING_VIOLATION ||
         e == ERROR_LOCK_VIOLATION || e == ERROR_BUSY || e == ERROR_NOT_READY;
}

static bool RemovePathInner(const std::wstring& path) {
  DWORD a = GetFileAttributesW(path.c_str());
  if (a == INVALID_FILE_ATTRIBUTES) {
    DWORD e = GetLastError();
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
  }
  if (a & FILE_ATTRIBUTE_DIRECTORY) {
    if (!(a & FILE_ATTRIBUTE_REPARSE_POINT)) {
      std::wstring pat = path + L"\\*";
      WIN32_FIND_DATAW fd;
      HANDLE h = FindFirstFileW(pat.c_str(), &fd);
      if (h != INVALID_HANDLE_VALUE) {
        bool ok = true;
        do {
          if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
          std::wstring child = path + L"\\" + fd.cFileName;
          if (!RemovePathInner(child)) { ok = false; break; }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
        if (!ok) return false;
      } else {
        DWORD e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_NO_MORE_FILES) return false;
      }
    }
    if (a & FILE_ATTRIBUTE_READONLY) {
      SetFileAttributesW(path.c_str(), a & ~(DWORD)FILE_ATTRIBUTE_READONLY);
    }
    if (!RemoveDirectoryW(path.c_str())) {
      DWORD e = GetLastError();
      if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return false;
    }
    return true;
  }
  if (a & FILE_ATTRIBUTE_READONLY) {
    SetFileAttributesW(path.c_str(), a & ~(DWORD)FILE_ATTRIBUTE_READONLY);
  }
  if (!DeleteFileW(path.c_str())) {
    DWORD e = GetLastError();
    if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return false;
  }
  return true;
}

static bool RemovePath(const std::wstring& path) {
  for (int attempt = 0; attempt < 10; ++attempt) {
    if (RemovePathInner(path)) return true;
    Sleep(60);
  }
  return false;
}

static bool EnsureDir(const std::wstring& path) {
  DWORD a = GetFileAttributesW(path.c_str());
  if (a != INVALID_FILE_ATTRIBUTES) return (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
  size_t pos = path.find_last_of(L'\\');
  if (pos == std::wstring::npos) return false;
  std::wstring parent;
  if (pos == 2 && path[1] == L':') parent = path.substr(0, 3);
  else if (pos == 0) parent = L"\\";
  else parent = path.substr(0, pos);
  if (!EnsureDir(parent)) return false;
  if (!CreateDirectoryW(path.c_str(), nullptr)) {
    DWORD e = GetLastError();
    if (e == ERROR_ALREADY_EXISTS) return IsDirPath(path);
    return false;
  }
  return true;
}

static bool MoveRetry(const std::wstring& src, const std::wstring& dst, bool replace, DWORD& lastErr) {
  DWORD flags = replace ? MOVEFILE_REPLACE_EXISTING : 0;
  lastErr = 0;
  for (int attempt = 0; attempt < 20; ++attempt) {
    if (MoveFileExW(src.c_str(), dst.c_str(), flags)) return true;
    lastErr = GetLastError();
    if (!IsTransientError(lastErr)) return false;
    Sleep(100);
  }
  return false;
}

static bool CopyFileRetry(const std::wstring& src, const std::wstring& dst, DWORD& lastErr) {
  lastErr = 0;
  for (int attempt = 0; attempt < 10; ++attempt) {
    if (CopyFileW(src.c_str(), dst.c_str(), FALSE)) return true;
    lastErr = GetLastError();
    if (!IsTransientError(lastErr)) return false;
    Sleep(100);
  }
  return false;
}

static bool CopyTree(const std::wstring& src, const std::wstring& dst, std::wstring& err) {
  DWORD a = GetFileAttributesW(src.c_str());
  if (a == INVALID_FILE_ATTRIBUTES) {
    err = L"cannot read staged path " + src + L": " + WinErr(GetLastError());
    return false;
  }
  if (a & FILE_ATTRIBUTE_REPARSE_POINT) {
    err = L"staged path is a reparse point: " + src;
    return false;
  }
  if (a & FILE_ATTRIBUTE_DIRECTORY) {
    if (!CreateDirectoryW(dst.c_str(), nullptr)) {
      DWORD e = GetLastError();
      if (e != ERROR_ALREADY_EXISTS) {
        err = L"cannot create directory " + dst + L": " + WinErr(e);
        return false;
      }
      if (!IsDirPath(dst)) {
        err = L"destination exists and is not a directory: " + dst;
        return false;
      }
    }
    WIN32_FIND_DATAW fd;
    std::wstring pat = src + L"\\*";
    HANDLE h = FindFirstFileW(pat.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) {
      DWORD e = GetLastError();
      if (e == ERROR_FILE_NOT_FOUND) return true;
      err = L"cannot enumerate " + src + L": " + WinErr(e);
      return false;
    }
    bool ok = true;
    for (;;) {
      if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
        if (!CopyTree(src + L"\\" + fd.cFileName, dst + L"\\" + fd.cFileName, err)) {
          ok = false;
          break;
        }
      }
      if (!FindNextFileW(h, &fd)) {
        DWORD e = GetLastError();
        if (e != ERROR_NO_MORE_FILES) {
          err = L"cannot enumerate " + src + L": " + WinErr(e);
          ok = false;
        }
        break;
      }
    }
    FindClose(h);
    return ok;
  }
  DWORD e = 0;
  if (!CopyFileRetry(src, dst, e)) {
    err = L"cannot copy " + src + L" to " + dst + L": " + WinErr(e);
    return false;
  }
  return true;
}

static bool ReadFileAll(const std::wstring& path, size_t maxBytes, std::string& data, DWORD& errOut) {
  data.clear();
  HANDLE h = CreateFileW(path.c_str(), GENERIC_READ,
                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) { errOut = GetLastError(); return false; }
  LARGE_INTEGER size;
  if (!GetFileSizeEx(h, &size)) { errOut = GetLastError(); CloseHandle(h); return false; }
  if (size.QuadPart < 0 || (unsigned long long)size.QuadPart > maxBytes) {
    errOut = ERROR_FILE_TOO_LARGE;
    CloseHandle(h);
    return false;
  }
  data.resize((size_t)size.QuadPart);
  size_t off = 0;
  while (off < data.size()) {
    size_t remain = data.size() - off;
    DWORD want = (DWORD)(remain > 0x100000 ? 0x100000 : remain);
    DWORD got = 0;
    if (!ReadFile(h, &data[off], want, &got, nullptr)) {
      errOut = GetLastError();
      CloseHandle(h);
      return false;
    }
    if (got == 0) {
      errOut = ERROR_HANDLE_EOF;
      CloseHandle(h);
      return false;
    }
    off += got;
  }
  CloseHandle(h);
  return true;
}

static bool GetModulePath(std::wstring& out) {
  std::vector<wchar_t> buf(1024);
  for (;;) {
    DWORD n = GetModuleFileNameW(nullptr, buf.data(), (DWORD)buf.size());
    if (n == 0) return false;
    if (n < buf.size()) {
      out.assign(buf.data(), n);
      return true;
    }
    if (buf.size() >= 65536) return false;
    buf.resize(buf.size() * 2);
  }
}

// ---------------------------------------------------------------------------
// version.txt
// ---------------------------------------------------------------------------

static bool ParseVersionHashText(const std::string& data, std::wstring& shortHash) {
  size_t start = 0;
  if (data.size() >= 3 && (unsigned char)data[0] == 0xEF &&
      (unsigned char)data[1] == 0xBB && (unsigned char)data[2] == 0xBF) {
    start = 3;
  }
  size_t pos = start;
  for (;;) {
    size_t nl = data.find('\n', pos);
    size_t end = (nl == std::string::npos) ? data.size() : nl;
    std::string line = TrimAscii(data.substr(pos, end - pos));
    if (StartsWithAsciiCI(line, "build hash:")) {
      std::string v = TrimAscii(line.substr(11));
      if (EndsWithAsciiCI(v, "-dirty")) {
        v.resize(v.size() - 6);
        v = TrimAscii(v);
      }
      std::string lv;
      lv.reserve(v.size());
      for (char c : v) {
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        lv.push_back(c);
      }
      if (lv.empty() || lv == "unknown" || lv.size() < 7) return false;
      for (char c : lv) {
        bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        if (!hex) return false;
      }
      shortHash.clear();
      for (size_t i = 0; i < 7; ++i) shortHash.push_back((wchar_t)(unsigned char)lv[i]);
      return true;
    }
    if (nl == std::string::npos) break;
    pos = nl + 1;
  }
  return false;
}

static bool ReadVersionHashFile(const std::wstring& path, std::wstring& shortHash) {
  std::string data;
  DWORD e = 0;
  if (!ReadFileAll(path, 256 * 1024, data, e)) return false;
  return ParseVersionHashText(data, shortHash);
}

struct VersionInfo {
  std::wstring shortHash;
  std::wstring date;
  std::wstring type;
};

static bool ParseVersionInfoText(const std::string& data, VersionInfo& vi) {
  size_t start = 0;
  if (data.size() >= 3 && (unsigned char)data[0] == 0xEF &&
      (unsigned char)data[1] == 0xBB &&
      (unsigned char)data[2] == 0xBF) {
    start = 3;
  }
  vi = VersionInfo();
  size_t pos = start;
  for (;;) {
    size_t nl = data.find('\n', pos);
    size_t end = (nl == std::string::npos) ? data.size() : nl;
    std::string line = TrimAscii(data.substr(pos, end - pos));
    if (StartsWithAsciiCI(line, "build date:")) {
      std::string v = TrimAscii(line.substr(11));
      for (char c : v) vi.date.push_back((wchar_t)(unsigned char)c);
    } else if (StartsWithAsciiCI(line, "build type:")) {
      std::string v = TrimAscii(line.substr(11));
      for (char c : v) {
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        vi.type.push_back((wchar_t)(unsigned char)c);
      }
    } else if (StartsWithAsciiCI(line, "build hash:")) {
      std::string v = TrimAscii(line.substr(11));
      if (EndsWithAsciiCI(v, "-dirty")) {
        v.resize(v.size() - 6);
        v = TrimAscii(v);
      }
      std::string lv;
      lv.reserve(v.size());
      for (char c : v) {
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        lv.push_back(c);
      }
      if (lv.size() >= 7) {
        bool hex = true;
        for (char c : lv) {
          if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) { hex = false; break; }
        }
        if (hex) {
          vi.shortHash.clear();
          for (size_t i = 0; i < 7; ++i) vi.shortHash.push_back((wchar_t)(unsigned char)lv[i]);
        }
      }
    }
    if (nl == std::string::npos) break;
    pos = nl + 1;
  }
  return !vi.shortHash.empty();
}

static bool ReadVersionInfoFile(const std::wstring& path, VersionInfo& vi) {
  std::string data;
  DWORD e = 0;
  if (!ReadFileAll(path, 256 * 1024, data, e)) return false;
  return ParseVersionInfoText(data, vi);
}

// Versioned release folder names: <7+ hex short hash>-<release|debug|profile>[-dirty].
static bool IsVersionReleaseName(const std::wstring& name) {
  size_t dash = name.find(L'-');
  if (dash == std::wstring::npos || dash < 7 || dash + 1 >= name.size()) return false;
  for (size_t i = 0; i < dash; ++i) {
    wchar_t c = name[i];
    if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f') ||
          (c >= L'A' && c <= L'F'))) return false;
  }
  std::wstring tail = name.substr(dash + 1);
  if (EndsWithNoCase(tail, L"-dirty")) tail.resize(tail.size() - 6);
  return EqualsNoCase(tail, L"release") || EqualsNoCase(tail, L"debug") ||
         EqualsNoCase(tail, L"profile");
}

struct ReleaseDir {
  std::wstring path;
  std::wstring name;
  VersionInfo version;
};

// Enumerates valid <short>-<config> subfolders of installDir that contain a
// game\BO1Zombies.exe and a parseable game\version.txt, newest build first.
static bool FindVersionedReleases(const std::wstring& installDir, std::vector<ReleaseDir>& out) {
  out.clear();
  std::wstring pat = installDir + L"\\*";
  WIN32_FIND_DATAW fd;
  HANDLE h = FindFirstFileW(pat.c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE) return false;
  do {
    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
    std::wstring name = fd.cFileName;
    if (!IsVersionReleaseName(name)) continue;
    std::wstring dir = JoinPath(installDir, name);
    std::wstring game = JoinPath(dir, L"game");
    if (!IsFilePath(JoinPath(game, L"BO1Zombies.exe"))) continue;
    VersionInfo vi;
    if (!ReadVersionInfoFile(JoinPath(game, L"version.txt"), vi)) continue;
    ReleaseDir rd;
    rd.path = dir;
    rd.name = name;
    rd.version = vi;
    out.push_back(rd);
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  std::sort(out.begin(), out.end(), [](const ReleaseDir& a, const ReleaseDir& b) {
    if (a.version.date != b.version.date) return a.version.date > b.version.date;
    return a.name > b.name;
  });
  return true;
}

// ---------------------------------------------------------------------------
// Minimal JSON parser for the /version manifest
// ---------------------------------------------------------------------------

struct Manifest {
  std::wstring tag;
  std::wstring remoteShort;
  std::wstring archiveName;
  std::wstring archiveUrl;
  std::wstring sha256;
  unsigned long long archiveSize = 0;
  bool hasSize = false;
};

struct JsonCursor {
  const std::string& s;
  size_t p = 0;
  int depth = 0;
  std::wstring err;
  explicit JsonCursor(const std::string& src) : s(src) {}

  bool Fail(const wchar_t* msg) {
    if (err.empty()) err = msg;
    return false;
  }
  void Ws() {
    while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\r' || s[p] == '\n')) ++p;
  }
  bool Expect(wchar_t ch) {
    Ws();
    if (p < s.size() && s[p] == (char)ch) { ++p; return true; }
    return Fail(L"unexpected JSON syntax");
  }
  static int HexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  }
  bool ParseHex4(unsigned& out) {
    if (p + 4 > s.size()) return Fail(L"truncated \\u escape");
    unsigned v = 0;
    for (int i = 0; i < 4; ++i) {
      int h = HexVal(s[p++]);
      if (h < 0) return Fail(L"bad \\u escape");
      v = (v << 4) | (unsigned)h;
    }
    out = v;
    return true;
  }
  static void AppendUtf8(std::string& out, unsigned cp) {
    if (cp < 0x80) {
      out.push_back((char)cp);
    } else if (cp < 0x800) {
      out.push_back((char)(0xC0 | (cp >> 6)));
      out.push_back((char)(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
      out.push_back((char)(0xE0 | (cp >> 12)));
      out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back((char)(0x80 | (cp & 0x3F)));
    } else {
      out.push_back((char)(0xF0 | (cp >> 18)));
      out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
      out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back((char)(0x80 | (cp & 0x3F)));
    }
  }
  bool ParseStringRaw(std::string& out) {
    Ws();
    if (p >= s.size() || s[p] != '"') return Fail(L"expected JSON string");
    ++p;
    while (p < s.size()) {
      unsigned char c = (unsigned char)s[p++];
      if (c == '"') return true;
      if (c < 0x20) return Fail(L"control character in JSON string");
      if (c != '\\') { out.push_back((char)c); continue; }
      if (p >= s.size()) return Fail(L"truncated JSON escape");
      char e = s[p++];
      switch (e) {
        case '"': out.push_back('"'); break;
        case '\\': out.push_back('\\'); break;
        case '/': out.push_back('/'); break;
        case 'b': out.push_back('\b'); break;
        case 'f': out.push_back('\f'); break;
        case 'n': out.push_back('\n'); break;
        case 'r': out.push_back('\r'); break;
        case 't': out.push_back('\t'); break;
        case 'u': {
          unsigned v = 0;
          if (!ParseHex4(v)) return false;
          unsigned cp = v;
          if (v >= 0xD800 && v <= 0xDBFF) {
            if (p + 2 > s.size() || s[p] != '\\' || s[p + 1] != 'u') return Fail(L"missing low surrogate");
            p += 2;
            unsigned lo = 0;
            if (!ParseHex4(lo)) return false;
            if (lo < 0xDC00 || lo > 0xDFFF) return Fail(L"invalid low surrogate");
            cp = 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00);
          } else if (v >= 0xDC00 && v <= 0xDFFF) {
            return Fail(L"unexpected low surrogate");
          }
          if (cp == 0) return Fail(L"NUL in JSON string");
          AppendUtf8(out, cp);
          break;
        }
        default: return Fail(L"invalid JSON escape");
      }
    }
    return Fail(L"unterminated JSON string");
  }
  bool ParseString(std::wstring& out) {
    std::string raw;
    if (!ParseStringRaw(raw)) return false;
    if (!U82W(raw, out)) return Fail(L"invalid UTF-8 in JSON string");
    return true;
  }
  bool ParseNumberRaw(std::string& raw) {
    Ws();
    size_t start = p;
    if (p < s.size() && s[p] == '-') ++p;
    if (p >= s.size()) return Fail(L"expected JSON number");
    if (s[p] == '0') {
      ++p;
      if (p < s.size() && s[p] >= '0' && s[p] <= '9') return Fail(L"leading zero in JSON number");
    } else if (s[p] >= '1' && s[p] <= '9') {
      do { ++p; } while (p < s.size() && s[p] >= '0' && s[p] <= '9');
    } else {
      return Fail(L"expected JSON number");
    }
    if (p < s.size() && s[p] == '.') {
      ++p;
      if (p >= s.size() || s[p] < '0' || s[p] > '9') return Fail(L"bad JSON number");
      while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p;
    }
    if (p < s.size() && (s[p] == 'e' || s[p] == 'E')) {
      ++p;
      if (p < s.size() && (s[p] == '+' || s[p] == '-')) ++p;
      if (p >= s.size() || s[p] < '0' || s[p] > '9') return Fail(L"bad JSON number");
      while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p;
    }
    raw = s.substr(start, p - start);
    return true;
  }
  bool ParseUInt64(unsigned long long& out) {
    std::string raw;
    if (!ParseNumberRaw(raw)) return false;
    if (raw.empty() || raw[0] == '-' || raw.find_first_of(".eE") != std::string::npos) {
      return Fail(L"expected non-negative integer");
    }
    unsigned long long v = 0;
    for (char c : raw) {
      unsigned d = (unsigned)(c - '0');
      if (v > (0xFFFFFFFFFFFFFFFFull - d) / 10) return Fail(L"JSON number overflow");
      v = v * 10 + d;
    }
    out = v;
    return true;
  }
  bool SkipValue() {
    Ws();
    if (p >= s.size()) return Fail(L"unexpected end of JSON");
    char c = s[p];
    if (c == '{') {
      if (++depth > 64) return Fail(L"JSON nesting too deep");
      ++p;
      Ws();
      if (p < s.size() && s[p] == '}') { ++p; --depth; return true; }
      for (;;) {
        std::string k;
        if (!ParseStringRaw(k)) return false;
        if (!Expect(':')) return false;
        if (!SkipValue()) return false;
        Ws();
        if (p >= s.size()) return Fail(L"unexpected end of JSON");
        if (s[p] == ',') {
          ++p;
          Ws();
          if (p < s.size() && s[p] == '}') return Fail(L"trailing comma in JSON object");
          continue;
        }
        if (s[p] == '}') { ++p; --depth; return true; }
        return Fail(L"expected , or } in JSON object");
      }
    }
    if (c == '[') {
      if (++depth > 64) return Fail(L"JSON nesting too deep");
      ++p;
      Ws();
      if (p < s.size() && s[p] == ']') { ++p; --depth; return true; }
      for (;;) {
        if (!SkipValue()) return false;
        Ws();
        if (p >= s.size()) return Fail(L"unexpected end of JSON");
        if (s[p] == ',') {
          ++p;
          Ws();
          if (p < s.size() && s[p] == ']') return Fail(L"trailing comma in JSON array");
          continue;
        }
        if (s[p] == ']') { ++p; --depth; return true; }
        return Fail(L"expected , or ] in JSON array");
      }
    }
    if (c == '"') {
      std::string dummy;
      return ParseStringRaw(dummy);
    }
    if (c == 't') {
      if (s.compare(p, 4, "true") == 0) { p += 4; return true; }
      return Fail(L"bad JSON token");
    }
    if (c == 'f') {
      if (s.compare(p, 5, "false") == 0) { p += 5; return true; }
      return Fail(L"bad JSON token");
    }
    if (c == 'n') {
      if (s.compare(p, 4, "null") == 0) { p += 4; return true; }
      return Fail(L"bad JSON token");
    }
    std::string raw;
    return ParseNumberRaw(raw);
  }
};

static bool ParseManifest(const std::string& body, Manifest& m, std::wstring& err) {
  m = Manifest();
  JsonCursor c(body);
  c.Ws();
  if (c.p >= body.size() || body[c.p] != '{') {
    err = L"top-level JSON value is not an object";
    return false;
  }
  ++c.p;
  bool schemaSeen = false;
  unsigned long long schemaVal = 0;
  bool tagSeen = false;
  bool commitSeen = false;
  std::wstring commitVal;
  bool archiveSeen = false;
  bool hasName = false, hasSha = false, hasUrl = false;
  bool closed = false;

  auto parseArchive = [&]() -> bool {
    c.Ws();
    if (c.p >= body.size() || body[c.p] != '{') return c.Fail(L"archive is not an object");
    ++c.p;
    if (++c.depth > 64) return c.Fail(L"JSON nesting too deep");
    c.Ws();
    if (c.p < body.size() && body[c.p] == '}') { ++c.p; --c.depth; return true; }
    for (;;) {
      std::string key;
      if (!c.ParseStringRaw(key)) return false;
      if (!c.Expect(':')) return false;
      if (key == "name") {
        if (!c.ParseString(m.archiveName)) return false;
        hasName = true;
      } else if (key == "size") {
        if (!c.ParseUInt64(m.archiveSize)) return false;
        m.hasSize = true;
      } else if (key == "sha256") {
        if (!c.ParseString(m.sha256)) return false;
        hasSha = true;
      } else if (key == "url") {
        if (!c.ParseString(m.archiveUrl)) return false;
        hasUrl = true;
      } else if (!c.SkipValue()) {
        return false;
      }
      c.Ws();
      if (c.p >= body.size()) return c.Fail(L"unexpected end of JSON");
      if (body[c.p] == ',') {
        ++c.p;
        c.Ws();
        if (c.p < body.size() && body[c.p] == '}') return c.Fail(L"trailing comma in JSON object");
        continue;
      }
      if (body[c.p] == '}') { ++c.p; --c.depth; return true; }
      return c.Fail(L"expected , or } in JSON object");
    }
  };

  c.Ws();
  if (c.p < body.size() && body[c.p] == '}') { ++c.p; closed = true; }
  while (!closed) {
    std::string key;
    if (!c.ParseStringRaw(key)) { err = c.err; return false; }
    if (!c.Expect(':')) { err = c.err; return false; }
    if (key == "schema") {
      if (!c.ParseUInt64(schemaVal)) { err = c.err; return false; }
      schemaSeen = true;
    } else if (key == "tag") {
      if (!c.ParseString(m.tag)) { err = c.err; return false; }
      tagSeen = true;
    } else if (key == "commit") {
      c.Ws();
      if (c.p < body.size() && body[c.p] == 'n') {
        if (!c.SkipValue()) { err = c.err; return false; }
        commitVal.clear();
        commitSeen = false;
      } else {
        if (!c.ParseString(commitVal)) { err = c.err; return false; }
        commitSeen = true;
      }
    } else if (key == "published_at") {
      c.Ws();
      if (c.p < body.size() && body[c.p] == 'n') {
        if (!c.SkipValue()) { err = c.err; return false; }
      } else {
        std::wstring dummy;
        if (!c.ParseString(dummy)) { err = c.err; return false; }
      }
    } else if (key == "archive") {
      if (!parseArchive()) { err = c.err; return false; }
      archiveSeen = true;
    } else if (!c.SkipValue()) {
      err = c.err;
      return false;
    }
    c.Ws();
    if (c.p >= body.size()) { err = L"unexpected end of JSON"; return false; }
    if (body[c.p] == ',') {
      ++c.p;
      c.Ws();
      if (c.p < body.size() && body[c.p] == '}') { err = L"trailing comma in JSON object"; return false; }
      continue;
    }
    if (body[c.p] == '}') { ++c.p; closed = true; break; }
    err = L"expected , or } in JSON object";
    return false;
  }
  c.Ws();
  if (c.p != body.size()) { err = L"trailing data after JSON object"; return false; }

  if (!schemaSeen || schemaVal != 1) {
    err = L"unsupported or missing schema (expected 1)";
    return false;
  }
  if (!tagSeen || TrimWide(m.tag).empty()) {
    err = L"missing tag";
    return false;
  }
  if (!archiveSeen) {
    err = L"missing archive object";
    return false;
  }
  if (!hasName || m.archiveName.empty()) {
    err = L"missing archive.name";
    return false;
  }
  if (!m.hasSize) {
    err = L"missing archive.size";
    return false;
  }
  if (!hasSha) {
    err = L"missing archive.sha256";
    return false;
  }
  if (!hasUrl || m.archiveUrl.empty()) {
    err = L"missing archive.url";
    return false;
  }
  if (!m.sha256.empty()) {
    if (m.sha256.size() != 64) {
      err = L"archive.sha256 must be 64 hex characters";
      return false;
    }
    for (wchar_t ch : m.sha256) {
      bool hex = (ch >= L'0' && ch <= L'9') || (ch >= L'a' && ch <= L'f') || (ch >= L'A' && ch <= L'F');
      if (!hex) {
        err = L"archive.sha256 is not hexadecimal";
        return false;
      }
    }
  }
  std::wstring commit = commitSeen ? TrimWide(commitVal) : std::wstring();
  if (commit.empty()) {
    std::wstring t = TrimWide(m.tag);
    if (EndsWithNoCase(t, L"-release")) t.resize(t.size() - 8);
    commit = TrimWide(t);
  }
  commit = LowerAscii(commit);
  if (commit.empty()) {
    err = L"manifest has no commit and tag has no usable hash";
    return false;
  }
  m.remoteShort = commit.substr(0, commit.size() < 7 ? commit.size() : 7);
  return true;
}

// ---------------------------------------------------------------------------
// URLs
// ---------------------------------------------------------------------------

struct ParsedUrl {
  bool isHttps = false;
  std::wstring scheme;
  std::wstring host;
  unsigned short port = 0;
  std::wstring target;
};

static bool ParsePort(const std::wstring& s, unsigned short& port) {
  if (s.empty() || s.size() > 5) return false;
  unsigned long v = 0;
  for (wchar_t c : s) {
    if (c < L'0' || c > L'9') return false;
    v = v * 10 + (unsigned long)(c - L'0');
    if (v > 65535) return false;
  }
  if (v == 0) return false;
  port = (unsigned short)v;
  return true;
}

static bool ParseUrl(const std::wstring& url, ParsedUrl& out, std::wstring& err) {
  out = ParsedUrl();
  if (url.empty()) { err = L"empty URL"; return false; }
  for (wchar_t c : url) {
    if ((unsigned)c <= 0x20 || (unsigned)c >= 0x7F || c == L'\\') {
      err = L"URL contains invalid characters";
      return false;
    }
  }
  size_t sep = url.find(L"://");
  if (sep == std::wstring::npos) { err = L"URL has no scheme"; return false; }
  std::wstring scheme = LowerAscii(url.substr(0, sep));
  if (scheme != L"http" && scheme != L"https") {
    err = L"unsupported URL scheme (only https is allowed; http only with --version-url)";
    return false;
  }
  bool https = (scheme == L"https");
  size_t authStart = sep + 3;
  if (authStart >= url.size()) { err = L"URL has no host"; return false; }
  size_t authEnd = url.find_first_of(L"/?#", authStart);
  if (authEnd == std::wstring::npos) authEnd = url.size();
  std::wstring auth = url.substr(authStart, authEnd - authStart);
  if (auth.empty()) { err = L"URL has no host"; return false; }
  if (auth.find(L'@') != std::wstring::npos) { err = L"userinfo in URL is not supported"; return false; }
  std::wstring host;
  unsigned short port = https ? 443 : 80;
  if (auth[0] == L'[') {
    size_t rb = auth.find(L']');
    if (rb == std::wstring::npos || rb == 1) { err = L"bad IPv6 host in URL"; return false; }
    host = auth.substr(1, rb - 1);
    if (rb + 1 < auth.size()) {
      if (auth[rb + 1] != L':' || !ParsePort(auth.substr(rb + 2), port)) {
        err = L"bad port in URL";
        return false;
      }
    }
  } else {
    size_t colon = auth.rfind(L':');
    if (colon != std::wstring::npos) {
      if (auth.find(L':') != colon) { err = L"bad host in URL"; return false; }
      host = auth.substr(0, colon);
      if (!ParsePort(auth.substr(colon + 1), port)) { err = L"bad port in URL"; return false; }
    } else {
      host = auth;
    }
  }
  if (host.empty()) { err = L"URL has no host"; return false; }
  for (wchar_t c : host) {
    if ((unsigned)c <= 0x20 || (unsigned)c >= 0x7F || c == L'/' || c == L'\\' ||
        c == L'?' || c == L'#' || c == L'@' || c == L'[' || c == L']') {
      err = L"bad host in URL";
      return false;
    }
  }
  std::wstring target = url.substr(authEnd);
  size_t frag = target.find(L'#');
  if (frag != std::wstring::npos) target.resize(frag);
  if (target.empty()) target = L"/";
  else if (target[0] == L'?') target = L"/" + target;
  if (target[0] != L'/') { err = L"bad URL path"; return false; }
  out.isHttps = https;
  out.scheme = scheme;
  out.host = host;
  out.port = port;
  out.target = target;
  return true;
}

static bool CheckUrlScheme(const ParsedUrl& u, bool allowHttp, std::wstring& err) {
  if (u.isHttps) return true;
  if (allowHttp) return true;
  err = L"plain http URL is not allowed (https required; http is only allowed with --version-url)";
  return false;
}

static bool HasUrlScheme(const std::wstring& ref) {
  size_t colon = ref.find(L':');
  if (colon == std::wstring::npos || colon == 0) return false;
  size_t slash = ref.find_first_of(L"/?#");
  if (slash != std::wstring::npos && slash < colon) return false;
  wchar_t c0 = ref[0];
  if (!((c0 >= L'A' && c0 <= L'Z') || (c0 >= L'a' && c0 <= L'z'))) return false;
  for (size_t i = 1; i < colon; ++i) {
    wchar_t c = ref[i];
    bool ok = (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') ||
              (c >= L'0' && c <= L'9') || c == L'+' || c == L'-' || c == L'.';
    if (!ok) return false;
  }
  return true;
}

static bool ResolveUrl(const std::wstring& base, const std::wstring& ref, std::wstring& out, std::wstring& err) {
  if (ref.empty()) { err = L"empty relative URL"; return false; }
  if (StartsWithNoCase(ref, L"http://") || StartsWithNoCase(ref, L"https://")) {
    out = ref;
    return true;
  }
  if (HasUrlScheme(ref)) {
    err = L"unsupported URL scheme in " + ref;
    return false;
  }
  size_t sep = base.find(L"://");
  if (sep == std::wstring::npos) { err = L"invalid base URL"; return false; }
  size_t authStart = sep + 3;
  size_t authEnd = base.find_first_of(L"/?#", authStart);
  if (authEnd == std::wstring::npos) authEnd = base.size();
  std::wstring prefix = base.substr(0, authEnd);
  if (ref.size() >= 2 && ref[0] == L'/' && ref[1] == L'/') {
    out = base.substr(0, sep + 1) + ref;
    return true;
  }
  if (ref[0] == L'#') { err = L"fragment-only URL is not supported"; return false; }
  if (ref[0] == L'?') {
    std::wstring path = base.substr(authEnd);
    size_t q = path.find_first_of(L"?#");
    if (q != std::wstring::npos) path.resize(q);
    if (path.empty()) path = L"/";
    out = prefix + path + ref;
    return true;
  }
  std::wstring merged;
  if (ref[0] == L'/') {
    merged = ref;
  } else {
    std::wstring basePath = base.substr(authEnd);
    size_t q = basePath.find_first_of(L"?#");
    if (q != std::wstring::npos) basePath.resize(q);
    if (basePath.empty()) basePath = L"/";
    size_t slash = basePath.rfind(L'/');
    std::wstring dir = (slash == std::wstring::npos) ? std::wstring(L"/") : basePath.substr(0, slash + 1);
    merged = dir + ref;
  }
  size_t suff = merged.find_first_of(L"?#");
  std::wstring path = merged.substr(0, suff);
  std::wstring suffix = (suff == std::wstring::npos) ? std::wstring() : merged.substr(suff);
  std::wstring norm;
  size_t i = 0;
  while (i < path.size()) {
    while (i < path.size() && path[i] == L'/') ++i;
    size_t j = i;
    while (j < path.size() && path[j] != L'/') ++j;
    if (j > i) {
      std::wstring seg = path.substr(i, j - i);
      if (seg == L".") {
      } else if (seg == L"..") {
        if (!norm.empty()) {
          size_t p = norm.rfind(L'/');
          if (p == std::wstring::npos || p == 0) norm.clear();
          else norm.resize(p);
        }
      } else {
        norm += L"/";
        norm += seg;
      }
    }
    i = j;
  }
  if (norm.empty()) norm = L"/";
  out = prefix + norm + suffix;
  return true;
}

// ---------------------------------------------------------------------------
// WinHTTP
// ---------------------------------------------------------------------------

struct HttpSession {
  HINTERNET h = nullptr;
  ~HttpSession() { if (h) WinHttpCloseHandle(h); }
};

static bool OpenHttpSession(HttpSession& s, std::wstring& err) {
  s.h = WinHttpOpen(kUpdateTag, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!s.h) {
    s.h = WinHttpOpen(kUpdateTag, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  }
  if (!s.h) {
    err = L"WinHttpOpen failed: " + WinErr(GetLastError());
    return false;
  }
  return true;
}

static void CloseHttpPair(HINTERNET& req, HINTERNET& conn) {
  if (req) { WinHttpCloseHandle(req); req = nullptr; }
  if (conn) { WinHttpCloseHandle(conn); conn = nullptr; }
}

// Follows up to 5 redirects itself and returns an open 200 response.
static bool HttpGetFinal(HINTERNET session, const std::wstring& url, bool allowHttp,
                         bool metaTimeouts, HINTERNET& outReq, HINTERNET& outConn,
                         std::wstring& err) {
  std::wstring cur = url;
  for (int redirect = 0; redirect <= 5; ++redirect) {
    ParsedUrl pu;
    if (!ParseUrl(cur, pu, err)) return false;
    if (!CheckUrlScheme(pu, allowHttp, err)) return false;
    int tResolve = metaTimeouts ? 3000 : 10000;
    int tConnect = metaTimeouts ? 3000 : 10000;
    int tSend = metaTimeouts ? 3000 : 30000;
    int tReceive = metaTimeouts ? 3000 : 600000;
    if (!WinHttpSetTimeouts(session, tResolve, tConnect, tSend, tReceive)) {
      DWORD e = GetLastError();
      err = L"WinHttpSetTimeouts failed: " + WinErr(e);
      return false;
    }
    HINTERNET conn = WinHttpConnect(session, pu.host.c_str(), pu.port, 0);
    if (!conn) {
      err = L"WinHTTP connect to " + pu.host + L" failed: " + WinErr(GetLastError());
      return false;
    }
    DWORD flags = WINHTTP_FLAG_REFRESH | (pu.isHttps ? WINHTTP_FLAG_SECURE : 0);
    HINTERNET req = WinHttpOpenRequest(conn, L"GET", pu.target.c_str(), nullptr,
                                       WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!req) {
      DWORD e = GetLastError();
      WinHttpCloseHandle(conn);
      err = L"WinHttpOpenRequest failed: " + WinErr(e);
      return false;
    }
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy))) {
      DWORD e = GetLastError();
      CloseHttpPair(req, conn);
      err = L"WinHttpSetOption redirect policy failed: " + WinErr(e);
      return false;
    }
    if (!WinHttpSetTimeouts(req, tResolve, tConnect, tSend, tReceive)) {
      DWORD e = GetLastError();
      CloseHttpPair(req, conn);
      err = L"WinHttpSetTimeouts failed: " + WinErr(e);
      return false;
    }
    if (!WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
      DWORD e = GetLastError();
      CloseHttpPair(req, conn);
      err = L"HTTP request to " + cur + L" failed: " + WinErr(e);
      return false;
    }
    if (!WinHttpReceiveResponse(req, nullptr)) {
      DWORD e = GetLastError();
      CloseHttpPair(req, conn);
      err = L"HTTP response from " + cur + L" failed: " + WinErr(e);
      return false;
    }
    DWORD status = 0, statusSize = sizeof(status);
    if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,
                             WINHTTP_NO_HEADER_INDEX)) {
      DWORD e = GetLastError();
      CloseHttpPair(req, conn);
      err = L"HTTP status query failed: " + WinErr(e);
      return false;
    }
    if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
      DWORD locBytes = 0;
      WinHttpQueryHeaders(req, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                          WINHTTP_NO_OUTPUT_BUFFER, &locBytes, WINHTTP_NO_HEADER_INDEX);
      if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || locBytes < sizeof(wchar_t)) {
        CloseHttpPair(req, conn);
        err = L"HTTP redirect without Location header";
        return false;
      }
      std::wstring loc(locBytes / sizeof(wchar_t) + 2, L'\0');
      DWORD gotBytes = (DWORD)(loc.size() * sizeof(wchar_t));
      if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                               &loc[0], &gotBytes, WINHTTP_NO_HEADER_INDEX)) {
        DWORD e = GetLastError();
        CloseHttpPair(req, conn);
        err = L"HTTP Location query failed: " + WinErr(e);
        return false;
      }
      loc.resize(wcslen(loc.c_str()));
      CloseHttpPair(req, conn);
      if (redirect == 5) {
        err = L"too many HTTP redirects";
        return false;
      }
      std::wstring next;
      if (!ResolveUrl(cur, loc, next, err)) {
        err = L"bad HTTP redirect Location: " + err;
        return false;
      }
      cur = next;
      continue;
    }
    if (status != 200) {
      CloseHttpPair(req, conn);
      err = L"HTTP status " + std::to_wstring((unsigned long)status) + L" from " + cur;
      return false;
    }
    outReq = req;
    outConn = conn;
    return true;
  }
  err = L"too many HTTP redirects";
  return false;
}

static bool HttpGetString(HINTERNET session, const std::wstring& url, bool allowHttp,
                          std::string& body, std::wstring& err) {
  body.clear();
  HINTERNET req = nullptr, conn = nullptr;
  if (!HttpGetFinal(session, url, allowHttp, true, req, conn, err)) return false;
  bool ok = true;
  char buf[16384];
  for (;;) {
    DWORD got = 0;
    if (!WinHttpReadData(req, buf, sizeof(buf), &got)) {
      err = L"HTTP read failed: " + WinErr(GetLastError());
      ok = false;
      break;
    }
    if (got == 0) break;
    if (body.size() + got > (1u << 20)) {
      err = L"manifest response is too large";
      ok = false;
      break;
    }
    body.append(buf, got);
  }
  CloseHttpPair(req, conn);
  return ok;
}

static bool HttpDownloadFile(HINTERNET session, const std::wstring& url, bool allowHttp,
                             const std::wstring& destPath, unsigned long long expectedTotal,
                             unsigned long long& received, std::wstring& err) {
  received = 0;
  HINTERNET req = nullptr, conn = nullptr;
  if (!HttpGetFinal(session, url, allowHttp, false, req, conn, err)) return false;
  HANDLE h = CreateFileW(destPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) {
    DWORD e = GetLastError();
    CloseHttpPair(req, conn);
    err = L"cannot create " + destPath + L": " + WinErr(e);
    return false;
  }
  bool ok = true;
  std::vector<unsigned char> buf(65536);
  for (;;) {
    DWORD got = 0;
    if (!WinHttpReadData(req, buf.data(), (DWORD)buf.size(), &got)) {
      err = L"download read failed: " + WinErr(GetLastError());
      ok = false;
      break;
    }
    if (got == 0) break;
    received += got;
    UiProgressBytes(received, expectedTotal);
    size_t off = 0;
    while (off < got) {
      DWORD wrote = 0;
      DWORD chunk = (DWORD)(got - off);
      if (!WriteFile(h, buf.data() + off, chunk, &wrote, nullptr) || wrote == 0) {
        DWORD e = GetLastError();
        err = L"cannot write " + destPath + L": " + WinErr(e);
        ok = false;
        break;
      }
      off += wrote;
    }
    if (!ok) break;
  }
  if (!CloseHandle(h) && ok) {
    err = L"cannot close " + destPath + L": " + WinErr(GetLastError());
    ok = false;
  }
  CloseHttpPair(req, conn);
  return ok;
}

// ---------------------------------------------------------------------------
// SHA-256 (BCrypt)
// ---------------------------------------------------------------------------

static bool Sha256File(const std::wstring& path, std::string& hexLower, std::wstring& err) {
  hexLower.clear();
  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_HASH_HANDLE hash = nullptr;
  HANDLE file = INVALID_HANDLE_VALUE;
  std::vector<unsigned char> obj;
  bool ok = false;

  NTSTATUS st = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
  if (st < 0) {
    err = L"BCryptOpenAlgorithmProvider(SHA-256) failed";
    return false;
  }
  DWORD objLen = 0, cb = 0;
  st = BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&objLen, sizeof(objLen), &cb, 0);
  if (st < 0) {
    err = L"BCryptGetProperty failed";
    goto done;
  }
  obj.resize(objLen);
  st = BCryptCreateHash(alg, &hash, obj.empty() ? nullptr : obj.data(), objLen, nullptr, 0, 0);
  if (st < 0) {
    err = L"BCryptCreateHash failed";
    goto done;
  }
  file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                     FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    err = L"cannot open download for hashing: " + WinErr(GetLastError());
    goto done;
  }
  {
    LARGE_INTEGER totalSize;
    totalSize.QuadPart = 0;
    GetFileSizeEx(file, &totalSize);
    unsigned long long processed = 0;
    unsigned char buf[65536];
    for (;;) {
      DWORD got = 0;
      if (!ReadFile(file, buf, sizeof(buf), &got, nullptr)) {
        err = L"cannot read download for hashing: " + WinErr(GetLastError());
        goto done;
      }
      if (got == 0) break;
      processed += got;
      UiProgressBytes(processed, (unsigned long long)totalSize.QuadPart);
      st = BCryptHashData(hash, buf, got, 0);
      if (st < 0) {
        err = L"BCryptHashData failed";
        goto done;
      }
    }
  }
  {
    unsigned char digest[32];
    st = BCryptFinishHash(hash, digest, sizeof(digest), 0);
    if (st < 0) {
      err = L"BCryptFinishHash failed";
      goto done;
    }
    static const char hex[] = "0123456789abcdef";
    hexLower.resize(64);
    for (size_t i = 0; i < 32; ++i) {
      hexLower[2 * i] = hex[digest[i] >> 4];
      hexLower[2 * i + 1] = hex[digest[i] & 0xF];
    }
  }
  ok = true;

done:
  if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
  if (hash) BCryptDestroyHash(hash);
  if (alg) BCryptCloseAlgorithmProvider(alg, 0);
  return ok;
}

// ---------------------------------------------------------------------------
// 7z extraction (7-Zip C decoder)
// ---------------------------------------------------------------------------

static std::wstring SzErrText(SRes r) {
  switch (r) {
    case SZ_ERROR_NO_ARCHIVE: return L"not a 7z archive";
    case SZ_ERROR_ARCHIVE: return L"damaged 7z archive header";
    case SZ_ERROR_UNSUPPORTED: return L"unsupported 7z compression or encryption";
    case SZ_ERROR_MEM: return L"out of memory";
    case SZ_ERROR_CRC: return L"archive CRC mismatch";
    case SZ_ERROR_DATA: return L"corrupt compressed data";
    case SZ_ERROR_INPUT_EOF: return L"unexpected end of archive";
    case SZ_ERROR_READ: return L"archive read error";
    case SZ_ERROR_PARAM: return L"bad 7z parameter";
    default: return L"7z error " + std::to_wstring((int)r);
  }
}

static bool IsReservedDeviceName(const std::wstring& comp) {
  std::wstring upper = comp;
  for (wchar_t& c : upper) {
    if (c >= L'a' && c <= L'z') c = (wchar_t)(c - 32);
  }
  std::wstring base = upper;
  size_t dot = base.find(L'.');
  if (dot != std::wstring::npos) base.resize(dot);
  if (base == L"CON" || base == L"PRN" || base == L"AUX" || base == L"NUL" || base == L"CLOCK$") return true;
  if (base.size() == 4 && (base.compare(0, 3, L"COM") == 0 || base.compare(0, 3, L"LPT") == 0)) {
    if (base[3] >= L'1' && base[3] <= L'9') return true;
  }
  return false;
}

// Validates an archive entry name and returns a backslash-separated relative path.
static bool ValidateEntryPath(const std::wstring& name, bool isDir, std::wstring& rel, std::wstring& err) {
  rel.clear();
  if (name.empty()) { err = L"archive entry has an empty name"; return false; }
  size_t end = name.size();
  if (isDir) {
    while (end > 0 && (name[end - 1] == L'/' || name[end - 1] == L'\\')) --end;
  }
  if (end == 0) { err = L"archive entry has an empty name"; return false; }
  if (name[0] == L'/' || name[0] == L'\\') {
    err = L"unsafe archive path (absolute): " + name;
    return false;
  }
  size_t i = 0;
  while (i < end) {
    size_t j = i;
    while (j < end && name[j] != L'/' && name[j] != L'\\') ++j;
    if (j == i) {
      err = L"unsafe archive path (empty component): " + name;
      return false;
    }
    std::wstring comp = name.substr(i, j - i);
    if (comp == L"." || comp == L"..") {
      err = L"unsafe archive path (dot component): " + name;
      return false;
    }
    for (wchar_t c : comp) {
      if ((unsigned)c < 0x20 || (unsigned)c == 0x7F || c == L':' || c == L'<' || c == L'>' ||
          c == L'"' || c == L'|' || c == L'?' || c == L'*') {
        err = L"unsafe archive path (invalid character): " + name;
        return false;
      }
    }
    if (comp.back() == L'.' || comp.back() == L' ') {
      err = L"unsafe archive path (trailing dot or space): " + name;
      return false;
    }
    if (IsReservedDeviceName(comp)) {
      err = L"unsafe archive path (reserved device name): " + name;
      return false;
    }
    if (!rel.empty()) rel += L'\\';
    rel += comp;
    i = j;
    if (i < end) {
      ++i; // skip separator
      if (i == end && !isDir) {
        err = L"unsafe archive path (trailing separator): " + name;
        return false;
      }
    }
  }
  return true;
}

struct ExtractEntry {
  std::wstring rel;
  bool isDir = false;
};

static bool ExtractArchive(const std::wstring& archivePath, const std::wstring& stageDir,
                           std::wstring& err, int& fileCount) {
  fileCount = 0;
  const size_t kInputBufSize = (size_t)1 << 18;
  CFileInStream archiveStream;
  File_Construct(&archiveStream.file);
  CLookToRead2 lookStream;
  memset(&lookStream, 0, sizeof(lookStream));
  CSzArEx db;
  SzArEx_Init(&db);
  Byte* outBuffer = nullptr;
  size_t outBufferSize = 0;
  UInt32 blockIndex = 0xFFFFFFFF;
  bool ok = false;

  WRes wres = InFile_OpenW(&archiveStream.file, archivePath.c_str());
  if (wres != 0) {
    err = L"cannot open archive: " + WinErr((DWORD)wres);
    goto cleanup;
  }
  FileInStream_CreateVTable(&archiveStream);
  archiveStream.wres = 0;
  lookStream.buf = (Byte*)ISzAlloc_Alloc(&g_Alloc, kInputBufSize);
  if (!lookStream.buf) {
    err = L"out of memory";
    goto cleanup;
  }
  lookStream.bufSize = kInputBufSize;
  LookToRead2_CreateVTable(&lookStream, False);
  lookStream.realStream = &archiveStream.vt;
  LookToRead2_INIT(&lookStream);
  CrcGenerateTable();

  {
    SRes res = SzArEx_Open(&db, &lookStream.vt, &g_Alloc, &g_Alloc);
    if (res != SZ_OK) {
      err = L"cannot open 7z archive: " + SzErrText(res);
      goto cleanup;
    }
  }
  if (db.NumFiles == 0) {
    err = L"archive is empty";
    goto cleanup;
  }

  {
    std::vector<ExtractEntry> entries;
    entries.reserve(db.NumFiles);
    for (UInt32 i = 0; i < db.NumFiles; ++i) {
      size_t len = SzArEx_GetFileNameUtf16(&db, i, nullptr);
      if (len == 0 || len > (1u << 16)) {
        err = L"archive entry name is missing or too long";
        goto cleanup;
      }
      std::vector<UInt16> nameBuf(len);
      size_t wrote = SzArEx_GetFileNameUtf16(&db, i, nameBuf.data());
      if (wrote == 0 || nameBuf[len - 1] != 0) {
        err = L"archive entry name is invalid";
        goto cleanup;
      }
      std::wstring name(reinterpret_cast<const wchar_t*>(nameBuf.data()));
      bool isDir = SzArEx_IsDir(&db, i) != 0;
      ExtractEntry entry;
      entry.isDir = isDir;
      if (!ValidateEntryPath(name, isDir, entry.rel, err)) goto cleanup;
      if (SzBitWithVals_Check(&db.Attribs, i)) {
        UInt32 attrib = db.Attribs.Vals[i];
        UInt32 mode = (attrib >> 16) & 0xFFFFu;
        if ((mode & 0xF000u) == 0xA000u) {
          err = L"archive symlink entry is not allowed: " + name;
          goto cleanup;
        }
        if (attrib & FILE_ATTRIBUTE_REPARSE_POINT) {
          err = L"archive reparse-point entry is not allowed: " + name;
          goto cleanup;
        }
      }
      entries.push_back(entry);
    }

    for (UInt32 i = 0; i < db.NumFiles; ++i) {
      const ExtractEntry& entry = entries[i];
      std::wstring full = JoinPath(stageDir, entry.rel);
      if (entry.isDir) {
        if (!EnsureDir(full)) {
          err = L"cannot create directory for archive entry " + entry.rel + L": " + WinErr(GetLastError());
          goto cleanup;
        }
        UiProgress((int)(((unsigned long long)(i + 1) * 100) / db.NumFiles));
        continue;
      }
      size_t slash = full.find_last_of(L'\\');
      if (slash == std::wstring::npos || !EnsureDir(full.substr(0, slash))) {
        err = L"cannot create parent directory for archive entry " + entry.rel;
        goto cleanup;
      }
      size_t offset = 0, outSizeProcessed = 0;
      SRes res = SzArEx_Extract(&db, &lookStream.vt, i, &blockIndex, &outBuffer,
                                &outBufferSize, &offset, &outSizeProcessed, &g_Alloc, &g_Alloc);
      if (res != SZ_OK) {
        err = L"cannot extract " + entry.rel + L": " + SzErrText(res);
        goto cleanup;
      }
      UInt64 expected = SzArEx_GetFileSize(&db, i);
      if ((UInt64)outSizeProcessed != expected) {
        err = L"size mismatch for archive entry " + entry.rel;
        goto cleanup;
      }
      if (offset > outBufferSize || outSizeProcessed > outBufferSize - offset) {
        err = L"invalid extraction buffer range for " + entry.rel;
        goto cleanup;
      }
      if (SzBitWithVals_Check(&db.CRCs, i)) {
        static const Byte empty = 0;
        const Byte* data = outSizeProcessed ? (outBuffer + offset) : &empty;
        UInt32 crc = CrcCalc(data, outSizeProcessed);
        if (crc != db.CRCs.Vals[i]) {
          err = L"CRC mismatch for archive entry " + entry.rel;
          goto cleanup;
        }
      }
      HANDLE h = CreateFileW(full.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
      if (h == INVALID_HANDLE_VALUE) {
        err = L"cannot create extracted file " + entry.rel + L": " + WinErr(GetLastError());
        goto cleanup;
      }
      bool writeOk = true;
      DWORD writeErr = 0;
      size_t written = 0;
      const Byte* src = outSizeProcessed ? (outBuffer + offset) : nullptr;
      while (written < outSizeProcessed) {
        size_t remain = outSizeProcessed - written;
        DWORD chunk = (DWORD)(remain > 0x100000 ? 0x100000 : remain);
        DWORD w = 0;
        if (!WriteFile(h, src + written, chunk, &w, nullptr) || w == 0) {
          writeErr = GetLastError();
          writeOk = false;
          break;
        }
        written += w;
      }
      if (!CloseHandle(h) && writeOk) {
        writeErr = GetLastError();
        writeOk = false;
      }
      if (!writeOk) {
        err = L"cannot write extracted file " + entry.rel + L": " + WinErr(writeErr);
        goto cleanup;
      }
      ++fileCount;
      UiProgress((int)(((unsigned long long)(i + 1) * 100) / db.NumFiles));
    }
  }
  ok = true;

cleanup:
  if (lookStream.buf) ISzAlloc_Free(&g_Alloc, lookStream.buf);
  ISzAlloc_Free(&g_Alloc, outBuffer);
  SzArEx_Free(&db, &g_Alloc);
  if (archiveStream.file.handle != INVALID_HANDLE_VALUE) File_Close(&archiveStream.file);
  return ok;
}

static bool HasRootHtaFiles(const std::wstring& dir) {
  WIN32_FIND_DATAW fd;
  std::wstring pat = dir + L"\\*.hta";
  HANDLE h = FindFirstFileW(pat.c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE) return false;
  bool found = false;
  do {
    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { found = true; break; }
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  return found;
}

static bool ResolveStageRoot(const std::wstring& stageDir, std::wstring& root, std::wstring& err) {
  if (IsDirPath(JoinPath(stageDir, L"game"))) {
    root = stageDir;
    return true;
  }
  std::vector<std::wstring> candidates;
  std::vector<std::wstring> launcherRoots;
  WIN32_FIND_DATAW fd;
  std::wstring pat = stageDir + L"\\*";
  HANDLE h = FindFirstFileW(pat.c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE) {
    err = L"cannot enumerate stage folder: " + WinErr(GetLastError());
    return false;
  }
  do {
    if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
    std::wstring dir = JoinPath(stageDir, fd.cFileName);
    if (IsDirPath(JoinPath(dir, L"game"))) {
      candidates.push_back(dir);
      continue;
    }
    std::vector<ReleaseDir> payloads;
    if (FindVersionedReleases(dir, payloads) && payloads.size() == 1 &&
        (IsDirPath(JoinPath(dir, L"maps")) || HasRootHtaFiles(dir))) {
      launcherRoots.push_back(dir);
    }
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  if (candidates.size() == 1) {
    root = candidates[0];
    return true;
  }
  if (candidates.empty() && launcherRoots.size() == 1) {
    root = launcherRoots[0];
    return true;
  }
  err = L"archive does not contain a single top-level folder with a game directory or versioned release folder";
  return false;
}

// ---------------------------------------------------------------------------
// Install transaction
// ---------------------------------------------------------------------------

struct Action {
  std::wstring label;
  std::wstring target;
  std::wstring newPath;
  std::wstring backup;
  std::wstring source;
  bool isDir = false;
  bool prepared = false;
  bool hadOld = false;
  bool placedNew = false;
};

static bool AddFileAction(std::vector<Action>& actions, const std::wstring& label,
                          const std::wstring& target, const std::wstring& source) {
  Action a;
  a.label = label;
  a.target = target;
  a.newPath = target + L".bo1-update-new";
  a.backup = target + L".bo1-update-old";
  a.source = source;
  a.isDir = false;
  actions.push_back(a);
  return true;
}

static bool AddDirAction(std::vector<Action>& actions, const std::wstring& label,
                         const std::wstring& target, const std::wstring& source) {
  Action a;
  a.label = label;
  a.target = target;
  a.newPath = target + L".bo1-update-new";
  a.backup = target + L".bo1-update-old";
  a.source = source;
  a.isDir = true;
  actions.push_back(a);
  return true;
}

static void CleanupPrepared(const std::vector<Action>& actions, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (actions[i].prepared) RemovePath(actions[i].newPath);
  }
}

static bool PrepareAction(Action& a, std::wstring& err) {
  size_t slash = a.target.find_last_of(L'\\');
  if (slash == std::wstring::npos || !IsDirPath(a.target.substr(0, slash))) {
    err = L"target parent directory does not exist: " + a.target;
    return false;
  }
  RemovePath(a.newPath);
  RemovePath(a.backup);
  if (a.isDir) {
    if (!CopyTree(a.source, a.newPath, err)) {
      RemovePath(a.newPath);
      return false;
    }
  } else {
    DWORD e = 0;
    if (!CopyFileRetry(a.source, a.newPath, e)) {
      err = L"cannot stage " + a.target + L": " + WinErr(e);
      RemovePath(a.newPath);
      return false;
    }
  }
  a.prepared = true;
  return true;
}

static bool RollbackActions(std::vector<Action>& actions) {
  bool ok = true;
  for (size_t j = actions.size(); j-- > 0;) {
    Action& a = actions[j];
    if (a.placedNew) {
      if (!RemovePath(a.target)) {
        Warn(L"rollback: could not remove new " + a.target);
        ok = false;
      } else {
        a.placedNew = false;
      }
    }
    if (a.hadOld) {
      DWORD me = 0;
      bool restored = MoveRetry(a.backup, a.target, false, me);
      if (!restored && !a.isDir) {
        restored = MoveRetry(a.backup, a.target, true, me);
      }
      if (!restored) {
        Warn(L"rollback: could not restore " + a.target + L": " + WinErr(me));
        ok = false;
      } else {
        a.hadOld = false;
      }
    }
  }
  return ok;
}

static bool ApplyFlatUpdate(const std::wstring& installDir, const std::wstring& gameDir,
                            const std::wstring& stageRoot, const std::wstring& selfPath,
                            std::wstring& err) {
  std::vector<Action> actions;

  // game folder (always replaced)
  std::wstring stagedGame = JoinPath(stageRoot, L"game");
  AddDirAction(actions, L"game", gameDir, stagedGame);

  // maps folder: only when the archive contains one; otherwise existing maps stay
  std::wstring stagedMaps = JoinPath(stageRoot, L"maps");
  DWORD mapsAttr = PathAttrs(stagedMaps);
  if (mapsAttr != INVALID_FILE_ATTRIBUTES) {
    if (!(mapsAttr & FILE_ATTRIBUTE_DIRECTORY)) {
      err = L"staged maps entry is not a directory";
      return false;
    }
    std::wstring mapsTarget = JoinPath(installDir, L"maps");
    if (EqualsNoCase(mapsTarget, gameDir) || PathHasPrefix(mapsTarget, gameDir) || PathHasPrefix(gameDir, mapsTarget)) {
      err = L"game directory conflicts with " + mapsTarget;
      return false;
    }
    AddDirAction(actions, L"maps", mapsTarget, stagedMaps);
  }

  // root *.hta files
  std::vector<std::wstring> htaNames;
  {
    WIN32_FIND_DATAW fd;
    std::wstring pat = stageRoot + L"\\*.hta";
    HANDLE h = FindFirstFileW(pat.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
      do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        htaNames.push_back(fd.cFileName);
      } while (FindNextFileW(h, &fd));
      FindClose(h);
    }
    std::sort(htaNames.begin(), htaNames.end(), [](const std::wstring& a, const std::wstring& b) {
      return CompareStringOrdinal(a.c_str(), (int)a.size(), b.c_str(), (int)b.size(), TRUE) == CSTR_LESS_THAN;
    });
    for (const std::wstring& name : htaNames) {
      AddFileAction(actions, L"hta " + name, JoinPath(installDir, name), JoinPath(stageRoot, name));
    }
  }

  // updater.exe
  std::wstring updaterTarget = JoinPath(installDir, L"updater.exe");
  std::wstring stagedUpdater = JoinPath(stageRoot, L"updater.exe");
  std::wstring updaterNote;
  DWORD suAttr = PathAttrs(stagedUpdater);
  if (suAttr != INVALID_FILE_ATTRIBUTES) {
    if (suAttr & FILE_ATTRIBUTE_DIRECTORY) {
      err = L"staged updater.exe is a directory";
      return false;
    }
    if (EqualsNoCase(updaterTarget, selfPath)) {
      updaterNote = L"updater.exe is the running executable; left unchanged";
    } else {
      AddFileAction(actions, L"updater.exe", updaterTarget, stagedUpdater);
    }
  } else if (!PathExists(updaterTarget)) {
    if (selfPath.empty()) {
      err = L"cannot determine running updater path";
      return false;
    }
    AddFileAction(actions, L"updater.exe", updaterTarget, selfPath);
  } else {
    updaterNote = L"updater.exe not in archive; existing file kept";
  }

  // Phase 1: prepare all new copies next to their targets.
  for (size_t i = 0; i < actions.size(); ++i) {
    Action& a = actions[i];
    if (!PrepareAction(a, err)) {
      CleanupPrepared(actions, actions.size());
      return false;
    }
    UiProgress((int)(((i + 1) * 40) / actions.size()));
  }

  // Phase 2: swap with backups, rolling everything back on any failure.
  for (size_t i = 0; i < actions.size(); ++i) {
    Action& a = actions[i];
    DWORD attrs = PathAttrs(a.target);
    if (attrs != INVALID_FILE_ATTRIBUTES) {
      if (a.isDir && !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        err = L"target exists and is not a directory: " + a.target;
        RollbackActions(actions);
        CleanupPrepared(actions, actions.size());
        return false;
      }
      if (!a.isDir && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        err = L"target exists and is a directory: " + a.target;
        RollbackActions(actions);
        CleanupPrepared(actions, actions.size());
        return false;
      }
      if (attrs & FILE_ATTRIBUTE_READONLY) {
        SetFileAttributesW(a.target.c_str(), attrs & ~(DWORD)FILE_ATTRIBUTE_READONLY);
      }
      DWORD me = 0;
      if (!MoveRetry(a.target, a.backup, false, me)) {
        err = L"cannot move old " + a.target + L" aside: " + WinErr(me);
        RollbackActions(actions);
        CleanupPrepared(actions, actions.size());
        return false;
      }
      a.hadOld = true;
    }
    DWORD pe = 0;
    if (!MoveRetry(a.newPath, a.target, false, pe)) {
      err = L"cannot move new " + a.target + L" into place: " + WinErr(pe);
      RollbackActions(actions);
      CleanupPrepared(actions, actions.size());
      return false;
    }
    a.placedNew = true;
    UiProgress(40 + (int)(((i + 1) * 40) / actions.size()));
  }

  // All swaps succeeded: report replace progress.
  for (const Action& a : actions) {
    Out(L"replace: " + a.label + L" -> " + a.target);
  }
  if (!updaterNote.empty()) Out(L"replace: " + updaterNote);

  // Phase 3: remove backups. A cleanup failure does not undo a good update.
  for (Action& a : actions) {
    if (a.hadOld) {
      if (!RemovePath(a.backup)) {
        Warn(L"could not remove backup " + a.backup);
      }
      a.hadOld = false;
    }
    if (RemovePath(a.newPath)) {
      a.prepared = false;
    }
  }
  return true;
}

// Versioned layout: installDir is the stable launcher folder (bo1zm10\) with
// *.hta and maps\ at its root, and one <short>-<config>\ child containing
// updater.exe and game\. The staged archive has the same layout under one root.
static bool ApplyVersionedUpdate(const std::wstring& installDir,
                                 const std::wstring& currentReleaseDir,
                                 const std::wstring& stageRoot,
                                 const std::wstring& selfPath,
                                 std::wstring& err) {
  std::vector<ReleaseDir> stagedReleases;
  if (!FindVersionedReleases(stageRoot, stagedReleases) || stagedReleases.size() != 1) {
    err = L"archive does not contain a single versioned release folder with game\\BO1Zombies.exe";
    return false;
  }
  const std::wstring newName = stagedReleases[0].name;
  const std::wstring stagedPayload = stagedReleases[0].path;
  const std::wstring newTarget = JoinPath(installDir, newName);
  if (EqualsNoCase(newTarget, currentReleaseDir)) {
    err = L"staged release is the same as the installed release";
    return false;
  }

  std::vector<Action> actions;
  AddDirAction(actions, L"release " + newName, newTarget, stagedPayload);

  std::wstring stagedMaps = JoinPath(stageRoot, L"maps");
  DWORD mapsAttr = PathAttrs(stagedMaps);
  if (mapsAttr != INVALID_FILE_ATTRIBUTES) {
    if (!(mapsAttr & FILE_ATTRIBUTE_DIRECTORY)) {
      err = L"staged maps entry is not a directory";
      return false;
    }
    std::wstring mapsTarget = JoinPath(installDir, L"maps");
    if (EqualsNoCase(mapsTarget, newTarget) || PathHasPrefix(mapsTarget, newTarget) ||
        PathHasPrefix(newTarget, mapsTarget)) {
      err = L"maps directory conflicts with " + newTarget;
      return false;
    }
    AddDirAction(actions, L"maps", mapsTarget, stagedMaps);
  }

  std::vector<std::wstring> htaNames;
  {
    WIN32_FIND_DATAW fd;
    std::wstring pat = stageRoot + L"\\*.hta";
    HANDLE h = FindFirstFileW(pat.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
      do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        htaNames.push_back(fd.cFileName);
      } while (FindNextFileW(h, &fd));
      FindClose(h);
    }
    std::sort(htaNames.begin(), htaNames.end(), [](const std::wstring& a, const std::wstring& b) {
      return CompareStringOrdinal(a.c_str(), (int)a.size(), b.c_str(), (int)b.size(), TRUE) == CSTR_LESS_THAN;
    });
    for (const std::wstring& name : htaNames) {
      AddFileAction(actions, L"hta " + name, JoinPath(installDir, name), JoinPath(stageRoot, name));
    }
  }

  // Phase 1: prepare all new copies next to their targets.
  for (size_t i = 0; i < actions.size(); ++i) {
    Action& a = actions[i];
    if (!PrepareAction(a, err)) {
      CleanupPrepared(actions, actions.size());
      return false;
    }
    UiProgress((int)(((i + 1) * 40) / actions.size()));
  }

  // Phase 2: swap with backups, rolling everything back on any failure.
  for (size_t i = 0; i < actions.size(); ++i) {
    Action& a = actions[i];
    DWORD attrs = PathAttrs(a.target);
    if (attrs != INVALID_FILE_ATTRIBUTES) {
      if (a.isDir && !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        err = L"target exists and is not a directory: " + a.target;
        RollbackActions(actions);
        CleanupPrepared(actions, actions.size());
        return false;
      }
      if (!a.isDir && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        err = L"target exists and is a directory: " + a.target;
        RollbackActions(actions);
        CleanupPrepared(actions, actions.size());
        return false;
      }
      if (attrs & FILE_ATTRIBUTE_READONLY) {
        SetFileAttributesW(a.target.c_str(), attrs & ~(DWORD)FILE_ATTRIBUTE_READONLY);
      }
      DWORD me = 0;
      if (!MoveRetry(a.target, a.backup, false, me)) {
        err = L"cannot move old " + a.target + L" aside: " + WinErr(me);
        RollbackActions(actions);
        CleanupPrepared(actions, actions.size());
        return false;
      }
      a.hadOld = true;
    }
    DWORD pe = 0;
    if (!MoveRetry(a.newPath, a.target, false, pe)) {
      err = L"cannot move new " + a.target + L" into place: " + WinErr(pe);
      RollbackActions(actions);
      CleanupPrepared(actions, actions.size());
      return false;
    }
    a.placedNew = true;
    UiProgress(40 + (int)(((i + 1) * 40) / actions.size()));
  }

  for (const Action& a : actions) {
    Out(L"replace: " + a.label + L" -> " + a.target);
  }

  // Phase 3: remove backups. Cleanup failure does not undo a good update.
  for (Action& a : actions) {
    if (a.hadOld) {
      if (!RemovePath(a.backup)) Warn(L"could not remove backup " + a.backup);
      a.hadOld = false;
    }
    if (RemovePath(a.newPath)) a.prepared = false;
  }

  // Remove the old release folder. If a game is still running from it, leave
  // it; the HTA selects the newest release by version.txt build date and stale
  // folders are cleaned up on the next update.
  if (!currentReleaseDir.empty() && !EqualsNoCase(currentReleaseDir, newTarget)) {
    if (RemovePath(currentReleaseDir)) {
      Out(L"remove: old release " + currentReleaseDir);
    } else {
      Warn(L"could not remove old release " + currentReleaseDir +
           L" (in use); launcher will select the newest version");
    }
  }
  std::wstring legacyUpdater = JoinPath(installDir, L"updater.exe");
  if (IsFilePath(legacyUpdater) && !EqualsNoCase(legacyUpdater, selfPath)) {
    if (RemovePath(legacyUpdater)) Out(L"remove: legacy updater.exe in launcher folder");
    else Warn(L"could not remove legacy updater.exe " + legacyUpdater);
  }
  return true;
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

// Starts the updated HTA launcher again with mshta.exe (no shell association
// dependency). Used by the --relaunch-hta flag after a successful update or a
// no-op (exit codes 1 and 0); failures to start it are only warnings.
static bool LaunchHta(const std::wstring& htaPath, std::wstring& err) {
  if (!IsFilePath(htaPath)) {
    err = L"HTA file not found: " + htaPath;
    return false;
  }
  std::wstring dir = htaPath;
  size_t slash = dir.find_last_of(L"\\/");
  if (slash == std::wstring::npos) dir.clear();
  else dir.resize(slash);
  std::wstring cmd = L"mshta.exe \"" + htaPath + L"\"";
  std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
  cmdBuf.push_back(L'\0');
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESHOWWINDOW;
  si.wShowWindow = SW_SHOWNORMAL;
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE, 0, nullptr,
                      dir.empty() ? nullptr : dir.c_str(), &si, &pi)) {
    err = WinErr(GetLastError());
    return false;
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}

static void RelaunchHtaAfterRun(const std::wstring& htaPath, int rc) {
  if (htaPath.empty() || (rc != 0 && rc != 1)) return;
  std::wstring err;
  if (LaunchHta(htaPath, err)) {
    Out(L"relaunch: " + htaPath);
  } else {
    Warn(L"could not relaunch launcher " + htaPath + L": " + err);
  }
}

static const wchar_t kUsageLine[] =
    L"usage: updater.exe --install <installDir> [--game <gameDir>] [--version-url <url>] [--gui] [--relaunch-hta <path>]";

static void PrintUsage() {
  HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
  WriteHandleText(h, std::wstring(kUsageLine) + L"\n");
  WriteHandleText(h, L"Run \"updater.exe --help\" for details and examples.\n");
}

static void PrintHelp() {
  HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
  WriteHandleText(h, UpdaterBuildTitle() + L"\n\n");
  static const wchar_t* const kHelpLines[] = {
    L"BO1 Zombies updater: checks the master /version manifest, downloads and",
    L"verifies a release 7z archive, then replaces game\\, maps\\, *.hta and",
    L"updater.exe in the launcher folder with rollback on failure.",
    L"",
    L"usage:",
    L"  updater.exe --install <installDir> [--game <gameDir>] [--version-url <url>] [--gui] [--relaunch-hta <path>]",
    L"  updater.exe --help",
    L"",
    L"options:",
    L"  --install <installDir>   (required) Stable bo1zm10 launcher folder holding",
    L"                           *.hta, maps\\ and one <short>-<config>\\ release",
    L"                           child (or a legacy flat dist folder with game\\).",
    L"                           Must already exist and not be a drive/share root.",
    L"  --game <gameDir>         (optional) Custom game folder to replace instead",
    L"                           of the auto-detected versioned release game\\.",
    L"                           May point outside installDir, but must not be a",
    L"                           drive/share root, installDir, its parent, or",
    L"                           overlap <installDir>\\maps.",
    L"  --version-url <url>      (optional, test override) Manifest URL. Default:",
    L"                           https://master.bo1zm.one.pl/version. With the",
    L"                           default, https is required for the manifest,",
    L"                           redirects and archive. When passed explicitly,",
    L"                           http:// is also allowed for a local/test server.",
    L"  --gui                    Show the small progress window with a read-only",
    L"                           log and per-stage progress bar instead of the",
    L"                           console output (used by the HTA launchers).",
    L"  --relaunch-hta <path>    After exit code 0 or 1, open this .hta launcher",
    L"                           again with mshta.exe. The HTA launchers close",
    L"                           themselves before the updater runs so they do",
    L"                           not keep the stale UI or lock files.",
    L"  --help                   Print this help text and examples to the console,",
    L"                           then exit with code 0.",
    L"",
    L"notes:",
    L"  - Both --flag value and --flag=value are accepted.",
    L"  - Forward and backslashes are accepted in paths; surrounding quotes are",
    L"    stripped and spaces in paths are supported.",
    L"  - Versioned layout: --install is the stable bo1zm10 launcher folder;",
    L"    updates replace the single <short>-<config> subfolder (game +",
    L"    updater.exe) and refresh the root *.hta and maps\\ files.",
    L"  - Run from a different folder than --install (for example",
    L"    Documents\\BO1Zombies) so updater.exe can replace files in --install.",
    L"  - Single-dash flags (-install, -game, -version-url) are not accepted.",
    L"",
    L"exit codes:",
    L"  0  Already up to date, or no usable local game\\version.txt.",
    L"  1  Update downloaded, verified, extracted and applied.",
    L"  2  Usage error, network/manifest/verification failure, or rollback.",
    L"",
    L"examples:",
    L"  1) Standard launcher update (game folder defaults to <installDir>\\game):",
    L"     updater.exe --install \"C:\\Games\\BO1Zombies\"",
    L"  2) Explicit game folder outside the launcher folder:",
    L"     updater.exe --install \"C:\\Games\\BO1Zombies\" --game \"D:\\Games\\Call of Duty Black Ops\"",
    L"  3) Inline = form with a local test manifest (allows http://):",
    L"     updater.exe --install=\"C:\\Games\\BO1Zombies\" --version-url=\"http://127.0.0.1:8080/version\"",
    L"  4) Show this help:",
    L"     updater.exe --help",
    nullptr
  };
  for (int i = 0; kHelpLines[i] != nullptr; ++i) {
    WriteHandleText(h, std::wstring(kHelpLines[i]) + L"\n");
  }
}

static bool StdHandleIsRedirected(DWORD stdId) {
  HANDLE h = GetStdHandle(stdId);
  if (h == NULL || h == INVALID_HANDLE_VALUE) return false;
  return GetFileType(h) != FILE_TYPE_CHAR;
}

// Returns true when no-args was launched like a GUI/double-click (fresh hidden
// console or no console) and the message box should be shown. Returns false
// for starts attached to an existing console (cmd/PowerShell) or any redirected
// stdin/stdout/stderr capture.
static bool IsNoArgsDoubleClick(bool& hideConsole) {
  hideConsole = false;
  if (StdHandleIsRedirected(STD_INPUT_HANDLE) ||
      StdHandleIsRedirected(STD_OUTPUT_HANDLE) ||
      StdHandleIsRedirected(STD_ERROR_HANDLE)) {
    return false;
  }
  HWND consoleWnd = GetConsoleWindow();
  if (consoleWnd == NULL) return true;
  DWORD pids[2] = {0, 0};
  DWORD count = GetConsoleProcessList(pids, 2);
  if (count <= 1) {
    hideConsole = true;
    return true;
  }
  return false;
}

struct TempDirGuard {
  std::wstring path;
  bool active = false;
  ~TempDirGuard() {
    if (active && !path.empty()) RemovePath(path);
  }
};

static bool CreateTempDir(const std::wstring& path, std::wstring& err) {
  if (PathExists(path)) {
    if (!RemovePath(path)) {
      err = L"cannot remove stale temp directory " + path;
      return false;
    }
  }
  if (!CreateDirectoryW(path.c_str(), nullptr)) {
    err = L"cannot create temp directory " + path + L": " + WinErr(GetLastError());
    return false;
  }
  return true;
}

static int RunUpdater(const std::wstring& installDir, const std::wstring& gameDir,
                      const std::wstring& currentReleaseDir, bool versionedLayout,
                      const std::wstring& versionUrl, bool allowHttp) {
  UiStage(L"Checking for updates");
  UiProgress(0);
  std::wstring localShort;
  if (!ReadVersionHashFile(JoinPath(gameDir, L"version.txt"), localShort)) {
    Out(L"check: no valid local version.txt in " + gameDir);
    Out(L"done: no update needed");
    return 0;
  }

  HttpSession session;
  std::wstring err;
  if (!OpenHttpSession(session, err)) {
    Err(err);
    return 2;
  }

  std::string body;
  if (!HttpGetString(session.h, versionUrl, allowHttp, body, err)) {
    Err(L"manifest request failed: " + err);
    return 2;
  }
  Manifest manifest;
  if (!ParseManifest(body, manifest, err)) {
    Err(L"invalid manifest: " + err);
    return 2;
  }
  std::wstring archiveUrl;
  if (!ResolveUrl(versionUrl, manifest.archiveUrl, archiveUrl, err)) {
    Err(L"invalid archive URL in manifest: " + err);
    return 2;
  }
  ParsedUrl archiveParsed;
  if (!ParseUrl(archiveUrl, archiveParsed, err) || !CheckUrlScheme(archiveParsed, allowHttp, err)) {
    Err(L"invalid archive URL in manifest: " + err);
    return 2;
  }

  Out(L"check: local " + localShort + L", remote " + manifest.remoteShort +
      (manifest.tag.empty() ? L"" : L" (" + manifest.tag + L")"));
  if (localShort == manifest.remoteShort) {
    Out(L"done: already up to date");
    return 0;
  }

  wchar_t tempBase[MAX_PATH + 1];
  DWORD tempLen = GetTempPathW(MAX_PATH + 1, tempBase);
  if (tempLen == 0 || tempLen > MAX_PATH) {
    Err(L"cannot resolve %TEMP%: " + WinErr(GetLastError()));
    return 2;
  }
  TempDirGuard tmp;
  tmp.path = JoinPath(std::wstring(tempBase, tempLen),
                      L"bo1-update-" + std::to_wstring((unsigned long)GetCurrentProcessId()));
  if (!CreateTempDir(tmp.path, err)) {
    Err(err);
    return 2;
  }
  tmp.active = true;

  std::wstring archivePath = JoinPath(tmp.path, L"update.7z");
  std::wstring stageDir = JoinPath(tmp.path, L"stage");

  UiStage(L"Downloading update");
  UiProgress(0);
  Out(L"download: " + archiveUrl);
  unsigned long long received = 0;
  if (!HttpDownloadFile(session.h, archiveUrl, allowHttp, archivePath, manifest.archiveSize, received, err)) {
    Err(L"download failed: " + err);
    return 2;
  }
  UiProgress(100);

  UiStage(L"Verifying archive");
  UiProgress(0);
  LARGE_INTEGER fileSize;
  if (!GetPathSize(archivePath, fileSize)) {
    Err(L"cannot read downloaded archive size");
    return 2;
  }
  unsigned long long actualSize = (unsigned long long)fileSize.QuadPart;
  if (manifest.archiveSize > 0) {
    if (actualSize != manifest.archiveSize) {
      Err(L"archive size mismatch: manifest says " + std::to_wstring(manifest.archiveSize) +
          L", downloaded " + std::to_wstring(actualSize));
      return 2;
    }
    Out(L"verify: size " + std::to_wstring(actualSize) + L" ok");
  } else {
    Out(L"verify: size not provided, skipping size check");
  }

  if (!manifest.sha256.empty()) {
    std::string actualHex;
    if (!Sha256File(archivePath, actualHex, err)) {
      Err(L"sha256 failed: " + err);
      return 2;
    }
    std::wstring actualW = HexToWide(actualHex);
    if (!EqualsNoCase(actualW, manifest.sha256)) {
      Err(L"sha256 mismatch: manifest says " + manifest.sha256 + L", downloaded " + actualW);
      return 2;
    }
    Out(L"verify: sha256 " + actualW + L" ok");
  } else {
    Out(L"verify: sha256 not provided, skipping sha256 check");
  }

  UiStage(L"Extracting update");
  UiProgress(0);
  Out(L"extract: expanding " + manifest.archiveName);
  if (!EnsureDir(stageDir)) {
    Err(L"cannot create stage directory " + stageDir + L": " + WinErr(GetLastError()));
    return 2;
  }
  int fileCount = 0;
  if (!ExtractArchive(archivePath, stageDir, err, fileCount)) {
    Err(L"extract failed: " + err);
    return 2;
  }
  std::wstring stageRoot;
  if (!ResolveStageRoot(stageDir, stageRoot, err)) {
    Err(err);
    return 2;
  }
  std::wstring stagedGame;
  if (versionedLayout) {
    std::vector<ReleaseDir> stagedReleases;
    if (!FindVersionedReleases(stageRoot, stagedReleases) || stagedReleases.size() != 1) {
      Err(L"archive does not contain a single versioned release folder with game\\BO1Zombies.exe");
      return 2;
    }
    stagedGame = JoinPath(stagedReleases[0].path, L"game");
  } else {
    stagedGame = JoinPath(stageRoot, L"game");
  }
  if (!IsFilePath(JoinPath(stagedGame, L"BO1Zombies.exe"))) {
    Err(L"staged game\\BO1Zombies.exe is missing from the archive");
    return 2;
  }
  std::wstring stagedShort;
  if (!ReadVersionHashFile(JoinPath(stagedGame, L"version.txt"), stagedShort)) {
    Err(L"staged game\\version.txt is missing or invalid");
    return 2;
  }
  if (stagedShort != manifest.remoteShort) {
    Err(L"staged game version " + stagedShort + L" does not match manifest commit " + manifest.remoteShort);
    return 2;
  }
  Out(L"extract: " + std::to_wstring(fileCount) + L" files, staged version " + stagedShort + L" ok");

  std::wstring selfPath;
  if (!GetModulePath(selfPath)) {
    Err(L"cannot determine running updater path");
    return 2;
  }
  std::wstring selfNorm;
  if (NormalizeLocalPath(selfPath, selfNorm)) selfPath = selfNorm;

  UiStage(L"Installing update");
  UiProgress(0);
  bool applied = versionedLayout
      ? ApplyVersionedUpdate(installDir, currentReleaseDir, stageRoot, selfPath, err)
      : ApplyFlatUpdate(installDir, gameDir, stageRoot, selfPath, err);
  if (!applied) {
    Err(err);
    return 2;
  }

  if (!RemovePath(tmp.path)) {
    Warn(L"could not remove temp directory " + tmp.path);
  } else {
    tmp.active = false;
  }
  Out(L"done: updated to " + manifest.remoteShort + L" (" + manifest.tag + L")");
  return 1;
}

int wmain(int argc, wchar_t** argv) {
  SetUpdaterConsoleTitle();
  if (argc <= 1) {
    PrintUsage();
    bool hideConsole = false;
    if (IsNoArgsDoubleClick(hideConsole)) {
      HWND consoleWnd = GetConsoleWindow();
      if (hideConsole && consoleWnd != NULL) {
        ShowWindow(consoleWnd, SW_HIDE);
      }
      std::wstring text = L"No arguments.\n\n" + std::wstring(kUsageLine) +
                          L"\n\nRun \"updater.exe --help\" for details and examples.";
      std::wstring boxTitle = UpdaterBuildTitle();
      MessageBoxW(nullptr, text.c_str(), boxTitle.c_str(), MB_OK | MB_ICONINFORMATION);
    }
    return 2;
  }

  for (int i = 1; i < argc; ++i) {
    if (std::wstring(argv[i]) == L"--help") {
      PrintHelp();
      return 0;
    }
  }

  std::wstring installArg, gameArg, urlArg, relaunchArg;
  bool haveInstall = false, haveGame = false, haveUrl = false, haveRelaunch = false;
  bool guiMode = false;

  for (int i = 1; i < argc; ++i) {
    std::wstring a = argv[i];
    if (a == L"--gui") {
      guiMode = true;
      continue;
    }
    std::wstring key = a, val;
    bool inlineVal = false;
    if (a.compare(0, 2, L"--") == 0) {
      size_t eq = a.find(L'=');
      if (eq != std::wstring::npos) {
        std::wstring k = a.substr(0, eq);
        if (k == L"--install" || k == L"--game" || k == L"--version-url" || k == L"--relaunch-hta") {
          key = k;
          val = a.substr(eq + 1);
          inlineVal = true;
        }
      }
    }
    if (key != L"--install" && key != L"--game" && key != L"--version-url" && key != L"--relaunch-hta") {
      Err(L"unknown argument: " + a);
      PrintUsage();
      return 2;
    }
    if (!inlineVal) {
      if (i + 1 >= argc) {
        Err(L"missing value for " + key);
        PrintUsage();
        return 2;
      }
      std::wstring next = argv[i + 1];
      if (next.compare(0, 1, L"-") == 0) {
        Err(L"missing value for " + key);
        PrintUsage();
        return 2;
      }
      val = next;
      ++i;
    }
    val = StripOuterQuotes(val);
    if (val.empty()) {
      Err(L"empty value for " + key);
      PrintUsage();
      return 2;
    }
    if (key == L"--install") { installArg = val; haveInstall = true; }
    else if (key == L"--game") { gameArg = val; haveGame = true; }
    else if (key == L"--relaunch-hta") { relaunchArg = val; haveRelaunch = true; }
    else { urlArg = val; haveUrl = true; }
  }

  if (!haveInstall) {
    Err(L"missing --install");
    PrintUsage();
    return 2;
  }

  std::wstring installDir;
  if (!NormalizeLocalPath(installArg, installDir)) {
    Err(L"invalid --install path: " + installArg);
    return 2;
  }
  if (!IsDirPath(installDir)) {
    Err(L"install directory does not exist: " + installDir);
    return 2;
  }
  if (IsFilesystemRoot(installDir)) {
    Err(L"install directory must not be a drive or share root: " + installDir);
    return 2;
  }

  std::wstring gameDir, currentReleaseDir;
  bool versionedLayout = false;
  if (haveGame) {
    if (!NormalizeLocalPath(gameArg, gameDir)) {
      Err(L"invalid --game path: " + gameArg);
      return 2;
    }
  } else {
    std::vector<ReleaseDir> releases;
    if (FindVersionedReleases(installDir, releases) && !releases.empty()) {
      versionedLayout = true;
      currentReleaseDir = releases[0].path;
      gameDir = JoinPath(currentReleaseDir, L"game");
    } else {
      gameDir = JoinPath(installDir, L"game");
    }
  }
  if (IsFilesystemRoot(gameDir)) {
    Err(L"game directory must not be a drive or share root: " + gameDir);
    return 2;
  }
  if (EqualsNoCase(gameDir, installDir) || PathHasPrefix(installDir, gameDir)) {
    Err(L"game directory must not be the install directory or a parent of it: " + gameDir);
    return 2;
  }

  std::wstring versionUrl = haveUrl ? urlArg : std::wstring(kDefaultVersionUrl);
  bool allowHttp = haveUrl;
  {
    ParsedUrl check;
    std::wstring err;
    if (!ParseUrl(versionUrl, check, err) || !CheckUrlScheme(check, allowHttp, err)) {
      Err(L"invalid --version-url: " + err);
      return 2;
    }
  }

  std::wstring relaunchHta;
  if (haveRelaunch) {
    if (!NormalizeLocalPath(relaunchArg, relaunchHta) || !EndsWithNoCase(relaunchHta, L".hta")) {
      Err(L"invalid --relaunch-hta path (expected an .hta file): " + relaunchArg);
      return 2;
    }
  }

  if (guiMode) {
    g_ui = UpdaterUi_Create(UpdaterBuildTitle());
    if (g_ui) {
      UpdaterUi_HideOwnConsole();
      int rc = RunUpdater(installDir, gameDir, currentReleaseDir, versionedLayout, versionUrl, allowHttp);
      RelaunchHtaAfterRun(relaunchHta, rc);
      UpdaterUi_Finish(g_ui, rc);
      UpdaterUi_WaitForClose(g_ui);
      UpdaterUi_Destroy(g_ui);
      g_ui = nullptr;
      return rc;
    }
  }
  int rc = RunUpdater(installDir, gameDir, currentReleaseDir, versionedLayout, versionUrl, allowHttp);
  RelaunchHtaAfterRun(relaunchHta, rc);
  return rc;
}
