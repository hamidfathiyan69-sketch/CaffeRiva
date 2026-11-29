// ===========================================================================
//  Saynaa Studio v2 - Modern Native C++ IDE for the Saynaa Language (Win11)
//  Fresh redesign: shadcn-inspired dark UI, line-number gutter, find bar,
//  hover toolbar, tree context menu, draggable splitters, live console,
//  .syp project packages (zip via embedded miniz), RUN with STOP support.
//  Left: explorer | Right: editor | Bottom: output | Status: Ln/Col/zoom
//  Build: zig c++ -> x86_64-windows-gnu (zero runtime dependencies)
// ===========================================================================
#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <richedit.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include "third_party/miniz/miniz.h"

#ifndef MSFTEDIT_CLASS
#define MSFTEDIT_CLASS L"RICHEDIT50W"
#endif
#ifndef EM_SETBKCOLOR
#define EM_SETBKCOLOR (WM_USER + 260)
#endif

// ---------------------------------------------------------------------------
// Palette v2 (modern dark, shadcn-inspired)
// ---------------------------------------------------------------------------
static const COLORREF ColBg      = RGB(10, 11, 15);
static const COLORREF ColPanel   = RGB(16, 18, 24);
static const COLORREF ColCard    = RGB(20, 22, 29);
static const COLORREF ColHover   = RGB(29, 32, 41);
static const COLORREF ColBorder  = RGB(38, 42, 53);
static const COLORREF ColEditor  = RGB(12, 13, 18);
static const COLORREF ColText    = RGB(230, 233, 240);
static const COLORREF ColMuted   = RGB(138, 145, 165);
static const COLORREF ColSky     = RGB(56, 189, 248);
static const COLORREF ColSkyDim  = RGB(13, 74, 104);
static const COLORREF ColViolet  = RGB(167, 139, 250);
static const COLORREF ColGreen   = RGB(52, 211, 153);
static const COLORREF ColRed     = RGB(248, 113, 113);

// syntax colors
static const COLORREF SynDefault  = RGB(214, 219, 229);
static const COLORREF SynKeyword  = RGB(97, 175, 239);
static const COLORREF SynString   = RGB(206, 145, 120);
static const COLORREF SynComment  = RGB(106, 153, 85);
static const COLORREF SynNumber   = RGB(181, 206, 168);
static const COLORREF SynBuiltin  = RGB(196, 181, 253);

// control ids
#define IDB_RUN      1001
#define IDB_NEW      1002
#define IDB_OPEN     1003
#define IDB_SAVE     1004
#define IDB_SAVEAS   1005
#define IDB_SNIP     1006
#define IDB_FOLDER   1007
#define IDB_FINDNEXT 1008
#define IDB_FINDX    1009
#define IDC_TREE     2001
#define IDC_EDITOR   2002
#define IDC_OUTPUT   2003
#define IDC_STATUS   2004
#define IDC_SIDEHDR  2005
#define IDC_OUTHDR   2006
#define IDC_GUTTER   2007
#define IDC_FINDEDIT 2008
#define IDC_STATE    2009
#define WM_APP_OUTPUT (WM_APP + 1)
#define WM_APP_DONE    (WM_APP + 2)
#define TIMER_HL    1
#define TIMER_GUT   2

static HINSTANCE g_hInst = NULL;
static HWND g_main = NULL, g_header = NULL, g_tree = NULL, g_editor = NULL;
static HWND g_output = NULL, g_status = NULL, g_sidehdr = NULL, g_outhdr = NULL;
static HWND g_gutter = NULL, g_state = NULL;
static HWND g_findBar = NULL, g_findEdit = NULL;
static bool g_findVisible = false;
static HFONT g_fUI = NULL, g_fUIBold = NULL, g_fCode = NULL;
static HFONT g_fConsole = NULL, g_fGutter = NULL, g_fSmall = NULL;
static std::wstring g_curPath;
static std::wstring g_root;
static bool g_dirty = false;
static bool g_running = false;
static HANDLE g_runProc = NULL;
static int g_sideW = 300;
static int g_outH = 190;
static int g_gutW = 58;
static int g_zoom = 100;
static WNDPROC g_editProc = NULL;
static WNDPROC g_findProc = NULL;
static HBRUSH g_brPanel = NULL, g_brEditorBg = NULL, g_brBgCache = NULL;

// ---------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------
static HFONT MkFont(const wchar_t* face, int px, bool bold) {
  return CreateFontW(-px, 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, 0, 0, 0,
                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                     CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}
static HBRUSH MkBrush(COLORREF c) { return CreateSolidBrush(c); }
static void FillRc(HDC dc, const RECT& r, COLORREF c) {
  HBRUSH b = MkBrush(c);
  FillRect(dc, &r, b);
  DeleteObject(b);
}

static std::wstring ExeDir() {
  wchar_t buf[MAX_PATH + 4] = L"";
  GetModuleFileNameW(NULL, buf, MAX_PATH);
  std::wstring p(buf);
  size_t s = p.find_last_of(L"\\/");
  if (s == std::wstring::npos) return L".";
  return p.substr(0, s);
}
static std::wstring BaseName(const std::wstring& p) {
  size_t s = p.find_last_of(L"\\/");
  return s == std::wstring::npos ? p : p.substr(s + 1);
}
static std::wstring DirOf(const std::wstring& p) {
  size_t s = p.find_last_of(L"\\/");
  return s == std::wstring::npos ? L"." : p.substr(0, s);
}
static std::wstring StemOf(const std::wstring& p) {
  std::wstring b = BaseName(p);
  size_t s = b.find_last_of(L".");
  return s == std::wstring::npos ? b : b.substr(0, s);
}
static std::wstring LowerCopy(const std::wstring& s) {
  std::wstring r = s;
  for (size_t i = 0; i < r.size(); i++)
    if (r[i] >= L'A' && r[i] <= L'Z') r[i] = (wchar_t)(r[i] + 32);
  return r;
}

// ---------------------------------------------------------------------------
// UTF conversions
// ---------------------------------------------------------------------------
static std::wstring Utf8ToWide(const std::string& s) {
  if (s.empty()) return L"";
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0);
  std::wstring w(n, 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
  return w;
}
static std::string WideToUtf8(const std::wstring& w) {
  if (w.empty()) return "";
  int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
  std::string s(n, 0);
  WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, NULL, NULL);
  return s;
}

// ---------------------------------------------------------------------------
// file io
// ---------------------------------------------------------------------------
static bool ReadFileUtf8(const std::wstring& path, std::wstring& out) {
  HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
                         OPEN_EXISTING, 0, NULL);
  if (h == INVALID_HANDLE_VALUE) return false;
  std::string data;
  char buf[65536];
  DWORD rd = 0;
  for (;;) {
    if (!ReadFile(h, buf, sizeof(buf), &rd, NULL) || rd == 0) break;
    data.append(buf, rd);
  }
  CloseHandle(h);
  size_t off = (data.size() >= 3 && (unsigned char)data[0] == 0xEF &&
                (unsigned char)data[1] == 0xBB && (unsigned char)data[2] == 0xBF) ? 3 : 0;
  out = Utf8ToWide(data.substr(off));
  return true;
}
static bool WriteFileUtf8(const std::wstring& path, const std::wstring& text) {
  std::wstring flat = text;
  for (size_t i = 0; i < flat.size(); i++)
    if (flat[i] == L'\r') flat[i] = L'\n';
  std::string u8 = WideToUtf8(flat);
  HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
  if (h == INVALID_HANDLE_VALUE) return false;
  DWORD wr = 0;
  BOOL ok = WriteFile(h, u8.data(), (DWORD)u8.size(), &wr, NULL);
  CloseHandle(h);
  return ok != FALSE;
}

// ---------------------------------------------------------------------------
// .syp project package = zip archive -> extract with miniz
// ---------------------------------------------------------------------------
static void EnsureDirW(const std::wstring& dir) {
  if (dir.size() < 2 || dir[1] != L':') return;
  SHCreateDirectoryExW(NULL, dir.c_str(), NULL);
}
static bool NameIsSafe(const char* name) {
  if (!name || !name[0]) return false;
  if (name[0] == '/' || name[0] == '\\') return false;
  if (strstr(name, "..")) return false;
  if (strchr(name, ':')) return false;
  return true;
}
static bool ExtractSyp(const std::wstring& sypPath, const std::wstring& destRoot,
                       std::wstring& outDir) {
  // unique destination
  std::wstring dest = destRoot;
  int k = 1;
  for (;;) {
    DWORD a = GetFileAttributesW(dest.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) break;
    wchar_t suf[16];
    wsprintfW(suf, L"_%d", ++k);
    dest = destRoot + suf;
  }
  EnsureDirW(dest);
  std::string zip8 = WideToUtf8(sypPath);
  mz_zip_archive za;
  ZeroMemory(&za, sizeof(za));
  if (!mz_zip_reader_init_file(&za, zip8.c_str(), 0)) return false;
  int n = (int)mz_zip_reader_get_num_files(&za);
  int extracted = 0;
  for (int i = 0; i < n; i++) {
    mz_zip_archive_file_stat st;
    if (!mz_zip_reader_file_stat(&za, i, &st)) continue;
    if (!NameIsSafe(st.m_filename)) continue;
    std::wstring rel = Utf8ToWide(std::string(st.m_filename));
    for (size_t j = 0; j < rel.size(); j++)
      if (rel[j] == L'/') rel[j] = L'\\';
    while (rel.size() && rel[0] == L'\\') rel.erase(0, 1);
    if (rel.empty()) continue;
    std::wstring full = dest + L"\\" + rel;
    if (mz_zip_reader_is_file_a_directory(&za, i)) {
      EnsureDirW(full);
      continue;
    }
    EnsureDirW(DirOf(full));
    std::string full8 = WideToUtf8(full);
    if (mz_zip_reader_extract_to_file(&za, i, full8.c_str(), 0)) extracted++;
  }
  mz_zip_reader_end(&za);
  outDir = dest;
  return extracted > 0;
}

