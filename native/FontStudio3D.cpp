// ============================================================================
//  FontStudio 3D (فونت‌نگار سه‌بعدی) - v1.0 Portable Windows 11 Edition
//  Real Persian & English Font Changer + Exact-Font Direct Chat Sender
//  + Draggable 3D Embossed Floating Orb on Minimize
//
//  Architecture:
//   1. 16 Embedded Real OpenType/TrueType Fonts (10 Persian + 6 English)
//      decompressed in-memory via miniz & registered privately in Win32 GDI/Uniscribe.
//      Sent as 2x-supersampled 32-bit Transparent PNG / Styled 3D Cards via
//      Clipboard ("PNG" + CF_DIBV5 + CF_BITMAP) + automatic Paste/Send to active chat,
//      guaranteeing 100% EXACT font preservation in Telegram, WhatsApp, Discord, Web!
//   2. 24 True Unicode Text Fonts (12 Persian/Bilingual + 12 English/Bilingual)
//      with hole-free UTF-32 Mathematical tables & smart Persian cursive Kashida/Swash
//      shaping. Previewed honestly in Segoe UI so what you see is 100% what sends!
//   3. Per-pixel 32-bit ARGB Layered Floating 3D Embossed Orb (UpdateLayeredWindow)
//      with real analytical sphere lighting, gold-pearl 3D relief monogram, breathing
//      aura, smooth multi-monitor drag, click-to-restore, and tray safety icon.
// ============================================================================

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <psapi.h>
#include <mmsystem.h>

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <math.h>

#include <string>
#include <vector>
#include <algorithm>

#include "third_party/miniz/miniz.h"
#include "third_party/webp/encode.h"
#include "FontStudioFontsBlob.h"

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR 36
#endif

// ============================================================================
//  Color Palette (Obsidian Royal Dark UI)
// ============================================================================
static const COLORREF CLR_BG_MAIN      = RGB(15, 17, 26);    // #0F111A
static const COLORREF CLR_BG_TOPBAR    = RGB(20, 23, 36);    // #141724
static const COLORREF CLR_BG_PANEL     = RGB(23, 26, 40);    // #171A28
static const COLORREF CLR_BG_CARD      = RGB(30, 34, 52);    // #1E2234
static const COLORREF CLR_BG_CARD_HOV  = RGB(38, 44, 68);    // #262C44
static const COLORREF CLR_BG_CARD_SEL  = RGB(42, 38, 78);    // #2A264E
static const COLORREF CLR_BG_EDIT      = RGB(20, 23, 35);    // #141723
static const COLORREF CLR_BORDER       = RGB(48, 54, 82);    // #303652
static const COLORREF CLR_ACCENT       = RGB(114, 90, 242);  // #725AF2
static const COLORREF CLR_ACCENT_CYAN  = RGB(0, 210, 255);   // #00D2FF
static const COLORREF CLR_ACCENT_GREEN = RGB(16, 196, 130);  // #10C482
static const COLORREF CLR_ACCENT_GOLD  = RGB(245, 189, 31);  // #F5BD1F
static const COLORREF CLR_TEXT_MAIN    = RGB(242, 245, 255); // #F2F5FF
static const COLORREF CLR_TEXT_DIM     = RGB(150, 160, 192); // #96A0C0
static const COLORREF CLR_TEXT_MUTED   = RGB(105, 115, 148); // #697394

// ============================================================================
//  Data Structures
// ============================================================================
struct RGBAImage {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> rgba;       // Straight RGBA (4 bytes/px) for PNG export
    std::vector<uint32_t> bgraPremul; // Premultiplied BGRA for GDI AlphaBlend / DIB
};

struct SentItem {
    bool isImage = false;
    std::wstring label;
    std::wstring targetInfo;
    std::wstring timeStr;
    std::wstring unicodeText;
    RGBAImage img;
};

enum TabMode {
    TAB_REAL_TTF = 0,     // 16 Real Embedded OpenType/TrueType Fonts (exact PNG/Sticker send)
    TAB_UNICODE_TEXT = 1  // 24 True Unicode Text Fonts (exact plain-text Unicode send)
};

enum LangFilter {
    FILTER_ALL = 0,
    FILTER_PERSIAN = 1,
    FILTER_ENGLISH = 2
};

struct HitZone {
    int id;
    RECT rc;
};

enum ZoneID {
    Z_NONE = 0,
    Z_BTN_FLOAT_ORB,
    Z_TOGGLE_AUTOSEND,
    Z_TOGGLE_AUTOENTER,
    Z_TOGGLE_TOPMOST,
    Z_TOGGLE_ENTERSEND,
    Z_TAB_TTF,
    Z_TAB_UNICODE,
    Z_FILT_ALL,
    Z_FILT_FA,
    Z_FILT_EN,
    Z_BTN_CLEAR,
    Z_BTN_SAMPLE,
    Z_THEME_0,
    Z_THEME_1,
    Z_THEME_2,
    Z_THEME_3,
    Z_THEME_4,
    Z_FSIZE_DEC,
    Z_FSIZE_INC,
    Z_BTN_SEND_MAIN,
    Z_BTN_COPY_MAIN,
    Z_BTN_EXTRA_ACT,
    Z_CARD_BASE = 1000 // 1000 + visible card index
};

// Tray & Timer IDs
#define WM_TRAYICON          (WM_APP + 10)
#define TIMER_TRACK_TARGET   1
#define TIMER_ORB_ANIM       2
#define TIMER_FLASH_STATUS   3
#define HOTKEY_TOGGLE_ID     9001

#define IDM_ORB_RESTORE      4001
#define IDM_ORB_SNAP_RIGHT   4002
#define IDM_ORB_EXIT         4003

// ============================================================================
//  Globals
// ============================================================================
static HINSTANCE g_hInst = NULL;
static HWND      g_hwndMain = NULL;
static HWND      g_hwndEdit = NULL;
static HWND      g_hwndOrb  = NULL;
static WNDPROC   g_origEditProc = NULL;

static int       g_dpi = 96;
static TabMode   g_tabMode = TAB_REAL_TTF;
static LangFilter g_langFilter = FILTER_ALL;
static int       g_selTTF = 0;         // 0..15
static int       g_selUnicode = 0;     // 0..23
static int       g_visualTheme = 0;    // 0..4 for Real TTF rendering
static int       g_fontSizePt = 40;    // 22..72

static bool      g_autoPasteToChat = true;
static bool      g_autoPressEnter  = true;
static bool      g_alwaysOnTop     = true;
static bool      g_enterKeySends   = true;

static int       g_scrollY = 0;
static int       g_maxScrollY = 0;
static RECT      g_rcFontList = {};
static std::vector<int> g_filteredIndices;
static std::vector<HitZone> g_hitZones;
static int       g_hoverZone = Z_NONE;
static int       g_downZone  = Z_NONE;

static std::wstring g_inputText = L"سلام رفیق چطوری؟ ✨ Font 3D";
static RGBAImage    g_livePreviewImg;
static bool         g_previewDirty = true;

static HWND         g_targetHwnd = NULL;
static std::wstring g_targetProcLower;
static std::wstring g_targetTitle = L"در انتظار انتخاب پنجره چت (تلگرام / واتساپ / وب)";
static std::wstring g_statusMsg = L"آماده ارسال دقیق فونت فارسی و انگلیسی | میانبر سراسری: Ctrl+Shift+F";
static DWORD        g_flashUntilTick = 0;
static std::wstring g_flashBanner;

static std::vector<SentItem> g_sentFeed;
static HBRUSH    g_brEditBg = NULL;
static UINT      g_cfPng = 0;

// Loaded embedded font handles
static std::vector<HANDLE>       g_memFontHandles;
static std::vector<std::wstring> g_tempFontFiles;
static uint8_t*                  g_uncompressedFontPack = NULL;

// Floating 3D Orb state
static bool      g_isMinimizedToOrb = false;
static int       g_orbX = -1;
static int       g_orbY = -1;
static int       g_orbSizePx = 96;
static bool      g_orbHover = false;
static bool      g_orbPressed = false;
static bool      g_orbDragging = false;
static POINT     g_orbDragStartMouse = {};
static POINT     g_orbDragStartWin = {};
static float     g_orbPhase = 0.0f;
static std::vector<uint8_t> g_orbEmblemMask; // 128x128 pre-rendered emblem heightfield

static NOTIFYICONDATAW g_nid = {};
static bool g_trayAdded = false;

static int ScaleDPI(int px) { return MulDiv(px, g_dpi, 96); }

