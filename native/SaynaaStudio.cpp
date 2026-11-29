// ===========================================================================
//  Saynaa Studio - Tactical Native C++ IDE for the Saynaa Language (Win11)
//  Left: explorer tree (files & classes) | Right: syntax-highlighted editor
//  Bottom: live runtime console | F5 runs the current script via saynaa.exe
//  Pure Win32 + RichEdit. No frameworks. Build: zig c++ -> x86_64-windows-gnu
//  Design: dark shadcn-like palette + MT-Manager-style workflow.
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

#ifndef MSFTEDIT_CLASS
#define MSFTEDIT_CLASS L"RICHEDIT50W"
#endif
#ifndef EM_SETBKCOLOR
#define EM_SETBKCOLOR (WM_USER + 260)
#endif

// ---------------------------------------------------------------------------
// Palette (matches the shadcn dark reference + tactical accents)
// ---------------------------------------------------------------------------
static const COLORREF ColBg      = RGB(11, 12, 16);
static const COLORREF ColSide    = RGB(15, 16, 21);
static const COLORREF ColCard    = RGB(18, 19, 24);
static const COLORREF ColBorder  = RGB(38, 41, 52);
static const COLORREF ColEditor  = RGB(13, 14, 19);
static const COLORREF ColText    = RGB(228, 231, 238);
static const COLORREF ColMuted   = RGB(127, 133, 148);
static const COLORREF ColSky     = RGB(56, 189, 248);
static const COLORREF ColSkyDark = RGB(10, 62, 86);

// syntax colors
static const COLORREF SynDefault  = RGB(214, 219, 229);
static const COLORREF SynKeyword  = RGB(97, 175, 239);
static const COLORREF SynString   = RGB(206, 145, 120);
static const COLORREF SynComment  = RGB(106, 153, 85);
static const COLORREF SynNumber   = RGB(181, 206, 168);
static const COLORREF SynBuiltin  = RGB(220, 176, 255);

// control ids
#define IDB_RUN     1001
#define IDB_NEW     1002
#define IDB_OPEN    1003
#define IDB_SAVE    1004
#define IDB_SNIP    1005
#define IDB_FOLDER  1006
#define IDC_TREE    2001
#define IDC_EDITOR  2002
#define IDC_OUTPUT  2003
#define IDC_STATUS  2004
#define IDC_SIDEHDR 2005
#define IDC_OUTHDR  2006
#define WM_APP_OUTPUT (WM_APP + 1)
#define WM_APP_DONE    (WM_APP + 2)
#define TIMER_HL 1

static HINSTANCE g_hInst = NULL;
static HWND g_main = NULL, g_header = NULL, g_tree = NULL, g_editor = NULL;
static HWND g_output = NULL, g_status = NULL, g_sidehdr = NULL, g_outhdr = NULL;
static HFONT g_fUI = NULL, g_fUIBold = NULL, g_fCode = NULL, g_fConsole = NULL;
static HBRUSH g_brBg = NULL, g_brSide = NULL, g_brCard = NULL, g_brOut = NULL;
static std::wstring g_curPath;      // currently open script
static std::wstring g_root;         // explorer root folder
static int g_sideW = 290;
static int g_outH = 180;
static int g_zoom = 100;            // editor zoom percent
static WNDPROC g_editProc = NULL;