// ---------------------------------------------------------------------------
// syntax highlighting
// ---------------------------------------------------------------------------
static const wchar_t* kKeywords[] = {
  L"class", L"function", L"end", L"if", L"then", L"else", L"elseif", L"elsif",
  L"for", L"in", L"while", L"do", L"break", L"continue", L"return", L"import",
  L"this", L"new", L"true", L"false", L"nil", L"and", L"or", L"not", L"local",
  L"try", L"catch", L"throw", L"switch", L"case", L"default", L"repeat",
  L"until", L"public", L"private", NULL
};
static const wchar_t* kBuiltins[] = {
  L"print", L"str", L"num", L"int", L"tostring", L"tonum", L"type", L"typeof",
  L"require", L"loadfile", L"error", L"pcall", L"json", L"os", L"path", L"zip",
  L"math", L"time", L"re", L"activity", L"toast", L"sleep", L"range", NULL
};
static bool WordIn(const wchar_t* w, const wchar_t* const* list) {
  for (int i = 0; list[i]; i++)
    if (wcscmp(w, list[i]) == 0) return true;
  return false;
}
struct HLRange { int start; int len; COLORREF c; bool bold; };

static void ApplyHL(const std::vector<HLRange>& rs) {
  CHARFORMAT2W base;
  ZeroMemory(&base, sizeof(base));
  base.cbSize = sizeof(base);
  base.dwMask = CFM_COLOR | CFM_BOLD;
  base.crTextColor = SynDefault;
  base.dwEffects = 0;
  SendMessageW(g_editor, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&base);
  SendMessageW(g_editor, WM_SETREDRAW, FALSE, 0);
  for (size_t i = 0; i < rs.size(); i++) {
    CHARFORMAT2W cf;
    ZeroMemory(&cf, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR | CFM_BOLD;
    cf.crTextColor = rs[i].c;
    cf.dwEffects = rs[i].bold ? CFE_BOLD : 0;
    SendMessageW(g_editor, EM_SETSEL, (WPARAM)rs[i].start,
                 (LPARAM)(rs[i].start + rs[i].len));
    SendMessageW(g_editor, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
  }
  SendMessageW(g_editor, EM_SETSEL, (WPARAM)-1, (LPARAM)-1);
  SendMessageW(g_editor, WM_SETREDRAW, TRUE, 0);
  InvalidateRect(g_editor, NULL, FALSE);
}

static void HighlightEditor() {
  int n = GetWindowTextLengthW(g_editor);
  if (n <= 0) return;
  std::vector<wchar_t> buf(n + 2, 0);
  GetWindowTextW(g_editor, &buf[0], n + 1);
  const wchar_t* s = &buf[0];
  std::vector<HLRange> rs;
  rs.reserve(n / 4 + 8);
  int i = 0;
  wchar_t word[128];
  while (i < n) {
    wchar_t c = s[i];
    if (c == L'#' || (c == L'/' && i + 1 < n && s[i + 1] == L'/')) {
      int j = i;
      while (j < n && s[j] != L'\n' && s[j] != L'\r') j++;
      HLRange r; r.start = i; r.len = j - i; r.c = SynComment; r.bold = false;
      rs.push_back(r); i = j; continue;
    }
    if (c == L'"' || c == L'\'') {
      int j = i + 1;
      while (j < n && s[j] != c) {
        if (s[j] == L'\\' && j + 1 < n) j++;
        j++;
      }
      if (j < n) j++;
      HLRange r; r.start = i; r.len = j - i; r.c = SynString; r.bold = false;
      rs.push_back(r); i = j; continue;
    }
    if (c >= L'0' && c <= L'9') {
      int j = i;
      while (j < n && ((s[j] >= L'0' && s[j] <= L'9') || s[j] == L'.' ||
                       s[j] == L'x' || s[j] == L'X' || s[j] == L'_')) j++;
      HLRange r; r.start = i; r.len = j - i; r.c = SynNumber; r.bold = false;
      rs.push_back(r); i = j; continue;
    }
    if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || c == L'_') {
      int j = i;
      while (j < n && ((s[j] >= L'a' && s[j] <= L'z') ||
                       (s[j] >= L'A' && s[j] <= L'Z') || s[j] == L'_' ||
                       (s[j] >= L'0' && s[j] <= L'9'))) j++;
      int len = j - i;
      if (len > 0 && len < 120) {
        for (int k = 0; k < len; k++) word[k] = s[i + k];
        word[len] = 0;
        COLORREF col = SynDefault;
        bool bold = false;
        if (WordIn(word, kKeywords)) { col = SynKeyword; bold = true; }
        else if (WordIn(word, kBuiltins)) { col = SynBuiltin; bold = false; }
        if (col != SynDefault) {
          HLRange r; r.start = i; r.len = len; r.c = col; r.bold = bold;
          rs.push_back(r);
        }
      }
      i = j; continue;
    }
    i++;
  }
  ApplyHL(rs);
}

// ---------------------------------------------------------------------------
// output console
// ---------------------------------------------------------------------------
static void AppendOutput(const wchar_t* text) {
  int len = GetWindowTextLengthW(g_output);
  if (len > 240000) {
    SendMessageW(g_output, EM_SETSEL, 0, (LPARAM)40000);
    SendMessageW(g_output, EM_REPLACESEL, FALSE, (LPARAM)L"");
  }
  SendMessageW(g_output, EM_SETSEL, (WPARAM)-1, (LPARAM)-1);
  SendMessageW(g_output, EM_REPLACESEL, FALSE, (LPARAM)text);
  SendMessageW(g_output, EM_SCROLLCARET, 0, 0);
}
static void SetStateDot(COLORREF c, const wchar_t* label) {
  SetWindowTextW(g_state, label);
  SetPropW(g_state, L"nls_color", (HANDLE)(INT_PTR)c);
  InvalidateRect(g_state, NULL, TRUE);
}

struct RunCtx { HANDLE hRead; HANDLE hProc; };

static DWORD WINAPI RunThread(LPVOID p) {
  RunCtx* ctx = (RunCtx*)p;
  char buf[8192];
  DWORD rd = 0;
  for (;;) {
    if (!ReadFile(ctx->hRead, buf, sizeof(buf) - 1, &rd, NULL) || rd == 0) break;
    buf[rd] = 0;
    std::wstring w = Utf8ToWide(std::string(buf, rd));
    wchar_t* heap = (wchar_t*)HeapAlloc(GetProcessHeap(), 0,
                                        (w.size() + 1) * sizeof(wchar_t));
    if (heap) {
      lstrcpyW(heap, w.c_str());
      PostMessageW(g_main, WM_APP_OUTPUT, 0, (LPARAM)heap);
    }
  }
  DWORD code = (DWORD)-1;
  WaitForSingleObject(ctx->hProc, 15000);
  GetExitCodeProcess(ctx->hProc, &code);
  CloseHandle(ctx->hRead);
  CloseHandle(ctx->hProc);
  delete ctx;
  wchar_t* done = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, 160 * sizeof(wchar_t));
  if (done) {
    wsprintfW(done, L"\u2500\u2500\u2500 process finished (exit %lu) \u2500\u2500\u2500\n", code);
    PostMessageW(g_main, WM_APP_OUTPUT, 0, (LPARAM)done);
  }
  PostMessageW(g_main, WM_APP_DONE, 0, 0);
  return 0;
}