// ============================================================================
//  Win11 Dark Menus via uxtheme Ordinals 135 & 136 (Separate Typedefs!)
// ============================================================================
static void EnableWin11DarkMode(HWND hwnd) {
    HMODULE hUx = LoadLibraryW(L"uxtheme.dll");
    if (hUx) {
        typedef int  (WINAPI *SetPreferredAppModeFn)(int);
        typedef void (WINAPI *FlushMenuThemesFn)(void);
        SetPreferredAppModeFn pSetMode = (SetPreferredAppModeFn)GetProcAddress(hUx, MAKEINTRESOURCEA(135));
        FlushMenuThemesFn     pFlush   = (FlushMenuThemesFn)GetProcAddress(hUx, MAKEINTRESOURCEA(136));
        if (pSetMode) pSetMode(2); // ForceDark
        if (pFlush)   pFlush();
    }
    HMODULE hDwm = LoadLibraryW(L"dwmapi.dll");
    if (hDwm && hwnd) {
        typedef HRESULT (WINAPI *DwmSetAttrFn)(HWND, DWORD, LPCVOID, DWORD);
        DwmSetAttrFn pSet = (DwmSetAttrFn)GetProcAddress(hDwm, "DwmSetWindowAttribute");
        if (pSet) {
            BOOL dark = TRUE;
            pSet(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
            DWORD corner = 2; // DWMWCP_ROUND
            pSet(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
            COLORREF capClr = CLR_BG_TOPBAR;
            COLORREF brdClr = RGB(58, 64, 98);
            COLORREF txtClr = CLR_TEXT_MAIN;
            pSet(hwnd, DWMWA_CAPTION_COLOR, &capClr, sizeof(capClr));
            pSet(hwnd, DWMWA_BORDER_COLOR, &brdClr, sizeof(brdClr));
            pSet(hwnd, DWMWA_TEXT_COLOR, &txtClr, sizeof(txtClr));
        }
    }
}

// ============================================================================
//  Decompress & Register All 16 Real Persian/English TTF Fonts
// ============================================================================
static void LoadEmbeddedFonts() {
    mz_ulong rawLen = (mz_ulong)g_fontRawTotalSize;
    g_uncompressedFontPack = (uint8_t*)malloc(rawLen);
    if (!g_uncompressedFontPack) return;

    int st = mz_uncompress(g_uncompressedFontPack, &rawLen, g_fontCompBlob, (mz_ulong)g_fontCompSize);
    if (st != MZ_OK) {
        free(g_uncompressedFontPack);
        g_uncompressedFontPack = NULL;
        return;
    }

    wchar_t tempDir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tempDir);
    std::wstring cacheDir = std::wstring(tempDir) + L"FontStudio3D_FontsCache";
    CreateDirectoryW(cacheDir.c_str(), NULL);

    for (int i = 0; i < g_embeddedFontCount; ++i) {
        const EmbeddedFontMeta& m = g_embeddedFonts[i];
        if (m.offset + m.length > rawLen) continue;
        const uint8_t* ptr = g_uncompressedFontPack + m.offset;

        // 1) Register directly in GDI memory
        DWORD numAdded = 0;
        HANDLE hMem = AddFontMemResourceEx((PVOID)ptr, m.length, 0, &numAdded);
        if (hMem) g_memFontHandles.push_back(hMem);

        // 2) Also register private temp file for full Windows 11 Uniscribe / GSUB / GPOS shaping
        wchar_t wFile[128] = {};
        MultiByteToWideChar(CP_UTF8, 0, m.fileName, -1, wFile, 127);
        std::wstring fullPath = cacheDir + L"\\" + wFile;

        DWORD attr = GetFileAttributesW(fullPath.c_str());
        bool needWrite = true;
        if (attr != INVALID_FILE_ATTRIBUTES) {
            HANDLE hfCheck = CreateFileW(fullPath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
            if (hfCheck != INVALID_HANDLE_VALUE) {
                DWORD sz = GetFileSize(hfCheck, NULL);
                CloseHandle(hfCheck);
                if (sz == m.length) needWrite = false;
            }
        }
        if (needWrite) {
            HANDLE hf = CreateFileW(fullPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hf != INVALID_HANDLE_VALUE) {
                DWORD wr = 0;
                WriteFile(hf, ptr, m.length, &wr, NULL);
                CloseHandle(hf);
            }
        }
        if (AddFontResourceExW(fullPath.c_str(), FR_PRIVATE, 0) > 0) {
            g_tempFontFiles.push_back(fullPath);
        }
    }
}

static void UnloadEmbeddedFonts() {
    for (const auto& p : g_tempFontFiles) {
        RemoveFontResourceExW(p.c_str(), FR_PRIVATE, 0);
    }
    g_tempFontFiles.clear();
    for (HANDLE h : g_memFontHandles) {
        RemoveFontMemResourceEx(h);
    }
    g_memFontHandles.clear();
    if (g_uncompressedFontPack) {
        free(g_uncompressedFontPack);
        g_uncompressedFontPack = NULL;
    }
}

// ============================================================================
//  True Unicode Font Engine (24 Bilingual Persian + English Styles)
//  Hole-free UTF-32 Mathematical Alphabets + Contextual Persian Cursive Shaper
// ============================================================================
static void AppendUTF32(std::wstring& out, uint32_t cp) {
    if (cp <= 0xFFFF) {
        out.push_back((wchar_t)cp);
    } else {
        cp -= 0x10000;
        out.push_back((wchar_t)(0xD800 + (cp >> 10)));
        out.push_back((wchar_t)(0xDC00 + (cp & 0x3FF)));
    }
}

enum LatinAlphabet {
    LAT_NONE = 0,
    LAT_BOLD_SERIF,
    LAT_ITALIC_SERIF,
    LAT_BOLD_ITALIC_SERIF,
    LAT_SCRIPT_BOLD,
    LAT_SCRIPT_LIGHT,
    LAT_FRAKTUR_BOLD,
    LAT_FRAKTUR_LIGHT,
    LAT_DOUBLE_STRUCK,
    LAT_SANS_BOLD,
    LAT_SANS_BOLD_ITALIC,
    LAT_MONOSPACE,
    LAT_SMALL_CAPS,
    LAT_CIRCLED_DARK,
    LAT_SQUARED_BLOCK,
    LAT_FULLWIDTH
};

static uint32_t MapLatinChar(wchar_t c, LatinAlphabet mode) {
    if (mode == LAT_NONE) return (uint32_t)c;

    static const uint32_t kSmallCaps[26] = {
        0x1D00,0x0299,0x1D04,0x1D05,0x1D07,0xA730,0x0262,0x029C,0x026A,0x1D0A,
        0x1D0B,0x029F,0x1D0D,0x0274,0x1D0F,0x1D18,0x01EB,0x0280,0xA731,0x1D1B,
        0x1D1C,0x1D20,0x1D21,0x0078,0x028F,0x1D22
    };
    static const uint32_t kScriptLightUpper[26] = {
        0x1D49C,0x212C,0x1D49E,0x1D49F,0x2130,0x2131,0x1D4A2,0x210B,0x2110,0x1D4A5,
        0x1D4A6,0x2112,0x2133,0x1D4A9,0x1D4AA,0x1D4AB,0x1D4AC,0x211B,0x1D4AE,0x1D4AF,
        0x1D4B0,0x1D4B1,0x1D4B2,0x1D4B3,0x1D4B4,0x1D4B5
    };
    static const uint32_t kScriptLightLower[26] = {
        0x1D4B6,0x1D4B7,0x1D4B8,0x1D4B9,0x212F,0x1D4BB,0x210A,0x1D4BD,0x1D4BE,0x1D4BF,
        0x1D4C0,0x1D4C1,0x1D4C2,0x1D4C3,0x2134,0x1D4C5,0x1D4C6,0x1D4C7,0x1D4C8,0x1D4C9,
        0x1D4CA,0x1D4CB,0x1D4CC,0x1D4CD,0x1D4CE,0x1D4CF
    };
    static const uint32_t kFrakturLightUpper[26] = {
        0x1D504,0x1D505,0x212D,0x1D507,0x1D508,0x1D509,0x1D50A,0x210C,0x2111,0x1D50D,
        0x1D50E,0x1D50F,0x1D510,0x1D511,0x1D512,0x1D513,0x1D514,0x211C,0x1D516,0x1D517,
        0x1D518,0x1D519,0x1D51A,0x1D51B,0x1D51C,0x2128
    };
    static const uint32_t kDoubleUpper[26] = {
        0x1D538,0x1D539,0x2102,0x1D53B,0x1D53C,0x1D53D,0x1D53E,0x210D,0x1D540,0x1D541,
        0x1D542,0x1D543,0x1D544,0x2115,0x1D546,0x2119,0x211A,0x211D,0x1D54A,0x1D54B,
        0x1D54C,0x1D54D,0x1D54E,0x1D54F,0x1D550,0x2124
    };

    if (c >= L'A' && c <= L'Z') {
        int i = c - L'A';
        switch (mode) {
            case LAT_BOLD_SERIF:        return 0x1D400 + i;
            case LAT_ITALIC_SERIF:      return 0x1D434 + i;
            case LAT_BOLD_ITALIC_SERIF: return 0x1D468 + i;
            case LAT_SCRIPT_BOLD:       return 0x1D4D0 + i;
            case LAT_SCRIPT_LIGHT:      return kScriptLightUpper[i];
            case LAT_FRAKTUR_BOLD:      return 0x1D56C + i;
            case LAT_FRAKTUR_LIGHT:     return kFrakturLightUpper[i];
            case LAT_DOUBLE_STRUCK:     return kDoubleUpper[i];
            case LAT_SANS_BOLD:         return 0x1D5D4 + i;
            case LAT_SANS_BOLD_ITALIC:  return 0x1D63C + i;
            case LAT_MONOSPACE:         return 0x1D670 + i;
            case LAT_SMALL_CAPS:        return kSmallCaps[i];
            case LAT_CIRCLED_DARK:      return 0x1F150 + i;
            case LAT_SQUARED_BLOCK:     return 0x1F170 + i;
            case LAT_FULLWIDTH:         return 0xFF21 + i;
            default: break;
        }
    }
    if (c >= L'a' && c <= L'z') {
        int i = c - L'a';
        switch (mode) {
            case LAT_BOLD_SERIF:        return 0x1D41A + i;
            case LAT_ITALIC_SERIF:      return (i == 7) ? 0x210E : (0x1D44E + i);
            case LAT_BOLD_ITALIC_SERIF: return 0x1D482 + i;
            case LAT_SCRIPT_BOLD:       return 0x1D4EA + i;
            case LAT_SCRIPT_LIGHT:      return kScriptLightLower[i];
            case LAT_FRAKTUR_BOLD:      return 0x1D586 + i;
            case LAT_FRAKTUR_LIGHT:     return 0x1D51E + i;
            case LAT_DOUBLE_STRUCK:     return 0x1D552 + i;
            case LAT_SANS_BOLD:         return 0x1D5EE + i;
            case LAT_SANS_BOLD_ITALIC:  return 0x1D656 + i;
            case LAT_MONOSPACE:         return 0x1D68A + i;
            case LAT_SMALL_CAPS:        return kSmallCaps[i];
            case LAT_CIRCLED_DARK:      return 0x1F150 + i;
            case LAT_SQUARED_BLOCK:     return 0x1F170 + i;
            case LAT_FULLWIDTH:         return 0xFF41 + i;
            default: break;
        }
    }
    if (c >= L'0' && c <= L'9') {
        int d = c - L'0';
        switch (mode) {
            case LAT_BOLD_SERIF:
            case LAT_BOLD_ITALIC_SERIF:
            case LAT_SCRIPT_BOLD:
            case LAT_FRAKTUR_BOLD:      return 0x1D7CE + d;
            case LAT_DOUBLE_STRUCK:     return 0x1D7D8 + d;
            case LAT_SANS_BOLD:
            case LAT_SANS_BOLD_ITALIC:  return 0x1D7EC + d;
            case LAT_MONOSPACE:         return 0x1D7F6 + d;
            case LAT_FULLWIDTH:         return 0xFF10 + d;
            default: break;
        }
    }
    return (uint32_t)c;
}

// Persian Cursive Contextual Helpers
static bool IsPersianDualJoiner(wchar_t c) {
    static const wchar_t* kDual = L"بپتثجچحخسشصضطظعغفقکڪكگلمنهہھیيئ";
    return (c != 0 && wcschr(kDual, c) != NULL);
}

static bool IsPersianRightJoiner(wchar_t c) {
    if (IsPersianDualJoiner(c)) return true;
    static const wchar_t* kRightOnly = L"اآأإدذرزژوؤةے";
    return (c != 0 && wcschr(kRightOnly, c) != NULL);
}

static bool IsPersianLetter(wchar_t c) {
    return IsPersianRightJoiner(c) || (c == L'ء');
}

static bool CanInsertKashida(wchar_t cur, wchar_t nxt) {
    if (!IsPersianDualJoiner(cur) || !IsPersianRightJoiner(nxt)) return false;
    // Never break Lam-Alef ligature!
    if (cur == L'ل' && (nxt == L'ا' || nxt == L'آ' || nxt == L'أ' || nxt == L'إ')) return false;
    return true;
}

struct UnicodeStyleSpec {
    const wchar_t* title;
    const wchar_t* badge;
    int langGroup; // 1 = Persian focus, 2 = English focus
    LatinAlphabet latinMode;
    int persianMode; // 0..11
    const wchar_t* prefix;
    const wchar_t* suffix;
};

static const UnicodeStyleSpec g_unicodeStyles[24] = {
    // 12 Persian-first (also transforms English!)
    { L"کشیده خوشنویسی اصیل",       L"متن یونیکد فارسی",  1, LAT_BOLD_SERIF,        1,  L"",          L"" },
    { L"شکسته و کشیده سلطنتی",      L"ڪـشـیـده + ے",      1, LAT_SCRIPT_BOLD,       2,  L"",          L"" },
    { L"معرب و تذهیب شاهانه",       L"اعراب هنری",        1, LAT_BOLD_ITALIC_SERIF, 3,  L"۞ ",        L" ۞" },
    { L"ابریشمی بال‌دار لوکس",       L"کشیده بلند",        1, LAT_SCRIPT_BOLD,       4,  L"༺ ",        L" ༻" },
    { L"حروف مجزای معماری",         L"مینیمال مدرن",      1, LAT_SMALL_CAPS,        5,  L"",          L"" },
    { L"فانتزی دوچشمی و کاف",       L"خوش‌فرم چت",        1, LAT_SANS_BOLD,         6,  L"✦ ",        L" ✦" },
    { L"زیرخط‌دار پیوسته",           L"خط ممتد زیر",       1, LAT_SANS_BOLD,         7,  L"",          L"" },
    { L"تاج‌دار امپراتوری",          L"تاج و نشان",        1, LAT_BOLD_SERIF,        8,  L"♛ ",        L" ♛" },
    { L"خط‌خورده فانتزی",            L"استایل خاص",        1, LAT_SANS_BOLD_ITALIC,  9,  L"",          L"" },
    { L"دوخطی بالای حروف",          L"تایپوگرافی خطی",    1, LAT_MONOSPACE,         10, L"",          L"" },
    { L"کادردار الماسی",            L"بیو و کپشن",        1, LAT_BOLD_SERIF,        11, L"『 ✦ ",     L" ✦ 』" },
    { L"براکت ریاضی نئون",          L"مدرن گیمینگ",       1, LAT_SANS_BOLD_ITALIC,  12, L"⟦ ",        L" ⟧" },

    // 12 English-first (also transforms Persian!)
    { L"Royal Script Calligraphy",  L"کالیگرافی یونیکد",  2, LAT_SCRIPT_BOLD,       2,  L"",          L"" },
    { L"Fine Chancery Script",      L"دست‌نویس ظریف",     2, LAT_SCRIPT_LIGHT,      1,  L"",          L"" },
    { L"Gothic Fraktur Bold",       L"گوتیک سلطنتی",      2, LAT_FRAKTUR_BOLD,      2,  L"",          L"" },
    { L"Medieval Gothic Classic",   L"گوتیک کلاسیک",      2, LAT_FRAKTUR_LIGHT,     1,  L"",          L"" },
    { L"Bold Serif Luxury",         L"سریف ضخیم",         2, LAT_BOLD_SERIF,        1,  L"",          L"" },
    { L"Bold Italic Editorial",     L"ایتالیک لوکس",      2, LAT_BOLD_ITALIC_SERIF, 2,  L"",          L"" },
    { L"Double-Struck Blackboard",  L"دوخطی توخالی",      2, LAT_DOUBLE_STRUCK,     1,  L"",          L"" },
    { L"Modern Sans Bold",          L"سنس مدرن",          2, LAT_SANS_BOLD,         1,  L"",          L"" },
    { L"Dynamic Sans Italic",       L"سنس ایتالیک",       2, LAT_SANS_BOLD_ITALIC,  2,  L"",          L"" },
    { L"Cyber Monospace Code",      L"مونواسپیس کد",      2, LAT_MONOSPACE,         5,  L"",          L"" },
    { L"Elite Small Capitals",      L"حروف کوچک‌تاج",     2, LAT_SMALL_CAPS,        5,  L"",          L"" },
    { L"Dark Bubble Circles",       L"دایره‌ای تیره",     2, LAT_CIRCLED_DARK,      11, L"",          L"" }
};

static std::wstring TransformUnicodeStyle(const std::wstring& src, int styleIdx) {
    if (styleIdx < 0 || styleIdx >= 24) return src;
    const UnicodeStyleSpec& sp = g_unicodeStyles[styleIdx];
    std::wstring out;
    out.reserve(src.size() * 3 + 16);

    if (sp.prefix && sp.prefix[0]) out += sp.prefix;

    const size_t n = src.size();
    for (size_t i = 0; i < n; ++i) {
        wchar_t c = src[i];
        wchar_t nxt = (i + 1 < n) ? src[i + 1] : 0;
        wchar_t prv = (i > 0) ? src[i - 1] : 0;
        bool wordEnd = (nxt == 0 || nxt == L' ' || nxt == L'\n' || nxt == L'\r' || !IsPersianLetter(nxt));

        if (c == L'\r' || c == L'\n') {
            out.push_back(c);
            continue;
        }

        // Convert ASCII digits to Persian digits in Persian-focused styles 1..4
        if (c >= L'0' && c <= L'9' && sp.langGroup == 1) {
            out.push_back((wchar_t)(0x06F0 + (c - L'0')));
            continue;
        }

        // Handle Latin characters
        if ((c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9')) {
            AppendUTF32(out, MapLatinChar(c, sp.latinMode));
            if (sp.persianMode == 7) out.push_back(0x0332);      // underline
            else if (sp.persianMode == 9) out.push_back(0x0336); // strike
            else if (sp.persianMode == 10) out.push_back(0x033F);// double overline
            continue;
        }

        // Handle Persian characters according to persianMode
        if (IsPersianLetter(c)) {
            wchar_t mapped = c;
            if (sp.persianMode == 2 || sp.persianMode == 6) {
                // Shekasteh / Swash Unicode glyphs
                if (c == L'ک' || c == L'ك') mapped = L'ڪ'; // Swash Kaf U+06AA
                else if ((c == L'ی' || c == L'ي') && wordEnd && IsPersianDualJoiner(prv)) mapped = L'ے'; // Bari Ye U+06D2
                else if (c == L'ه' && !wordEnd && sp.persianMode == 6) mapped = L'ھ'; // Doachashmee Heh U+06BE
            }

            out.push_back(mapped);

            switch (sp.persianMode) {
                case 1: // کشیده خوشنویسی اصیل
                    if (CanInsertKashida(c, nxt)) {
                        out.push_back(L'ـ');
                        if (c == L'س' || c == L'ش' || c == L'ص' || c == L'ض' || c == L'ف' || c == L'ق' || c == L'ک' || c == L'گ')
                            out.push_back(L'ـ');
                    }
                    break;
                case 2: // شکسته و کشیده سلطنتی
                case 6: // فانتزی دوچشمی
                case 11:// کادردار الماسی
                case 12:// براکت نئون
                    if (CanInsertKashida(c, nxt) && mapped != L'ے') {
                        out.push_back(L'ـ');
                    }
                    break;
                case 3: // معرب و تذهیب شاهانه
                    if (c != L'ا' && c != L'آ' && c != L'و' && c != L'ی') {
                        const wchar_t marks[4] = { 0x064E, 0x0650, 0x064F, 0x0652 };
                        out.push_back(marks[i % 4]);
                    } else if (c == L'ا') {
                        out.push_back(0x0670); // superscript alef
                    }
                    if (CanInsertKashida(c, nxt)) out.push_back(L'ـ');
                    break;
                case 4: // ابریشمی بال‌دار لوکس
                    if (CanInsertKashida(c, nxt)) {
                        if (c == L'س' || c == L'ش' || c == L'ب' || c == L'ت' || c == L'خ' || c == L'ع' || c == L'ف' || c == L'ک' || c == L'گ' || c == L'م' || c == L'ن') {
                            out.append(L"ـــ");
                        } else {
                            out.push_back(L'ـ');
                        }
                    }
                    break;
                case 5: // حروف مجزای معماری (ZWNJ artistic unjoined)
                    if (IsPersianDualJoiner(c) && IsPersianRightJoiner(nxt)) {
                        out.push_back(0x200C); // ZWNJ keeps glyphs crisp & isolated
                    }
                    break;
                case 7: // زیرخط‌دار پیوسته
                    out.push_back(0x0332);
                    if (CanInsertKashida(c, nxt)) { out.push_back(L'ـ'); out.push_back(0x0332); }
                    break;
                case 8: // تاج‌دار امپراتوری
                    if (c == L'س' || c == L'ش' || c == L'ک' || c == L'گ' || c == L'ل' || c == L'م')
                        out.push_back(0x06E4); // small high madda crown
                    if (CanInsertKashida(c, nxt)) out.push_back(L'ـ');
                    break;
                case 9: // خط‌خورده فانتزی
                    out.push_back(0x0336);
                    break;
                case 10: // دوخطی بالای حروف
                    out.push_back(0x033F);
                    break;
            }
            continue;
        }

        if (c == L' ' && sp.persianMode == 5) {
            out.append(L" • ");
            continue;
        }
        out.push_back(c);
    }

    if (sp.suffix && sp.suffix[0]) out += sp.suffix;
    return out;
}

// ============================================================================
//  2x Supersampled GDI + Uniscribe OpenType Renderer -> 32-bit RGBA Sticker
// ============================================================================
static bool ContainsRTL(const std::wstring& s) {
    for (wchar_t c : s) {
        if ((c >= 0x0590 && c <= 0x08FF) || (c >= 0xFB50 && c <= 0xFEFF)) return true;
    }
    return false;
}

static inline float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
static inline float SmoothStep(float e0, float e1, float x) {
    float t = Clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}

static float RoundedRectSDF(float px, float py, float cx, float cy, float halfW, float halfH, float rad) {
    float qx = fabsf(px - cx) - (halfW - rad);
    float qy = fabsf(py - cy) - (halfH - rad);
    float outDist = sqrtf(std::max(qx, 0.0f) * std::max(qx, 0.0f) + std::max(qy, 0.0f) * std::max(qy, 0.0f));
    float inDist = std::min(std::max(qx, qy), 0.0f);
    return outDist + inDist - rad;
}

static void BoxBlurSeparable(const std::vector<uint8_t>& src, std::vector<uint8_t>& dst, int w, int h, int radius) {
    if (radius <= 0 || w <= 0 || h <= 0) { dst = src; return; }
    std::vector<uint8_t> tmp(w * h, 0);
    int diam = radius * 2 + 1;
    for (int y = 0; y < h; ++y) {
        int sum = 0;
        const uint8_t* row = &src[y * w];
        uint8_t* trow = &tmp[y * w];
        for (int k = -radius; k <= radius; ++k) {
            int xk = std::max(0, std::min(w - 1, k));
            sum += row[xk];
        }
        for (int x = 0; x < w; ++x) {
            trow[x] = (uint8_t)(sum / diam);
            int xRem = std::max(0, std::min(w - 1, x - radius));
            int xAdd = std::max(0, std::min(w - 1, x + radius + 1));
            sum += (int)row[xAdd] - (int)row[xRem];
        }
    }
    dst.resize(w * h);
    for (int x = 0; x < w; ++x) {
        int sum = 0;
        for (int k = -radius; k <= radius; ++k) {
            int yk = std::max(0, std::min(h - 1, k));
            sum += tmp[yk * w + x];
        }
        for (int y = 0; y < h; ++y) {
            dst[y * w + x] = (uint8_t)(sum / diam);
            int yRem = std::max(0, std::min(h - 1, y - radius));
            int yAdd = std::max(0, std::min(h - 1, y + radius + 1));
            sum += (int)tmp[yAdd * w + x] - (int)tmp[yRem * w + x];
        }
    }
}

static void MaxDilate(const std::vector<uint8_t>& src, std::vector<uint8_t>& dst, int w, int h, int radius) {
    std::vector<uint8_t> tmp(w * h, 0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint8_t mv = 0;
            int x0 = std::max(0, x - radius), x1 = std::min(w - 1, x + radius);
            const uint8_t* row = &src[y * w];
            for (int k = x0; k <= x1; ++k) if (row[k] > mv) mv = row[k];
            tmp[y * w + x] = mv;
        }
    }
    dst.resize(w * h);
    for (int y = 0; y < h; ++y) {
        int y0 = std::max(0, y - radius), y1 = std::min(h - 1, y + radius);
        for (int x = 0; x < w; ++x) {
            uint8_t mv = 0;
            for (int k = y0; k <= y1; ++k) {
                uint8_t v = tmp[k * w + x];
                if (v > mv) mv = v;
            }
            dst[y * w + x] = mv;
        }
    }
}

static RGBAImage RenderRealFontSticker(const std::wstring& rawText, int fontIdx, int ptSize, int themeIdx, int maxTargetW = 460) {
    RGBAImage result;
    std::wstring text = rawText.empty() ? L"سلام دنیا ✨ Font 3D" : rawText;
    if (fontIdx < 0 || fontIdx >= g_embeddedFontCount) fontIdx = 0;
    const EmbeddedFontMeta& fm = g_embeddedFonts[fontIdx];

    bool rtl = ContainsRTL(text);
    const int SS = 2; // 2x supersampling
    int pxHeight2 = std::max(28, ptSize * SS * 96 / 72);

    HDC hdcScreen = GetDC(NULL);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);

    LOGFONTW lf = {};
    lf.lfHeight = -pxHeight2;
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = ANTIALIASED_QUALITY; // Pure grayscale coverage
    wcsncpy(lf.lfFaceName, fm.familyName, LF_FACESIZE - 1);

    HFONT hFont = CreateFontIndirectW(&lf);
    HFONT hOldFont = (HFONT)SelectObject(hdcMem, hFont);

    UINT dtCalcFlags = DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | DT_CENTER | (rtl ? DT_RTLREADING : 0);
    RECT rcCalc = { 0, 0, maxTargetW * SS, 10 };
    DrawTextW(hdcMem, text.c_str(), (int)text.size(), &rcCalc, dtCalcFlags);

    int calcW = std::max(64, (int)(rcCalc.right - rcCalc.left));
    int calcH = std::max(48, (int)(rcCalc.bottom - rcCalc.top));

    // Generous breathing pad for Nastaliq / Script ascenders & descenders
    int padX2 = 96;
    int padY2 = std::max(96, calcH / 2 + 32);
    int w2 = std::min(1600, calcW + padX2 * 2);
    int h2 = std::min(1400, calcH + padY2 * 2);
    w2 = (w2 + 1) & ~1;
    h2 = (h2 + 1) & ~1;

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w2;
    bmi.bmiHeader.biHeight = -h2; // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    uint32_t* pBits2 = NULL;
    HBITMAP hDib2 = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, (void**)&pBits2, NULL, 0);
    if (!hDib2 || !pBits2) {
        SelectObject(hdcMem, hOldFont);
        DeleteObject(hFont);
        DeleteDC(hdcMem);
        ReleaseDC(NULL, hdcScreen);
        return result;
    }

    HBITMAP hOldBmp = (HBITMAP)SelectObject(hdcMem, hDib2);
    memset(pBits2, 0, (size_t)w2 * h2 * 4);

    SetBkMode(hdcMem, TRANSPARENT);
    SetTextColor(hdcMem, RGB(255, 255, 255));

    RECT rcDraw = { padX2, padY2, w2 - padX2, h2 - padY2 };
    UINT dtDrawFlags = DT_WORDBREAK | DT_NOPREFIX | DT_CENTER | (rtl ? DT_RTLREADING : 0);
    DrawTextW(hdcMem, text.c_str(), (int)text.size(), &rcDraw, dtDrawFlags);
    GdiFlush();

    // Downsample 2x -> 1x coverage mask
    int w1 = w2 / 2;
    int h1 = h2 / 2;
    std::vector<uint8_t> maskFull(w1 * h1, 0);
    int minX = w1, minY = h1, maxX = -1, maxY = -1;

    for (int y = 0; y < h1; ++y) {
        const uint32_t* r0 = pBits2 + (y * 2) * w2;
        const uint32_t* r1 = pBits2 + (y * 2 + 1) * w2;
        for (int x = 0; x < w1; ++x) {
            // Average green channel of 2x2 block
            int g00 = (r0[x * 2] >> 8) & 0xFF;
            int g01 = (r0[x * 2 + 1] >> 8) & 0xFF;
            int g10 = (r1[x * 2] >> 8) & 0xFF;
            int g11 = (r1[x * 2 + 1] >> 8) & 0xFF;
            uint8_t a = (uint8_t)((g00 + g01 + g10 + g11 + 2) >> 2);
            maskFull[y * w1 + x] = a;
            if (a > 4) {
                if (x < minX) minX = x;
                if (x > maxX) maxX = x;
                if (y < minY) minY = y;
                if (y > maxY) maxY = y;
            }
        }
    }

    SelectObject(hdcMem, hOldBmp);
    DeleteObject(hDib2);
    SelectObject(hdcMem, hOldFont);
    DeleteObject(hFont);
    DeleteDC(hdcMem);
    ReleaseDC(NULL, hdcScreen);

    if (maxX < minX || maxY < minY) {
        minX = 0; minY = 0; maxX = 120; maxY = 40;
    }

    // Auto-crop tightly around actual shaped glyph ink + clean sticker margin
    int marginX = (themeIdx == 0) ? 20 : 28;
    int marginY = (themeIdx == 0) ? 16 : 22;
    int inkW = maxX - minX + 1;
    int inkH = maxY - minY + 1;
    int outW = inkW + marginX * 2;
    int outH = inkH + marginY * 2;

    std::vector<uint8_t> mask(outW * outH, 0);
    for (int y = 0; y < inkH; ++y) {
        memcpy(&mask[(y + marginY) * outW + marginX], &maskFull[(minY + y) * w1 + minX], inkW);
    }

    // Prepare dilated contour + soft glow masks
    std::vector<uint8_t> contour, softGlow, wideGlow;
    MaxDilate(mask, contour, outW, outH, 3);
    BoxBlurSeparable(contour, contour, outW, outH, 1);
    BoxBlurSeparable(contour, softGlow, outW, outH, 5);
    if (themeIdx == 3) {
        BoxBlurSeparable(softGlow, wideGlow, outW, outH, 8);
    }

    result.w = outW;
    result.h = outH;
    result.rgba.resize((size_t)outW * outH * 4, 0);
    result.bgraPremul.resize((size_t)outW * outH, 0);

    float cx = outW * 0.5f, cy = outH * 0.5f;
    float halfW = outW * 0.5f - 2.0f, halfH = outH * 0.5f - 2.0f;
    float cardRad = std::min(18.0f, std::min(halfW, halfH) * 0.45f);

    for (int y = 0; y < outH; ++y) {
        float fy = (float)y / (float)std::max(1, outH - 1);
        for (int x = 0; x < outW; ++x) {
            int idx = y * outW + x;
            float aGlyph = mask[idx] / 255.0f;
            float aCont  = contour[idx] / 255.0f;
            float aGlow  = softGlow[idx] / 255.0f;

            float outR = 0, outG = 0, outB = 0, outA = 0;

            if (themeIdx == 0) {
                // Theme 0: Transparent High-Contrast Sticker (works on BOTH dark & light Telegram/WhatsApp!)
                // Outer cyan-violet aura + crisp dark obsidian stroke + snow-pearl glyph fill
                float auraA = aGlow * 0.55f;
                outR = 20.0f; outG = 175.0f; outB = 255.0f; outA = auraA;

                // Blend dark contour over aura
                float strokeA = Clamp01(aCont * 0.94f);
                outA = strokeA + outA * (1.0f - strokeA);
                if (outA > 0.001f) {
                    outR = (14.0f * strokeA + outR * auraA * (1.0f - strokeA)) / outA;
                    outG = (18.0f * strokeA + outG * auraA * (1.0f - strokeA)) / outA;
                    outB = (34.0f * strokeA + outB * auraA * (1.0f - strokeA)) / outA;
                }

                // Blend bright pearl-white glyph fill on top
                float gR = 255.0f, gG = 252.0f - fy * 12.0f, gB = 255.0f;
                float prevA = outA;
                outA = aGlyph + prevA * (1.0f - aGlyph);
                if (outA > 0.001f) {
                    outR = (gR * aGlyph + outR * prevA * (1.0f - aGlyph)) / outA;
                    outG = (gG * aGlyph + outG * prevA * (1.0f - aGlyph)) / outA;
                    outB = (gB * aGlyph + outB * prevA * (1.0f - aGlyph)) / outA;
                }
            } else {
                // Card-based themes (1..4) with anti-aliased rounded corners
                float sdf = RoundedRectSDF((float)x + 0.5f, (float)y + 0.5f, cx, cy, halfW, halfH, cardRad);
                float cardA = SmoothStep(1.2f, -0.8f, sdf);
                float borderMask = SmoothStep(2.2f, 0.5f, fabsf(sdf + 1.0f)) * cardA;

                if (themeIdx == 1) {
                    // Theme 1: Dark Luxury Glass Bubble
                    float bgR = 22.0f + fy * 10.0f, bgG = 25.0f + fy * 12.0f, bgB = 42.0f + fy * 18.0f;
                    bgR = bgR * (1.0f - borderMask * 0.65f) + 114.0f * (borderMask * 0.65f);
                    bgG = bgG * (1.0f - borderMask * 0.65f) + 96.0f  * (borderMask * 0.65f);
                    bgB = bgB * (1.0f - borderMask * 0.65f) + 245.0f * (borderMask * 0.65f);

                    // Subtle violet glow behind text
                    bgR += aGlow * 55.0f; bgG += aGlow * 40.0f; bgB += aGlow * 110.0f;
                    outR = bgR * (1.0f - aGlyph) + 248.0f * aGlyph;
                    outG = bgG * (1.0f - aGlyph) + 250.0f * aGlyph;
                    outB = bgB * (1.0f - aGlyph) + 255.0f * aGlyph;
                    outA = cardA;
                } else if (themeIdx == 2) {
                    // Theme 2: 3D Royal Gold Embossed on Velvet Obsidian
                    float bgR = 16.0f + fy * 6.0f, bgG = 14.0f + fy * 5.0f, bgB = 22.0f + fy * 8.0f;
                    bgR = bgR * (1.0f - borderMask * 0.75f) + 218.0f * (borderMask * 0.75f);
                    bgG = bgG * (1.0f - borderMask * 0.75f) + 175.0f * (borderMask * 0.75f);
                    bgB = bgB * (1.0f - borderMask * 0.75f) + 55.0f  * (borderMask * 0.75f);

                    // 3D extruded shadow at (-2, -3)
                    int sx = std::max(0, x - 2), sy = std::max(0, y - 3);
                    float shA = (mask[sy * outW + sx] / 255.0f) * 0.85f;
                    bgR *= (1.0f - shA * 0.8f); bgG *= (1.0f - shA * 0.8f); bgB *= (1.0f - shA * 0.8f);

                    // 3D bevel normal from glyph alpha gradient
                    int xm = std::max(0, x - 1), xp = std::min(outW - 1, x + 1);
                    int ym = std::max(0, y - 1), yp = std::min(outH - 1, y + 1);
                    float gx = (mask[y * outW + xm] - mask[y * outW + xp]) / 255.0f;
                    float gy = (mask[ym * outW + x] - mask[yp * outW + x]) / 255.0f;
                    float bevel = Clamp01(0.55f + gx * 0.9f + gy * 1.1f - fy * 0.18f);

                    float goldR = 175.0f + bevel * 80.0f;
                    float goldG = 118.0f + bevel * 120.0f;
                    float goldB = 18.0f  + SmoothStep(0.68f, 1.0f, bevel) * 175.0f;

                    outR = bgR * (1.0f - aGlyph) + goldR * aGlyph;
                    outG = bgG * (1.0f - aGlyph) + goldG * aGlyph;
                    outB = bgB * (1.0f - aGlyph) + goldB * aGlyph;
                    outA = cardA;
                } else if (themeIdx == 3) {
                    // Theme 3: Cyber Neon Dual-Glow
                    float aWide = wideGlow[idx] / 255.0f;
                    float bgR = 9.0f, bgG = 11.0f, bgB = 22.0f;
                    bgR = bgR * (1.0f - borderMask * 0.8f) + 0.0f   * (borderMask * 0.8f);
                    bgG = bgG * (1.0f - borderMask * 0.8f) + 225.0f * (borderMask * 0.8f);
                    bgB = bgB * (1.0f - borderMask * 0.8f) + 255.0f * (borderMask * 0.8f);

                    // Outer magenta + inner cyan neon bloom
                    bgR += aWide * 210.0f + aGlow * 20.0f;
                    bgG += aWide * 25.0f  + aGlow * 215.0f;
                    bgB += aWide * 155.0f + aGlow * 255.0f;

                    outR = bgR * (1.0f - aGlyph) + 242.0f * aGlyph;
                    outG = bgG * (1.0f - aGlyph) + 255.0f * aGlyph;
                    outB = bgB * (1.0f - aGlyph) + 255.0f * aGlyph;
                    outA = cardA;
                } else {
                    // Theme 4: Clean Pearl Light Card
                    float bgR = 248.0f - fy * 6.0f, bgG = 250.0f - fy * 6.0f, bgB = 254.0f - fy * 4.0f;
                    bgR = bgR * (1.0f - borderMask * 0.5f) + 180.0f * (borderMask * 0.5f);
                    bgG = bgG * (1.0f - borderMask * 0.5f) + 190.0f * (borderMask * 0.5f);
                    bgB = bgB * (1.0f - borderMask * 0.5f) + 212.0f * (borderMask * 0.5f);

                    outR = bgR * (1.0f - aGlyph) + 20.0f * aGlyph;
                    outG = bgG * (1.0f - aGlyph) + 24.0f * aGlyph;
                    outB = bgB * (1.0f - aGlyph) + 44.0f * aGlyph;
                    outA = cardA;
                }
            }

            uint8_t r8 = (uint8_t)std::min(255.0f, std::max(0.0f, outR + 0.5f));
            uint8_t g8 = (uint8_t)std::min(255.0f, std::max(0.0f, outG + 0.5f));
            uint8_t b8 = (uint8_t)std::min(255.0f, std::max(0.0f, outB + 0.5f));
            uint8_t a8 = (uint8_t)std::min(255.0f, std::max(0.0f, outA * 255.0f + 0.5f));

            result.rgba[idx * 4 + 0] = r8;
            result.rgba[idx * 4 + 1] = g8;
            result.rgba[idx * 4 + 2] = b8;
            result.rgba[idx * 4 + 3] = a8;

            uint8_t pr = (uint8_t)((r8 * a8 + 127) / 255);
            uint8_t pg = (uint8_t)((g8 * a8 + 127) / 255);
            uint8_t pb = (uint8_t)((b8 * a8 + 127) / 255);
            result.bgraPremul[idx] = ((uint32_t)a8 << 24) | ((uint32_t)pr << 16) | ((uint32_t)pg << 8) | (uint32_t)pb;
        }
    }

    return result;
}