// ---------------------------------------------------------------------------
// small helpers
// ---------------------------------------------------------------------------
static HFONT MkFont(const wchar_t* face, int px, bool bold) {
  return CreateFontW(-px, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0,
                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                     CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}
static HBRUSH MkBrush(COLORREF c) { return CreateSolidBrush(c); }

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

// ---------------------------------------------------------------------------
// UTF-8 <-> UTF-16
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
  // RichEdit uses \r internally -> normalize to \n on disk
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
  UpdateWindow(g_editor);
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
    if ((c >= L'0' && c <= L'9')) {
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
  if (len > 240000) {  // keep console bounded
    SendMessageW(g_output, EM_SETSEL, 0, (LPARAM)40000);
    SendMessageW(g_output, EM_REPLACESEL, FALSE, (LPARAM)L"");
    len = GetWindowTextLengthW(g_output);
  }
  SendMessageW(g_output, EM_SETSEL, (WPARAM)-1, (LPARAM)-1);
  SendMessageW(g_output, EM_REPLACESEL, FALSE, (LPARAM)text);
  SendMessageW(g_output, EM_SCROLLCARET, 0, 0);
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
    wchar_t* heap = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, (w.size() + 1) * sizeof(wchar_t));
    if (heap) {
      lstrcpyW(heap, w.c_str());
      PostMessageW(g_main, WM_APP_OUTPUT, 0, (LPARAM)heap);
    }
  }
  WaitForSingleObject(ctx->hProc, 15000);
  DWORD code = (DWORD)-1;
  GetExitCodeProcess(ctx->hProc, &code);
  CloseHandle(ctx->hRead);
  CloseHandle(ctx->hProc);
  delete ctx;
  wchar_t* done = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, 128 * sizeof(wchar_t));
  if (done) {
    wsprintfW(done, L"\n\u2500\u2500\u2500 process finished (exit %lu) \u2500\u2500\u2500\n", code);
    PostMessageW(g_main, WM_APP_OUTPUT, 0, (LPARAM)done);
  }
  PostMessageW(g_main, WM_APP_DONE, 0, 0);
  return 0;
}