static void RunCurrent() {
  if (g_running && g_runProc) {
    TerminateProcess(g_runProc, (UINT)-2);
    AppendOutput(L"\u2500\u2500\u2500 stopped by user \u2500\u2500\u2500\n");
    return;
  }
  if (g_curPath.empty()) {
    AppendOutput(L"[run] no script open - double-click a file in the explorer.\n");
    return;
  }
  int n = GetWindowTextLengthW(g_editor);
  std::vector<wchar_t> txt(n + 2, 0);
  GetWindowTextW(g_editor, &txt[0], n + 1);
  if (!WriteFileUtf8(g_curPath, &txt[0])) {
    AppendOutput(L"[run] could not save file - aborting.\n");
    return;
  }
  g_dirty = false;
  std::wstring saynaa = ExeDir() + L"\\saynaa.exe";
  if (GetFileAttributesW(saynaa.c_str()) == INVALID_FILE_ATTRIBUTES) {
    AppendOutput(L"[run] saynaa.exe not found next to SaynaaStudio.exe!\n");
    return;
  }
  AppendOutput(L"\u2500\u2500\u2500 run started \u2500\u2500\u2500 ");
  AppendOutput(BaseName(g_curPath).c_str());
  AppendOutput(L"\n");
  HANDLE outR = NULL, outW = NULL;
  SECURITY_ATTRIBUTES sa;
  ZeroMemory(&sa, sizeof(sa));
  sa.nLength = sizeof(sa);
  sa.bInheritHandle = TRUE;
  if (!CreatePipe(&outR, &outW, &sa, 0)) {
    AppendOutput(L"[run] pipe creation failed.\n");
    return;
  }
  HANDLE errW = NULL;
  DuplicateHandle(GetCurrentProcess(), outW, GetCurrentProcess(), &errW, 0, TRUE,
                  DUPLICATE_SAME_ACCESS);
  STARTUPINFOW si;
  ZeroMemory(&si, sizeof(si));
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
  si.wShowWindow = SW_HIDE;
  si.hStdOutput = outW;
  si.hStdError = errW;
  si.hStdInput = NULL;
  PROCESS_INFORMATION pi;
  ZeroMemory(&pi, sizeof(pi));
  std::wstring dir = DirOf(g_curPath);
  std::wstring cmd = L"\"" + saynaa + L"\" \"" + g_curPath + L"\"";
  BOOL ok = CreateProcessW(NULL, &cmd[0], NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL,
                           dir.c_str(), &si, &pi);
  CloseHandle(outW);
  if (errW) CloseHandle(errW);
  if (!ok) {
    CloseHandle(outR);
    AppendOutput(L"[run] failed to launch saynaa.exe\n");
    return;
  }
  CloseHandle(pi.hThread);
  g_runProc = pi.hProcess;
  g_running = true;
  SetWindowTextW(GetDlgItem(g_main, IDB_RUN), L"\u25A0  STOP");
  SetStateDot(ColGreen, L"  \u25CF running");
  RunCtx* ctx = new RunCtx();
  ctx->hRead = outR;
  ctx->hProc = pi.hProcess;
  HANDLE t = CreateThread(NULL, 0, RunThread, ctx, 0, NULL);
  if (t) CloseHandle(t);
}

// ---------------------------------------------------------------------------
// explorer tree
// ---------------------------------------------------------------------------
static bool IsSkippedDir(const wchar_t* name) {
  const wchar_t* skip[] = { L"node_modules", L".git", L"build", L"dist", L"obj",
                            L"bin", L".vs", L".vscode", L"__pycache__", NULL };
  for (int i = 0; skip[i]; i++)
    if (wcscmp(name, skip[i]) == 0) return true;
  return false;
}
static wchar_t* DupStr(const std::wstring& s) {
  wchar_t* p = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, (s.size() + 1) * sizeof(wchar_t));
  if (p) lstrcpyW(p, s.c_str());
  return p;
}
static int g_treeCount = 0;
static void AddTreeDir(const std::wstring& dir, HTREEITEM parent, int depth) {
  if (depth > 6 || g_treeCount > 1500) return;
  std::wstring pattern = dir + L"\\*";
  WIN32_FIND_DATAW fd;
  HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
      if (IsSkippedDir(fd.cFileName)) continue;
      if (fd.cFileName[0] == L'.') continue;
      g_treeCount++;
      std::wstring full = dir + L"\\" + fd.cFileName;
      wchar_t* heap = DupStr(full);
      wchar_t label[300];
      wsprintfW(label, L"\u25B8 %s", fd.cFileName);
      TVINSERTSTRUCTW tvis;
      ZeroMemory(&tvis, sizeof(tvis));
      tvis.hParent = parent;
      tvis.hInsertAfter = TVI_LAST;
      tvis.item.mask = TVIF_TEXT | TVIF_PARAM;
      tvis.item.pszText = label;
      tvis.item.lParam = (LPARAM)heap;
      HTREEITEM node = TreeView_InsertItem(g_tree, &tvis);
      AddTreeDir(full, node, depth + 1);
    }
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  h = FindFirstFileW(pattern.c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
    if (fd.cFileName[0] == L'.') continue;
    DWORD64 sz = ((DWORD64)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
    if (sz > 3 * 1024 * 1024) continue;
    g_treeCount++;
    std::wstring full = dir + L"\\" + fd.cFileName;
    wchar_t* heap = DupStr(full);
    wchar_t label[300];
    std::wstring low = LowerCopy(fd.cFileName);
    const wchar_t* mark = L"\u2022 ";
    if (low.rfind(L".syp") == low.size() - 4) mark = L"\u25AA ";
    else if (low.rfind(L".sa") == low.size() - 3) mark = L"\u25CF ";
    wsprintfW(label, L"%s%s", mark, fd.cFileName);
    TVINSERTSTRUCTW tvis;
    ZeroMemory(&tvis, sizeof(tvis));
    tvis.hParent = parent;
    tvis.hInsertAfter = TVI_LAST;
    tvis.item.mask = TVIF_TEXT | TVIF_PARAM;
    tvis.item.pszText = label;
    tvis.item.lParam = (LPARAM)heap;
    TreeView_InsertItem(g_tree, &tvis);
  } while (FindNextFileW(h, &fd));
  FindClose(h);
}
static void FillTree(const std::wstring& root) {
  g_root = root;
  TreeView_DeleteAllItems(g_tree);
  g_treeCount = 0;
  wchar_t* rootHeap = DupStr(root);
  wchar_t label[300];
  wsprintfW(label, L"\u25AC %s", BaseName(root).c_str());
  TVINSERTSTRUCTW tvis;
  ZeroMemory(&tvis, sizeof(tvis));
  tvis.hParent = TVI_ROOT;
  tvis.hInsertAfter = TVI_ROOT;
  tvis.item.mask = TVIF_TEXT | TVIF_PARAM;
  tvis.item.pszText = label;
  tvis.item.lParam = (LPARAM)rootHeap;
  HTREEITEM rootNode = TreeView_InsertItem(g_tree, &tvis);
  AddTreeDir(root, rootNode, 0);
  TreeView_Expand(g_tree, rootNode, TVE_EXPAND);
}

// ---------------------------------------------------------------------------
// open project / file routing
// ---------------------------------------------------------------------------
static void UpdateTitle();
static void OpenPath(const std::wstring& path);
static void OpenSyp(const std::wstring& path) {
  std::wstring destRoot = DirOf(path) + L"\\" + StemOf(path);
  std::wstring outDir;
  AppendOutput(L"[project] extracting ");
  AppendOutput(BaseName(path).c_str());
  AppendOutput(L" ...\n");
  if (!ExtractSyp(path, destRoot, outDir)) {
    AppendOutput(L"[project] extraction FAILED (not a valid .syp zip?)\n");
    return;
  }
  AppendOutput(L"[project] loaded into explorer: ");
  AppendOutput(outDir.c_str());
  AppendOutput(L"\n");
  FillTree(outDir);
  std::wstring mainSa = outDir + L"\\main.sa";
  if (GetFileAttributesW(mainSa.c_str()) != INVALID_FILE_ATTRIBUTES)
    OpenPath(mainSa);
  else {
    WIN32_FIND_DATAW fd;
    std::wstring pat = outDir + L"\\*.sa";
    HANDLE h = FindFirstFileW(pat.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
      OpenPath(outDir + L"\\" + fd.cFileName);
      FindClose(h);
    }
  }
  wchar_t st[1024];
  wsprintfW(st, L"  project: %s", outDir.c_str());
  SetWindowTextW(g_status, st);
}

static void RouteOpen(const std::wstring& path) {
  DWORD attr = GetFileAttributesW(path.c_str());
  if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
    FillTree(path);
    return;
  }
  std::wstring low = LowerCopy(path);
  if (low.size() >= 4 && low.rfind(L".syp") == low.size() - 4) {
    OpenSyp(path);
    return;
  }
  OpenPath(path);
}

// ---------------------------------------------------------------------------
// editor ops
// ---------------------------------------------------------------------------
static void UpdateTitle() {
  std::wstring t = L"Saynaa Studio";
  if (!g_curPath.empty())
    t += L" \u2014 " + BaseName(g_curPath) + (g_dirty ? L" *" : L"");
  SetWindowTextW(g_main, t.c_str());
}

static void UpdateCaretStatus() {
  CHARRANGE cr;
  ZeroMemory(&cr, sizeof(cr));
  SendMessageW(g_editor, EM_EXGETSEL, 0, (LPARAM)&cr);
  long line = (long)SendMessageW(g_editor, EM_LINEFROMCHAR, (WPARAM)cr.cpMin, 0);
  long ls = (long)SendMessageW(g_editor, EM_LINEINDEX, (WPARAM)line, 0);
  long col = cr.cpMin - ls + 1;
  wchar_t path[700] = L"untitled";
  lstrcpynW(path, g_curPath.empty() ? L"untitled" : g_curPath.c_str(), 700);
  wchar_t st[1100];
  wsprintfW(st, L"  %s   |   Ln %ld, Col %ld   |   zoom %d%%   |   UTF-8",
            path, line + 1, col, g_zoom);
  SetWindowTextW(g_status, st);
  InvalidateRect(g_gutter, NULL, FALSE);
}