// ============================================================================
//  Clipboard Writers (Exact Unicode Text & 32-bit Transparent PNG + CF_DIBV5)
// ============================================================================
static bool CopyTextToClipboard(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) return false;
    EmptyClipboard();
    size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        void* p = GlobalLock(hMem);
        if (p) {
            memcpy(p, text.c_str(), bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
    }
    CloseClipboard();
    return hMem != NULL;
}

static bool CopyRGBAImageToClipboard(HWND owner, const RGBAImage& img) {
    if (img.w <= 0 || img.h <= 0 || img.rgba.empty()) return false;

    // 1) Encode 32-bit RGBA PNG in memory via miniz (Telegram, Discord, Chrome, WhatsApp read "PNG"!)
    size_t pngSize = 0;
    void* pngBytes = tdefl_write_image_to_png_file_in_memory(img.rgba.data(), img.w, img.h, 4, &pngSize);

    if (!OpenClipboard(owner)) {
        if (pngBytes) mz_free(pngBytes);
        return false;
    }
    EmptyClipboard(); // IMPORTANT: No CF_UNICODETEXT here so messengers paste the exact font image!

    if (pngBytes && pngSize > 0 && g_cfPng != 0) {
        HGLOBAL hPng = GlobalAlloc(GMEM_MOVEABLE, pngSize);
        if (hPng) {
            void* dst = GlobalLock(hPng);
            if (dst) {
                memcpy(dst, pngBytes, pngSize);
                GlobalUnlock(hPng);
                SetClipboardData(g_cfPng, hPng);
            }
        }
    }
    if (pngBytes) mz_free(pngBytes);

    // 2) Also set CF_DIBV5 (bottom-up 32-bit BGRA) for native Windows apps
    size_t pixBytes = (size_t)img.w * img.h * 4;
    HGLOBAL hDib = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPV5HEADER) + pixBytes);
    if (hDib) {
        uint8_t* ptr = (uint8_t*)GlobalLock(hDib);
        if (ptr) {
            BITMAPV5HEADER* bh = (BITMAPV5HEADER*)ptr;
            memset(bh, 0, sizeof(BITMAPV5HEADER));
            bh->bV5Size = sizeof(BITMAPV5HEADER);
            bh->bV5Width = img.w;
            bh->bV5Height = img.h; // bottom-up for maximum app compatibility
            bh->bV5Planes = 1;
            bh->bV5BitCount = 32;
            bh->bV5Compression = BI_BITFIELDS;
            bh->bV5RedMask   = 0x00FF0000;
            bh->bV5GreenMask = 0x0000FF00;
            bh->bV5BlueMask  = 0x000000FF;
            bh->bV5AlphaMask = 0xFF000000;
            bh->bV5CSType = LCS_sRGB;

            uint32_t* dstPx = (uint32_t*)(ptr + sizeof(BITMAPV5HEADER));
            for (int y = 0; y < img.h; ++y) {
                int srcY = img.h - 1 - y;
                for (int x = 0; x < img.w; ++x) {
                    int idx = srcY * img.w + x;
                    uint8_t r = img.rgba[idx * 4 + 0];
                    uint8_t g = img.rgba[idx * 4 + 1];
                    uint8_t b = img.rgba[idx * 4 + 2];
                    uint8_t a = img.rgba[idx * 4 + 3];
                    // Composite transparent pixels over dark slate for apps that ignore alpha
                    if (a < 255) {
                        r = (uint8_t)((r * a + 20 * (255 - a)) / 255);
                        g = (uint8_t)((g * a + 23 * (255 - a)) / 255);
                        b = (uint8_t)((b * a + 36 * (255 - a)) / 255);
                    }
                    dstPx[y * img.w + x] = ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
                }
            }
            GlobalUnlock(hDib);
            SetClipboardData(CF_DIBV5, hDib);
        }
    }

    CloseClipboard();
    return true;
}

#pragma pack(push, 1)
struct WinDropFilesHdr {
    DWORD pFiles;
    LONG  ptX;
    LONG  ptY;
    BOOL  fNC;
    BOOL  fWide;
};
#pragma pack(pop)