static void RunCurrent() {
  if (g_curPath.empty()) {
    AppendOutput(L"[run] no script open - open a .sa file first.\n");
    return;
  }
  // auto-save before run (MT-manager style)
  int n = GetWindowTextLengthW(g_editor);
  std::vector<wchar_t> txt(n + 2, 0);
  GetWindowTextW(g_editor, &txt[0], n + 1);
  if (!WriteFileUtf8(g_curPath, &txt[0])) {
    AppendOutput(L"[run] could not save file - aborting.\n");
    return;
  }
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
  std::wstring dir = g_curPath.substr(0, g_curPath.find_last_of(L"\\/"));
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
  // first pass: directories
  do {
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
      if (IsSkippedDir(fd.cFileName)) continue;
      if (fd.cFileName[0] == L'.') continue;
      g_treeCount++;
      std::wstring full = dir + L"\\" + fd.cFileName;
      wchar_t* heap = DupStr(full);
      wchar_t label[300];
      wsprintfW(label, L"\x25B8 %s", fd.cFileName);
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
  // second pass: files
  h = FindFirstFileW(pattern.c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
    if (fd.cFileName[0] == L'.') continue;
    DWORD64 sz = ((DWORD64)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
    if (sz > 3 * 1024 * 1024) continue;  // skip big binaries
    g_treeCount++;
    std::wstring full = dir + L"\\" + fd.cFileName;
    wchar_t* heap = DupStr(full);
    wchar_t label[300];
    wsprintfW(label, L"\x2022 %s", fd.cFileName);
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
  wsprintfW(label, L"\x25AC %s", BaseName(root).c_str());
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
// editor ops
// ---------------------------------------------------------------------------
static void UpdateTitle() {
  std::wstring t = L"Saynaa Studio";
  if (!g_curPath.empty()) t += L" \u2014 " + BaseName(g_curPath);
  SetWindowTextW(g_main, t.c_str());
}

static void OpenPath(const std::wstring& path) {
  std::wstring text;
  if (!ReadFileUtf8(path, text)) {
    AppendOutput(L"[open] cannot read: ");
    AppendOutput(path.c_str());
    AppendOutput(L"\n");
    return;
  }
  // \n -> \r for RichEdit
  for (size_t i = 0; i < text.size(); i++)
    if (text[i] == L'\n' && (i == 0 || text[i - 1] != L'\r')) text[i] = L'\r';
  SetWindowTextW(g_editor, text.c_str());
  g_curPath = path;
  UpdateTitle();
  HighlightEditor();
  wchar_t st[1024];
  wsprintfW(st, L"  %s   |   %d chars   |   F5 run   |   Ctrl+S save",
            path.c_str(), (int)text.size());
  SetWindowTextW(g_status, st);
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
    ofn.lpstrFilter = L"Saynaa script (*.sa)\0*.sa\0Layout (*.ly)\0*.ly\0All files\0*.*\0";
    ofn.lpstrDefExt = L"sa";
    std::wstring initDir = g_root.empty() ? ExeDir() : g_root;
    ofn.lpstrInitialDir = initDir.c_str();
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;
    path = file;
  }
  int n = GetWindowTextLengthW(g_editor);
  std::vector<wchar_t> txt(n + 2, 0);
  GetWindowTextW(g_editor, &txt[0], n + 1);
  if (!WriteFileUtf8(path, &txt[0])) {
    AppendOutput(L"[save] failed: ");
    AppendOutput(path.c_str());
    AppendOutput(L"\n");
    return;
  }
  g_curPath = path;
  UpdateTitle();
  wchar_t st[1024];
  wsprintfW(st, L"  saved: %s", path.c_str());
  SetWindowTextW(g_status, st);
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
  SetWindowTextW(g_editor, L"# new saynaa script\n\nprint(\"hello saynaa\")\n");
  g_curPath = L"";
  UpdateTitle();
  HighlightEditor();
}

// ---------------------------------------------------------------------------
// snippets (tactical starter pack)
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
  RECT r;
  GetWindowRect(btn, &r);
  SetForegroundWindow(g_main);
  int pick = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, r.left,
                            r.bottom + 2, 0, g_main, NULL);
  DestroyMenu(m);
  if (pick >= 1 && pick <= 4) InsertSnippet(pick - 1);
}

// ---------------------------------------------------------------------------
// tree interaction
// ---------------------------------------------------------------------------
static void OpenTreeSelection() {
  HTREEITEM h = TreeView_GetSelection(g_tree);
  if (!h) return;
  TVITEMW it;
  ZeroMemory(&it, sizeof(it));
  it.mask = TVIF_PARAM | TVIF_HANDLE;
  it.hItem = h;
  TreeView_GetItem(g_tree, &it);
  if (!it.lParam) return;
  std::wstring path = (wchar_t*)it.lParam;
  DWORD attr = GetFileAttributesW(path.c_str());
  if (attr == INVALID_FILE_ATTRIBUTES) return;
  if (attr & FILE_ATTRIBUTE_DIRECTORY) {
    TreeView_Expand(g_tree, h, TVE_TOGGLE);
    return;
  }
  OpenPath(path);
}

// ---------------------------------------------------------------------------
// header painting + owner-drawn buttons
// ---------------------------------------------------------------------------
static void DrawFlatButton(HDC dc, const RECT& r, const wchar_t* text, bool accent,
                           bool down) {
  COLORREF bg = accent ? (down ? ColSkyDark : RGB(14, 80, 112)) : (down ? RGB(28, 31, 40) : ColCard);
  HBRUSH br = MkBrush(bg);
  FillRect(dc, &r, br);
  DeleteObject(br);
  HPEN pen = CreatePen(PS_SOLID, 1, accent ? ColSky : ColBorder);
  HPEN old = (HPEN)SelectObject(dc, pen);
  Rectangle(dc, r.left, r.top, r.right, r.bottom);
  SelectObject(dc, old);
  DeleteObject(pen);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, accent ? RGB(220, 245, 255) : ColText);
  HFONT f = g_fUIBold;
  HFONT fo = (HFONT)SelectObject(dc, f);
  RECT tr = r;
  DrawTextW(dc, text, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  SelectObject(dc, fo);
}

// ---------------------------------------------------------------------------
// subclassed editor: Ctrl+S / F5 / Ctrl+wheel zoom
// ---------------------------------------------------------------------------
static LRESULT CALLBACK EditProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_CHAR && wp == 13) {
    // keep '\r' only (RichEdit style) - default is fine; passthrough
  }
  if (msg == WM_KEYDOWN) {
    if (wp == VK_F5) { RunCurrent(); return 0; }
    if (wp == 'S' && (GetKeyState(VK_CONTROL) & 0x8000)) { SaveCurrent(false); return 0; }
    if (wp == 'N' && (GetKeyState(VK_CONTROL) & 0x8000)) { NewFile(); return 0; }
    if (wp == 'O' && (GetKeyState(VK_CONTROL) & 0x8000)) { OpenFolderDialog(); return 0; }
  }
  if (msg == WM_MOUSEWHEEL && (GET_KEYSTATE_WPARAM(wp) & MK_CONTROL)) {
    short delta = GET_WHEEL_DELTA_WPARAM(wp);
    if (delta > 0 && g_zoom < 300) g_zoom += 15;
    else if (delta < 0 && g_zoom > 70) g_zoom -= 15;
    SendMessageW(g_editor, EM_SETZOOM, (WPARAM)g_zoom, (LPARAM)100);
    wchar_t st[128];
    wsprintfW(st, L"  editor zoom: %d%%", g_zoom);
    SetWindowTextW(g_status, st);
    return 0;
  }
  return CallWindowProcW(g_editProc, h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// layout
// ---------------------------------------------------------------------------
static void LayoutChildren() {
  RECT rc;
  GetClientRect(g_main, &rc);
  int W = rc.right, H = rc.bottom;
  int hdr = 52;
  int strip = 30;
  int status = 26;
  int sideH = H - hdr - g_outH - status;
  int editX = g_sideW + 6;
  int editW = W - editX;
  int outTop = H - status - g_outH;
  MoveWindow(g_header, 0, 0, W, hdr, TRUE);
  MoveWindow(g_sidehdr, 0, hdr, g_sideW, strip, TRUE);
  MoveWindow(g_tree, 0, hdr + strip, g_sideW, sideH - strip, TRUE);
  MoveWindow(g_outhdr, editX, outTop, editW, strip, TRUE);
  MoveWindow(g_editor, editX, hdr + strip, editW, outTop - hdr - strip, TRUE);
  MoveWindow(g_output, editX, outTop + strip, editW, g_outH - strip, TRUE);
  MoveWindow(g_status, 0, H - status, W, status, TRUE);
  // header buttons (children of g_main, laid over the header band)
  HWND run = GetDlgItem(g_main, IDB_RUN);
  HWND nw = GetDlgItem(g_main, IDB_NEW);
  HWND op = GetDlgItem(g_main, IDB_OPEN);
  HWND sv = GetDlgItem(g_main, IDB_SAVE);
  HWND sn = GetDlgItem(g_main, IDB_SNIP);
  HWND fo = GetDlgItem(g_main, IDB_FOLDER);
  int by = 9;
  MoveWindow(run, W - 124, by, 110, 34, TRUE);
  MoveWindow(nw, W - 124 - 80, by, 72, 34, TRUE);
  MoveWindow(op, W - 124 - 80 - 90, by, 82, 34, TRUE);
  MoveWindow(sv, W - 124 - 80 - 90 - 90, by, 82, 34, TRUE);
  MoveWindow(sn, W - 124 - 80 - 90 - 90 - 148, by, 140, 34, TRUE);
  MoveWindow(fo, g_sideW - 152, hdr + 3, 146, 24, TRUE);
  InvalidateRect(g_main, NULL, TRUE);
}

// ---------------------------------------------------------------------------
// window procs
// ---------------------------------------------------------------------------
static LRESULT CALLBACK HeaderProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    HBRUSH br = MkBrush(ColBg);
    FillRect(dc, &rc, br);
    DeleteObject(br);
    HPEN pen = CreatePen(PS_SOLID, 1, ColBorder);
    HPEN po = (HPEN)SelectObject(dc, pen);
    MoveToEx(dc, 0, rc.bottom - 1, NULL);
    LineTo(dc, rc.right, rc.bottom - 1);
    SelectObject(dc, po);
    DeleteObject(pen);
    // brand
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ColText);
    HFONT f1 = MkFont(L"Segoe UI", 20, true);
    HFONT o1 = (HFONT)SelectObject(dc, f1);
    TextOutW(dc, 16, 12, L"\x26A1 SAYNAA STUDIO", 16);
    SelectObject(dc, o1);
    DeleteObject(f1);
    SetTextColor(dc, ColMuted);
    HFONT f2 = MkFont(L"Segoe UI", 12, false);
    HFONT o2 = (HFONT)SelectObject(dc, f2);
    TextOutW(dc, 268, 20, L"native c++ tactical ide \u2014 windows 11", 36);
    SelectObject(dc, o2);
    DeleteObject(f2);
    SetTextColor(dc, ColSky);
    HFONT f3 = MkFont(L"Consolas", 12, true);
    HFONT o3 = (HFONT)SelectObject(dc, f3);
    RECT rr = { rc.right - 60, 18, rc.right - 10, 40 };
    DrawTextW(dc, L"F5", -1, &rr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, o3);
    DeleteObject(f3);
    EndPaint(h, &ps);
    return 0;
  }
  return DefWindowProcW(h, msg, wp, lp);
}