static void OpenPath(const std::wstring& path) {
  std::wstring text;
  if (!ReadFileUtf8(path, text)) {
    AppendOutput(L"[open] cannot read: ");
    AppendOutput(path.c_str());
    AppendOutput(L"\n");
    return;
  }
  for (size_t i = 0; i < text.size(); i++)
    if (text[i] == L'\n' && (i == 0 || text[i - 1] != L'\r')) text[i] = L'\r';
  SetWindowTextW(g_editor, text.c_str());
  g_curPath = path;
  g_dirty = false;
  UpdateTitle();
  HighlightEditor();
  SendMessageW(g_editor, EM_SETSEL, 0, 0);
  SendMessageW(g_editor, EM_SCROLLCARET, 0, 0);
  UpdateCaretStatus();
}

static bool SaveTo(const std::wstring& path) {
  int n = GetWindowTextLengthW(g_editor);
  std::vector<wchar_t> txt(n + 2, 0);
  GetWindowTextW(g_editor, &txt[0], n + 1);
  if (!WriteFileUtf8(path, &txt[0])) return false;
  g_curPath = path;
  g_dirty = false;
  UpdateTitle();
  UpdateCaretStatus();
  return true;
}

static bool ConfirmDiscard() {
  if (!g_dirty) return true;
  int r = MessageBoxW(g_main,
                      L"Current file has unsaved changes.\nSave before continuing?",
                      L"Saynaa Studio", MB_YESNOCANCEL | MB_ICONWARNING);
  if (r == IDCANCEL) return false;
  if (r == IDYES && !g_curPath.empty()) SaveTo(g_curPath);
  return true;
}

static void SaveCurrent(bool saveAs) {
  std::wstring path = g_curPath;
  if (path.empty() || saveAs) {
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    wchar_t file[MAX_PATH] = L"";
    if (!path.empty()) lstrcpyW(file, BaseName(path).c_str());
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_main;
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter =
        L"Saynaa script (*.sa)\0*.sa\0Layout (*.ly)\0*.ly\0Project package (*.syp)\0*.syp\0All files\0*.*\0";
    ofn.lpstrDefExt = L"sa";
    std::wstring initDir = g_root.empty() ? ExeDir() : g_root;
    ofn.lpstrInitialDir = initDir.c_str();
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;
    path = file;
  }
  if (SaveTo(path)) {
    wchar_t st[1024];
    wsprintfW(st, L"  saved: %s", path.c_str());
    SetWindowTextW(g_status, st);
  } else {
    AppendOutput(L"[save] FAILED: ");
    AppendOutput(path.c_str());
    AppendOutput(L"\n");
  }
}

static void OpenFileDialog() {
  OPENFILENAMEW ofn;
  ZeroMemory(&ofn, sizeof(ofn));
  wchar_t file[MAX_PATH] = L"";
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = g_main;
  ofn.lpstrFile = file;
  ofn.nMaxFile = MAX_PATH;
  ofn.lpstrFilter =
      L"Saynaa project (*.syp)\0*.syp\0Saynaa script (*.sa)\0*.sa\0Layout (*.ly)\0*.ly\0All\0*.*\0";
  std::wstring initDir = g_root.empty() ? ExeDir() : g_root;
  ofn.lpstrInitialDir = initDir.c_str();
  ofn.Flags = OFN_FILEMUSTEXIST;
  if (!GetOpenFileNameW(&ofn)) return;
  std::wstring low = LowerCopy(file);
  if (low.size() >= 4 && low.rfind(L".syp") == low.size() - 4) {
    OpenSyp(file);
    return;
  }
  OpenPath(file);
  FillTree(DirOf(file));
}

static void OpenFolderDialog() {
  BROWSEINFOW bi;
  ZeroMemory(&bi, sizeof(bi));
  wchar_t display[MAX_PATH] = L"";
  bi.hwndOwner = g_main;
  bi.pszDisplayName = display;
  bi.lpszTitle = L"Select project folder";
  bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
  LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
  if (!pidl) return;
  wchar_t path[MAX_PATH] = L"";
  BOOL ok = SHGetPathFromIDListW(pidl, path);
  CoTaskMemFree(pidl);
  if (!ok || !path[0]) return;
  FillTree(path);
  wchar_t st[1024];
  wsprintfW(st, L"  explorer root: %s", path);
  SetWindowTextW(g_status, st);
}

static void NewFile() {
  if (!ConfirmDiscard()) return;
  SetWindowTextW(g_editor, L"# new saynaa script\n\nprint(\"hello saynaa\")\n");
  g_curPath = L"";
  g_dirty = false;
  UpdateTitle();
  HighlightEditor();
  UpdateCaretStatus();
}

// ---------------------------------------------------------------------------
// snippets
// ---------------------------------------------------------------------------
static void InsertSnippet(int which) {
  const wchar_t* snip = NULL;
  if (which == 0)
    snip = L"# console demo\nname = \"Saynaa\"\nprint(\"hello \" + name)\n\n"
           L"import re\nm = re.findall(\"\\\\d+\", \"order 99 v3\")\nprint(str(m))\n";
  else if (which == 1)
    snip = L"class Greeter\n  function _init(prefix)\n    this.prefix = prefix\n  end\n"
           L"  function greet(name)\n    return this.prefix + \", \" + name + \"!\"\n  end\nend\n\n"
           L"g = Greeter(\"welcome\")\nprint(str(g.greet(\"Jordan\")))\n";
  else if (which == 2)
    snip = L"# loop + list\nxs = [3, 1, 4, 1, 5]\ntotal = 0\nfor x in xs\n  total = total + x\nend\n"
           L"print(\"sum: \" + str(total))\n";
  else if (which == 3)
    snip = L"# json + time\nimport json, time\nm = json.parse('{\"ok\": true, \"n\": 7}')\n"
           L"print(str(m.n))\ntime.sleep(250)\nprint(\"done\")\n";
  else if (which == 4)
    snip = L"# file io + os\nimport os\nfiles = os.listdir(\".\")\nfor f in files\n  print(f)\nend\n";
  else if (which == 5)
    snip = L"# map (dict)\nm = { name: \"nu\", ver: 2 }\nprint(m.name)\nprint(str(m.ver))\n";
  if (snip) SendMessageW(g_editor, EM_REPLACESEL, TRUE, (LPARAM)snip);
  SendMessageW(g_main, WM_COMMAND, MAKEWPARAM(IDC_EDITOR, EN_CHANGE), (LPARAM)g_editor);
  SetFocus(g_editor);
}
static void ShowSnippetsMenu(HWND btn) {
  HMENU m = CreatePopupMenu();
  AppendMenuW(m, MF_STRING, 1, L"Console demo (print + regex)");
  AppendMenuW(m, MF_STRING, 2, L"Class template (OOP)");
  AppendMenuW(m, MF_STRING, 3, L"Loop + list");
  AppendMenuW(m, MF_STRING, 4, L"JSON + time");
  AppendMenuW(m, MF_STRING, 5, L"Files + os.listdir");
  AppendMenuW(m, MF_STRING, 6, L"Map (dict)");
  RECT r;
  GetWindowRect(btn, &r);
  SetForegroundWindow(g_main);
  int pick = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, r.left,
                            r.bottom + 2, 0, g_main, NULL);
  DestroyMenu(m);
  if (pick >= 1 && pick <= 6) InsertSnippet(pick - 1);
}

// ---------------------------------------------------------------------------
// tree interaction
// ---------------------------------------------------------------------------
static std::wstring SelectedTreePath() {
  HTREEITEM h = TreeView_GetSelection(g_tree);
  if (!h) return L"";
  TVITEMW it;
  ZeroMemory(&it, sizeof(it));
  it.mask = TVIF_PARAM | TVIF_HANDLE;
  it.hItem = h;
  TreeView_GetItem(g_tree, &it);
  if (!it.lParam) return L"";
  return std::wstring((wchar_t*)it.lParam);
}
static void OpenTreeSelection() {
  std::wstring path = SelectedTreePath();
  if (path.empty()) return;
  DWORD attr = GetFileAttributesW(path.c_str());
  if (attr == INVALID_FILE_ATTRIBUTES) return;
  if (attr & FILE_ATTRIBUTE_DIRECTORY) {
    TreeView_Expand(g_tree, TreeView_GetSelection(g_tree), TVE_TOGGLE);
    return;
  }
  RouteOpen(path);
}
static void ShowTreeContextMenu(HWND tree, int x, int y) {
  HTREEITEM h = TreeView_GetSelection(g_tree);
  if (!h) return;
  TVITEMW it;
  ZeroMemory(&it, sizeof(it));
  it.mask = TVIF_PARAM | TVIF_HANDLE;
  it.hItem = h;
  TreeView_GetItem(tree, &it);
  if (!it.lParam) return;
  std::wstring path = (wchar_t*)it.lParam;
  DWORD attr = GetFileAttributesW(path.c_str());
  if (attr == INVALID_FILE_ATTRIBUTES) return;
  bool isDir = (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
  HMENU m = CreatePopupMenu();
  if (isDir) {
    AppendMenuW(m, MF_STRING, 1, L"Expand / collapse");
    AppendMenuW(m, MF_STRING, 2, L"Set as explorer root");
  } else {
    AppendMenuW(m, MF_STRING, 3, L"Open");
    AppendMenuW(m, MF_STRING, 4, L"Run this file (F5)");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, 5, L"Reveal in Explorer");
  }
  SetForegroundWindow(g_main);
  int pick = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, x, y, 0, g_main, NULL);
  DestroyMenu(m);
  if (pick == 1 && isDir) {
    TreeView_Expand(tree, h, TVE_TOGGLE);
  } else if (pick == 2 && isDir) {
    FillTree(path);
  } else if (pick == 3 && !isDir) {
    RouteOpen(path);
  } else if (pick == 4 && !isDir) {
    RouteOpen(path);
    RunCurrent();
  } else if (pick == 5 && !isDir) {
    wchar_t args[MAX_PATH + 24];
    wsprintfW(args, L"/select,\"%s\"", path.c_str());
    ShellExecuteW(g_main, L"open", L"explorer.exe", args, NULL, SW_SHOWNORMAL);
  }
}