static bool BuildTelegramWebPStickerBuffer(const RGBAImage& src, std::vector<uint8_t>& outWebP) {
    if (src.w <= 0 || src.h <= 0 || src.rgba.empty()) return false;

    // Telegram Sticker Spec: one side MUST be 512px, the other <= 512px!
    const int targetW = 512;
    float scale = 1.0f;
    if (src.w > 492 || src.h > 492) {
        scale = std::min(492.0f / (float)src.w, 492.0f / (float)src.h);
    } else if (src.w < 340) {
        // Upscale crisp small words slightly so they look bold & balanced as a 512px sticker
        scale = std::min(1.45f, 460.0f / (float)src.w);
    }

    int drawW = std::max(1, std::min(512, (int)(src.w * scale + 0.5f)));
    int drawH = std::max(1, std::min(512, (int)(src.h * scale + 0.5f)));
    int targetH = std::max(140, std::min(512, drawH + 16));

    std::vector<uint8_t> canvas((size_t)targetW * targetH * 4, 0);
    int offX = (targetW - drawW) / 2;
    int offY = (targetH - drawH) / 2;

    for (int y = 0; y < drawH; ++y) {
        float sy = (y + 0.5f) / scale - 0.5f;
        int iy = std::max(0, std::min(src.h - 1, (int)floorf(sy)));
        int iy1 = std::min(src.h - 1, iy + 1);
        float ty = Clamp01(sy - iy);
        for (int x = 0; x < drawW; ++x) {
            float sx = (x + 0.5f) / scale - 0.5f;
            int ix = std::max(0, std::min(src.w - 1, (int)floorf(sx)));
            int ix1 = std::min(src.w - 1, ix + 1);
            float tx = Clamp01(sx - ix);

            int dstIdx = ((offY + y) * targetW + (offX + x)) * 4;
            for (int c = 0; c < 4; ++c) {
                float v00 = src.rgba[(iy  * src.w + ix)  * 4 + c];
                float v10 = src.rgba[(iy  * src.w + ix1) * 4 + c];
                float v01 = src.rgba[(iy1 * src.w + ix)  * 4 + c];
                float v11 = src.rgba[(iy1 * src.w + ix1) * 4 + c];
                float top = v00 + (v10 - v00) * tx;
                float bot = v01 + (v11 - v01) * tx;
                canvas[dstIdx + c] = (uint8_t)std::min(255.0f, std::max(0.0f, top + (bot - top) * ty + 0.5f));
            }
        }
    }

    uint8_t* webpPtr = NULL;
    size_t webpSz = WebPEncodeLosslessRGBA(canvas.data(), targetW, targetH, targetW * 4, &webpPtr);
    if (!webpPtr || webpSz == 0) {
        if (webpPtr) WebPFree(webpPtr);
        return false;
    }
    outWebP.assign(webpPtr, webpPtr + webpSz);
    WebPFree(webpPtr);
    return true;
}

static bool CopyTelegramWebPStickerToClipboard(HWND owner, const RGBAImage& img) {
    std::vector<uint8_t> webpBytes;
    if (!BuildTelegramWebPStickerBuffer(img, webpBytes)) return false;

    wchar_t tempDir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tempDir);
    std::wstring webpPath = std::wstring(tempDir) + L"FontStudio3D_Sticker.webp";

    HANDLE hf = CreateFileW(webpPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    bool wrote = WriteFile(hf, webpBytes.data(), (DWORD)webpBytes.size(), &wr, NULL) && (wr == webpBytes.size());
    CloseHandle(hf);
    if (!wrote) return false;

    if (!OpenClipboard(owner)) return false;
    EmptyClipboard();

    // Put CF_HDROP pointing to the 512px lossless .webp sticker so Telegram sends it as a real transparent sticker!
    size_t pathBytes = (webpPath.size() + 2) * sizeof(wchar_t); // double-null terminated
    HGLOBAL hDrop = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(WinDropFilesHdr) + pathBytes);
    if (hDrop) {
        uint8_t* p = (uint8_t*)GlobalLock(hDrop);
        if (p) {
            WinDropFilesHdr* df = (WinDropFilesHdr*)p;
            df->pFiles = sizeof(WinDropFilesHdr);
            df->fWide = TRUE;
            memcpy(p + sizeof(WinDropFilesHdr), webpPath.c_str(), (webpPath.size() + 1) * sizeof(wchar_t));
            GlobalUnlock(hDrop);
            SetClipboardData(CF_HDROP, hDrop);
        }
    }
    CloseClipboard();
    return hDrop != NULL;
}

static bool IsTargetTelegramDesktop() {
    if (g_targetProcLower.empty()) return false;
    return (g_targetProcLower.find(L"telegram") != std::wstring::npos ||
            g_targetProcLower.find(L"ayugram")  != std::wstring::npos ||
            g_targetProcLower.find(L"64gram")   != std::wstring::npos ||
            g_targetProcLower.find(L"kotatogram") != std::wstring::npos ||
            g_targetProcLower.find(L"unigram")  != std::wstring::npos);
}

static bool SavePNGToFileDialog(HWND owner, const RGBAImage& img) {
    if (img.w <= 0 || img.h <= 0) return false;
    wchar_t fileBuf[MAX_PATH] = L"Font3D_Sticker.webp";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"Telegram Transparent Sticker (*.webp)\0*.webp\0PNG Transparent Image (*.png)\0*.png\0";
    ofn.nFilterIndex = (g_visualTheme == 0) ? 1 : 2;
    if (g_visualTheme != 0) wcscpy(fileBuf, L"Font3D_Message.png");
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = (g_visualTheme == 0) ? L"webp" : L"png";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return false;

    std::wstring chosen(fileBuf);
    std::wstring low = chosen;
    for (wchar_t& c : low) c = (wchar_t)towlower(c);

    if (low.size() >= 5 && low.substr(low.size() - 5) == L".webp") {
        std::vector<uint8_t> webpBytes;
        if (!BuildTelegramWebPStickerBuffer(img, webpBytes)) return false;
        HANDLE hf = CreateFileW(fileBuf, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hf == INVALID_HANDLE_VALUE) return false;
        DWORD wr = 0;
        bool ok = WriteFile(hf, webpBytes.data(), (DWORD)webpBytes.size(), &wr, NULL) && (wr == webpBytes.size());
        CloseHandle(hf);
        return ok;
    }

    size_t pngSize = 0;
    void* pngBytes = tdefl_write_image_to_png_file_in_memory(img.rgba.data(), img.w, img.h, 4, &pngSize);
    if (!pngBytes) return false;

    HANDLE hf = CreateFileW(fileBuf, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    bool ok = false;
    if (hf != INVALID_HANDLE_VALUE) {
        DWORD wr = 0;
        ok = WriteFile(hf, pngBytes, (DWORD)pngSize, &wr, NULL) && (wr == pngSize);
        CloseHandle(hf);
    }
    mz_free(pngBytes);
    return ok;
}

// ============================================================================
//  Target Chat Window Tracker & Reliable Direct Paste+Send (SendInput)
// ============================================================================
static void UpdateTargetChatWindow() {
    HWND fg = GetForegroundWindow();
    if (!fg || fg == g_hwndMain || fg == g_hwndOrb || !IsWindowVisible(fg)) return;
    if (GetWindow(fg, GW_OWNER) == g_hwndMain || GetWindow(fg, GW_OWNER) == g_hwndOrb) return;

    wchar_t cls[128] = {};
    GetClassNameW(fg, cls, 127);
    if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0 ||
        wcscmp(cls, L"Shell_TrayWnd") == 0 || wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
        wcscmp(cls, L"#32768") == 0) {
        return;
    }

    wchar_t wtitle[256] = {};
    GetWindowTextW(fg, wtitle, 255);

    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    std::wstring procName;
    if (pid) {
        HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hp) {
            wchar_t exePath[MAX_PATH] = {};
            DWORD sz = MAX_PATH;
            if (QueryFullProcessImageNameW(hp, 0, exePath, &sz)) {
                const wchar_t* slash = wcsrchr(exePath, L'\\');
                procName = slash ? (slash + 1) : exePath;
            }
            CloseHandle(hp);
        }
    }

    if (fg != g_targetHwnd || wtitle[0] != 0) {
        g_targetHwnd = fg;
        g_targetProcLower = procName;
        for (wchar_t& ch : g_targetProcLower) ch = (wchar_t)towlower(ch);
        std::wstring label;
        if (!procName.empty()) label += procName;
        if (wtitle[0]) {
            if (!label.empty()) label += L" — ";
            std::wstring wt(wtitle);
            if (wt.size() > 32) wt = wt.substr(0, 32) + L"…";
            label += wt;
        }
        if (label.empty()) label = L"پنجره فعال ویندوز";
        if (label != g_targetTitle) {
            g_targetTitle = label;
            if (g_hwndMain && IsWindowVisible(g_hwndMain)) {
                RECT rcTop = { 0, 0, 2000, ScaleDPI(58) };
                InvalidateRect(g_hwndMain, &rcTop, FALSE);
            }
        }
    }
}

static bool ActivateWindowReliably(HWND hwndTarget) {
    if (!hwndTarget || !IsWindow(hwndTarget)) return false;
    if (IsIconic(hwndTarget)) ShowWindow(hwndTarget, SW_RESTORE);

    HWND fg = GetForegroundWindow();
    DWORD curTid = GetCurrentThreadId();
    DWORD fgTid  = fg ? GetWindowThreadProcessId(fg, NULL) : 0;
    DWORD dstTid = GetWindowThreadProcessId(hwndTarget, NULL);

    bool attachedFg = false, attachedDst = false;
    if (fgTid && fgTid != curTid) attachedFg = AttachThreadInput(curTid, fgTid, TRUE) != FALSE;
    if (dstTid && dstTid != curTid && dstTid != fgTid) attachedDst = AttachThreadInput(curTid, dstTid, TRUE) != FALSE;

    BringWindowToTop(hwndTarget);
    SetForegroundWindow(hwndTarget);
    SetFocus(hwndTarget);

    if (attachedDst) AttachThreadInput(curTid, dstTid, FALSE);
    if (attachedFg)  AttachThreadInput(curTid, fgTid, FALSE);
    return (GetForegroundWindow() == hwndTarget);
}