static LRESULT CALLBACK MainProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_CREATE:
      break;
    case WM_SIZE:
      LayoutChildren();
      return 0;
    case WM_ERASEBKGND: {
      HDC dc = (HDC)wp;
      RECT rc;
      GetClientRect(h, &rc);
      HBRUSH br = MkBrush(ColBg);
      FillRect(dc, &rc, br);
      DeleteObject(br);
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
        bool accent = (di->CtlID == IDB_RUN);
        bool down = (di->itemState & ODS_SELECTED) != 0;
        wchar_t txt[64] = L"";
        GetWindowTextW(di->hwndItem, txt, 64);
        DrawFlatButton(di->hDC, di->rcItem, txt, accent, down);
        if (di->itemState & ODS_FOCUS) {
          // no ugly focus rect
        }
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
      else if (id == IDB_OPEN && code == BN_CLICKED) {
        OPENFILENAMEW ofn;
        ZeroMemory(&ofn, sizeof(ofn));
        wchar_t file[MAX_PATH] = L"";
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = h;
        ofn.lpstrFile = file;
        ofn.nMaxFile = MAX_PATH;
        ofn.lpstrFilter = L"Saynaa script (*.sa)\0*.sa\0Layout (*.ly)\0*.ly\0All\0*.*\0";
        std::wstring initDir = g_root.empty() ? ExeDir() : g_root;
        ofn.lpstrInitialDir = initDir.c_str();
        ofn.Flags = OFN_FILEMUSTEXIST;
        if (GetOpenFileNameW(&ofn)) {
          OpenPath(file);
          std::wstring dir = std::wstring(file).substr(
              0, std::wstring(file).find_last_of(L"\\/"));
          FillTree(dir);
        }
      } else if (id == IDB_SNIP && code == BN_CLICKED) {
        ShowSnippetsMenu((HWND)lp);
      } else if (id == IDB_FOLDER && code == BN_CLICKED) {
        OpenFolderDialog();
      } else if (id == IDC_EDITOR && code == EN_CHANGE) {
        SetTimer(h, TIMER_HL, 350, NULL);
      }
      break;
    }
    case WM_TIMER:
      if (wp == TIMER_HL) {
        KillTimer(h, TIMER_HL);
        HighlightEditor();
      }
      return 0;
    case WM_NOTIFY: {
      NMHDR* nm = (NMHDR*)lp;
      if (nm->idFrom == IDC_TREE && nm->code == NM_DBLCLK) {
        OpenTreeSelection();
        return 0;
      }
      if (nm->idFrom == IDC_TREE && nm->code == TVN_DELETEITEM) {
        NMTREEVIEW* ntv = (NMTREEVIEW*)lp;
        if (ntv->itemOld.lParam)
          HeapFree(GetProcessHeap(), 0, (void*)ntv->itemOld.lParam);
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
      SetForegroundWindow(h);
      return 0;
    }
    case WM_LBUTTONDOWN: {
      int x = GET_X_LPARAM(lp);
      int y = GET_Y_LPARAM(lp);
      RECT rc;
      GetClientRect(h, &rc);
      if (y > 52 && y < rc.bottom - g_outH - 26 && x >= g_sideW - 2 && x <= g_sideW + 6) {
        SetCapture(h);
        return 0;
      }
      break;
    }
    case WM_MOUSEMOVE: {
      if (GetCapture() == h) {
        int x = GET_X_LPARAM(lp);
        if (x > 180 && x < 520) {
          g_sideW = x;
          LayoutChildren();
        }
      }
      break;
    }
    case WM_LBUTTONUP:
      if (GetCapture() == h) ReleaseCapture();
      break;
    case WM_DROPFILES: {
      HDROP drop = (HDROP)wp;
      wchar_t file[MAX_PATH] = L"";
      if (DragQueryFileW(drop, 0, file, MAX_PATH)) {
        OpenPath(file);
        std::wstring dir = std::wstring(file).substr(
            0, std::wstring(file).find_last_of(L"\\/"));
        FillTree(dir);
      }
      DragFinish(drop);
      return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN: {
      HDC dc = (HDC)wp;
      HWND ctl = (HWND)lp;
      SetBkMode(dc, TRANSPARENT);
      if (ctl == g_output) {
        SetTextColor(dc, RGB(150, 190, 150));
        SetBkColor(dc, ColBg);
        return (LRESULT)g_brOut;
      }
      if (ctl == g_status || ctl == g_sidehdr || ctl == g_outhdr) {
        SetTextColor(dc, ColMuted);
        SetBkColor(dc, ColSide);
        return (LRESULT)g_brSide;
      }
      if (ctl == g_tree) {
        SetTextColor(dc, ColText);
        SetBkColor(dc, ColSide);
        return (LRESULT)g_brSide;
      }
      SetTextColor(dc, ColText);
      SetBkColor(dc, ColBg);
      return (LRESULT)g_brBg;
    }
    case WM_GETMINMAXINFO: {
      MINMAXINFO* mmi = (MINMAXINFO*)lp;
      mmi->ptMinTrackSize.x = 900;
      mmi->ptMinTrackSize.y = 600;
      return 0;
    }
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// buttons factory
// ---------------------------------------------------------------------------
static HWND MkBtn(HWND parent, int id, const wchar_t* text, int x, int y, int w,
                  int hbtn, bool accent) {
  HWND b = CreateWindowW(L"BUTTON", text,
                         WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | BS_PUSHBUTTON,
                         x, y, w, hbtn, parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
  SendMessageW(b, WM_SETFONT, (WPARAM)g_fUIBold, TRUE);
  (void)accent;
  return b;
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
  HMODULE hMsft = LoadLibraryW(L"MsftEdit.dll");
  if (!hMsft) return 1;
  DragAcceptFiles(NULL, TRUE);  // process-level default; re-enabled on main

  g_fUI = MkFont(L"Segoe UI", 14, false);
  g_fUIBold = MkFont(L"Segoe UI", 14, true);
  g_fCode = MkFont(L"Consolas", 16, false);
  g_fConsole = MkFont(L"Consolas", 13, false);
  g_brBg = MkBrush(ColBg);
  g_brSide = MkBrush(ColSide);
  g_brCard = MkBrush(ColCard);
  g_brOut = MkBrush(ColBg);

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

  g_main = CreateWindowExW(WS_EX_APPWINDOW, L"SaynaaStudioMain",
                           L"Saynaa Studio \u2014 native c++ tactical ide",
                           WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1280,
                           860, NULL, NULL, hInst, NULL);
  DragAcceptFiles(g_main, TRUE);

  g_header = CreateWindowExW(0, L"SaynaaStudioHeader", L"", WS_CHILD | WS_VISIBLE, 0,
                             0, 100, 52, g_main, NULL, hInst, NULL);

  // header buttons
  MkBtn(g_main, IDB_RUN, L"\x25B6  RUN", 0, 0, 110, 36, true);
  MkBtn(g_main, IDB_NEW, L"NEW", 0, 0, 74, 36, false);
  MkBtn(g_main, IDB_OPEN, L"OPEN", 0, 0, 84, 36, false);
  MkBtn(g_main, IDB_SAVE, L"SAVE", 0, 0, 84, 36, false);
  MkBtn(g_main, IDB_SNIP, L"SNIPPETS \x25BE", 0, 0, 130, 36, false);

  // sidebar strip
  g_sidehdr = CreateWindowW(L"STATIC", L"  EXPLORER \u2014 files & classes",
                            WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 100, 30, g_main,
                            (HMENU)(INT_PTR)IDC_SIDEHDR, hInst, NULL);
  SendMessageW(g_sidehdr, WM_SETFONT, (WPARAM)g_fUIBold, TRUE);

  // tree
  g_tree = CreateWindowExW(WS_EX_CLIENTEDGE, WC_TREEVIEWW, L"",
                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_HASLINES |
                               TVS_HASBUTTONS | TVS_SHOWSELALWAYS | TVS_LINESATROOT,
                           0, 0, 100, 100, g_main, (HMENU)(INT_PTR)IDC_TREE, hInst,
                           NULL);
  TreeView_SetBkColor(g_tree, ColSide);
  TreeView_SetTextColor(g_tree, ColText);
  SendMessageW(g_tree, WM_SETFONT, (WPARAM)g_fUI, TRUE);

  // explorer folder button (small, top-right of sidebar strip)
  MkBtn(g_main, IDB_FOLDER, L"OPEN FOLDER", 0, 0, 150, 24, false);

  // editor
  g_editor = CreateWindowExW(0, MSFTEDIT_CLASS, L"# saynaa studio\n# open a file from the explorer, or press SNIPPETS\n",
                             WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL |
                                 ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL |
                                 ES_WANTRETURN | ES_NOHIDESEL,
                             0, 0, 100, 100, g_main, (HMENU)(INT_PTR)IDC_EDITOR,
                             hInst, NULL);
  SendMessageW(g_editor, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE);
  SendMessageW(g_editor, EM_SETBKCOLOR, 0, (LPARAM)ColEditor);
  CHARFORMAT2W cf;
  ZeroMemory(&cf, sizeof(cf));
  cf.cbSize = sizeof(cf);
  cf.dwMask = CFM_COLOR | CFM_FACE | CFM_SIZE;
  cf.crTextColor = SynDefault;
  cf.yHeight = 320;  // 16pt (yHeight unit = 1/20 pt)
  lstrcpyW(cf.szFaceName, L"Consolas");
  SendMessageW(g_editor, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
  SendMessageW(g_editor, EM_SETOPTIONS, ECOOP_OR, ECO_NOHIDESEL);
  g_editProc = (WNDPROC)SetWindowLongPtrW(g_editor, GWLP_WNDPROC, (LONG_PTR)EditProc);

  // output strip + console
  g_outhdr = CreateWindowW(L"STATIC", L"  OUTPUT \u2014 saynaa runtime (auto-run on F5)",
                           WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 100, 30, g_main,
                           (HMENU)(INT_PTR)IDC_OUTHDR, hInst, NULL);
  SendMessageW(g_outhdr, WM_SETFONT, (WPARAM)g_fUIBold, TRUE);
  g_output = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                             WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE |
                                 ES_AUTOVSCROLL | ES_READONLY,
                             0, 0, 100, 100, g_main, (HMENU)(INT_PTR)IDC_OUTPUT,
                             hInst, NULL);
  SendMessageW(g_output, WM_SETFONT, (WPARAM)g_fConsole, TRUE);
  SendMessageW(g_output, EM_SETBKCOLOR, 0, (LPARAM)ColBg);
  SendMessageW(g_output, EM_SETLIMITTEXT, 0, 0);

  // status
  g_status = CreateWindowW(L"STATIC",
                           L"  ready   |   open a folder, double-click a script, press F5",
                           WS_CHILD | WS_VISIBLE | SS_LEFT, 0, 0, 100, 26, g_main,
                           (HMENU)(INT_PTR)IDC_STATUS, hInst, NULL);
  SendMessageW(g_status, WM_SETFONT, (WPARAM)g_fUI, TRUE);

  LayoutChildren();
  ShowWindow(g_main, nCmdShow);
  UpdateWindow(g_main);

  // auto-load examples folder shipped next to the exe
  std::wstring ex = ExeDir() + L"\\examples";
  if (GetFileAttributesW(ex.c_str()) != INVALID_FILE_ATTRIBUTES) FillTree(ex);

  MSG m;
  while (GetMessageW(&m, NULL, 0, 0)) {
    if (IsDialogMessageW(g_main, &m)) continue;
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
  CoUninitialize();
  return 0;
}