// ---------------------------------------------------------------------------
// owner-drawn buttons with hover
// ---------------------------------------------------------------------------
static void DrawModernButton(HDC dc, const RECT& r, const wchar_t* text, int id,
                             HWND hwnd) {
  INT_PTR hov = (INT_PTR)GetPropW(hwnd, L"nls_hover");
  bool down = (GetKeyState(VK_LBUTTON) & 0x8000) && hov;
  bool accent = (id == IDB_RUN);
  bool danger = (id == IDB_RUN && g_running);
  COLORREF bg = ColCard;
  COLORREF line = ColBorder;
  COLORREF fg = ColText;
  if (danger) { bg = RGB(74, 26, 26); line = ColRed; fg = RGB(255, 205, 205); }
  else if (accent) { bg = hov ? ColSkyDim : RGB(14, 80, 112); line = ColSky; fg = RGB(224, 246, 255); }
  else if (hov) { bg = ColHover; line = RGB(60, 66, 82); }
  HBRUSH b = MkBrush(bg);
  HPEN pen = CreatePen(PS_SOLID, 1, line);
  HGDIOBJ ob = SelectObject(dc, b);
  HGDIOBJ op = SelectObject(dc, pen);
  RoundRect(dc, r.left, r.top, r.right - 1, r.bottom - 1, 9, 9);
  SelectObject(dc, ob);
  SelectObject(dc, op);
  DeleteObject(b);
  DeleteObject(pen);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, fg);
  HFONT fo = (HFONT)SelectObject(dc, g_fUIBold);
  RECT tr = r;
  DrawTextW(dc, text, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  SelectObject(dc, fo);
}

// ---------------------------------------------------------------------------
// line-number gutter
// ---------------------------------------------------------------------------
static int GutterLineHeight() {
  HDC dc = GetDC(g_gutter);
  HFONT fo = (HFONT)SelectObject(dc, g_fGutter);
  TEXTMETRICW tm;
  GetTextMetricsW(dc, &tm);
  SelectObject(dc, fo);
  ReleaseDC(g_gutter, dc);
  return tm.tmHeight + 2;
}
static LRESULT CALLBACK GutterProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    FillRc(dc, rc, ColPanel);
    int lh = GutterLineHeight();
    if (lh <= 4) lh = 20;
    long first = (long)SendMessageW(g_editor, EM_GETFIRSTVISIBLELINE, 0, 0);
    int visible = (rc.bottom - rc.top) / lh + 1;
    CHARRANGE cr;
    ZeroMemory(&cr, sizeof(cr));
    SendMessageW(g_editor, EM_EXGETSEL, 0, (LPARAM)&cr);
    long caretLine = (long)SendMessageW(g_editor, EM_LINEFROMCHAR, (WPARAM)cr.cpMin, 0);
    SetBkMode(dc, TRANSPARENT);
    HFONT fo = (HFONT)SelectObject(dc, g_fGutter);
    for (int i = 0; i < visible; i++) {
      long idx = SendMessageW(g_editor, EM_LINEINDEX, (WPARAM)(first + i), 0);
      if (idx < 0) break;
      wchar_t num[16];
      wsprintfW(num, L"%ld", first + i + 1);
      bool caret = ((long)(first + i)) == caretLine;
      SetTextColor(dc, caret ? ColSky : RGB(96, 103, 122));
      RECT nr = { rc.right - 50, i * lh + 2, rc.right - 8, i * lh + lh + 2 };
      DrawTextW(dc, num, -1, &nr, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
    }
    SelectObject(dc, fo);
    HPEN pen = CreatePen(PS_SOLID, 1, ColBorder);
    HPEN op = (HPEN)SelectObject(dc, pen);
    MoveToEx(dc, rc.right - 1, 0, NULL);
    LineTo(dc, rc.right - 1, rc.bottom);
    SelectObject(dc, op);
    DeleteObject(pen);
    EndPaint(h, &ps);
    return 0;
  }
  return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// find bar
// ---------------------------------------------------------------------------
static void ToggleFind(bool show) {
  g_findVisible = show;
  ShowWindow(g_findBar, show ? SW_SHOW : SW_HIDE);
  if (show) {
    SetFocus(g_findEdit);
    SendMessageW(g_findEdit, EM_SETSEL, 0, (LPARAM)-1);
  } else {
    SetFocus(g_editor);
  }
  SendMessageW(g_main, WM_SIZE, 0, 0);
}
static void FindNext() {
  wchar_t q[256] = L"";
  GetWindowTextW(g_findEdit, q, 256);
  if (!q[0]) return;
  CHARRANGE cr;
  ZeroMemory(&cr, sizeof(cr));
  SendMessageW(g_editor, EM_EXGETSEL, 0, (LPARAM)&cr);
  long total = GetWindowTextLengthW(g_editor);
  FINDTEXTEXW ft;
  ZeroMemory(&ft, sizeof(ft));
  ft.lpstrText = q;
  ft.chrg.cpMin = cr.cpMax;
  ft.chrg.cpMax = -1;
  long found = (long)SendMessageW(g_editor, EM_FINDTEXTEXW, FR_DOWN, (LPARAM)&ft);
  if (found < 0 && cr.cpMax > 0) {
    ft.chrg.cpMin = 0;
    ft.chrg.cpMax = cr.cpMin;
    found = (long)SendMessageW(g_editor, EM_FINDTEXTEXW, FR_DOWN, (LPARAM)&ft);
  }
  if (found < 0) {
    AppendOutput(L"[find] no match for query.\n");
    return;
  }
  SendMessageW(g_editor, EM_SETSEL, (WPARAM)ft.chrgText.cpMin,
               (LPARAM)ft.chrgText.cpMax);
  SendMessageW(g_editor, EM_SCROLLCARET, 0, 0);
  SetFocus(g_editor);
  UpdateCaretStatus();
}

// ---------------------------------------------------------------------------
// subclassed editor
// ---------------------------------------------------------------------------
static LRESULT CALLBACK EditProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_KEYDOWN) {
    if (wp == VK_F5) { RunCurrent(); return 0; }
    if (wp == 'S' && (GetKeyState(VK_CONTROL) & 0x8000) &&
        (GetKeyState(VK_SHIFT) & 0x8000)) { SaveCurrent(true); return 0; }
    if (wp == 'S' && (GetKeyState(VK_CONTROL) & 0x8000)) { SaveCurrent(false); return 0; }
    if (wp == 'N' && (GetKeyState(VK_CONTROL) & 0x8000)) { NewFile(); return 0; }
    if (wp == 'O' && (GetKeyState(VK_CONTROL) & 0x8000)) { OpenFileDialog(); return 0; }
    if (wp == 'F' && (GetKeyState(VK_CONTROL) & 0x8000)) { ToggleFind(true); return 0; }
    if (wp == VK_ESCAPE && g_findVisible) { ToggleFind(false); return 0; }
  }
  if (msg == WM_MOUSEWHEEL && (GET_KEYSTATE_WPARAM(wp) & MK_CONTROL)) {
    short delta = GET_WHEEL_DELTA_WPARAM(wp);
    if (delta > 0 && g_zoom < 300) g_zoom += 15;
    else if (delta < 0 && g_zoom > 70) g_zoom -= 15;
    SendMessageW(g_editor, EM_SETZOOM, (WPARAM)g_zoom, (LPARAM)100);
    UpdateCaretStatus();
    return 0;
  }
  return CallWindowProcW(g_editProc, h, msg, wp, lp);
}
static LRESULT CALLBACK FindEditProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_KEYDOWN) {
    if (wp == VK_RETURN) { FindNext(); return 0; }
    if (wp == VK_ESCAPE) { ToggleFind(false); return 0; }
  }
  return CallWindowProcW(g_findProc, h, msg, wp, lp);
}
static LRESULT CALLBACK BtnProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_MOUSEMOVE) {
    TRACKMOUSEEVENT te;
    te.cbSize = sizeof(te);
    te.dwFlags = TME_LEAVE;
    te.hwndTrack = h;
    TrackMouseEvent(&te);
    HANDLE cur = GetPropW(h, L"nls_hover");
    if (!cur) {
      SetPropW(h, L"nls_hover", (HANDLE)1);
      InvalidateRect(h, NULL, TRUE);
    }
  }
  if (msg == WM_MOUSELEAVE) {
    RemovePropW(h, L"nls_hover");
    InvalidateRect(h, NULL, TRUE);
  }
  return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// layout