static void SendPasteAndOptionalEnter(bool isImageMode) {
    // Release any held modifiers cleanly so Ctrl+V isn't interpreted as Ctrl+Shift+V or Alt+Ctrl+V
    INPUT rel[3] = {};
    WORD mods[3] = { VK_MENU, VK_SHIFT, VK_CONTROL };
    for (int i = 0; i < 3; ++i) {
        rel[i].type = INPUT_KEYBOARD;
        rel[i].ki.wVk = mods[i];
        rel[i].ki.dwFlags = KEYEVENTF_KEYUP;
    }
    SendInput(3, rel, sizeof(INPUT));
    Sleep(25);

    // Send Ctrl + V
    INPUT paste[4] = {};
    paste[0].type = INPUT_KEYBOARD; paste[0].ki.wVk = VK_CONTROL;
    paste[1].type = INPUT_KEYBOARD; paste[1].ki.wVk = 'V';
    paste[2].type = INPUT_KEYBOARD; paste[2].ki.wVk = 'V';        paste[2].ki.dwFlags = KEYEVENTF_KEYUP;
    paste[3].type = INPUT_KEYBOARD; paste[3].ki.wVk = VK_CONTROL; paste[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, paste, sizeof(INPUT));

    if (g_autoPressEnter) {
        // In Telegram/Discord/WhatsApp, pasting a PNG opens the media confirm box (~200ms); text needs ~45ms
        Sleep(isImageMode ? 240 : 50);
        INPUT ent[2] = {};
        ent[0].type = INPUT_KEYBOARD; ent[0].ki.wVk = VK_RETURN;
        ent[1].type = INPUT_KEYBOARD; ent[1].ki.wVk = VK_RETURN; ent[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(2, ent, sizeof(INPUT));
    }
}

static void FlashStatusBanner(const std::wstring& msg) {
    g_flashBanner = msg;
    g_flashUntilTick = GetTickCount() + 2600;
    SetTimer(g_hwndMain, TIMER_FLASH_STATUS, 2700, NULL);
    InvalidateRect(g_hwndMain, NULL, FALSE);
}

static void ExecuteSendAction(bool copyOnly) {
    // Sync latest text from EDIT control
    if (g_hwndEdit) {
        int len = GetWindowTextLengthW(g_hwndEdit);
        std::wstring buf(len + 1, L'\0');
        GetWindowTextW(g_hwndEdit, &buf[0], len + 1);
        buf.resize(len);
        g_inputText = buf;
    }
    std::wstring activeText = g_inputText.empty() ? L"سلام رفیق چطوری؟ ✨ Font 3D" : g_inputText;

    SYSTEMTIME st = {};
    GetLocalTime(&st);
    wchar_t tbuf[32] = {};
    wsprintfW(tbuf, L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);

    SentItem item;
    item.timeStr = tbuf;

    bool pastedExternally = false;

    if (g_tabMode == TAB_REAL_TTF) {
        if (g_previewDirty || g_livePreviewImg.w == 0) {
            g_livePreviewImg = RenderRealFontSticker(activeText, g_selTTF, g_fontSizePt, g_visualTheme, 460);
            g_previewDirty = false;
        }
        bool sentAsTgSticker = false;
        if (!copyOnly && g_visualTheme == 0 && IsTargetTelegramDesktop()) {
            sentAsTgSticker = CopyTelegramWebPStickerToClipboard(g_hwndMain, g_livePreviewImg);
            if (!sentAsTgSticker) CopyRGBAImageToClipboard(g_hwndMain, g_livePreviewImg);
        } else {
            CopyRGBAImageToClipboard(g_hwndMain, g_livePreviewImg);
        }

        item.isImage = true;
        item.label = g_embeddedFonts[g_selTTF].displayName;
        item.img = g_livePreviewImg;

        if (!copyOnly && g_autoPasteToChat && g_targetHwnd && IsWindow(g_targetHwnd)) {
            if (ActivateWindowReliably(g_targetHwnd)) {
                Sleep(70);
                SendPasteAndOptionalEnter(true);
                pastedExternally = true;
            }
        }
        item.targetInfo = copyOnly ? L"📋 تصویر فونت واقعی کپی شد"
                        : (pastedExternally ? ((sentAsTgSticker ? L"💎 استیکر شفاف ارسال شد به: " : L"🚀 ارسال شد به: ") + g_targetTitle)
                                            : L"📋 کپی شد در کلیپ‌بورد (در تلگرام/واتساپ Ctrl+V بزنید)");
        FlashStatusBanner(copyOnly
            ? L"✓ فونت واقعی با کیفیت شفاف در کلیپ‌بورد کپی شد!"
            : (pastedExternally ? L"✓ دقیقاً با همین فونت واقعی به چت ارسال شد!"
                                : L"✓ آماده در کلیپ‌بورد! روی چت تلگرام/واتساپ کلیک کنید یا Ctrl+V بزنید"));
    } else {
        std::wstring styled = TransformUnicodeStyle(activeText, g_selUnicode);
        CopyTextToClipboard(g_hwndMain, styled);

        item.isImage = false;
        item.label = g_unicodeStyles[g_selUnicode].title;
        item.unicodeText = styled;

        if (!copyOnly && g_autoPasteToChat && g_targetHwnd && IsWindow(g_targetHwnd)) {
            if (ActivateWindowReliably(g_targetHwnd)) {
                Sleep(55);
                SendPasteAndOptionalEnter(false);
                pastedExternally = true;
            }
        }
        item.targetInfo = copyOnly ? L"📋 متن یونیکد کپی شد"
                        : (pastedExternally ? (L"🚀 ارسال شد به: " + g_targetTitle)
                                            : L"📋 کپی شد در کلیپ‌بورد (آماده Paste در هر برنامه)");
        FlashStatusBanner(copyOnly
            ? L"✓ متن یونیکد تغییریافته دقیقاً کپی شد!"
            : (pastedExternally ? L"✓ متن دقیقاً با همین فونت به چت ارسال شد!"
                                : L"✓ متن کپی شد! برای ارسال خودکار، یک‌بار روی پنجره چت کلیک کنید"));
    }

    if (!copyOnly) {
        g_sentFeed.insert(g_sentFeed.begin(), item);
        if (g_sentFeed.size() > 8) g_sentFeed.pop_back();
    }
    InvalidateRect(g_hwndMain, NULL, FALSE);
}

// ============================================================================
//  3D Embossed Floating Round Orb Renderer (UpdateLayeredWindow 32-bit ARGB)
// ============================================================================
static void BuildOrbEmblemMask() {
    const int M = 128;
    g_orbEmblemMask.assign(M * M, 0);

    HDC hdcSc = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(hdcSc);

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = M;
    bmi.bmiHeader.biHeight = -M;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    uint32_t* bits = NULL;
    HBITMAP hBmp = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
    if (hBmp && bits) {
        HBITMAP hOldB = (HBITMAP)SelectObject(hdc, hBmp);
        memset(bits, 0, M * M * 4);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(255, 255, 255));

        LOGFONTW lf = {};
        lf.lfHeight = -54;
        lf.lfWeight = FW_BOLD;
        lf.lfQuality = ANTIALIASED_QUALITY;
        wcscpy(lf.lfFaceName, L"Lalezar");
        HFONT hf1 = CreateFontIndirectW(&lf);
        HFONT hOldF = (HFONT)SelectObject(hdc, hf1);

        RECT rcTop = { 6, 16, M - 6, M - 16 };
        DrawTextW(hdc, L"فA", -1, &rcTop, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        GdiFlush();

        for (int i = 0; i < M * M; ++i) {
            g_orbEmblemMask[i] = (uint8_t)((bits[i] >> 8) & 0xFF);
        }

        SelectObject(hdc, hOldF);
        DeleteObject(hf1);
        SelectObject(hdc, hOldB);
        DeleteObject(hBmp);
    }
    DeleteDC(hdc);
    ReleaseDC(NULL, hdcSc);

    // Slight smooth blur for rounded 3D gold bevel relief
    std::vector<uint8_t> blurred;
    BoxBlurSeparable(g_orbEmblemMask, blurred, M, M, 1);
    for (int i = 0; i < M * M; ++i) {
        g_orbEmblemMask[i] = (uint8_t)std::min(255, ((int)g_orbEmblemMask[i] * 2 + (int)blurred[i]) / 3);
    }
}

static float SampleEmblem(float u, float v) {
    // u, v in [-1, 1] inside inner dome
    float fx = (u * 0.56f + 0.5f) * 127.0f;
    float fy = (v * 0.56f + 0.5f) * 127.0f;
    if (fx < 1.0f || fx >= 126.0f || fy < 1.0f || fy >= 126.0f || g_orbEmblemMask.empty()) return 0.0f;
    int ix = (int)fx, iy = (int)fy;
    float tx = fx - ix, ty = fy - iy;
    float v00 = g_orbEmblemMask[iy * 128 + ix];
    float v10 = g_orbEmblemMask[iy * 128 + ix + 1];
    float v01 = g_orbEmblemMask[(iy + 1) * 128 + ix];
    float v11 = g_orbEmblemMask[(iy + 1) * 128 + ix + 1];
    float top = v00 + (v10 - v00) * tx;
    float bot = v01 + (v11 - v01) * tx;
    return (top + (bot - top) * ty) / 255.0f;
}

static HICON CreateRuntimeOrbIcon(int sz) {
    HDC hdcSc = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(hdcSc);
    BITMAPV5HEADER bi = {};
    bi.bV5Size = sizeof(bi);
    bi.bV5Width = sz;
    bi.bV5Height = -sz;
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask   = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask  = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;

    uint32_t* px = NULL;
    HBITMAP hColor = CreateDIBSection(hdc, (BITMAPINFO*)&bi, DIB_RGB_COLORS, (void**)&px, NULL, 0);
    HBITMAP hMask  = CreateBitmap(sz, sz, 1, 1, NULL);
    HICON hIcon = NULL;
    if (hColor && px && hMask) {
        for (int y = 0; y < sz; ++y) {
            for (int x = 0; x < sz; ++x) {
                float nx = (((x + 0.5f) / (float)sz) * 2.0f - 1.0f) * 1.04f;
                float ny = (((y + 0.5f) / (float)sz) * 2.0f - 1.0f) * 1.04f;
                float r = sqrtf(nx * nx + ny * ny);
                float sm = SmoothStep(0.98f, 0.91f, r);
                if (sm <= 0.002f) { px[y * sz + x] = 0; continue; }
                float R = 0, G = 0, B = 0;
                if (r >= 0.80f) {
                    float t = Clamp01((r - 0.80f) / 0.16f) * 2.0f - 1.0f;
                    float rz = sqrtf(std::max(0.0f, 1.0f - t * t));
                    float invR = 1.0f / std::max(0.001f, r);
                    float diff = Clamp01(-0.5f * nx * invR - 0.58f * ny * invR + 0.64f * rz);
                    R = 60.0f + diff * 165.0f; G = 72.0f + diff * 175.0f; B = 115.0f + diff * 140.0f;
                } else {
                    float ux = nx / 0.80f, uy = ny / 0.80f;
                    float uz = sqrtf(std::max(0.0f, 1.0f - ux * ux - uy * uy));
                    float nd = Clamp01(-0.44f * ux - 0.54f * uy + 0.72f * uz);
                    float fr = powf(1.0f - uz, 2.5f);
                    R = 32.0f + nd * 95.0f + fr * 40.0f;
                    G = 24.0f + nd * 70.0f + fr * 200.0f;
                    B = 92.0f + nd * 155.0f + fr * 220.0f;
                    float em = SampleEmblem(ux, uy);
                    if (em > 0.03f) {
                        R = R * (1.0f - em) + 250.0f * em;
                        G = G * (1.0f - em) + 205.0f * em;
                        B = B * (1.0f - em) + 75.0f * em;
                    }
                    float sp = powf(Clamp01(-0.38f * ux - 0.48f * uy + 0.79f * uz), 36.0f) * 0.85f;
                    R += (255.0f - R) * sp; G += (255.0f - G) * sp; B += (255.0f - B) * sp;
                }
                uint8_t a8 = (uint8_t)(sm * 255.0f + 0.5f);
                uint8_t r8 = (uint8_t)std::min(255.0f, R);
                uint8_t g8 = (uint8_t)std::min(255.0f, G);
                uint8_t b8 = (uint8_t)std::min(255.0f, B);
                px[y * sz + x] = ((uint32_t)a8 << 24) | ((uint32_t)r8 << 16) | ((uint32_t)g8 << 8) | b8;
            }
        }
        ICONINFO ii = {};
        ii.fIcon = TRUE;
        ii.hbmMask = hMask;
        ii.hbmColor = hColor;
        hIcon = CreateIconIndirect(&ii);
    }
    if (hColor) DeleteObject(hColor);
    if (hMask)  DeleteObject(hMask);
    DeleteDC(hdc);
    ReleaseDC(NULL, hdcSc);
    return hIcon;
}

static void RenderAndPushOrbWindow() {
    if (!g_hwndOrb) return;
    int S = g_orbSizePx;

    HDC hdcScreen = GetDC(NULL);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = S;
    bmi.bmiHeader.biHeight = -S;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    uint32_t* pxBuf = NULL;
    HBITMAP hBmp = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, (void**)&pxBuf, NULL, 0);
    if (!hBmp || !pxBuf) {
        DeleteDC(hdcMem);
        ReleaseDC(NULL, hdcScreen);
        return;
    }
    HBITMAP hOld = (HBITMAP)SelectObject(hdcMem, hBmp);

    float pulse = 0.5f + 0.5f * sinf(g_orbPhase);
    float hoverBoost = g_orbHover ? 1.0f : 0.0f;
    float pressShift = g_orbPressed ? 0.035f : 0.0f;

    // 2x2 Supersampled analytical 3D sphere + metallic bezel + embossed gold relief shader
    for (int py = 0; py < S; ++py) {
        for (int px = 0; px < S; ++px) {
            float accR = 0.0f, accG = 0.0f, accB = 0.0f, accA = 0.0f;

            for (int sy = 0; sy < 2; ++sy) {
                for (int sx = 0; sx < 2; ++sx) {
                    float nx = (((px + (sx + 0.5f) * 0.5f) / (float)S) * 2.0f - 1.0f) * 1.24f;
                    float ny = (((py + (sy + 0.5f) * 0.5f) / (float)S) * 2.0f - 1.0f) * 1.24f;

                    // 1) Soft floating drop shadow + neon breathing aura
                    float sdx = nx;
                    float sdy = ny - 0.11f;
                    float sr = sqrtf(sdx * sdx + sdy * sdy);
                    float shadowA = SmoothStep(1.18f, 0.55f, sr) * 0.46f;

                    float r = sqrtf(nx * nx + (ny - pressShift) * (ny - pressShift));
                    float haloA = SmoothStep(1.22f, 0.80f, r) * (0.18f + 0.10f * pulse + 0.26f * hoverBoost);

                    float bgA = Clamp01(shadowA + haloA * (1.0f - shadowA * 0.4f));
                    float bgR = (haloA > 0.001f) ? (35.0f * (haloA / (bgA + 0.001f))) : 0.0f;
                    float bgG = (haloA > 0.001f) ? (190.0f * (haloA / (bgA + 0.001f))) : 0.0f;
                    float bgB = (haloA > 0.001f) ? (255.0f * (haloA / (bgA + 0.001f))) : 0.0f;

                    float cy = ny - pressShift;
                    float sphereMask = SmoothStep(0.955f, 0.925f, r);

                    if (sphereMask > 0.001f) {
                        float spR = 0.0f, spG = 0.0f, spB = 0.0f;

                        if (r >= 0.80f) {
                            // 2) 3D Sculpted Metallic Chrome-Cyan-Gold Torus Bezel Ring
                            float t = Clamp01((r - 0.80f) / 0.145f) * 2.0f - 1.0f;
                            float rnz = sqrtf(std::max(0.0f, 1.0f - t * t));
                            float invR = (r > 0.0001f) ? (1.0f / r) : 0.0f;
                            float rnx = nx * invR * (t * 0.65f + 0.35f);
                            float rny = cy * invR * (t * 0.65f + 0.35f);

                            float diff = Clamp01(-0.50f * rnx - 0.58f * rny + 0.64f * rnz);
                            float spec = powf(Clamp01(-0.35f * rnx - 0.45f * rny + 0.82f * rnz), 22.0f);
                            float groove = SmoothStep(0.80f, 0.835f, r);

                            spR = (48.0f + diff * 145.0f + spec * 95.0f + hoverBoost * 25.0f) * groove;
                            spG = (58.0f + diff * 165.0f + spec * 100.0f + hoverBoost * 35.0f) * groove;
                            spB = (95.0f + diff * 175.0f + spec * 80.0f) * groove;
                        } else {
                            // 3) 3D Jewel Crystal Sphere Dome
                            float ux = nx / 0.80f;
                            float uy = cy / 0.80f;
                            float uz = sqrtf(std::max(0.0f, 1.0f - ux * ux - uy * uy));

                            // Key light + bounce light
                            float ndotl = Clamp01(-0.44f * ux - 0.54f * uy + 0.72f * uz);
                            float fresnel = powf(1.0f - uz, 2.7f);
                            float bounce = Clamp01(0.35f * ux + 0.68f * uy + 0.25f * uz);

                            // Rich royal indigo -> violet -> electric cyan 3D body
                            spR = 26.0f + ndotl * 88.0f  + bounce * 75.0f + fresnel * 35.0f;
                            spG = 22.0f + ndotl * 64.0f  + bounce * 145.0f + fresnel * 195.0f;
                            spB = 78.0f + ndotl * 155.0f + bounce * 115.0f + fresnel * 220.0f;

                            if (g_orbHover) {
                                spR += 16.0f; spG += 24.0f; spB += 28.0f;
                            }

                            // 4) Embossed 3D Gold-Pearl Center Monogram ("فA")
                            float shE = SampleEmblem(ux - 0.045f, uy - 0.055f);
                            spR *= (1.0f - shE * 0.62f);
                            spG *= (1.0f - shE * 0.62f);
                            spB *= (1.0f - shE * 0.55f);

                            float em = SampleEmblem(ux, uy);
                            if (em > 0.02f) {
                                float ex1 = SampleEmblem(ux - 0.025f, uy);
                                float ex2 = SampleEmblem(ux + 0.025f, uy);
                                float ey1 = SampleEmblem(ux, uy - 0.025f);
                                float ey2 = SampleEmblem(ux, uy + 0.025f);
                                float bev = Clamp01(0.58f + (ex1 - ex2) * 1.4f + (ey1 - ey2) * 1.6f);

                                float gR = 215.0f + bev * 40.0f;
                                float gG = 168.0f + bev * 82.0f;
                                float gB = 75.0f  + SmoothStep(0.62f, 1.0f, bev) * 170.0f;
                                spR = spR * (1.0f - em) + gR * em;
                                spG = spG * (1.0f - em) + gG * em;
                                spB = spB * (1.0f - em) + gB * em;
                            }

                            // 5) Crisp Curved Upper Glass Reflection + Blinn-Phong Star Glint
                            float lx = ux + 0.18f, ly = uy + 0.34f;
                            float lensDist = sqrtf(lx * lx * 0.75f + ly * ly * 1.45f);
                            float glassArc = SmoothStep(0.52f, 0.36f, lensDist) * SmoothStep(-0.02f, -0.35f, uy) * 0.34f;
                            float specHot = powf(Clamp01(-0.38f * ux - 0.48f * uy + 0.79f * uz), 46.0f) * 0.88f;

                            float glint = Clamp01(glassArc + specHot);
                            spR = spR + (255.0f - spR) * glint;
                            spG = spG + (255.0f - spG) * glint;
                            spB = spB + (255.0f - spB) * glint;
                        }

                        float outA = sphereMask + bgA * (1.0f - sphereMask);
                        float outR = (spR * sphereMask + bgR * bgA * (1.0f - sphereMask)) / std::max(0.001f, outA);
                        float outG = (spG * sphereMask + bgG * bgA * (1.0f - sphereMask)) / std::max(0.001f, outA);
                        float outB = (spB * sphereMask + bgB * bgA * (1.0f - sphereMask)) / std::max(0.001f, outA);

                        accR += outR; accG += outG; accB += outB; accA += outA;
                    } else {
                        accR += bgR; accG += bgG; accB += bgB; accA += bgA;
                    }
                }
            }

            float fR = Clamp01(accR * (0.25f / 255.0f)) * 255.0f;
            float fG = Clamp01(accG * (0.25f / 255.0f)) * 255.0f;
            float fB = Clamp01(accB * (0.25f / 255.0f)) * 255.0f;
            float fA = Clamp01(accA * 0.25f);

            uint8_t a8 = (uint8_t)(fA * 255.0f + 0.5f);
            uint8_t pr = (uint8_t)((fR * fA) + 0.5f);
            uint8_t pg = (uint8_t)((fG * fA) + 0.5f);
            uint8_t pb = (uint8_t)((fB * fA) + 0.5f);

            pxBuf[py * S + px] = ((uint32_t)a8 << 24) | ((uint32_t)pr << 16) | ((uint32_t)pg << 8) | (uint32_t)pb;
        }
    }

    POINT ptSrc = { 0, 0 };
    POINT ptDst = { g_orbX, g_orbY };
    SIZE  szWnd = { S, S };
    BLENDFUNCTION bf = {};
    bf.BlendOp = AC_SRC_OVER;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat = AC_SRC_ALPHA;

    UpdateLayeredWindow(g_hwndOrb, hdcScreen, &ptDst, &szWnd, hdcMem, &ptSrc, 0, &bf, ULW_ALPHA);

    SelectObject(hdcMem, hOld);
    DeleteObject(hBmp);
    DeleteDC(hdcMem);
    ReleaseDC(NULL, hdcScreen);
}

static void ClampOrbPositionToMonitors() {
    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (vw <= 0) { vw = GetSystemMetrics(SM_CXSCREEN); vh = GetSystemMetrics(SM_CYSCREEN); }

    if (g_orbX < vx - 12) g_orbX = vx + 8;
    if (g_orbY < vy - 12) g_orbY = vy + 8;
    if (g_orbX + g_orbSizePx > vx + vw + 12) g_orbX = vx + vw - g_orbSizePx - 8;
    if (g_orbY + g_orbSizePx > vy + vh + 12) g_orbY = vy + vh - g_orbSizePx - 8;
}