// ---------------------------------------------------------------------------
static int DragSide = 0, DragOut = 0;

static void LayoutChildren() {
  RECT rc;
  GetClientRect(g_main, &rc);
  int W = rc.right, H = rc.bottom;
  int hdr = 60;
  int strip = 34;
  int status = 28;
  int findH = g_findVisible ? 42 : 0;
  int sideH = H - hdr - g_outH - status;
  int editX = g_sideW + 5;
  int editW = W - editX;
  int outTop = H - status - g_outH;
  MoveWindow(g_header, 0, 0, W, hdr, TRUE);
  MoveWindow(g_sidehdr, 0, hdr, g_sideW, strip, TRUE);
  MoveWindow(g_tree, 0, hdr + strip, g_sideW, sideH - strip, TRUE);
  int edTop = hdr + strip + findH;
  MoveWindow(g_gutter, editX, edTop, g_gutW, outTop - edTop, TRUE);
  MoveWindow(g_editor, editX + g_gutW, edTop, editW - g_gutW, outTop - edTop, TRUE);
  if (g_findVisible)
    MoveWindow(g_findBar, editX, hdr + strip, editW, 42, TRUE);
  MoveWindow(g_outhdr, editX, outTop, editW, strip, TRUE);
  MoveWindow(g_output, editX, outTop + strip, editW, g_outH - strip, TRUE);
  MoveWindow(g_status, 0, H - status, W, status, TRUE);
  HWND run = GetDlgItem(g_main, IDB_RUN);
  HWND nw = GetDlgItem(g_main, IDB_NEW);
  HWND op = GetDlgItem(g_main, IDB_OPEN);
  HWND sv = GetDlgItem(g_main, IDB_SAVE);
  HWND sa = GetDlgItem(g_main, IDB_SAVEAS);
  HWND sn = GetDlgItem(g_main, IDB_SNIP);
  HWND fo = GetDlgItem(g_main, IDB_FOLDER);
  int by = 12;
  MoveWindow(run, W - 128, by, 112, 36, TRUE);
  MoveWindow(nw, W - 128 - 78, by, 70, 36, TRUE);
  MoveWindow(op, W - 128 - 78 - 88, by, 80, 36, TRUE);
  MoveWindow(sv, W - 128 - 78 - 88 - 84, by, 76, 36, TRUE);
  MoveWindow(sa, W - 128 - 78 - 88 - 84 - 104, by, 96, 36, TRUE);
  MoveWindow(sn, W - 128 - 78 - 88 - 84 - 104 - 146, by, 138, 36, TRUE);
  MoveWindow(fo, g_sideW - 156, hdr + 5, 150, 26, TRUE);
  int outTopY = outTop;
  MoveWindow(g_state, editX + 88, outTopY + 8, 170, 18, TRUE);
  InvalidateRect(g_main, NULL, TRUE);
}

// ---------------------------------------------------------------------------
// header painting
// ---------------------------------------------------------------------------
static LRESULT CALLBACK HeaderProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    // two-tone header gradient
    GRADIENT_RECT gr = { 0, 1 };
    TRIVERTEX tv[2];
    ZeroMemory(tv, sizeof(tv));
    tv[0].x = rc.left; tv[0].y = rc.top;
    tv[0].Alpha = 0xffff;
    tv[0].Red = 12 << 8; tv[0].Green = 13 << 8; tv[0].Blue = 18 << 8;
    tv[1].x = rc.right; tv[1].y = rc.bottom;
    tv[1].Alpha = 0xffff;
    tv[1].Red = 16 << 8; tv[1].Green = 18 << 8; tv[1].Blue = 26 << 8;
    GradientFill(dc, tv, 2, &gr, 1, GRADIENT_FILL_RECT_H);
    // accent underline
    RECT ar = { 0, rc.bottom - 3, rc.right, rc.bottom };
    FillRc(dc, ar, ColSky);
    RECT ar2 = { 0, rc.bottom - 3, 340, rc.bottom };
    FillRc(dc, ar2, ColViolet);
    // brand
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ColText);
    HFONT f1 = MkFont(L"Segoe UI", 22, true);
    HFONT o1 = (HFONT)SelectObject(dc, f1);
    TextOutW(dc, 18, 12, L"\u26A1 SAYNAA STUDIO", lstrlenW(L"\u26A1 SAYNAA STUDIO"));
    SelectObject(dc, o1);
    DeleteObject(f1);
    SetTextColor(dc, ColMuted);
    HFONT f2 = MkFont(L"Segoe UI", 12, false);
    HFONT o2 = (HFONT)SelectObject(dc, f2);
    TextOutW(dc, 312, 22, L"native c++ tactical ide \u2014 v2", lstrlenW(L"native c++ tactical ide \u2014 v2"));
    SelectObject(dc, o2);
    DeleteObject(f2);
    EndPaint(h, &ps);
    return 0;
  }
  return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// output header painting (state dot)
// ---------------------------------------------------------------------------
static LRESULT CALLBACK OutHdrProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    FillRc(dc, rc, ColPanel);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ColMuted);
    HFONT o = (HFONT)SelectObject(dc, g_fUIBold);
    TextOutW(dc, 12, 7, L"OUTPUT", lstrlenW(L"OUTPUT"));
    SelectObject(dc, o);
    HFONT f2 = MkFont(L"Segoe UI", 12, false);
    HFONT o2 = (HFONT)SelectObject(dc, f2);
    SetTextColor(dc, RGB(96, 103, 122));
    TextOutW(dc, 84, 9, L"saynaa runtime \u2014 F5 run / stop", lstrlenW(L"saynaa runtime \u2014 F5 run / stop"));
    SelectObject(dc, o2);
    DeleteObject(f2);
    // right side: current file chip
    if (!g_curPath.empty()) {
      std::wstring chip = BaseName(g_curPath);
      HFONT f3 = MkFont(L"Consolas", 12, false);
      HFONT o3 = (HFONT)SelectObject(dc, f3);
      SetTextColor(dc, ColSky);
      SIZE sz;
      GetTextExtentPoint32W(dc, chip.c_str(), (int)chip.size(), &sz);
      int cw = sz.cx + 18;
      RECT cr = { rc.right - cw - 10, 5, rc.right - 10, rc.bottom - 5 };
      HBRUSH b = MkBrush(ColCard);
      HPEN pen = CreatePen(PS_SOLID, 1, ColBorder);
      HGDIOBJ ob = SelectObject(dc, b);
      HGDIOBJ op = SelectObject(dc, pen);
      RoundRect(dc, cr.left, cr.top, cr.right, cr.bottom, 7, 7);
      SelectObject(dc, ob);
      SelectObject(dc, op);
      DeleteObject(b);
      DeleteObject(pen);
      RECT tr = cr;
      DrawTextW(dc, chip.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
      SelectObject(dc, o3);
      DeleteObject(f3);
    }
    EndPaint(h, &ps);
    return 0;
  }
  return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// sidebar header painting
// ---------------------------------------------------------------------------
static LRESULT CALLBACK SideHdrProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    FillRc(dc, rc, ColPanel);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ColMuted);
    HFONT o = (HFONT)SelectObject(dc, g_fUIBold);
    TextOutW(dc, 12, 8, L"EXPLORER", lstrlenW(L"EXPLORER"));
    SelectObject(dc, o);
    HFONT f2 = MkFont(L"Segoe UI", 12, false);
    HFONT o2 = (HFONT)SelectObject(dc, f2);
    SetTextColor(dc, RGB(96, 103, 122));
    TextOutW(dc, 100, 10, L"files \u2022 classes \u2022 projects", lstrlenW(L"files \u2022 classes \u2022 projects"));
    SelectObject(dc, o2);
    DeleteObject(f2);
    EndPaint(h, &ps);
    return 0;
  }
  return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// find bar painting + buttons
// ---------------------------------------------------------------------------
static LRESULT CALLBACK FindBarProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    FillRc(dc, rc, ColPanel);
    HPEN pen = CreatePen(PS_SOLID, 1, ColBorder);
    HPEN op = (HPEN)SelectObject(dc, pen);
    MoveToEx(dc, 0, rc.bottom - 1, NULL);
    LineTo(dc, rc.right, rc.bottom - 1);
    SelectObject(dc, op);
    DeleteObject(pen);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ColMuted);
    HFONT o = (HFONT)SelectObject(dc, g_fUI);
    TextOutW(dc, 12, 12, L"Find:", lstrlenW(L"Find:"));
    SelectObject(dc, o);
    EndPaint(h, &ps);
    return 0;
  }
  if (msg == WM_CTLCOLOREDIT) {
    HDC dc = (HDC)wp;
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ColText);
    SetBkColor(dc, ColCard);
    return (LRESULT)MkBrush(ColCard);
  }
  if (msg == WM_CTLCOLORSTATIC) {
    HDC dc = (HDC)wp;
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ColMuted);
    SetBkColor(dc, ColPanel);
    return (LRESULT)MkBrush(ColPanel);
  }
  return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// main window proc