static void MinimizeToFloatingOrb() {
    if (g_isMinimizedToOrb) return;
    g_isMinimizedToOrb = true;

    if (g_orbX < 0 || g_orbY < 0) {
        RECT wa = {};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        g_orbX = wa.right - g_orbSizePx - ScaleDPI(28);
        g_orbY = wa.top + ScaleDPI(90);
    }
    ClampOrbPositionToMonitors();

    ShowWindow(g_hwndMain, SW_HIDE);
    RenderAndPushOrbWindow();
    ShowWindow(g_hwndOrb, SW_SHOWNOACTIVATE);
    SetWindowPos(g_hwndOrb, HWND_TOPMOST, g_orbX, g_orbY, g_orbSizePx, g_orbSizePx, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    SetTimer(g_hwndOrb, TIMER_ORB_ANIM, 45, NULL);
}

static void RestoreFromFloatingOrb() {
    if (!g_isMinimizedToOrb) {
        ShowWindow(g_hwndMain, SW_SHOWNORMAL);
        SetForegroundWindow(g_hwndMain);
        return;
    }
    g_isMinimizedToOrb = false;
    KillTimer(g_hwndOrb, TIMER_ORB_ANIM);
    ShowWindow(g_hwndOrb, SW_HIDE);

    ShowWindow(g_hwndMain, SW_SHOWNORMAL);
    SetWindowPos(g_hwndMain, g_alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(g_hwndMain);
    if (g_hwndEdit) SetFocus(g_hwndEdit);
    InvalidateRect(g_hwndMain, NULL, FALSE);
}

// ============================================================================
//  Drawing Helpers for Modern Dark Rounded UI
// ============================================================================
static void FillRoundCard(HDC hdc, const RECT& rc, int rad, COLORREF fillClr, COLORREF borderClr, int borderWidth = 1) {
    HBRUSH hBr = CreateSolidBrush(fillClr);
    HPEN   hPn = CreatePen(PS_SOLID, borderWidth, borderClr);
    HBRUSH ob = (HBRUSH)SelectObject(hdc, hBr);
    HPEN   op = (HPEN)SelectObject(hdc, hPn);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, rad, rad);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(hBr);
    DeleteObject(hPn);
}

static HFONT MakeUIFont(int ptSize, int weight = FW_NORMAL, const wchar_t* face = L"Segoe UI") {
    LOGFONTW lf = {};
    lf.lfHeight = -MulDiv(ptSize, g_dpi, 72);
    lf.lfWeight = weight;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcsncpy(lf.lfFaceName, face, LF_FACESIZE - 1);
    return CreateFontIndirectW(&lf);
}

static void BlitRGBAImageCentered(HDC hdc, const RECT& stageRc, const RGBAImage& img, bool drawCheckerboard) {
    int sw = stageRc.right - stageRc.left;
    int sh = stageRc.bottom - stageRc.top;
    if (sw <= 8 || sh <= 8 || img.w <= 0 || img.h <= 0) return;

    if (drawCheckerboard) {
        int cell = ScaleDPI(10);
        HBRUSH b1 = CreateSolidBrush(RGB(24, 27, 40));
        HBRUSH b2 = CreateSolidBrush(RGB(31, 35, 52));
        for (int y = stageRc.top + 4; y < stageRc.bottom - 4; y += cell) {
            for (int x = stageRc.left + 4; x < stageRc.right - 4; x += cell) {
                RECT r = { x, y, std::min((int)stageRc.right - 4, x + cell), std::min((int)stageRc.bottom - 4, y + cell) };
                bool odd = (((x - stageRc.left) / cell) + ((y - stageRc.top) / cell)) & 1;
                FillRect(hdc, &r, odd ? b1 : b2);
            }
        }
        DeleteObject(b1);
        DeleteObject(b2);
    }

    int availW = sw - ScaleDPI(16);
    int availH = sh - ScaleDPI(16);
    float scale = std::min(1.0f, std::min((float)availW / (float)img.w, (float)availH / (float)img.h));
    int dw = std::max(1, (int)(img.w * scale));
    int dh = std::max(1, (int)(img.h * scale));
    int dx = stageRc.left + (sw - dw) / 2;
    int dy = stageRc.top + (sh - dh) / 2;

    HDC hdcBmp = CreateCompatibleDC(hdc);
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = img.w;
    bmi.bmiHeader.biHeight = -img.h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = NULL;
    HBITMAP hDib = CreateDIBSection(hdcBmp, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (hDib && bits) {
        memcpy(bits, img.bgraPremul.data(), (size_t)img.w * img.h * 4);
        HBITMAP hOld = (HBITMAP)SelectObject(hdcBmp, hDib);
        BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        AlphaBlend(hdc, dx, dy, dw, dh, hdcBmp, 0, 0, img.w, img.h, bf);
        SelectObject(hdcBmp, hOld);
        DeleteObject(hDib);
    }
    DeleteDC(hdcBmp);
}

static void RebuildFilteredList() {
    g_filteredIndices.clear();
    if (g_tabMode == TAB_REAL_TTF) {
        for (int i = 0; i < g_embeddedFontCount; ++i) {
            if (g_langFilter == FILTER_PERSIAN && !g_embeddedFonts[i].isPersian) continue;
            if (g_langFilter == FILTER_ENGLISH && g_embeddedFonts[i].isPersian) continue;
            g_filteredIndices.push_back(i);
        }
    } else {
        for (int i = 0; i < 24; ++i) {
            if (g_langFilter == FILTER_PERSIAN && g_unicodeStyles[i].langGroup != 1) continue;
            if (g_langFilter == FILTER_ENGLISH && g_unicodeStyles[i].langGroup != 2) continue;
            g_filteredIndices.push_back(i);
        }
    }
}

// ============================================================================
//  Main Window Full Flicker-Free Paint
// ============================================================================
static void PaintMainWindow(HWND hwnd, HDC hdcReal) {
    RECT rcClient = {};
    GetClientRect(hwnd, &rcClient);
    int W = rcClient.right;
    int H = rcClient.bottom;
    if (W <= 0 || H <= 0) return;

    HDC hdc = CreateCompatibleDC(hdcReal);
    HBITMAP hBuf = CreateCompatibleBitmap(hdcReal, W, H);
    HBITMAP hOldBuf = (HBITMAP)SelectObject(hdc, hBuf);

    // Exclude child EDIT rect from overdrawing flicker later via clipping only at BitBlt
    HBRUSH brBg = CreateSolidBrush(CLR_BG_MAIN);
    FillRect(hdc, &rcClient, brBg);
    DeleteObject(brBg);

    SetBkMode(hdc, TRANSPARENT);
    g_hitZones.clear();

    HFONT fTitle = MakeUIFont(11, FW_BOLD);
    HFONT fBold  = MakeUIFont(9, FW_SEMIBOLD);
    HFONT fReg   = MakeUIFont(9, FW_NORMAL);
    HFONT fSmall = MakeUIFont(8, FW_NORMAL);
    HFONT fPrevU = MakeUIFont(15, FW_NORMAL);

    // ------------------------------------------------------------------------
    // 1) TOP BAR (0 .. 54)
    // ------------------------------------------------------------------------
    int topH = ScaleDPI(54);
    RECT rcTop = { 0, 0, W, topH };
    HBRUSH brTop = CreateSolidBrush(CLR_BG_TOPBAR);
    FillRect(hdc, &rcTop, brTop);
    DeleteObject(brTop);

    HPEN penLine = CreatePen(PS_SOLID, 1, CLR_BORDER);
    HPEN oldPen = (HPEN)SelectObject(hdc, penLine);
    MoveToEx(hdc, 0, topH - 1, NULL); LineTo(hdc, W, topH - 1);
    SelectObject(hdc, oldPen);
    DeleteObject(penLine);

    // Left button: Prominent 3D Floating Orb Minimize button
    int pad = ScaleDPI(12);
    RECT rcBtnOrb = { pad, ScaleDPI(10), pad + ScaleDPI(188), topH - ScaleDPI(10) };
    bool hovOrb = (g_hoverZone == Z_BTN_FLOAT_ORB);
    FillRoundCard(hdc, rcBtnOrb, ScaleDPI(10), hovOrb ? RGB(130, 102, 255) : CLR_ACCENT, CLR_ACCENT_CYAN, 1);
    g_hitZones.push_back({ Z_BTN_FLOAT_ORB, rcBtnOrb });
    SelectObject(hdc, fBold);
    SetTextColor(hdc, RGB(255, 255, 255));
    DrawTextW(hdc, L"🟣 حالت آیکون شناور سه‌بعدی", -1, &rcBtnOrb, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // Toggle pills next to it
    int curX = rcBtnOrb.right + ScaleDPI(8);
    auto drawTogglePill = [&](ZoneID zid, bool on, const wchar_t* label, int wPx) {
        RECT r = { curX, ScaleDPI(12), curX + ScaleDPI(wPx), topH - ScaleDPI(12) };
        bool hov = (g_hoverZone == zid);
        COLORREF fill = on ? RGB(24, 58, 52) : (hov ? CLR_BG_CARD_HOV : CLR_BG_CARD);
        COLORREF brd  = on ? CLR_ACCENT_GREEN : CLR_BORDER;
        FillRoundCard(hdc, r, ScaleDPI(8), fill, brd, 1);
        SelectObject(hdc, fSmall);
        SetTextColor(hdc, on ? RGB(140, 255, 210) : CLR_TEXT_DIM);
        std::wstring txt = std::wstring(on ? L"✓ " : L"○ ") + label;
        DrawTextW(hdc, txt.c_str(), -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        g_hitZones.push_back({ zid, r });
        curX = r.right + ScaleDPI(6);
    };

    drawTogglePill(Z_TOGGLE_AUTOSEND, g_autoPasteToChat, L"ارسال خودکار به چت", 122);
    drawTogglePill(Z_TOGGLE_AUTOENTER, g_autoPressEnter, L"Enter خودکار", 92);
    drawTogglePill(Z_TOGGLE_TOPMOST, g_alwaysOnTop, L"همیشه رو", 78);

    // Right side of Top Bar: Target chat indicator + App title
    RECT rcRightTitle = { curX + ScaleDPI(8), ScaleDPI(6), W - pad, ScaleDPI(28) };
    SelectObject(hdc, fTitle);
    SetTextColor(hdc, CLR_TEXT_MAIN);
    DrawTextW(hdc, L"✨ فونت‌نگار سه‌بعدی — فارسی و انگلیسی", -1, &rcRightTitle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);

    RECT rcTargetInfo = { curX + ScaleDPI(8), ScaleDPI(28), W - pad, topH - ScaleDPI(4) };
    SelectObject(hdc, fSmall);
    SetTextColor(hdc, g_targetHwnd ? CLR_ACCENT_CYAN : CLR_ACCENT_GOLD);
    std::wstring tgtLine = L"🎯 مقصد ارسال: " + g_targetTitle;
    DrawTextW(hdc, tgtLine.c_str(), -1, &rcTargetInfo, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_RTLREADING);

    // ------------------------------------------------------------------------
    // 2) BOTTOM STATUS BAR
    // ------------------------------------------------------------------------
    int statusH = ScaleDPI(28);
    RECT rcStatus = { 0, H - statusH, W, H };
    HBRUSH brSt = CreateSolidBrush(RGB(12, 14, 22));
    FillRect(hdc, &rcStatus, brSt);
    DeleteObject(brSt);

    bool flashing = (GetTickCount() < g_flashUntilTick && !g_flashBanner.empty());
    RECT rcStText = { pad, H - statusH, W - pad, H };
    SelectObject(hdc, fSmall);
    SetTextColor(hdc, flashing ? CLR_ACCENT_GREEN : CLR_TEXT_DIM);
    DrawTextW(hdc, (flashing ? g_flashBanner : g_statusMsg).c_str(), -1, &rcStText,
              DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);

    // ------------------------------------------------------------------------
    // 3) TWO-COLUMN WORKSPACE
    // ------------------------------------------------------------------------
    int workTop = topH + ScaleDPI(10);
    int workBot = H - statusH - ScaleDPI(10);
    int leftW   = std::min(ScaleDPI(435), (W - pad * 3) * 44 / 100);
    RECT rcLeftCol  = { pad, workTop, pad + leftW, workBot };
    RECT rcRightCol = { rcLeftCol.right + pad, workTop, W - pad, workBot };

    // === LEFT COLUMN: Font Mode Tabs + Language Filter + Live Font Cards ===
    FillRoundCard(hdc, rcLeftCol, ScaleDPI(12), CLR_BG_PANEL, CLR_BORDER, 1);

    int lpad = ScaleDPI(10);
    int tabY = rcLeftCol.top + lpad;
    int tabH = ScaleDPI(36);
    int halfTabW = (leftW - lpad * 2 - ScaleDPI(6)) / 2;

    RECT rcTabTTF = { rcLeftCol.left + lpad, tabY, rcLeftCol.left + lpad + halfTabW, tabY + tabH };
    RECT rcTabUni = { rcTabTTF.right + ScaleDPI(6), tabY, rcLeftCol.right - lpad, tabY + tabH };

    FillRoundCard(hdc, rcTabTTF, ScaleDPI(8),
                  g_tabMode == TAB_REAL_TTF ? CLR_ACCENT : (g_hoverZone == Z_TAB_TTF ? CLR_BG_CARD_HOV : CLR_BG_CARD),
                  g_tabMode == TAB_REAL_TTF ? CLR_ACCENT_CYAN : CLR_BORDER);
    FillRoundCard(hdc, rcTabUni, ScaleDPI(8),
                  g_tabMode == TAB_UNICODE_TEXT ? CLR_ACCENT : (g_hoverZone == Z_TAB_UNICODE ? CLR_BG_CARD_HOV : CLR_BG_CARD),
                  g_tabMode == TAB_UNICODE_TEXT ? CLR_ACCENT_CYAN : CLR_BORDER);
    g_hitZones.push_back({ Z_TAB_TTF, rcTabTTF });
    g_hitZones.push_back({ Z_TAB_UNICODE, rcTabUni });

    SelectObject(hdc, fBold);
    SetTextColor(hdc, CLR_TEXT_MAIN);
    DrawTextW(hdc, L"🔥 فونت واقعی گرافیکی (۱۶)", -1, &rcTabTTF, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
    DrawTextW(hdc, L"🔤 فونت متنی یونیکد (۲۴)", -1, &rcTabUni, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);

    // Filter Pills
    int filtY = rcTabTTF.bottom + ScaleDPI(8);
    int filtH = ScaleDPI(28);
    int thirdW = (leftW - lpad * 2 - ScaleDPI(12)) / 3;
    RECT rcFAll = { rcLeftCol.left + lpad, filtY, rcLeftCol.left + lpad + thirdW, filtY + filtH };
    RECT rcFFa  = { rcFAll.right + ScaleDPI(6), filtY, rcFAll.right + ScaleDPI(6) + thirdW, filtY + filtH };
    RECT rcFEn  = { rcFFa.right + ScaleDPI(6), filtY, rcLeftCol.right - lpad, filtY + filtH };

    auto drawFilterChip = [&](ZoneID zid, LangFilter lfVal, const RECT& r, const wchar_t* lbl) {
        bool sel = (g_langFilter == lfVal);
        FillRoundCard(hdc, r, ScaleDPI(7), sel ? RGB(42, 48, 82) : CLR_BG_CARD, sel ? CLR_ACCENT_CYAN : CLR_BORDER);
        SelectObject(hdc, fSmall);
        SetTextColor(hdc, sel ? RGB(255, 255, 255) : CLR_TEXT_DIM);
        DrawTextW(hdc, lbl, -1, (LPRECT)&r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
        g_hitZones.push_back({ zid, r });
    };
    drawFilterChip(Z_FILT_ALL, FILTER_ALL,     rcFAll, L"همه فونت‌ها");
    drawFilterChip(Z_FILT_FA,  FILTER_PERSIAN, rcFFa,  L"🇮🇷 فونت فارسی");
    drawFilterChip(Z_FILT_EN,  FILTER_ENGLISH, rcFEn,  L"🇬🇧 فونت انگلیسی");

    // Scrollable Font Cards Viewport
    RebuildFilteredList();
    g_rcFontList = { rcLeftCol.left + lpad, filtY + filtH + ScaleDPI(8), rcLeftCol.right - lpad, rcLeftCol.bottom - lpad };
    int listH = g_rcFontList.bottom - g_rcFontList.top;
    int cardH = ScaleDPI(64);
    int cardGap = ScaleDPI(6);
    int totalContentH = (int)g_filteredIndices.size() * (cardH + cardGap);
    g_maxScrollY = std::max(0, totalContentH - listH);
    if (g_scrollY > g_maxScrollY) g_scrollY = g_maxScrollY;
    if (g_scrollY < 0) g_scrollY = 0;

    std::wstring sampleText = g_inputText.empty() ? L"سلام دنیا ✨ Font 3D" : g_inputText;
    // Single-line compact sample for card preview
    for (wchar_t& ch : sampleText) if (ch == L'\r' || ch == L'\n') ch = L' ';
    if (sampleText.size() > 42) sampleText = sampleText.substr(0, 42) + L"…";

    int savedDC = SaveDC(hdc);
    IntersectClipRect(hdc, g_rcFontList.left, g_rcFontList.top, g_rcFontList.right, g_rcFontList.bottom);

    int scrollBarW = (g_maxScrollY > 0) ? ScaleDPI(8) : 0;
    for (size_t idx = 0; idx < g_filteredIndices.size(); ++idx) {
        int realIdx = g_filteredIndices[idx];
        int cyTop = g_rcFontList.top + (int)idx * (cardH + cardGap) - g_scrollY;
        int cyBot = cyTop + cardH;
        if (cyBot < g_rcFontList.top || cyTop > g_rcFontList.bottom) continue;

        RECT rcCard = { g_rcFontList.left, cyTop, g_rcFontList.right - scrollBarW - ScaleDPI(3), cyBot };
        bool isSel = (g_tabMode == TAB_REAL_TTF) ? (realIdx == g_selTTF) : (realIdx == g_selUnicode);
        ZoneID czid = (ZoneID)(Z_CARD_BASE + (int)idx);
        bool isHov = (g_hoverZone == czid);

        FillRoundCard(hdc, rcCard, ScaleDPI(9),
                      isSel ? CLR_BG_CARD_SEL : (isHov ? CLR_BG_CARD_HOV : CLR_BG_CARD),
                      isSel ? CLR_ACCENT_CYAN : (isHov ? CLR_ACCENT : CLR_BORDER),
                      isSel ? 2 : 1);

        // Clip zone to visible viewport for accurate mouse clicks
        RECT rcClipHit = rcCard;
        rcClipHit.top = std::max(rcClipHit.top, g_rcFontList.top);
        rcClipHit.bottom = std::min(rcClipHit.bottom, g_rcFontList.bottom);
        if (rcClipHit.bottom > rcClipHit.top) g_hitZones.push_back({ czid, rcClipHit });

        // Card header row
        RECT rcHdr = { rcCard.left + ScaleDPI(10), rcCard.top + ScaleDPI(4), rcCard.right - ScaleDPI(10), rcCard.top + ScaleDPI(22) };
        SelectObject(hdc, fSmall);
        if (g_tabMode == TAB_REAL_TTF) {
            const EmbeddedFontMeta& m = g_embeddedFonts[realIdx];
            SetTextColor(hdc, isSel ? CLR_ACCENT_CYAN : CLR_TEXT_DIM);
            DrawTextW(hdc, m.displayName, -1, &rcHdr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
            SetTextColor(hdc, CLR_TEXT_MUTED);
            DrawTextW(hdc, m.categoryTag, -1, &rcHdr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);

            // Render live sample in the ACTUAL embedded TTF font!
            HFONT hfSample = MakeUIFont(14, FW_NORMAL, m.familyName);
            SelectObject(hdc, hfSample);
            SetTextColor(hdc, CLR_TEXT_MAIN);
            RECT rcSample = { rcCard.left + ScaleDPI(10), rcCard.top + ScaleDPI(22), rcCard.right - ScaleDPI(10), rcCard.bottom - ScaleDPI(4) };
            DrawTextW(hdc, sampleText.c_str(), -1, &rcSample,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | (ContainsRTL(sampleText) ? DT_RTLREADING : 0));
            SelectObject(hdc, fReg);
            DeleteObject(hfSample);
        } else {
            const UnicodeStyleSpec& us = g_unicodeStyles[realIdx];
            SetTextColor(hdc, isSel ? CLR_ACCENT_CYAN : CLR_TEXT_DIM);
            DrawTextW(hdc, us.title, -1, &rcHdr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
            SetTextColor(hdc, CLR_TEXT_MUTED);
            DrawTextW(hdc, us.badge, -1, &rcHdr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);

            // Render live sample in standard Segoe UI (100% honest WYSIWYG Unicode!)
            std::wstring uniSample = TransformUnicodeStyle(sampleText, realIdx);
            SelectObject(hdc, fBold);
            SetTextColor(hdc, CLR_TEXT_MAIN);
            RECT rcSample = { rcCard.left + ScaleDPI(10), rcCard.top + ScaleDPI(23), rcCard.right - ScaleDPI(10), rcCard.bottom - ScaleDPI(4) };
            DrawTextW(hdc, uniSample.c_str(), -1, &rcSample,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | (ContainsRTL(uniSample) ? DT_RTLREADING : 0));
        }
    }

    // Custom dark scrollbar thumb
    if (g_maxScrollY > 0) {
        RECT rcTrack = { g_rcFontList.right - ScaleDPI(6), g_rcFontList.top, g_rcFontList.right, g_rcFontList.bottom };
        FillRoundCard(hdc, rcTrack, ScaleDPI(3), RGB(18, 20, 32), RGB(18, 20, 32));
        int thumbH = std::max(ScaleDPI(28), MulDiv(listH, listH, totalContentH));
        int thumbY = g_rcFontList.top + MulDiv(g_scrollY, listH - thumbH, g_maxScrollY);
        RECT rcThumb = { rcTrack.left, thumbY, rcTrack.right, thumbY + thumbH };
        FillRoundCard(hdc, rcThumb, ScaleDPI(3), CLR_ACCENT, CLR_ACCENT);
    }
    RestoreDC(hdc, savedDC);

    // === RIGHT COLUMN: Input Box + Exact Send Preview + Send Buttons + Live Chat Feed ===
    int rW = rcRightCol.right - rcRightCol.left;

    // Section R1: Input Card (top 112 px)
    int inputCardH = ScaleDPI(112);
    RECT rcInputCard = { rcRightCol.left, rcRightCol.top, rcRightCol.right, rcRightCol.top + inputCardH };
    FillRoundCard(hdc, rcInputCard, ScaleDPI(12), CLR_BG_PANEL, CLR_BORDER, 1);

    // Small helper buttons on left of input header: Clear / Sample / Enter-to-send toggle
    RECT rcBtnClear  = { rcInputCard.left + lpad, rcInputCard.top + ScaleDPI(5), rcInputCard.left + lpad + ScaleDPI(66), rcInputCard.top + ScaleDPI(27) };
    RECT rcBtnSample = { rcBtnClear.right + ScaleDPI(6), rcBtnClear.top, rcBtnClear.right + ScaleDPI(78), rcBtnClear.bottom };
    RECT rcBtnEntKey = { rcBtnSample.right + ScaleDPI(6), rcBtnClear.top, rcBtnSample.right + ScaleDPI(118), rcBtnClear.bottom };

    RECT rcInHdr = { rcBtnEntKey.right + ScaleDPI(8), rcInputCard.top + ScaleDPI(6), rcInputCard.right - lpad, rcInputCard.top + ScaleDPI(28) };
    SelectObject(hdc, fBold);
    SetTextColor(hdc, CLR_TEXT_MAIN);
    DrawTextW(hdc, L"✍️ متن پیام (فارسی / انگلیسی):", -1, &rcInHdr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_RTLREADING);

    FillRoundCard(hdc, rcBtnClear, ScaleDPI(6), g_hoverZone == Z_BTN_CLEAR ? CLR_BG_CARD_HOV : CLR_BG_CARD, CLR_BORDER);
    FillRoundCard(hdc, rcBtnSample, ScaleDPI(6), g_hoverZone == Z_BTN_SAMPLE ? CLR_BG_CARD_HOV : CLR_BG_CARD, CLR_BORDER);
    FillRoundCard(hdc, rcBtnEntKey, ScaleDPI(6), g_enterKeySends ? RGB(24, 58, 52) : CLR_BG_CARD, g_enterKeySends ? CLR_ACCENT_GREEN : CLR_BORDER);
    SelectObject(hdc, fSmall);
    SetTextColor(hdc, CLR_TEXT_DIM);
    DrawTextW(hdc, L"✕ پاک‌کردن", -1, &rcBtnClear, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
    DrawTextW(hdc, L"🎲 متن نمونه", -1, &rcBtnSample, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
    SetTextColor(hdc, g_enterKeySends ? RGB(140, 255, 210) : CLR_TEXT_DIM);
    DrawTextW(hdc, g_enterKeySends ? L"✓ Enter = ارسال" : L"○ Enter = خط جدید", -1, &rcBtnEntKey, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
    g_hitZones.push_back({ Z_BTN_CLEAR, rcBtnClear });
    g_hitZones.push_back({ Z_BTN_SAMPLE, rcBtnSample });
    g_hitZones.push_back({ Z_TOGGLE_ENTERSEND, rcBtnEntKey });

    RECT rcEditFrame = { rcInputCard.left + lpad, rcInputCard.top + ScaleDPI(32), rcInputCard.right - lpad, rcInputCard.bottom - ScaleDPI(8) };
    FillRoundCard(hdc, rcEditFrame, ScaleDPI(8), CLR_BG_EDIT, CLR_ACCENT, 1);

    // Section R2: Exact Output Live Preview Stage (2-row non-overlapping header in TTF mode!)
    int prevTop = rcInputCard.bottom + ScaleDPI(10);
    int prevH   = ScaleDPI(216);
    RECT rcPrevCard = { rcRightCol.left, prevTop, rcRightCol.right, prevTop + prevH };
    FillRoundCard(hdc, rcPrevCard, ScaleDPI(12), CLR_BG_PANEL, CLR_BORDER, 1);

    int stageTopOffset = ScaleDPI(34);
    if (g_tabMode == TAB_REAL_TTF) {
        RECT rcPrevHdr = { rcPrevCard.left + lpad, rcPrevCard.top + ScaleDPI(5), rcPrevCard.right - lpad, rcPrevCard.top + ScaleDPI(26) };
        SelectObject(hdc, fBold);
        SetTextColor(hdc, CLR_ACCENT_CYAN);
        DrawTextW(hdc, L"👁 خروجی دقیق ارسالی (استیکر شفاف تلگرام / کارت فونت واقعی — بدون تغییر در مقصد)", -1, &rcPrevHdr,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_RTLREADING);

        // Clean Row 2: 5 Visual Theme Chips + Font size A- / pt / A+
        const wchar_t* thNames[5] = { L"💎 استیکر شفاف", L"🌙 حباب تیره", L"👑 طلایی سه‌بعدی", L"⚡ نئون سایبر", L"☀️ کارت روشن" };
        const int thWidths[5]     = { 88, 72, 86, 76, 68 };
        int tx = rcPrevCard.left + lpad;
        int ty1 = rcPrevCard.top + ScaleDPI(29);
        int ty2 = rcPrevCard.top + ScaleDPI(52);
        SelectObject(hdc, fSmall);
        for (int t = 0; t < 5; ++t) {
            RECT rt = { tx, ty1, tx + ScaleDPI(thWidths[t]), ty2 };
            bool sel = (g_visualTheme == t);
            FillRoundCard(hdc, rt, ScaleDPI(6), sel ? CLR_ACCENT : CLR_BG_CARD, sel ? CLR_ACCENT_CYAN : CLR_BORDER);
            SetTextColor(hdc, sel ? RGB(255, 255, 255) : CLR_TEXT_DIM);
            DrawTextW(hdc, thNames[t], -1, &rt, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
            g_hitZones.push_back({ (ZoneID)(Z_THEME_0 + t), rt });
            tx = rt.right + ScaleDPI(5);
        }
        RECT rMinus = { tx + ScaleDPI(4), ty1, tx + ScaleDPI(30), ty2 };
        RECT rPlus  = { rMinus.right + ScaleDPI(4), ty1, rMinus.right + ScaleDPI(30), ty2 };
        FillRoundCard(hdc, rMinus, ScaleDPI(6), CLR_BG_CARD, CLR_BORDER);
        FillRoundCard(hdc, rPlus,  ScaleDPI(6), CLR_BG_CARD, CLR_BORDER);
        SetTextColor(hdc, CLR_TEXT_MAIN);
        DrawTextW(hdc, L"A-", -1, &rMinus, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DrawTextW(hdc, L"A+", -1, &rPlus,  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        g_hitZones.push_back({ Z_FSIZE_DEC, rMinus });
        g_hitZones.push_back({ Z_FSIZE_INC, rPlus });
        stageTopOffset = ScaleDPI(58);
    } else {
        RECT rcPrevHdr = { rcPrevCard.left + lpad, rcPrevCard.top + ScaleDPI(6), rcPrevCard.right - lpad, rcPrevCard.top + ScaleDPI(30) };
        SelectObject(hdc, fBold);
        SetTextColor(hdc, CLR_ACCENT_CYAN);
        DrawTextW(hdc, L"👁 خروجی دقیق ارسالی (متن یونیکد واقعی — دقیقاً همین کاراکترها ارسال می‌شوند)", -1, &rcPrevHdr,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_RTLREADING);
    }

    RECT rcStage = { rcPrevCard.left + lpad, rcPrevCard.top + stageTopOffset, rcPrevCard.right - lpad, rcPrevCard.bottom - lpad };
    FillRoundCard(hdc, rcStage, ScaleDPI(9), RGB(16, 18, 28), CLR_BORDER, 1);

    std::wstring liveIn = g_inputText.empty() ? L"سلام رفیق چطوری؟ ✨ Font 3D" : g_inputText;
    if (g_tabMode == TAB_REAL_TTF) {
        if (g_previewDirty) {
            g_livePreviewImg = RenderRealFontSticker(liveIn, g_selTTF, g_fontSizePt, g_visualTheme, 460);
            g_previewDirty = false;
        }
        BlitRGBAImageCentered(hdc, rcStage, g_livePreviewImg, g_visualTheme == 0);
    } else {
        std::wstring uniOut = TransformUnicodeStyle(liveIn, g_selUnicode);
        SelectObject(hdc, fPrevU);
        SetTextColor(hdc, CLR_TEXT_MAIN);
        RECT rcTxt = { rcStage.left + ScaleDPI(14), rcStage.top + ScaleDPI(10), rcStage.right - ScaleDPI(14), rcStage.bottom - ScaleDPI(10) };
        DrawTextW(hdc, uniOut.c_str(), -1, &rcTxt,
                  DT_CENTER | DT_VCENTER | DT_WORDBREAK | DT_NOPREFIX | (ContainsRTL(uniOut) ? DT_RTLREADING : 0));
    }

    // Section R3: Action Buttons Row
    int actTop = rcPrevCard.bottom + ScaleDPI(10);
    int actH   = ScaleDPI(46);
    int wSend  = (rW * 52) / 100;
    int wCopy  = (rW - wSend - ScaleDPI(16)) / 2;

    RECT rcBtnExtra = { rcRightCol.left, actTop, rcRightCol.left + wCopy, actTop + actH };
    RECT rcBtnCopy  = { rcBtnExtra.right + ScaleDPI(8), actTop, rcBtnExtra.right + ScaleDPI(8) + wCopy, actTop + actH };
    RECT rcBtnSend  = { rcBtnCopy.right + ScaleDPI(8), actTop, rcRightCol.right, actTop + actH };

    FillRoundCard(hdc, rcBtnSend, ScaleDPI(10),
                  g_hoverZone == Z_BTN_SEND_MAIN ? RGB(18, 215, 145) : CLR_ACCENT_GREEN,
                  RGB(120, 255, 200), 1);
    FillRoundCard(hdc, rcBtnCopy, ScaleDPI(10),
                  g_hoverZone == Z_BTN_COPY_MAIN ? CLR_BG_CARD_HOV : CLR_BG_CARD, CLR_ACCENT_CYAN, 1);
    FillRoundCard(hdc, rcBtnExtra, ScaleDPI(10),
                  g_hoverZone == Z_BTN_EXTRA_ACT ? CLR_BG_CARD_HOV : CLR_BG_CARD, CLR_BORDER, 1);

    g_hitZones.push_back({ Z_BTN_SEND_MAIN, rcBtnSend });
    g_hitZones.push_back({ Z_BTN_COPY_MAIN, rcBtnCopy });
    g_hitZones.push_back({ Z_BTN_EXTRA_ACT, rcBtnExtra });

    SelectObject(hdc, fBold);
    SetTextColor(hdc, RGB(10, 22, 18));
    DrawTextW(hdc, L"🚀 ارسال دقیق با همین فونت", -1, &rcBtnSend, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);

    SetTextColor(hdc, CLR_TEXT_MAIN);
    DrawTextW(hdc, L"📋 کپی فونت", -1, &rcBtnCopy, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
    DrawTextW(hdc, (g_tabMode == TAB_REAL_TTF) ? L"💾 ذخیره WEBP / PNG" : L"🔤 کپی یونیکد", -1, &rcBtnExtra,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);

    // Section R4: Sent Messages Live Verification Feed
    int feedTop = actTop + actH + ScaleDPI(10);
    if (workBot - feedTop >= ScaleDPI(70)) {
        RECT rcFeed = { rcRightCol.left, feedTop, rcRightCol.right, workBot };
        FillRoundCard(hdc, rcFeed, ScaleDPI(12), CLR_BG_PANEL, CLR_BORDER, 1);

        RECT rcFHdr = { rcFeed.left + lpad, rcFeed.top + ScaleDPI(5), rcFeed.right - lpad, rcFeed.top + ScaleDPI(25) };
        SelectObject(hdc, fSmall);
        SetTextColor(hdc, CLR_TEXT_DIM);
        DrawTextW(hdc, L"💬 آخرین پیام‌های ارسال‌شده (تضمین ارسال دقیق با همان فونت):", -1, &rcFHdr,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);

        int fy = rcFHdr.bottom + ScaleDPI(4);
        int savedFeed = SaveDC(hdc);
        IntersectClipRect(hdc, rcFeed.left + 4, fy, rcFeed.right - 4, rcFeed.bottom - 6);

        if (g_sentFeed.empty()) {
            RECT rcEmpty = { rcFeed.left + lpad, fy, rcFeed.right - lpad, rcFeed.bottom - lpad };
            SetTextColor(hdc, CLR_TEXT_MUTED);
            DrawTextW(hdc, L"هنوز پیامی ارسال نشده — روی «🚀 ارسال دقیق با همین فونت» کلیک کنید یا کلید Enter را بزنید!",
                      -1, &rcEmpty, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
        } else {
            for (size_t i = 0; i < g_sentFeed.size(); ++i) {
                const SentItem& si = g_sentFeed[i];
                int bh = si.isImage ? ScaleDPI(66) : ScaleDPI(50);
                if (fy + bh > rcFeed.bottom + ScaleDPI(20)) break;

                RECT rcBub = { rcFeed.left + lpad, fy, rcFeed.right - lpad, fy + bh };
                FillRoundCard(hdc, rcBub, ScaleDPI(8), RGB(25, 32, 48), RGB(52, 72, 110), 1);

                RECT rcMeta = { rcBub.left + ScaleDPI(8), rcBub.top + ScaleDPI(3), rcBub.right - ScaleDPI(8), rcBub.top + ScaleDPI(19) };
                SelectObject(hdc, fSmall);
                SetTextColor(hdc, CLR_ACCENT_GREEN);
                std::wstring metaRight = L"✓ " + si.label + L"  •  " + si.timeStr;
                DrawTextW(hdc, metaRight.c_str(), -1, &rcMeta, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
                SetTextColor(hdc, CLR_TEXT_DIM);
                DrawTextW(hdc, si.targetInfo.c_str(), -1, &rcMeta, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_RTLREADING);

                RECT rcBody = { rcBub.left + ScaleDPI(10), rcBub.top + ScaleDPI(19), rcBub.right - ScaleDPI(10), rcBub.bottom - ScaleDPI(4) };
                if (si.isImage) {
                    BlitRGBAImageCentered(hdc, rcBody, si.img, false);
                } else {
                    SelectObject(hdc, fBold);
                    SetTextColor(hdc, CLR_TEXT_MAIN);
                    DrawTextW(hdc, si.unicodeText.c_str(), -1, &rcBody,
                              DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | (ContainsRTL(si.unicodeText) ? DT_RTLREADING : 0));
                }
                fy += bh + ScaleDPI(6);
            }
        }
        RestoreDC(hdc, savedFeed);
    }

    // Exclude child EDIT area right before blitting so typing never flickers!
    if (g_hwndEdit && IsWindowVisible(g_hwndEdit)) {
        RECT rcEdScreen = {};
        GetWindowRect(g_hwndEdit, &rcEdScreen);
        MapWindowPoints(NULL, hwnd, (LPPOINT)&rcEdScreen, 2);
        ExcludeClipRect(hdcReal, rcEdScreen.left, rcEdScreen.top, rcEdScreen.right, rcEdScreen.bottom);
    }
    BitBlt(hdcReal, 0, 0, W, H, hdc, 0, 0, SRCCOPY);

    DeleteObject(fTitle);
    DeleteObject(fBold);
    DeleteObject(fReg);
    DeleteObject(fSmall);
    DeleteObject(fPrevU);
    SelectObject(hdc, hOldBuf);
    DeleteObject(hBuf);
    DeleteDC(hdc);
}

// ============================================================================
//  Layout & Hit Testing
// ============================================================================
static void LayoutControls(HWND hwnd) {
    if (!g_hwndEdit) return;
    RECT rc = {};
    GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    if (W <= 100 || H <= 100) return;

    int pad = ScaleDPI(12);
    int lpad = ScaleDPI(10);
    int topH = ScaleDPI(54);
    int workTop = topH + ScaleDPI(10);
    int leftW = std::min(ScaleDPI(435), (W - pad * 3) * 44 / 100);
    int rightLeft = pad + leftW + pad;
    int rightRight = W - pad;
    int inputCardH = ScaleDPI(112);

    int ex = rightLeft + lpad + ScaleDPI(8);
    int ey = workTop + ScaleDPI(36);
    int ew = (rightRight - lpad - ScaleDPI(8)) - ex;
    int eh = (workTop + inputCardH - ScaleDPI(12)) - ey;
    MoveWindow(g_hwndEdit, ex, ey, std::max(40, ew), std::max(24, eh), TRUE);
}

static int HitTestZones(POINT pt) {
    for (int i = (int)g_hitZones.size() - 1; i >= 0; --i) {
        if (PtInRect(&g_hitZones[i].rc, pt)) return g_hitZones[i].id;
    }
    return Z_NONE;
}

static void HandleZoneClick(HWND hwnd, int zid) {
    if (zid == Z_NONE) return;

    static int s_sampleCycle = 0;
    static const wchar_t* kSamples[] = {
        L"سلام رفیق چطوری؟ ✨ Font 3D",
        L"زندگی زیباست اگر زیبا ببینی 🌹 Luxury Style",
        L"امشب همه چی عالیه! 🔥 Royal Power 2026",
        L"عشق یعنی لبخند تو در شلوغی دنیا ✨",
        L"Unstoppable Mind • ذهن توقف‌ناپذیر ⚡"
    };

    if (zid >= Z_CARD_BASE) {
        int visIdx = zid - Z_CARD_BASE;
        if (visIdx >= 0 && visIdx < (int)g_filteredIndices.size()) {
            int realIdx = g_filteredIndices[visIdx];
            if (g_tabMode == TAB_REAL_TTF) {
                g_selTTF = realIdx;
                g_previewDirty = true;
            } else {
                g_selUnicode = realIdx;
            }
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return;
    }

    switch (zid) {
        case Z_BTN_FLOAT_ORB:
            MinimizeToFloatingOrb();
            break;
        case Z_TOGGLE_AUTOSEND:
            g_autoPasteToChat = !g_autoPasteToChat;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case Z_TOGGLE_AUTOENTER:
            g_autoPressEnter = !g_autoPressEnter;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case Z_TOGGLE_TOPMOST:
            g_alwaysOnTop = !g_alwaysOnTop;
            SetWindowPos(hwnd, g_alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                         0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case Z_TOGGLE_ENTERSEND:
            g_enterKeySends = !g_enterKeySends;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case Z_TAB_TTF:
            g_tabMode = TAB_REAL_TTF;
            g_scrollY = 0;
            g_previewDirty = true;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case Z_TAB_UNICODE:
            g_tabMode = TAB_UNICODE_TEXT;
            g_scrollY = 0;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case Z_FILT_ALL:
            g_langFilter = FILTER_ALL; g_scrollY = 0; InvalidateRect(hwnd, NULL, FALSE); break;
        case Z_FILT_FA:
            g_langFilter = FILTER_PERSIAN; g_scrollY = 0; InvalidateRect(hwnd, NULL, FALSE); break;
        case Z_FILT_EN:
            g_langFilter = FILTER_ENGLISH; g_scrollY = 0; InvalidateRect(hwnd, NULL, FALSE); break;
        case Z_BTN_CLEAR:
            g_inputText.clear();
            SetWindowTextW(g_hwndEdit, L"");
            SetFocus(g_hwndEdit);
            g_previewDirty = true;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case Z_BTN_SAMPLE:
            s_sampleCycle = (s_sampleCycle + 1) % 5;
            g_inputText = kSamples[s_sampleCycle];
            SetWindowTextW(g_hwndEdit, g_inputText.c_str());
            g_previewDirty = true;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case Z_THEME_0: case Z_THEME_1: case Z_THEME_2: case Z_THEME_3: case Z_THEME_4:
            g_visualTheme = zid - Z_THEME_0;
            g_previewDirty = true;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case Z_FSIZE_DEC:
            g_fontSizePt = std::max(22, g_fontSizePt - 4);
            g_previewDirty = true;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case Z_FSIZE_INC:
            g_fontSizePt = std::min(72, g_fontSizePt + 4);
            g_previewDirty = true;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case Z_BTN_SEND_MAIN:
            ExecuteSendAction(false);
            break;
        case Z_BTN_COPY_MAIN:
            ExecuteSendAction(true);
            break;
        case Z_BTN_EXTRA_ACT:
            if (g_tabMode == TAB_REAL_TTF) {
                if (g_previewDirty || g_livePreviewImg.w == 0) {
                    std::wstring t = g_inputText.empty() ? L"سلام رفیق چطوری؟ ✨ Font 3D" : g_inputText;
                    g_livePreviewImg = RenderRealFontSticker(t, g_selTTF, g_fontSizePt, g_visualTheme, 460);
                    g_previewDirty = false;
                }
                if (SavePNGToFileDialog(hwnd, g_livePreviewImg)) {
                    FlashStatusBanner(L"✓ تصویر فونت واقعی با موفقیت به‌صورت PNG ذخیره شد!");
                }
            } else {
                std::wstring t = g_inputText.empty() ? L"سلام رفیق چطوری؟ ✨ Font 3D" : g_inputText;
                CopyTextToClipboard(hwnd, TransformUnicodeStyle(t, g_selUnicode));
                FlashStatusBanner(L"✓ متن یونیکد با موفقیت در کلیپ‌بورد کپی شد!");
            }
            break;
    }
}

// ============================================================================
//  Subclassed Input Edit Control (Ctrl+A + Enter/Ctrl+Enter Quick Send)
// ============================================================================
static LRESULT CALLBACK EditSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        bool shift = (GetKeyState(VK_SHIFT)   & 0x8000) != 0;
        if (ctrl && wParam == 'A') {
            SendMessageW(hwnd, EM_SETSEL, 0, -1);
            return 0;
        }
        if (wParam == VK_RETURN) {
            if (ctrl || (g_enterKeySends && !shift)) {
                ExecuteSendAction(false);
                return 0;
            }
        }
    } else if (msg == WM_CHAR) {
        if (wParam == 1) return 0; // Ctrl+A beep suppression
        if (wParam == 10 || (wParam == 13 && (g_enterKeySends && !(GetKeyState(VK_SHIFT) & 0x8000)))) {
            return 0;
        }
    }
    return CallWindowProcW(g_origEditProc, hwnd, msg, wParam, lParam);
}

// ============================================================================
//  Floating 3D Orb Window Procedure (Draggable + Click to Restore + Menu)
// ============================================================================
static LRESULT CALLBACK OrbWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(NULL, g_orbDragging ? IDC_SIZEALL : IDC_HAND));
            return TRUE;

        case WM_MOUSEMOVE: {
            if (!g_orbHover) {
                g_orbHover = true;
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                RenderAndPushOrbWindow();
            }
            if (g_orbPressed) {
                POINT cur = {};
                GetCursorPos(&cur);
                int dx = cur.x - g_orbDragStartMouse.x;
                int dy = cur.y - g_orbDragStartMouse.y;
                if (!g_orbDragging && (abs(dx) > 5 || abs(dy) > 5)) {
                    g_orbDragging = true;
                }
                if (g_orbDragging) {
                    g_orbX = g_orbDragStartWin.x + dx;
                    g_orbY = g_orbDragStartWin.y + dy;
                    SetWindowPos(hwnd, HWND_TOPMOST, g_orbX, g_orbY, g_orbSizePx, g_orbSizePx,
                                 SWP_NOACTIVATE | SWP_NOSIZE);
                }
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            g_orbHover = false;
            RenderAndPushOrbWindow();
            return 0;

        case WM_LBUTTONDOWN: {
            g_orbPressed = true;
            g_orbDragging = false;
            GetCursorPos(&g_orbDragStartMouse);
            g_orbDragStartWin = { g_orbX, g_orbY };
            SetCapture(hwnd);
            RenderAndPushOrbWindow();
            return 0;
        }

        case WM_LBUTTONUP: {
            bool wasDrag = g_orbDragging;
            bool wasPress = g_orbPressed;
            g_orbPressed = false;
            g_orbDragging = false;
            ReleaseCapture();
            if (wasDrag) {
                ClampOrbPositionToMonitors();
                RenderAndPushOrbWindow();
            } else if (wasPress) {
                RestoreFromFloatingOrb();
            }
            return 0;
        }

        case WM_LBUTTONDBLCLK:
            RestoreFromFloatingOrb();
            return 0;

        case WM_RBUTTONUP: {
            POINT pt = {};
            GetCursorPos(&pt);
            HMENU hMenu = CreatePopupMenu();
            AppendMenuW(hMenu, MF_STRING, IDM_ORB_RESTORE,    L"✨ باز کردن استودیو فونت");
            AppendMenuW(hMenu, MF_STRING, IDM_ORB_SNAP_RIGHT, L"📌 چسباندن به لبه راست صفحه");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hMenu, MF_STRING, IDM_ORB_EXIT,       L"❌ خروج کامل");
            SetForegroundWindow(hwnd);
            int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
            DestroyMenu(hMenu);
            if (cmd == IDM_ORB_RESTORE) {
                RestoreFromFloatingOrb();
            } else if (cmd == IDM_ORB_SNAP_RIGHT) {
                RECT wa = {};
                SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
                g_orbX = wa.right - g_orbSizePx - ScaleDPI(12);
                RenderAndPushOrbWindow();
            } else if (cmd == IDM_ORB_EXIT) {
                DestroyWindow(g_hwndMain);
            }
            return 0;
        }

        case WM_TIMER:
            if (wParam == TIMER_ORB_ANIM && g_isMinimizedToOrb) {
                g_orbPhase += 0.14f;
                if (g_orbPhase > 6.283185f) g_orbPhase -= 6.283185f;
                RenderAndPushOrbWindow();
            }
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ============================================================================
//  Main Studio Window Procedure
// ============================================================================
static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            HFONT hfEdit = MakeUIFont(12, FW_NORMAL);
            g_hwndEdit = CreateWindowExW(
                0, L"EDIT", g_inputText.c_str(),
                WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_RIGHT,
                0, 0, 100, 50, hwnd, (HMENU)101, g_hInst, NULL);
            SendMessageW(g_hwndEdit, WM_SETFONT, (WPARAM)hfEdit, TRUE);
            g_origEditProc = (WNDPROC)SetWindowLongPtrW(g_hwndEdit, GWLP_WNDPROC, (LONG_PTR)EditSubclassProc);

            SetTimer(hwnd, TIMER_TRACK_TARGET, 220, NULL);
            RegisterHotKey(hwnd, HOTKEY_TOGGLE_ID, MOD_CONTROL | MOD_SHIFT, 'F');

            // Add system tray safety icon
            g_nid.cbSize = sizeof(g_nid);
            g_nid.hWnd = hwnd;
            g_nid.uID = 1;
            g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
            g_nid.uCallbackMessage = WM_TRAYICON;
            g_nid.hIcon = CreateRuntimeOrbIcon(32);
            if (!g_nid.hIcon) g_nid.hIcon = LoadIconW(NULL, IDI_APPLICATION);
            wcscpy(g_nid.szTip, L"فونت‌نگار سه‌بعدی (کلیک = نمایش پنل)");
            g_trayAdded = Shell_NotifyIconW(NIM_ADD, &g_nid) != FALSE;

            LayoutControls(hwnd);
            return 0;
        }

        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) {
                MinimizeToFloatingOrb();
                return 0;
            }
            LayoutControls(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;

        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = (MINMAXINFO*)lParam;
            mmi->ptMinTrackSize.x = ScaleDPI(820);
            mmi->ptMinTrackSize.y = ScaleDPI(560);
            return 0;
        }

        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_MINIMIZE) {
                MinimizeToFloatingOrb();
                return 0;
            }
            break;

        case WM_HOTKEY:
            if (wParam == HOTKEY_TOGGLE_ID) {
                if (g_isMinimizedToOrb) RestoreFromFloatingOrb();
                else MinimizeToFloatingOrb();
                return 0;
            }
            break;

        case WM_TRAYICON:
            if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
                RestoreFromFloatingOrb();
            } else if (lParam == WM_RBUTTONUP) {
                POINT pt = {};
                GetCursorPos(&pt);
                HMENU hm = CreatePopupMenu();
                AppendMenuW(hm, MF_STRING, 1, g_isMinimizedToOrb ? L"✨ باز کردن پنل فونت" : L"🟣 حالت آیکون شناور سه‌بعدی");
                AppendMenuW(hm, MF_STRING, 2, L"❌ خروج");
                SetForegroundWindow(hwnd);
                int c = TrackPopupMenu(hm, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
                DestroyMenu(hm);
                if (c == 1) {
                    if (g_isMinimizedToOrb) RestoreFromFloatingOrb();
                    else MinimizeToFloatingOrb();
                } else if (c == 2) {
                    DestroyWindow(hwnd);
                }
            }
            return 0;

        case WM_COMMAND:
            if (LOWORD(wParam) == 101 && HIWORD(wParam) == EN_CHANGE) {
                int len = GetWindowTextLengthW(g_hwndEdit);
                std::wstring buf(len + 1, L'\0');
                GetWindowTextW(g_hwndEdit, &buf[0], len + 1);
                buf.resize(len);
                g_inputText = buf;
                g_previewDirty = true;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_CTLCOLOREDIT: {
            HDC hdcEd = (HDC)wParam;
            SetTextColor(hdcEd, CLR_TEXT_MAIN);
            SetBkColor(hdcEd, CLR_BG_EDIT);
            return (LRESULT)g_brEditBg;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps = {};
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintMainWindow(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_MOUSEMOVE: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            int hz = HitTestZones(pt);
            if (hz != g_hoverZone) {
                g_hoverZone = hz;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            SetCursor(LoadCursorW(NULL, hz != Z_NONE ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_LBUTTONDOWN: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            g_downZone = HitTestZones(pt);
            return 0;
        }

        case WM_LBUTTONUP: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            int upZone = HitTestZones(pt);
            if (upZone != Z_NONE && upZone == g_downZone) {
                HandleZoneClick(hwnd, upZone);
            }
            g_downZone = Z_NONE;
            return 0;
        }

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            g_scrollY -= (delta / WHEEL_DELTA) * ScaleDPI(48);
            if (g_scrollY < 0) g_scrollY = 0;
            if (g_scrollY > g_maxScrollY) g_scrollY = g_maxScrollY;
            InvalidateRect(hwnd, &g_rcFontList, FALSE);
            return 0;
        }

        case WM_TIMER:
            if (wParam == TIMER_TRACK_TARGET) {
                UpdateTargetChatWindow();
            } else if (wParam == TIMER_FLASH_STATUS) {
                KillTimer(hwnd, TIMER_FLASH_STATUS);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_DESTROY:
            UnregisterHotKey(hwnd, HOTKEY_TOGGLE_ID);
            if (g_trayAdded) Shell_NotifyIconW(NIM_DELETE, &g_nid);
            if (g_hwndOrb) DestroyWindow(g_hwndOrb);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ============================================================================
//  Entry Point (Pure GUI Subsystem - Zero Black CMD Window!)
// ============================================================================
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int) {
    // Enable Per-Monitor V2 DPI Awareness on Windows 10/11
    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    if (hUser) {
        typedef BOOL (WINAPI *SetDpiCtxFn)(HANDLE);
        SetDpiCtxFn pSetCtx = (SetDpiCtxFn)GetProcAddress(hUser, "SetProcessDpiAwarenessContext");
        if (pSetCtx) pSetCtx((HANDLE)-4); // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        else {
            typedef BOOL (WINAPI *SetDpiAwareFn)(void);
            SetDpiAwareFn pAware = (SetDpiAwareFn)GetProcAddress(hUser, "SetProcessDPIAware");
            if (pAware) pAware();
        }
    }

    g_hInst = hInstance;
    HDC hdcSc = GetDC(NULL);
    g_dpi = GetDeviceCaps(hdcSc, LOGPIXELSX);
    ReleaseDC(NULL, hdcSc);
    if (g_dpi <= 0) g_dpi = 96;

    g_orbSizePx = ScaleDPI(94);
    g_cfPng = RegisterClipboardFormatW(L"PNG");
    g_brEditBg = CreateSolidBrush(CLR_BG_EDIT);

    EnableWin11DarkMode(NULL);
    LoadEmbeddedFonts();
    BuildOrbEmblemMask();

    WNDCLASSEXW wcMain = {};
    wcMain.cbSize = sizeof(wcMain);
    wcMain.style = CS_HREDRAW | CS_VREDRAW;
    wcMain.lpfnWndProc = MainWndProc;
    wcMain.hInstance = hInstance;
    wcMain.hIcon = CreateRuntimeOrbIcon(64);
    if (!wcMain.hIcon) wcMain.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wcMain.hIconSm = CreateRuntimeOrbIcon(16);
    wcMain.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wcMain.lpszClassName = L"FontStudio3DMainWnd";
    RegisterClassExW(&wcMain);

    WNDCLASSEXW wcOrb = {};
    wcOrb.cbSize = sizeof(wcOrb);
    wcOrb.style = CS_DBLCLKS;
    wcOrb.lpfnWndProc = OrbWndProc;
    wcOrb.hInstance = hInstance;
    wcOrb.hCursor = LoadCursorW(NULL, IDC_HAND);
    wcOrb.lpszClassName = L"FontStudio3DFloatingOrb";
    RegisterClassExW(&wcOrb);

    int winW = ScaleDPI(1050);
    int winH = ScaleDPI(690);
    RECT wa = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int winX = wa.left + ((wa.right - wa.left) - winW) / 2;
    int winY = wa.top + ((wa.bottom - wa.top) - winH) / 2;

    g_hwndMain = CreateWindowExW(
        WS_EX_TOPMOST,
        L"FontStudio3DMainWnd",
        L"فونت‌نگار سه‌بعدی (FontStudio 3D) — تغییر واقعی فونت فارسی و انگلیسی + ارسال مستقیم",
        WS_OVERLAPPEDWINDOW,
        winX, winY, winW, winH,
        NULL, NULL, hInstance, NULL);

    g_hwndOrb = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        L"FontStudio3DFloatingOrb",
        L"FontStudio3DOrb",
        WS_POPUP,
        0, 0, g_orbSizePx, g_orbSizePx,
        NULL, NULL, hInstance, NULL);

    EnableWin11DarkMode(g_hwndMain);
    ShowWindow(g_hwndMain, SW_SHOW);
    UpdateWindow(g_hwndMain);
    if (g_hwndEdit) SetFocus(g_hwndEdit);

    MSG msg = {};
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_brEditBg) DeleteObject(g_brEditBg);
    UnloadEmbeddedFonts();
    return (int)msg.wParam;
}