// ---------------------------------------------------------------------------
static LRESULT CALLBACK MainProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_SIZE:
      LayoutChildren();
      return 0;
    case WM_ERASEBKGND: {
      HDC dc = (HDC)wp;
      RECT rc;
      GetClientRect(h, &rc);
      FillRc(dc, rc, ColBg);
      return 1;
    }
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(h, &ps);
      EndPaint(h, &ps);
      return 0;
    }
    case WM_DRAWITEM: {
      DRAWITEMSTRUCT* di = (DRAWITEMSTRUCT*)lp;
      if (di->CtlType == ODT_BUTTON) {
        wchar_t txt[64] = L"";
        GetWindowTextW(di->hwndItem, txt, 64);
        DrawModernButton(di->hDC, di->rcItem, txt, (int)di->CtlID, di->hwndItem);
        return TRUE;
      }
      break;
    }
    case WM_COMMAND: {
      int id = LOWORD(wp);
      int code = HIWORD(wp);
      if (id == IDB_RUN && code == BN_CLICKED) RunCurrent();
      else if (id == IDB_NEW && code == BN_CLICKED) NewFile();
      else if (id == IDB_SAVE && code == BN_CLICKED) SaveCurrent(false);
      else if (id == IDB_SAVEAS && code == BN_CLICKED) SaveCurrent(true);
      else if (id == IDB_OPEN && code == BN_CLICKED) OpenFileDialog();
      else if (id == IDB_SNIP && code == BN_CLICKED) ShowSnippetsMenu((HWND)lp);
      else if (id == IDB_FOLDER && code == BN_CLICKED) OpenFolderDialog();
      else if (id == IDB_FINDNEXT && code == BN_CLICKED) FindNext();
      else if (id == IDB_FINDX && code == BN_CLICKED) ToggleFind(false);
      else if (id == IDC_EDITOR && code == EN_CHANGE) {
        g_dirty = true;
        UpdateTitle();
        SetTimer(h, TIMER_HL, 300, NULL);
        InvalidateRect(g_gutter, NULL, FALSE);
      } else if (id == IDC_EDITOR && code == EN_SELCHANGE) {
        UpdateCaretStatus();
      }
      break;
    }
    case WM_TIMER:
      if (wp == TIMER_HL) {
        KillTimer(h, TIMER_HL);
        HighlightEditor();
      } else if (wp == TIMER_GUT) {
        InvalidateRect(g_gutter, NULL, FALSE);
      }
      return 0;
    case WM_NOTIFY: {
      NMHDR* nm = (NMHDR*)lp;
      if (nm->idFrom == IDC_TREE && nm->code == NM_DBLCLK) {
        OpenTreeSelection();
        return 0;
      }
      if (nm->idFrom == IDC_TREE && nm->code == NM_RCLICK) {
        POINT pt;
        GetCursorPos(&pt);
        POINT lpt = pt;
        ScreenToClient(g_tree, &lpt);
        TVHITTESTINFO ht;
        ZeroMemory(&ht, sizeof(ht));
        ht.pt = lpt;
        TreeView_HitTest(g_tree, &ht);
        if (ht.hItem && (ht.flags & TVHT_ONITEM)) {
          TreeView_Select(g_tree, ht.hItem, TVGN_CARET);
          ShowTreeContextMenu(g_tree, pt.x, pt.y);
        }
        return 0;
      }
      if (nm->idFrom == IDC_TREE && nm->code == TVN_DELETEITEM) {
        NMTREEVIEW* ntv = (NMTREEVIEW*)lp;
        if (ntv->itemOld.lParam)
          HeapFree(GetProcessHeap(), 0, (void*)ntv->itemOld.lParam);
      }
      if (nm->idFrom == IDC_EDITOR && nm->code == EN_SELCHANGE) {
        UpdateCaretStatus();
      }
      break;
    }
    case WM_APP_OUTPUT: {
      wchar_t* chunk = (wchar_t*)lp;
      if (chunk) {
        AppendOutput(chunk);
        HeapFree(GetProcessHeap(), 0, chunk);
      }
      return 0;
    }
    case WM_APP_DONE: {
      g_running = false;
      if (g_runProc) { CloseHandle(g_runProc); g_runProc = NULL; }
      SetWindowTextW(GetDlgItem(h, IDB_RUN), L"\u25B6  RUN");
      SetStateDot(ColMuted, L"  \u25CF idle");
      SetForegroundWindow(h);
      return 0;
    }
    case WM_LBUTTONDOWN: {
      int x = GET_X_LPARAM(lp);
      int y = GET_Y_LPARAM(lp);
      RECT rc;
      GetClientRect(h, &rc);
      int hdr = 60;
      if (x >= g_sideW - 2 && x <= g_sideW + 3 && y > hdr &&
          y < rc.bottom - g_outH - 28) {
        DragSide = 1;
        SetCapture(h);
        return 0;
      }
      int outTop = rc.bottom - 28 - g_outH;
      if (y >= outTop - 2 && y <= outTop + 3 && x > g_sideW + 5) {
        DragOut = 1;
        SetCapture(h);
        return 0;
      }
      break;
    }
    case WM_MOUSEMOVE: {
      if (DragSide) {
        int x = GET_X_LPARAM(lp);
        if (x > 180 && x < 560) {
          g_sideW = x;
          LayoutChildren();
        }
        return 0;
      }
      if (DragOut) {
        int y = GET_Y_LPARAM(lp);
        RECT rc;
        GetClientRect(h, &rc);
        int maxY = rc.bottom - 120;
        if (y > 200 && y < maxY) {
          g_outH = rc.bottom - 28 - y;
          LayoutChildren();
        }
        return 0;
      }
      break;
    }
    case WM_LBUTTONUP:
      if (DragSide || DragOut) {
        DragSide = DragOut = 0;
        ReleaseCapture();
      }
      break;
    case WM_DROPFILES: {
      HDROP drop = (HDROP)wp;
      wchar_t file[MAX_PATH] = L"";
      if (DragQueryFileW(drop, 0, file, MAX_PATH)) {
        RouteOpen(file);
        FillTree(DirOf(file));
      }
      DragFinish(drop);
      return 0;
    }
    case WM_GETMINMAXINFO: {
      MINMAXINFO* mmi = (MINMAXINFO*)lp;
      mmi->ptMinTrackSize.x = 980;
      mmi->ptMinTrackSize.y = 640;
      return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT: {
      HDC dc = (HDC)wp;
      HWND ctl = (HWND)lp;
      SetBkMode(dc, TRANSPARENT);
      if (ctl == g_output) {
        SetTextColor(dc, RGB(150, 190, 150));
        SetBkColor(dc, ColEditor);
        return (LRESULT)g_brEditorBg;
      }
      if (ctl == g_state) {
        SetTextColor(dc, ColGreen);
        SetBkColor(dc, ColPanel);
        return (LRESULT)g_brPanel;
      }
      if (ctl == g_status || ctl == g_sidehdr || ctl == g_outhdr ||
          ctl == g_tree) {
        SetTextColor(dc, ctl == g_status ? ColMuted : ColText);
        SetBkColor(dc, ColPanel);
        return (LRESULT)g_brPanel;
      }
      SetTextColor(dc, ColText);
      SetBkColor(dc, ColBg);
      return (LRESULT)g_brBgCache;
    }
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// entry
// ---------------------------------------------------------------------------
int APIENTRY wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int nCmdShow) {
  g_hInst = hInst;
  if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) return 1;
  INITCOMMONCONTROLSEX icc;
  ZeroMemory(&icc, sizeof(icc));
  icc.dwSize = sizeof(icc);
  icc.dwICC = ICC_TREEVIEW_CLASSES | ICC_STANDARD_CLASSES;
  InitCommonControlsEx(&icc);
  if (!LoadLibraryW(L"MsftEdit.dll")) return 1;

  g_fUI = MkFont(L"Segoe UI", 14, false);
  g_fUIBold = MkFont(L"Segoe UI", 14, true);
  g_fCode = MkFont(L"Consolas", 16, false);
  g_fConsole = MkFont(L"Consolas", 13, false);
  g_fGutter = MkFont(L"Consolas", 12, false);
  g_fSmall = MkFont(L"Segoe UI", 12, false);
  g_brPanel = MkBrush(ColPanel);
  g_brEditorBg = MkBrush(ColEditor);
  g_brBgCache = MkBrush(ColBg);

  WNDCLASSW wc;
  ZeroMemory(&wc, sizeof(wc));
  wc.lpfnWndProc = MainProc;
  wc.hInstance = hInst;
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  wc.hbrBackground = NULL;
  wc.lpszClassName = L"SaynaaStudioMain";
  wc.style = CS_HREDRAW | CS_VREDRAW;
  RegisterClassW(&wc);
  WNDCLASSW wh;
  ZeroMemory(&wh, sizeof(wh));
  wh.lpfnWndProc = HeaderProc;
  wh.hInstance = hInst;
  wh.hCursor = LoadCursor(NULL, IDC_ARROW);
  wh.hbrBackground = NULL;
  wh.lpszClassName = L"SaynaaStudioHeader";
  RegisterClassW(&wh);
  WNDCLASSW wsh;
  ZeroMemory(&wsh, sizeof(wsh));
  wsh.lpfnWndProc = SideHdrProc;
  wsh.hInstance = hInst;
  wsh.hCursor = LoadCursor(NULL, IDC_ARROW);
  wsh.hbrBackground = NULL;
  wsh.lpszClassName = L"SaynaaStudioSideHdr";
  RegisterClassW(&wsh);
  WNDCLASSW woh;
  ZeroMemory(&woh, sizeof(woh));
  woh.lpfnWndProc = OutHdrProc;
  woh.hInstance = hInst;
  woh.hCursor = LoadCursor(NULL, IDC_ARROW);
  woh.hbrBackground = NULL;
  woh.lpszClassName = L"SaynaaStudioOutHdr";
  RegisterClassW(&woh);
  WNDCLASSW wfb;
  ZeroMemory(&wfb, sizeof(wfb));
  wfb.lpfnWndProc = FindBarProc;
  wfb.hInstance = hInst;
  wfb.hCursor = LoadCursor(NULL, IDC_ARROW);
  wfb.hbrBackground = NULL;
  wfb.lpszClassName = L"SaynaaStudioFindBar";
  RegisterClassW(&wfb);
  WNDCLASSW wgu;
  ZeroMemory(&wgu, sizeof(wgu));
  wgu.lpfnWndProc = GutterProc;
  wgu.hInstance = hInst;
  wgu.hCursor = LoadCursor(NULL, IDC_ARROW);
  wgu.hbrBackground = NULL;
  wgu.lpszClassName = L"SaynaaStudioGutter";
  RegisterClassW(&wgu);

  g_main = CreateWindowExW(WS_EX_APPWINDOW, L"SaynaaStudioMain",
                           L"Saynaa Studio v2 \u2014 native c++ tactical ide",
                           WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1300,
                           880, NULL, NULL, hInst, NULL);
  DragAcceptFiles(g_main, TRUE);

  g_header = CreateWindowExW(0, L"SaynaaStudioHeader", L"", WS_CHILD | WS_VISIBLE, 0,
                             0, 100, 60, g_main, NULL, hInst, NULL);

  // toolbar buttons (children of main, hover-skinned)
  struct BtnDef { int id; const wchar_t* text; int w; };
  BtnDef defs[] = {
    { IDB_RUN, L"\u25B6  RUN", 112 },
    { IDB_NEW, L"NEW", 70 },
    { IDB_OPEN, L"OPEN", 80 },
    { IDB_SAVE, L"SAVE", 76 },
    { IDB_SAVEAS, L"SAVE AS", 96 },
    { IDB_SNIP, L"SNIPPETS \u25BE", 138 },
  };
  for (int i = 0; i < 6; i++) {
    HWND b = CreateWindowW(L"BUTTON", defs[i].text,
                           WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0,
                           defs[i].w, 36, g_main, (HMENU)(INT_PTR)defs[i].id,
                           hInst, NULL);
    SetWindowLongPtrW(b, GWLP_WNDPROC, (LONG_PTR)BtnProc);
  }
  g_sidehdr = CreateWindowExW(0, L"SaynaaStudioSideHdr", L"", WS_CHILD | WS_VISIBLE,
                              0, 0, 100, 34, g_main, (HMENU)(INT_PTR)IDC_SIDEHDR,
                              hInst, NULL);
  g_tree = CreateWindowExW(0, WC_TREEVIEWW, L"",
                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_HASBUTTONS |
                               TVS_SHOWSELALWAYS | TVS_FULLROWSELECT |
                               TVS_LINESATROOT,
                           0, 0, 100, 100, g_main, (HMENU)(INT_PTR)IDC_TREE, hInst,
                           NULL);
  TreeView_SetBkColor(g_tree, ColPanel);
  TreeView_SetTextColor(g_tree, ColText);
  TreeView_SetItemHeight(g_tree, 26);
  SendMessageW(g_tree, WM_SETFONT, (WPARAM)g_fUI, TRUE);

  HWND fo = CreateWindowW(L"BUTTON", L"OPEN FOLDER",
                          WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 150, 26,
                          g_main, (HMENU)(INT_PTR)IDB_FOLDER, hInst, NULL);
  SetWindowLongPtrW(fo, GWLP_WNDPROC, (LONG_PTR)BtnProc);

  g_findBar = CreateWindowExW(0, L"SaynaaStudioFindBar", L"",
                              WS_CHILD | WS_VISIBLE, 0, 0, 100, 42, g_main, NULL,
                              hInst, NULL);
  g_findEdit = CreateWindowExW(0, L"EDIT", L"",
                               WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 100,
                               28, g_findBar, (HMENU)(INT_PTR)IDC_FINDEDIT, hInst,
                               NULL);
  SendMessageW(g_findEdit, WM_SETFONT, (WPARAM)g_fCode, TRUE);
  g_findProc = (WNDPROC)SetWindowLongPtrW(g_findEdit, GWLP_WNDPROC,
                                          (LONG_PTR)FindEditProc);
  HWND fnext = CreateWindowW(L"BUTTON", L"NEXT \u21B5",
                             WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 92, 28,
                             g_findBar, (HMENU)(INT_PTR)IDB_FINDNEXT, hInst, NULL);
  SetWindowLongPtrW(fnext, GWLP_WNDPROC, (LONG_PTR)BtnProc);
  HWND fclose = CreateWindowW(L"BUTTON", L"\u2715",
                              WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 34, 28,
                              g_findBar, (HMENU)(INT_PTR)IDB_FINDX, hInst, NULL);
  SetWindowLongPtrW(fclose, GWLP_WNDPROC, (LONG_PTR)BtnProc);
  ShowWindow(g_findBar, SW_HIDE);
  g_findVisible = false;

  g_gutter = CreateWindowExW(0, L"SaynaaStudioGutter", L"", WS_CHILD | WS_VISIBLE, 0,
                             0, g_gutW, 100, g_main, (HMENU)(INT_PTR)IDC_GUTTER,
                             hInst, NULL);
  g_editor = CreateWindowExW(
      0, MSFTEDIT_CLASS,
      L"# saynaa studio v2\n# - open a project (.syp) via OPEN\n# - double-click files in the left EXPLORER\n# - press F5 to run  |  Ctrl+F find  |  Ctrl+wheel font zoom\n",
      WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE |
          ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN | ES_NOHIDESEL,
      0, 0, 100, 100, g_main, (HMENU)(INT_PTR)IDC_EDITOR, hInst, NULL);
  SendMessageW(g_editor, EM_SETEVENTMASK, 0,
               ENM_CHANGE | ENM_SELCHANGE | ENM_SCROLL);
  SendMessageW(g_editor, EM_SETBKCOLOR, 0, (LPARAM)ColEditor);
  CHARFORMAT2W cf;
  ZeroMemory(&cf, sizeof(cf));
  cf.cbSize = sizeof(cf);
  cf.dwMask = CFM_COLOR | CFM_FACE | CFM_SIZE;
  cf.crTextColor = SynDefault;
  cf.yHeight = 320;
  lstrcpyW(cf.szFaceName, L"Consolas");
  SendMessageW(g_editor, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
  SendMessageW(g_editor, EM_SETOPTIONS, ECOOP_OR, ECO_NOHIDESEL);
  g_editProc = (WNDPROC)SetWindowLongPtrW(g_editor, GWLP_WNDPROC, (LONG_PTR)EditProc);

  g_outhdr = CreateWindowExW(0, L"SaynaaStudioOutHdr", L"", WS_CHILD | WS_VISIBLE, 0,
                             0, 100, 34, g_main, (HMENU)(INT_PTR)IDC_OUTHDR, hInst,
                             NULL);
  g_output = CreateWindowExW(0, L"EDIT", L"",
                             WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE |
                                 ES_AUTOVSCROLL | ES_READONLY,
                             0, 0, 100, 100, g_main, (HMENU)(INT_PTR)IDC_OUTPUT,
                             hInst, NULL);
  SendMessageW(g_output, WM_SETFONT, (WPARAM)g_fConsole, TRUE);
  SendMessageW(g_output, EM_SETBKCOLOR, 0, (LPARAM)ColEditor);

  g_state = CreateWindowW(L"STATIC", L"  \u25CF idle", WS_CHILD | WS_VISIBLE, 0, 0,
                          100, 20, g_main, (HMENU)(INT_PTR)IDC_STATE, hInst, NULL);
  SendMessageW(g_state, WM_SETFONT, (WPARAM)g_fSmall, TRUE);

  g_status = CreateWindowW(L"STATIC",
                           L"  ready   |   open a .syp project or folder, press F5",
                           WS_CHILD | WS_VISIBLE, 0, 0, 100, 28, g_main,
                           (HMENU)(INT_PTR)IDC_STATUS, hInst, NULL);
  SendMessageW(g_status, WM_SETFONT, (WPARAM)g_fUI, TRUE);

  LayoutChildren();
  ShowWindow(g_main, nCmdShow);
  UpdateWindow(g_main);

  std::wstring ex = ExeDir() + L"\\examples";
  if (GetFileAttributesW(ex.c_str()) != INVALID_FILE_ATTRIBUTES) FillTree(ex);

  SetTimer(g_main, TIMER_GUT, 140, NULL);

  MSG m;
  while (GetMessageW(&m, NULL, 0, 0)) {
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
  CoUninitialize();
  return 0;
}
