// ============================================================================
//  FontKeyboard 3D (کیبورد فونت‌ساز زنده فارسی و انگلیسی) - v2.0 Win11 Portable
//
//  Solves the EXACT On-Screen Font Keyboard problem:
//   - Never steals focus from Chrome / Arena / Telegram / WhatsApp / Games
//     (WS_EX_NOACTIVATE | WS_EX_TOPMOST + MA_NOACTIVATE).
//   - Injects REAL styled Persian & English Unicode codepoints directly into
//     the active chat input box via SendInput(KEYEVENTF_UNICODE) (including
//     full UTF-16 surrogate pairs & live contextual Persian Kashida/Swash!).
//   - Works BOTH by clicking the 3D On-Screen Virtual Keyboard AND live while
//     typing on your physical hardware keyboard (WH_KEYBOARD_LL hook)!
//   - Minimizes into a per-pixel 32-bit ARGB ray-shaded 3D Embossed Floating
//     Round Orb (UpdateLayeredWindow) that is draggable anywhere on screen!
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
#include <shellapi.h>
#include <dwmapi.h>

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <math.h>

#include <string>
#include <vector>
#include <algorithm>

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif

static const ULONG_PTR INJECTED_MAGIC_TAG = 0xF0473D77ULL;

// ============================================================================
//  Color Palette (3D Dark Tactile Keyboard Theme)
// ============================================================================
static const COLORREF CLR_CHASSIS      = RGB(18, 20, 28);    // #12141C
static const COLORREF CLR_HEADER       = RGB(24, 27, 38);    // #181B26
static const COLORREF CLR_STRIP        = RGB(21, 24, 34);    // #151822
static const COLORREF CLR_KEY_SHADOW   = RGB(9, 10, 15);     // #090A0F
static const COLORREF CLR_KEY_FACE     = RGB(35, 39, 52);    // #232734
static const COLORREF CLR_KEY_MOD      = RGB(27, 30, 42);    // #1B1E2A
static const COLORREF CLR_KEY_HOVER    = RGB(48, 54, 74);    // #30364A
static const COLORREF CLR_KEY_DOWN     = RGB(88, 70, 210);   // #5846D2
static const COLORREF CLR_KEY_BEVEL    = RGB(64, 72, 98);    // #404862
static const COLORREF CLR_ACCENT       = RGB(114, 90, 242);  // #725AF2
static const COLORREF CLR_CYAN         = RGB(0, 212, 255);   // #00D4FF
static const COLORREF CLR_GREEN        = RGB(18, 202, 134);  // #12CA86
static const COLORREF CLR_GOLD         = RGB(248, 196, 58);  // #F8C43A
static const COLORREF CLR_RED_BTN      = RGB(215, 62, 78);   // #D73E4E
static const COLORREF CLR_TEXT_BRIGHT  = RGB(245, 247, 255); // #F5F7FF
static const COLORREF CLR_TEXT_SUB     = RGB(142, 152, 184); // #8E98B8
static const COLORREF CLR_TEXT_HINT    = RGB(98, 108, 138);  // #626C8A

// ============================================================================
//  16 Live Bilingual (Persian + English) True Unicode Font Styles
// ============================================================================
enum LatinAlpha {
    LA_PLAIN = 0,
    LA_SCRIPT_BOLD,
    LA_SCRIPT_LIGHT,
    LA_FRAKTUR_BOLD,
    LA_FRAKTUR_LIGHT,
    LA_SERIF_BOLD,
    LA_SERIF_BOLD_ITALIC,
    LA_DOUBLE_STRUCK,
    LA_SANS_BOLD,
    LA_SANS_BOLD_ITALIC,
    LA_MONOSPACE,
    LA_SMALL_CAPS,
    LA_BUBBLE_DARK,
    LA_SQUARE_BLOCK,
    LA_FULLWIDTH
};

enum PersianLiveStyle {
    PA_PLAIN = 0,
    PA_KASHIDA_CLASSIC,     // ســلــام خــوبــی
    PA_SHEKASTEH_SWASH,     // سـلـام خـوبـے ڪـجـایـے مـھـربـان
    PA_KUFIC_ARCHAIC,       // سـلـام حـوٮـے رڡـیـٯ مـں (خط کوفی کهن)
    PA_ROYAL_HARAKAT,       // سَلٰامٌ خُوْبِیْ (معرب شاهانه)
    PA_CROWNED_MADDA,       // سۤـلۤـام خۤـوبـے (تاج‌دار کشیده)
    PA_ZWNJ_ARCHITECTURAL,  // س‌ل‌ا‌م خ‌و‌ب‌ی (حروف مجزای مدرن)
    PA_UNDERLINE_CONT,      // س̲ل̲ا̲م̲ خ̲و̲ب̲ی̲ (زیرخط‌دار پیوسته)
    PA_DOUBLE_OVERLINE,     // س̿ل̿ا̿م̿ خ̿و̿ب̿ی̿ (دوخطی بالای حروف)
    PA_STRIKETHROUGH,       // س̶ل̶ا̶م̶ خ̶و̶ب̶ی̶ (خط‌خورده خاص)
    PA_WAVE_TILDE,          // س̃ـل̃ـام̃ (موج‌دار فانتزی)
    PA_SPACED_LUXE          // س ل ا م (فاصله‌دار لوکس)
};

struct FontPreset {
    const wchar_t* name;
    const wchar_t* samplePreview;
    LatinAlpha     lat;
    PersianLiveStyle per;
};

static const FontPreset g_presets[16] = {
    { L"۱. شکسته و کالیگرافی",  L"خـوبـے • 𝓗𝓮𝓵𝓵𝓸",     LA_SCRIPT_BOLD,       PA_SHEKASTEH_SWASH },
    { L"۲. کشیده و بولد کلاسیک", L"ســلــام • 𝐇𝐞𝐥𝐥𝐨",   LA_SERIF_BOLD,        PA_KASHIDA_CLASSIC },
    { L"۳. گوتیک و کشیده بلند", L"ســلــام • 𝕳𝖊𝖑𝖑𝖔",   LA_FRAKTUR_BOLD,      PA_KASHIDA_CLASSIC },
    { L"۴. کوفی کهن و باستان",  L"سـلـام حـوٮـے • 𝔄𝔟𝔠", LA_FRAKTUR_LIGHT,     PA_KUFIC_ARCHAIC },
    { L"۵. معرب و ایتالیک لوکس", L"سَلٰامْ • 𝑯𝒆𝒍𝒍𝒐",      LA_SERIF_BOLD_ITALIC, PA_ROYAL_HARAKAT },
    { L"۶. حروف مجزا و مدرن",   L"س‌ل‌ا‌م • ʜᴇʟʟᴏ",     LA_SMALL_CAPS,        PA_ZWNJ_ARCHITECTURAL },
    { L"۷. تاج‌دار و دوخطی",     L"سۤـلـام • ℍ𝕖𝕝𝕝𝕠",    LA_DOUBLE_STRUCK,     PA_CROWNED_MADDA },
    { L"۸. زیرخط‌دار پیوسته",    L"س̲ل̲ا̲م̲ • 𝗛̲𝗲̲𝗹̲𝗹̲𝗼̲",       LA_SANS_BOLD,         PA_UNDERLINE_CONT },
    { L"۹. دوخطی بالا و کد",    L"س̿ل̿ا̿م̿ • 𝙷𝚎𝚕𝚕𝚘",       LA_MONOSPACE,         PA_DOUBLE_OVERLINE },
    { L"۱۰. خط‌خورده گیمینگ",    L"س̶ل̶ا̶م̶ • 𝙃̶𝙚̶𝙡̶𝙡̶𝙤̶",       LA_SANS_BOLD_ITALIC,  PA_STRIKETHROUGH },
    { L"۱۱. موج‌دار و دست‌نویس",  L"س̃ـلـام • 𝒮𝒸𝓇𝒾𝓅𝓉",    LA_SCRIPT_LIGHT,      PA_WAVE_TILDE },
    { L"۱۲. حبابی دایره‌ای",    L"سـلـام • 🅗🅔🅛🅛🅞",     LA_BUBBLE_DARK,       PA_SHEKASTEH_SWASH },
    { L"۱۳. بلوکی مربعی",       L"سـلـام • 🅷🅴🅻🅻🅾",     LA_SQUARE_BLOCK,      PA_KASHIDA_CLASSIC },
    { L"۱۴. فاصله‌دار سینمایی",  L"س ل ا م • Ｈｅｌｌｏ", LA_FULLWIDTH,         PA_SPACED_LUXE },
    { L"۱۵. سنس مدرن تند",      L"سـلـام • 𝙃𝙚𝙡𝙡𝙤",     LA_SANS_BOLD_ITALIC,  PA_SHEKASTEH_SWASH },
    { L"۰. عادی (بدون تغییر)",  L"سلام • Hello",        LA_PLAIN,             PA_PLAIN }
};

static void AppendUTF32(std::wstring& out, uint32_t cp) {
    if (cp <= 0xFFFF) {
        out.push_back((wchar_t)cp);
    } else {
        cp -= 0x10000;
        out.push_back((wchar_t)(0xD800 + (cp >> 10)));
        out.push_back((wchar_t)(0xDC00 + (cp & 0x3FF)));
    }
}

static uint32_t MapLatin(wchar_t c, LatinAlpha mode) {
    if (mode == LA_PLAIN) return (uint32_t)c;

    static const uint32_t kSmallCaps[26] = {
        0x1D00,0x0299,0x1D04,0x1D05,0x1D07,0xA730,0x0262,0x029C,0x026A,0x1D0A,
        0x1D0B,0x029F,0x1D0D,0x0274,0x1D0F,0x1D18,0x01EB,0x0280,0xA731,0x1D1B,
        0x1D1C,0x1D20,0x1D21,0x0078,0x028F,0x1D22
    };
    static const uint32_t kScriptLightU[26] = {
        0x1D49C,0x212C,0x1D49E,0x1D49F,0x2130,0x2131,0x1D4A2,0x210B,0x2110,0x1D4A5,
        0x1D4A6,0x2112,0x2133,0x1D4A9,0x1D4AA,0x1D4AB,0x1D4AC,0x211B,0x1D4AE,0x1D4AF,
        0x1D4B0,0x1D4B1,0x1D4B2,0x1D4B3,0x1D4B4,0x1D4B5
    };
    static const uint32_t kScriptLightL[26] = {
        0x1D4B6,0x1D4B7,0x1D4B8,0x1D4B9,0x212F,0x1D4BB,0x210A,0x1D4BD,0x1D4BE,0x1D4BF,
        0x1D4C0,0x1D4C1,0x1D4C2,0x1D4C3,0x2134,0x1D4C5,0x1D4C6,0x1D4C7,0x1D4C8,0x1D4C9,
        0x1D4CA,0x1D4CB,0x1D4CC,0x1D4CD,0x1D4CE,0x1D4CF
    };
    static const uint32_t kFrakturLightU[26] = {
        0x1D504,0x1D505,0x212D,0x1D507,0x1D508,0x1D509,0x1D50A,0x210C,0x2111,0x1D50D,
        0x1D50E,0x1D50F,0x1D510,0x1D511,0x1D512,0x1D513,0x1D514,0x211C,0x1D516,0x1D517,
        0x1D518,0x1D519,0x1D51A,0x1D51B,0x1D51C,0x2128
    };
    static const uint32_t kDoubleU[26] = {
        0x1D538,0x1D539,0x2102,0x1D53B,0x1D53C,0x1D53D,0x1D53E,0x210D,0x1D540,0x1D541,
        0x1D542,0x1D543,0x1D544,0x2115,0x1D546,0x2119,0x211A,0x211D,0x1D54A,0x1D54B,
        0x1D54C,0x1D54D,0x1D54E,0x1D54F,0x1D550,0x2124
    };

    if (c >= L'A' && c <= L'Z') {
        int i = c - L'A';
        switch (mode) {
            case LA_SCRIPT_BOLD:       return 0x1D4D0 + i;
            case LA_SCRIPT_LIGHT:      return kScriptLightU[i];
            case LA_FRAKTUR_BOLD:      return 0x1D56C + i;
            case LA_FRAKTUR_LIGHT:     return kFrakturLightU[i];
            case LA_SERIF_BOLD:        return 0x1D400 + i;
            case LA_SERIF_BOLD_ITALIC: return 0x1D468 + i;
            case LA_DOUBLE_STRUCK:     return kDoubleU[i];
            case LA_SANS_BOLD:         return 0x1D5D4 + i;
            case LA_SANS_BOLD_ITALIC:  return 0x1D63C + i;
            case LA_MONOSPACE:         return 0x1D670 + i;
            case LA_SMALL_CAPS:        return kSmallCaps[i];
            case LA_BUBBLE_DARK:       return 0x1F150 + i;
            case LA_SQUARE_BLOCK:      return 0x1F170 + i;
            case LA_FULLWIDTH:         return 0xFF21 + i;
            default: break;
        }
    }
    if (c >= L'a' && c <= L'z') {
        int i = c - L'a';
        switch (mode) {
            case LA_SCRIPT_BOLD:       return 0x1D4EA + i;
            case LA_SCRIPT_LIGHT:      return kScriptLightL[i];
            case LA_FRAKTUR_BOLD:      return 0x1D586 + i;
            case LA_FRAKTUR_LIGHT:     return 0x1D51E + i;
            case LA_SERIF_BOLD:        return 0x1D41A + i;
            case LA_SERIF_BOLD_ITALIC: return 0x1D482 + i;
            case LA_DOUBLE_STRUCK:     return 0x1D552 + i;
            case LA_SANS_BOLD:         return 0x1D5EE + i;
            case LA_SANS_BOLD_ITALIC:  return 0x1D656 + i;
            case LA_MONOSPACE:         return 0x1D68A + i;
            case LA_SMALL_CAPS:        return kSmallCaps[i];
            case LA_BUBBLE_DARK:       return 0x1F150 + i;
            case LA_SQUARE_BLOCK:      return 0x1F170 + i;
            case LA_FULLWIDTH:         return 0xFF41 + i;
            default: break;
        }
    }
    if (c >= L'0' && c <= L'9') {
        int d = c - L'0';
        switch (mode) {
            case LA_SCRIPT_BOLD:
            case LA_FRAKTUR_BOLD:
            case LA_SERIF_BOLD:
            case LA_SERIF_BOLD_ITALIC: return 0x1D7CE + d;
            case LA_DOUBLE_STRUCK:     return 0x1D7D8 + d;
            case LA_SANS_BOLD:
            case LA_SANS_BOLD_ITALIC:  return 0x1D7EC + d;
            case LA_MONOSPACE:         return 0x1D7F6 + d;
            case LA_FULLWIDTH:         return 0xFF10 + d;
            default: break;
        }
    }
    return (uint32_t)c;
}

static bool IsDualJoinPersian(wchar_t c) {
    static const wchar_t* s = L"بپتثجچحخسشصضطظعغفقکڪكگلمنهہھیيئٮڡٯ";
    return c != 0 && wcschr(s, c) != NULL;
}

static bool IsRightJoinPersian(wchar_t c) {
    if (IsDualJoinPersian(c)) return true;
    static const wchar_t* s = L"اآأإدذرزژوؤةےں";
    return c != 0 && wcschr(s, c) != NULL;
}

static bool IsPersianChar(wchar_t c) {
    return IsRightJoinPersian(c) || c == L'ء';
}

static bool AllowKashidaBetween(wchar_t prev, wchar_t cur) {
    if (!IsDualJoinPersian(prev) || !IsRightJoinPersian(cur)) return false;
    if (prev == L'ل' && (cur == L'ا' || cur == L'آ' || cur == L'أ' || cur == L'إ')) return false;
    return true;
}

// ============================================================================
//  Keycap Preview Formatter (Shows on each keycap what it will type!)
// ============================================================================
static std::wstring FormatKeycapLabel(wchar_t baseCh, int presetIdx) {
    const FontPreset& fp = g_presets[presetIdx];
    std::wstring out;
    if ((baseCh >= L'A' && baseCh <= L'Z') || (baseCh >= L'a' && baseCh <= L'z') || (baseCh >= L'0' && baseCh <= L'9')) {
        AppendUTF32(out, MapLatin(baseCh, fp.lat));
        if (fp.per == PA_UNDERLINE_CONT) out.push_back(0x0332);
        else if (fp.per == PA_DOUBLE_OVERLINE) out.push_back(0x033F);
        else if (fp.per == PA_STRIKETHROUGH) out.push_back(0x0336);
        return out;
    }
    if (IsPersianChar(baseCh)) {
        wchar_t m = baseCh;
        if (fp.per == PA_SHEKASTEH_SWASH) {
            if (m == L'ک') m = L'ڪ';
            else if (m == L'ی') m = L'ے';
            else if (m == L'ه') m = L'ھ';
        } else if (fp.per == PA_KUFIC_ARCHAIC) {
            if (m == L'ب') m = L'ٮ';
            else if (m == L'ف') m = L'ڡ';
            else if (m == L'ق') m = L'ٯ';
            else if (m == L'ک') m = L'ڪ';
            else if (m == L'ن') m = L'ں';
            else if (m == L'ی') m = L'ے';
            else if (m == L'خ' || m == L'ج') m = L'ح';
        }
        out.push_back(m);
        if (fp.per == PA_KASHIDA_CLASSIC && IsDualJoinPersian(baseCh)) out.push_back(L'ـ');
        else if (fp.per == PA_ROYAL_HARAKAT && baseCh != L'ا' && baseCh != L'آ') out.push_back(0x064E);
        else if (fp.per == PA_CROWNED_MADDA) out.push_back(0x06E4);
        else if (fp.per == PA_UNDERLINE_CONT) out.push_back(0x0332);
        else if (fp.per == PA_DOUBLE_OVERLINE) out.push_back(0x033F);
        else if (fp.per == PA_STRIKETHROUGH) out.push_back(0x0336);
        else if (fp.per == PA_WAVE_TILDE) out.push_back(0x0303);
        return out;
    }
    out.push_back(baseCh);
    return out;
}

// ============================================================================
//  Live Keystroke Injector + Contextual Persian Shaper (SendInput UNICODE)
// ============================================================================
static int     g_activePreset = 0; // Default:Preset 0 (Shekasteh + Script Bold!) so user sees real change immediately!
static wchar_t g_prevPersianBase = 0;
static int     g_prevTailKind = 0; // 0=none, 1=word-final BariYe 'ے', 2=word-final NoonGhunna 'ں', 3=word-final HehGoal 'ہ'
static int     g_harakatStep = 0;

static void ResetLiveContext() {
    g_prevPersianBase = 0;
    g_prevTailKind = 0;
}

static void SendRawVirtualKey(WORD vk) {
    INPUT inp[2] = {};
    inp[0].type = INPUT_KEYBOARD;
    inp[0].ki.wVk = vk;
    inp[0].ki.dwExtraInfo = INJECTED_MAGIC_TAG;

    inp[1].type = INPUT_KEYBOARD;
    inp[1].ki.wVk = vk;
    inp[1].ki.dwFlags = KEYEVENTF_KEYUP;
    inp[1].ki.dwExtraInfo = INJECTED_MAGIC_TAG;
    SendInput(2, inp, sizeof(INPUT));
}

static void InjectUnicodeSequence(int backspacesFirst, const std::wstring& str) {
    std::vector<INPUT> events;
    events.reserve((size_t)backspacesFirst * 2 + str.size() * 2);

    for (int b = 0; b < backspacesFirst; ++b) {
        INPUT kd = {}, ku = {};
        kd.type = INPUT_KEYBOARD; kd.ki.wVk = VK_BACK; kd.ki.dwExtraInfo = INJECTED_MAGIC_TAG;
        ku.type = INPUT_KEYBOARD; ku.ki.wVk = VK_BACK; ku.ki.dwFlags = KEYEVENTF_KEYUP; ku.ki.dwExtraInfo = INJECTED_MAGIC_TAG;
        events.push_back(kd);
        events.push_back(ku);
    }

    for (wchar_t cu : str) {
        INPUT kd = {}, ku = {};
        kd.type = INPUT_KEYBOARD;
        kd.ki.wScan = (WORD)cu;
        kd.ki.dwFlags = KEYEVENTF_UNICODE;
        kd.ki.dwExtraInfo = INJECTED_MAGIC_TAG;

        ku.type = INPUT_KEYBOARD;
        ku.ki.wScan = (WORD)cu;
        ku.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        ku.ki.dwExtraInfo = INJECTED_MAGIC_TAG;

        events.push_back(kd);
        events.push_back(ku);
    }

    if (!events.empty()) {
        SendInput((UINT)events.size(), events.data(), sizeof(INPUT));
    }
}

static void ProcessAndInjectCharacter(wchar_t ch) {
    const FontPreset& fp = g_presets[g_activePreset];

    // Plain mode pass-through
    if (fp.lat == LA_PLAIN && fp.per == PA_PLAIN) {
        ResetLiveContext();
        std::wstring s(1, ch);
        InjectUnicodeSequence(0, s);
        return;
    }

    // Space / punctuation resets word context
    if (ch == L' ') {
        ResetLiveContext();
        InjectUnicodeSequence(0, (fp.per == PA_SPACED_LUXE) ? L"   " : ((fp.per == PA_ZWNJ_ARCHITECTURAL) ? L"  " : L" "));
        return;
    }

    // Latin letters & digits
    if ((ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z') || (ch >= L'0' && ch <= L'9')) {
        ResetLiveContext();
        std::wstring out;
        AppendUTF32(out, MapLatin(ch, fp.lat));
        if (fp.per == PA_UNDERLINE_CONT) out.push_back(0x0332);
        else if (fp.per == PA_DOUBLE_OVERLINE) out.push_back(0x033F);
        else if (fp.per == PA_STRIKETHROUGH) out.push_back(0x0336);
        InjectUnicodeSequence(0, out);
        return;
    }

    // Persian digits 0x06F0..0x06F9
    if (ch >= 0x06F0 && ch <= 0x06F9) {
        ResetLiveContext();
        std::wstring out(1, ch);
        InjectUnicodeSequence(0, out);
        return;
    }

    // Persian Letters (Live Contextual Cursive Engine!)
    if (IsPersianChar(ch)) {
        int backspaces = 0;
        std::wstring out;

        // Fix previous word-final glyph if user continued the word!
        if (g_prevTailKind == 1) {
            // Previous char was 'ی' emitted as word-final 'ے' -> morph back to medial 'ی'!
            backspaces = 1;
            out.push_back(L'ی');
            g_prevPersianBase = L'ی';
        } else if (g_prevTailKind == 2) {
            // Previous char was 'ن' emitted as word-final 'ں' -> morph back to medial 'ن'!
            backspaces = 1;
            out.push_back(L'ن');
            g_prevPersianBase = L'ن';
        } else if (g_prevTailKind == 3) {
            // Previous char was 'ق' emitted as word-final 'ٯ' -> morph to dual-joining 'ڡ'!
            backspaces = 1;
            out.push_back(L'ڡ');
            g_prevPersianBase = L'ق';
        }
        g_prevTailKind = 0;

        // Pre-insert contextual connector between previous Persian char and current char
        if (g_prevPersianBase != 0) {
            if (fp.per == PA_ZWNJ_ARCHITECTURAL) {
                if (IsDualJoinPersian(g_prevPersianBase)) out.push_back(0x200C); // ZWNJ
            } else if (fp.per == PA_SPACED_LUXE) {
                out.push_back(L' ');
            } else if (AllowKashidaBetween(g_prevPersianBase, ch)) {
                if (fp.per == PA_KASHIDA_CLASSIC) {
                    out.push_back(L'ـ');
                    if (g_prevPersianBase == L'س' || g_prevPersianBase == L'ش' ||
                        g_prevPersianBase == L'ص' || g_prevPersianBase == L'ض' ||
                        g_prevPersianBase == L'ف' || g_prevPersianBase == L'ق' ||
                        g_prevPersianBase == L'ک' || g_prevPersianBase == L'گ') {
                        out.push_back(L'ـ');
                    }
                } else if (fp.per == PA_SHEKASTEH_SWASH || fp.per == PA_KUFIC_ARCHAIC ||
                           fp.per == PA_CROWNED_MADDA || fp.per == PA_WAVE_TILDE) {
                    out.push_back(L'ـ');
                } else if (fp.per == PA_UNDERLINE_CONT) {
                    out.push_back(L'ـ');
                    out.push_back(0x0332);
                }
            }
        }

        // Map current Persian letter
        wchar_t mapped = ch;
        int newTailKind = 0;

        if (fp.per == PA_SHEKASTEH_SWASH) {
            if (ch == L'ک' || ch == L'ك') mapped = L'ڪ';
            else if (ch == L'ه') mapped = L'ھ';
            else if ((ch == L'ی' || ch == L'ي') && IsDualJoinPersian(g_prevPersianBase)) {
                mapped = L'ے';
                newTailKind = 1;
            }
        } else if (fp.per == PA_KUFIC_ARCHAIC) {
            if (ch == L'ب') mapped = L'ٮ';
            else if (ch == L'ف') mapped = L'ڡ';
            else if (ch == L'ق') { mapped = L'ٯ'; newTailKind = 3; }
            else if (ch == L'ک' || ch == L'ك') mapped = L'ڪ';
            else if (ch == L'ن') { mapped = L'ں'; newTailKind = 2; }
            else if ((ch == L'ی' || ch == L'ي') && IsDualJoinPersian(g_prevPersianBase)) {
                mapped = L'ے'; newTailKind = 1;
            }
        }

        out.push_back(mapped);

        // Post-combining ornaments on current Persian letter
        if (fp.per == PA_ROYAL_HARAKAT) {
            if (ch == L'ا') out.push_back(0x0670);
            else if (ch != L'آ' && ch != L'و' && ch != L'ی') {
                static const wchar_t kMarks[4] = { 0x064E, 0x0650, 0x064F, 0x0652 };
                out.push_back(kMarks[(g_harakatStep++) & 3]);
            }
        } else if (fp.per == PA_CROWNED_MADDA) {
            if (ch == L'س' || ch == L'ش' || ch == L'ک' || ch == L'گ' || ch == L'ل' || ch == L'م' || ch == L'ب')
                out.push_back(0x06E4);
        } else if (fp.per == PA_UNDERLINE_CONT) {
            out.push_back(0x0332);
        } else if (fp.per == PA_DOUBLE_OVERLINE) {
            out.push_back(0x033F);
        } else if (fp.per == PA_STRIKETHROUGH) {
            out.push_back(0x0336);
        } else if (fp.per == PA_WAVE_TILDE) {
            out.push_back(0x0303);
        }

        g_prevPersianBase = ch;
        g_prevTailKind = newTailKind;
        InjectUnicodeSequence(backspaces, out);
        return;
    }

    // Any other punctuation / symbol
    ResetLiveContext();
    std::wstring s(1, ch);
    InjectUnicodeSequence(0, s);
}

// ============================================================================
//  Virtual Keyboard Key Definitions (English QWERTY + Iranian Persian Standard)
// ============================================================================
enum KeyAction {
    KA_CHAR = 0,
    KA_BACKSPACE,
    KA_TAB,
    KA_CAPS,
    KA_RETURN,
    KA_SHIFT,
    KA_SPACE,
    KA_LANG_TOGGLE,
    KA_HW_HOOK_TOGGLE,
    KA_ZWNJ,
    KA_LEFT,
    KA_DOWN,
    KA_UP,
    KA_RIGHT,
    KA_ESC
};

struct VKeySpec {
    float widthWeight;
    KeyAction action;
    const wchar_t* fixedLabel;
    wchar_t enNormal, enShift;
    wchar_t faNormal, faShift;
};

static const VKeySpec g_row1[] = {
    { 0.9f, KA_ESC,   L"esc", 0, 0, 0, 0 },
    { 1.0f, KA_CHAR,  NULL, L'`', L'~', L'÷', L'×' },
    { 1.0f, KA_CHAR,  NULL, L'1', L'!', L'۱', L'!' },
    { 1.0f, KA_CHAR,  NULL, L'2', L'@', L'۲', L'٬' },
    { 1.0f, KA_CHAR,  NULL, L'3', L'#', L'۳', L'٫' },
    { 1.0f, KA_CHAR,  NULL, L'4', L'$', L'۴', L'﷼' },
    { 1.0f, KA_CHAR,  NULL, L'5', L'%', L'۵', L'٪' },
    { 1.0f, KA_CHAR,  NULL, L'6', L'^', L'۶', L'×' },
    { 1.0f, KA_CHAR,  NULL, L'7', L'&', L'۷', L'،' },
    { 1.0f, KA_CHAR,  NULL, L'8', L'*', L'۸', L'*' },
    { 1.0f, KA_CHAR,  NULL, L'9', L'(', L'۹', L')' },
    { 1.0f, KA_CHAR,  NULL, L'0', L')', L'۰', L'(' },
    { 1.0f, KA_CHAR,  NULL, L'-', L'_', L'-', L'ـ' },
    { 1.0f, KA_CHAR,  NULL, L'=', L'+', L'=', L'+' },
    { 1.7f, KA_BACKSPACE, L"⌫", 0, 0, 0, 0 }
};

static const VKeySpec g_row2[] = {
    { 1.35f, KA_TAB, L"⇥ tab", 0, 0, 0, 0 },
    { 1.0f, KA_CHAR, NULL, L'q', L'Q', L'ض', L'ْ' },
    { 1.0f, KA_CHAR, NULL, L'w', L'W', L'ص', L'ٌ' },
    { 1.0f, KA_CHAR, NULL, L'e', L'E', L'ث', L'ٍ' },
    { 1.0f, KA_CHAR, NULL, L'r', L'R', L'ق', L'ً' },
    { 1.0f, KA_CHAR, NULL, L't', L'T', L'ف', L'ُ' },
    { 1.0f, KA_CHAR, NULL, L'y', L'Y', L'غ', L'ِ' },
    { 1.0f, KA_CHAR, NULL, L'u', L'U', L'ع', L'َ' },
    { 1.0f, KA_CHAR, NULL, L'i', L'I', L'ه', L'ّ' },
    { 1.0f, KA_CHAR, NULL, L'o', L'O', L'خ', L']' },
    { 1.0f, KA_CHAR, NULL, L'p', L'P', L'ح', L'[' },
    { 1.0f, KA_CHAR, NULL, L'[', L'{', L'ج', L'}' },
    { 1.0f, KA_CHAR, NULL, L']', L'}', L'چ', L'{' },
    { 1.25f,KA_CHAR, NULL, L'\\',L'|', L'پ', L'|' }
};

static const VKeySpec g_row3[] = {
    { 1.55f, KA_CAPS, L"caps", 0, 0, 0, 0 },
    { 1.0f, KA_CHAR, NULL, L'a', L'A', L'ش', L'ؤ' },
    { 1.0f, KA_CHAR, NULL, L's', L'S', L'س', L'ئ' },
    { 1.0f, KA_CHAR, NULL, L'd', L'D', L'ی', L'ي' },
    { 1.0f, KA_CHAR, NULL, L'f', L'F', L'ب', L'إ' },
    { 1.0f, KA_CHAR, NULL, L'g', L'G', L'ل', L'أ' },
    { 1.0f, KA_CHAR, NULL, L'h', L'H', L'ا', L'آ' },
    { 1.0f, KA_CHAR, NULL, L'j', L'J', L'ت', L'ة' },
    { 1.0f, KA_CHAR, NULL, L'k', L'K', L'ن', L'»' },
    { 1.0f, KA_CHAR, NULL, L'l', L'L', L'م', L'«' },
    { 1.0f, KA_CHAR, NULL, L';', L':', L'ک', L':' },
    { 1.0f, KA_CHAR, NULL, L'\'',L'"', L'گ', L'؛' },
    { 2.05f, KA_RETURN, L"↵ return / ارسال", 0, 0, 0, 0 }
};

static const VKeySpec g_row4[] = {
    { 1.85f, KA_SHIFT, L"⇧ shift", 0, 0, 0, 0 },
    { 1.0f, KA_CHAR, NULL, L'z', L'Z', L'ظ', L'ك' },
    { 1.0f, KA_CHAR, NULL, L'x', L'X', L'ط', L'ٓ' },
    { 1.0f, KA_CHAR, NULL, L'c', L'C', L'ز', L'ژ' },
    { 1.0f, KA_CHAR, NULL, L'v', L'V', L'ژ', L'ٰ' },
    { 1.0f, KA_CHAR, NULL, L'b', L'B', L'ر', L'ٔ' },
    { 1.0f, KA_CHAR, NULL, L'n', L'N', L'ذ', L'ء' },
    { 1.0f, KA_CHAR, NULL, L'm', L'M', L'د', L'أ' },
    { 1.0f, KA_CHAR, NULL, L',', L'<', L'آ', L'<' },
    { 1.0f, KA_CHAR, NULL, L'.', L'>', L'و', L'.' },
    { 1.0f, KA_CHAR, NULL, L'/', L'?', L'؟', L'/' },
    { 1.75f, KA_SHIFT, L"⇧ shift", 0, 0, 0, 0 }
};

static const VKeySpec g_row5[] = {
    { 1.4f, KA_LANG_TOGGLE,    L"🌐 FA / EN", 0, 0, 0, 0 },
    { 2.4f, KA_HW_HOOK_TOGGLE, L"⚡ کیبورد واقعی", 0, 0, 0, 0 },
    { 1.3f, KA_ZWNJ,           L"نیم‌فاصله", 0, 0, 0, 0 },
    { 5.5f, KA_SPACE,          L"فاصله  •  Space", 0, 0, 0, 0 },
    { 0.9f, KA_LEFT,           L"←", 0, 0, 0, 0 },
    { 0.9f, KA_DOWN,           L"↓", 0, 0, 0, 0 },
    { 0.9f, KA_UP,             L"↑", 0, 0, 0, 0 },
    { 0.9f, KA_RIGHT,          L"→", 0, 0, 0, 0 }
};

static const wchar_t* g_ornaments[10] = {
    L"༺", L"༻", L"『", L"』", L"♛", L"✦", L"۞", L"⟦", L"⟧", L"✨"
};

// ============================================================================
//  Globals & UI State
// ============================================================================
static HINSTANCE g_hInst = NULL;
static HWND      g_hwndKbd = NULL;
static HWND      g_hwndOrb = NULL;
static HHOOK     g_hKbdHook = NULL;
static HHOOK     g_hMouseHook = NULL;
static int       g_dpi = 96;

static bool      g_isPersianLayout = true; // Virtual keyboard language (FA / EN)
static bool      g_shiftLatch = false;
static bool      g_capsLock   = false;
static bool      g_hwHookEnabled = true;   // Live hardware keyboard font converter ON by default!
static int       g_fontPageOffset = 0;     // Scroll offset for 16 font pills

struct HitRect {
    int id;
    RECT rc;
};

enum HitID {
    HID_NONE = 0,
    HID_BTN_MINIMIZE_ORB,
    HID_BTN_CLOSE,
    HID_BTN_HW_TOGGLE_TOP,
    HID_BTN_ALL_FONTS_MENU,
    HID_FONT_PREV,
    HID_FONT_NEXT,
    HID_FONT_BASE = 100,    // 100..115
    HID_ORN_BASE  = 200,    // 200..209
    HID_VKEY_BASE = 1000    // 1000 + row*32 + col
};

static std::vector<HitRect> g_hits;
static int   g_hoverHit = HID_NONE;
static int   g_downHit  = HID_NONE;
static int   g_flashKeyHit = HID_NONE;
static bool  g_draggingKbd = false;
static POINT g_kbdDragStartMouse = {};
static POINT g_kbdDragStartWin   = {};

// Floating 3D Orb state
static bool  g_isMinimizedToOrb = false;
static int   g_orbX = -1, g_orbY = -1;
static int   g_orbSizePx = 94;
static bool  g_orbHover = false;
static bool  g_orbPressed = false;
static bool  g_orbDragging = false;
static POINT g_orbDragMouse0 = {};
static POINT g_orbDragWin0   = {};
static float g_orbPhase = 0.0f;

static NOTIFYICONDATAW g_nid = {};
static bool g_trayAdded = false;

#define WM_TRAY_MSG         (WM_APP + 20)
#define TIMER_ORB_PULSE     10
#define TIMER_KEY_FLASH     11
#define HOTKEY_ORB_TOGGLE   9101

static int ScaleDPI(int px) { return MulDiv(px, g_dpi, 96); }
static inline float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
static inline float SmoothStep(float e0, float e1, float x) {
    float t = Clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}

// ============================================================================
//  Physical Hardware Keyboard Live Font Converter Hook (WH_KEYBOARD_LL)
// ============================================================================
static LRESULT CALLBACK LowLevelKbdProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && g_hwHookEnabled && g_activePreset != 15) {
        KBDLLHOOKSTRUCT* kb = (KBDLLHOOKSTRUCT*)lParam;

        // 1) Never intercept our own injected Unicode events!
        if ((kb->flags & LLKHF_INJECTED) != 0 || kb->dwExtraInfo == INJECTED_MAGIC_TAG) {
            return CallNextHookEx(g_hKbdHook, nCode, wParam, lParam);
        }

        if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
            DWORD vk = kb->vkCode;

            // F9 quick toggle for Live Hardware Keyboard Mode
            if (vk == VK_F9) {
                g_hwHookEnabled = !g_hwHookEnabled;
                ResetLiveContext();
                if (g_hwndKbd && IsWindowVisible(g_hwndKbd)) InvalidateRect(g_hwndKbd, NULL, FALSE);
                return 1;
            }

            // Let all shortcuts (Ctrl+C, Ctrl+V, Alt+Tab, Win+...) pass untouched!
            bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
            bool alt  = (GetAsyncKeyState(VK_MENU)    & 0x8000) != 0;
            bool win  = ((GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000) != 0;
            if (ctrl || alt || win) {
                ResetLiveContext();
                return CallNextHookEx(g_hKbdHook, nCode, wParam, lParam);
            }

            // Navigation / editing keys reset word join state and pass natively
            if (vk == VK_BACK || vk == VK_RETURN || vk == VK_TAB || vk == VK_ESCAPE ||
                (vk >= VK_PRIOR && vk <= VK_DELETE) || (vk >= VK_F1 && vk <= VK_F24)) {
                ResetLiveContext();
                return CallNextHookEx(g_hKbdHook, nCode, wParam, lParam);
            }

            // Ignore pure modifier presses
            if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_CAPITAL) {
                return CallNextHookEx(g_hKbdHook, nCode, wParam, lParam);
            }

            // Translate physical key using the ACTIVE FOREGROUND CHAT WINDOW'S keyboard layout (FA or EN)!
            HWND fg = GetForegroundWindow();
            DWORD fgTid = fg ? GetWindowThreadProcessId(fg, NULL) : 0;
            HKL hkl = GetKeyboardLayout(fgTid);

            BYTE ks[256] = {};
            if (GetAsyncKeyState(VK_SHIFT) & 0x8000) {
                ks[VK_SHIFT] = 0x80;
                ks[VK_LSHIFT] = 0x80;
            }
            if (GetKeyState(VK_CAPITAL) & 0x0001) {
                ks[VK_CAPITAL] = 0x01;
            }

            wchar_t outBuf[8] = {};
            // Flag 0x4 (Win10+) prevents mutating kernel dead-key state
            int nChars = ToUnicodeEx(vk, kb->scanCode, ks, outBuf, 6, 0x4, hkl);
            if (nChars == 1 && outBuf[0] >= 0x20) {
                ProcessAndInjectCharacter(outBuf[0]);
                return 1; // Swallow plain key; our styled Unicode glyph was just injected!
            }
        }
    }
    return CallNextHookEx(g_hKbdHook, nCode, wParam, lParam);
}

static LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN)) {
        MSLLHOOKSTRUCT* ms = (MSLLHOOKSTRUCT*)lParam;
        HWND hHit = WindowFromPoint(ms->pt);
        if (hHit != g_hwndKbd && hHit != g_hwndOrb) {
            // User clicked outside our keyboard (e.g. clicked Send button or moved caret) -> reset word join state!
            ResetLiveContext();
        }
    }
    return CallNextHookEx(g_hMouseHook, nCode, wParam, lParam);
}

// ============================================================================
//  3D Embossed Floating Round Orb (Per-Pixel 32-bit ARGB UpdateLayeredWindow)
// ============================================================================
static std::vector<uint8_t> g_orbGlyphMask; // 128x128 "فA" relief mask

static void InitOrbGlyphMask() {
    const int M = 128;
    g_orbGlyphMask.assign(M * M, 0);
    HDC sc = GetDC(NULL);
    HDC dc = CreateCompatibleDC(sc);
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = M;
    bmi.bmiHeader.biHeight = -M;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    uint32_t* bits = NULL;
    HBITMAP hBmp = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
    if (hBmp && bits) {
        HBITMAP ob = (HBITMAP)SelectObject(dc, hBmp);
        memset(bits, 0, M * M * 4);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        LOGFONTW lf = {};
        lf.lfHeight = -52;
        lf.lfWeight = FW_HEAVY;
        lf.lfQuality = ANTIALIASED_QUALITY;
        wcscpy(lf.lfFaceName, L"Segoe UI");
        HFONT hf = CreateFontIndirectW(&lf);
        HFONT of = (HFONT)SelectObject(dc, hf);
        RECT r = { 4, 14, M - 4, M - 14 };
        DrawTextW(dc, L"فA", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        GdiFlush();
        for (int i = 0; i < M * M; ++i) g_orbGlyphMask[i] = (uint8_t)((bits[i] >> 8) & 0xFF);
        SelectObject(dc, of); DeleteObject(hf);
        SelectObject(dc, ob); DeleteObject(hBmp);
    }
    DeleteDC(dc);
    ReleaseDC(NULL, sc);
}

static float SampleOrbGlyph(float u, float v) {
    float fx = (u * 0.56f + 0.5f) * 127.0f;
    float fy = (v * 0.56f + 0.5f) * 127.0f;
    if (fx < 1.0f || fx >= 126.0f || fy < 1.0f || fy >= 126.0f || g_orbGlyphMask.empty()) return 0.0f;
    int ix = (int)fx, iy = (int)fy;
    float tx = fx - ix, ty = fy - iy;
    float a = g_orbGlyphMask[iy * 128 + ix] * (1 - tx) + g_orbGlyphMask[iy * 128 + ix + 1] * tx;
    float b = g_orbGlyphMask[(iy + 1) * 128 + ix] * (1 - tx) + g_orbGlyphMask[(iy + 1) * 128 + ix + 1] * tx;
    return (a * (1 - ty) + b * ty) / 255.0f;
}

static HICON Create3DOrbIcon(int sz) {
    HDC sc = GetDC(NULL);
    HDC dc = CreateCompatibleDC(sc);
    BITMAPV5HEADER bi = {};
    bi.bV5Size = sizeof(bi);
    bi.bV5Width = sz; bi.bV5Height = -sz;
    bi.bV5Planes = 1; bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000; bi.bV5GreenMask = 0x0000FF00; bi.bV5BlueMask = 0x000000FF; bi.bV5AlphaMask = 0xFF000000;
    uint32_t* px = NULL;
    HBITMAP hCol = CreateDIBSection(dc, (BITMAPINFO*)&bi, DIB_RGB_COLORS, (void**)&px, NULL, 0);
    HBITMAP hMsk = CreateBitmap(sz, sz, 1, 1, NULL);
    HICON hIco = NULL;
    if (hCol && px && hMsk) {
        for (int y = 0; y < sz; ++y) {
            for (int x = 0; x < sz; ++x) {
                float nx = (((x + 0.5f) / sz) * 2.0f - 1.0f) * 1.04f;
                float ny = (((y + 0.5f) / sz) * 2.0f - 1.0f) * 1.04f;
                float r = sqrtf(nx * nx + ny * ny);
                float sm = SmoothStep(0.98f, 0.91f, r);
                if (sm <= 0.002f) { px[y * sz + x] = 0; continue; }
                float R = 0, G = 0, B = 0;
                if (r >= 0.80f) {
                    float t = Clamp01((r - 0.80f) / 0.16f) * 2.0f - 1.0f;
                    float rz = sqrtf(std::max(0.0f, 1.0f - t * t));
                    float invR = 1.0f / std::max(0.001f, r);
                    float df = Clamp01(-0.5f * nx * invR - 0.58f * ny * invR + 0.64f * rz);
                    R = 62 + df * 165; G = 75 + df * 175; B = 120 + df * 135;
                } else {
                    float ux = nx / 0.80f, uy = ny / 0.80f;
                    float uz = sqrtf(std::max(0.0f, 1.0f - ux * ux - uy * uy));
                    float nd = Clamp01(-0.44f * ux - 0.54f * uy + 0.72f * uz);
                    float fr = powf(1.0f - uz, 2.5f);
                    R = 30 + nd * 95 + fr * 40; G = 24 + nd * 70 + fr * 200; B = 92 + nd * 155 + fr * 220;
                    float em = SampleOrbGlyph(ux, uy);
                    if (em > 0.03f) {
                        R = R * (1 - em) + 252 * em; G = G * (1 - em) + 208 * em; B = B * (1 - em) + 80 * em;
                    }
                    float sp = powf(Clamp01(-0.38f * ux - 0.48f * uy + 0.79f * uz), 36.0f) * 0.85f;
                    R += (255 - R) * sp; G += (255 - G) * sp; B += (255 - B) * sp;
                }
                uint8_t a8 = (uint8_t)(sm * 255.0f + 0.5f);
                px[y * sz + x] = ((uint32_t)a8 << 24) | ((uint32_t)std::min(255.0f, R) << 16) |
                                 ((uint32_t)std::min(255.0f, G) << 8) | (uint32_t)std::min(255.0f, B);
            }
        }
        ICONINFO ii = { TRUE, 0, 0, hMsk, hCol };
        hIco = CreateIconIndirect(&ii);
    }
    if (hCol) DeleteObject(hCol);
    if (hMsk) DeleteObject(hMsk);
    DeleteDC(dc);
    ReleaseDC(NULL, sc);
    return hIco;
}

static void RenderFloatingOrb3D() {
    if (!g_hwndOrb) return;
    int S = g_orbSizePx;
    HDC hdcSc = GetDC(NULL);
    HDC hdcMem = CreateCompatibleDC(hdcSc);
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = S;
    bmi.bmiHeader.biHeight = -S;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;

    uint32_t* pxBuf = NULL;
    HBITMAP hBmp = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, (void**)&pxBuf, NULL, 0);
    if (!hBmp || !pxBuf) {
        DeleteDC(hdcMem); ReleaseDC(NULL, hdcSc); return;
    }
    HBITMAP hOld = (HBITMAP)SelectObject(hdcMem, hBmp);

    float pulse = 0.5f + 0.5f * sinf(g_orbPhase);
    float hov = g_orbHover ? 1.0f : 0.0f;
    float pShift = g_orbPressed ? 0.035f : 0.0f;

    for (int py = 0; py < S; ++py) {
        for (int px = 0; px < S; ++px) {
            float accR = 0, accG = 0, accB = 0, accA = 0;
            for (int sy = 0; sy < 2; ++sy) {
                for (int sx = 0; sx < 2; ++sx) {
                    float nx = (((px + (sx + 0.5f) * 0.5f) / S) * 2.0f - 1.0f) * 1.24f;
                    float ny = (((py + (sy + 0.5f) * 0.5f) / S) * 2.0f - 1.0f) * 1.24f;

                    float sr = sqrtf(nx * nx + (ny - 0.11f) * (ny - 0.11f));
                    float shA = SmoothStep(1.18f, 0.55f, sr) * 0.46f;

                    float cy = ny - pShift;
                    float r = sqrtf(nx * nx + cy * cy);
                    float haloA = SmoothStep(1.22f, 0.80f, r) * (0.18f + 0.10f * pulse + 0.28f * hov);

                    float bgA = Clamp01(shA + haloA * (1.0f - shA * 0.4f));
                    float bgR = (haloA > 0.001f) ? ((g_hwHookEnabled ? 20.0f : 120.0f) * (haloA / (bgA + 0.001f))) : 0.0f;
                    float bgG = (haloA > 0.001f) ? (210.0f * (haloA / (bgA + 0.001f))) : 0.0f;
                    float bgB = (haloA > 0.001f) ? (255.0f * (haloA / (bgA + 0.001f))) : 0.0f;

                    float sm = SmoothStep(0.955f, 0.925f, r);
                    if (sm > 0.001f) {
                        float spR = 0, spG = 0, spB = 0;
                        if (r >= 0.80f) {
                            float t = Clamp01((r - 0.80f) / 0.145f) * 2.0f - 1.0f;
                            float rnz = sqrtf(std::max(0.0f, 1.0f - t * t));
                            float invR = 1.0f / std::max(0.0001f, r);
                            float rnx = nx * invR * (t * 0.65f + 0.35f);
                            float rny = cy * invR * (t * 0.65f + 0.35f);
                            float diff = Clamp01(-0.50f * rnx - 0.58f * rny + 0.64f * rnz);
                            float spec = powf(Clamp01(-0.35f * rnx - 0.45f * rny + 0.82f * rnz), 22.0f);
                            float grv = SmoothStep(0.80f, 0.835f, r);
                            spR = (52.0f + diff * 150.0f + spec * 95.0f + hov * 25.0f) * grv;
                            spG = (64.0f + diff * 168.0f + spec * 100.0f + hov * 35.0f) * grv;
                            spB = (102.0f + diff * 170.0f + spec * 80.0f) * grv;
                        } else {
                            float ux = nx / 0.80f, uy = cy / 0.80f;
                            float uz = sqrtf(std::max(0.0f, 1.0f - ux * ux - uy * uy));
                            float nd = Clamp01(-0.44f * ux - 0.54f * uy + 0.72f * uz);
                            float fr = powf(1.0f - uz, 2.7f);
                            float bc = Clamp01(0.35f * ux + 0.68f * uy + 0.25f * uz);

                            spR = 26.0f + nd * 88.0f + bc * 75.0f + fr * 35.0f;
                            spG = 22.0f + nd * 64.0f + bc * 145.0f + fr * 195.0f;
                            spB = 82.0f + nd * 155.0f + bc * 115.0f + fr * 220.0f;

                            // 3D Embossed Gold Relief ("فA")
                            float shE = SampleOrbGlyph(ux - 0.045f, uy - 0.055f);
                            spR *= (1.0f - shE * 0.62f); spG *= (1.0f - shE * 0.62f); spB *= (1.0f - shE * 0.55f);

                            float em = SampleOrbGlyph(ux, uy);
                            if (em > 0.02f) {
                                float ex1 = SampleOrbGlyph(ux - 0.025f, uy), ex2 = SampleOrbGlyph(ux + 0.025f, uy);
                                float ey1 = SampleOrbGlyph(ux, uy - 0.025f), ey2 = SampleOrbGlyph(ux, uy + 0.025f);
                                float bev = Clamp01(0.58f + (ex1 - ex2) * 1.4f + (ey1 - ey2) * 1.6f);
                                float gR = 218.0f + bev * 37.0f;
                                float gG = 172.0f + bev * 78.0f;
                                float gB = 72.0f  + SmoothStep(0.62f, 1.0f, bev) * 175.0f;
                                spR = spR * (1.0f - em) + gR * em;
                                spG = spG * (1.0f - em) + gG * em;
                                spB = spB * (1.0f - em) + gB * em;
                            }

                            // Top glass reflection crescent + hot specular glint
                            float lx = ux + 0.18f, ly = uy + 0.34f;
                            float ldist = sqrtf(lx * lx * 0.75f + ly * ly * 1.45f);
                            float arc = SmoothStep(0.52f, 0.36f, ldist) * SmoothStep(-0.02f, -0.35f, uy) * 0.34f;
                            float specHot = powf(Clamp01(-0.38f * ux - 0.48f * uy + 0.79f * uz), 46.0f) * 0.88f;
                            float gl = Clamp01(arc + specHot);
                            spR += (255.0f - spR) * gl; spG += (255.0f - spG) * gl; spB += (255.0f - spB) * gl;
                        }
                        float oA = sm + bgA * (1.0f - sm);
                        accR += (spR * sm + bgR * bgA * (1.0f - sm)) / std::max(0.001f, oA);
                        accG += (spG * sm + bgG * bgA * (1.0f - sm)) / std::max(0.001f, oA);
                        accB += (spB * sm + bgB * bgA * (1.0f - sm)) / std::max(0.001f, oA);
                        accA += oA;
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
            uint8_t pr = (uint8_t)(fR * fA + 0.5f);
            uint8_t pg = (uint8_t)(fG * fA + 0.5f);
            uint8_t pb = (uint8_t)(fB * fA + 0.5f);
            pxBuf[py * S + px] = ((uint32_t)a8 << 24) | ((uint32_t)pr << 16) | ((uint32_t)pg << 8) | pb;
        }
    }

    POINT ptSrc = { 0, 0 }, ptDst = { g_orbX, g_orbY };
    SIZE szWnd = { S, S };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(g_hwndOrb, hdcSc, &ptDst, &szWnd, hdcMem, &ptSrc, 0, &bf, ULW_ALPHA);

    SelectObject(hdcMem, hOld);
    DeleteObject(hBmp);
    DeleteDC(hdcMem);
    ReleaseDC(NULL, hdcSc);
}

static void ClampOrbToScreen() {
    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (vw <= 0) { vw = GetSystemMetrics(SM_CXSCREEN); vh = GetSystemMetrics(SM_CYSCREEN); }
    if (g_orbX < vx - 10) g_orbX = vx + 8;
    if (g_orbY < vy - 10) g_orbY = vy + 8;
    if (g_orbX + g_orbSizePx > vx + vw + 10) g_orbX = vx + vw - g_orbSizePx - 8;
    if (g_orbY + g_orbSizePx > vy + vh + 10) g_orbY = vy + vh - g_orbSizePx - 8;
}

static void SwitchToFloatingOrb() {
    if (g_isMinimizedToOrb) return;
    g_isMinimizedToOrb = true;
    if (g_orbX < 0 || g_orbY < 0) {
        RECT wa = {};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        g_orbX = wa.right - g_orbSizePx - ScaleDPI(24);
        g_orbY = wa.bottom - g_orbSizePx - ScaleDPI(95);
    }
    ClampOrbToScreen();
    ShowWindow(g_hwndKbd, SW_HIDE);
    RenderFloatingOrb3D();
    ShowWindow(g_hwndOrb, SW_SHOWNOACTIVATE);
    SetWindowPos(g_hwndOrb, HWND_TOPMOST, g_orbX, g_orbY, g_orbSizePx, g_orbSizePx, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    SetTimer(g_hwndOrb, TIMER_ORB_PULSE, 45, NULL);
}

static void RestoreKeyboardFromOrb() {
    g_isMinimizedToOrb = false;
    KillTimer(g_hwndOrb, TIMER_ORB_PULSE);
    ShowWindow(g_hwndOrb, SW_HIDE);
    ShowWindow(g_hwndKbd, SW_SHOWNOACTIVATE);
    SetWindowPos(g_hwndKbd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_hwndKbd, NULL, FALSE);
}

// ============================================================================
//  Drawing Helpers & 3D Keycap Renderer
// ============================================================================
static HFONT MakeFont(int pt, int weight = FW_NORMAL, const wchar_t* face = L"Segoe UI") {
    LOGFONTW lf = {};
    lf.lfHeight = -MulDiv(pt, g_dpi, 72);
    lf.lfWeight = weight;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcsncpy(lf.lfFaceName, face, LF_FACESIZE - 1);
    return CreateFontIndirectW(&lf);
}

static void DrawRoundBox(HDC hdc, const RECT& r, int rad, COLORREF fill, COLORREF border, int bw = 1) {
    HBRUSH hb = CreateSolidBrush(fill);
    HPEN hp = CreatePen(PS_SOLID, bw, border);
    HBRUSH ob = (HBRUSH)SelectObject(hdc, hb);
    HPEN op = (HPEN)SelectObject(hdc, hp);
    RoundRect(hdc, r.left, r.top, r.right, r.bottom, rad, rad);
    SelectObject(hdc, ob); SelectObject(hdc, op);
    DeleteObject(hb); DeleteObject(hp);
}

static void Draw3DKeycap(HDC hdc, const RECT& rc, bool isMod, bool isHov, bool isDown, bool isToggledOn) {
    int rad = ScaleDPI(8);
    // 1) Recessed 3D drop shadow base
    RECT rcSh = { rc.left, rc.top + ScaleDPI(2), rc.right, rc.bottom + ScaleDPI(2) };
    DrawRoundBox(hdc, rcSh, rad, CLR_KEY_SHADOW, CLR_KEY_SHADOW, 1);

    // 2) Keycap face (sinks +2px when pressed!)
    int sink = isDown ? ScaleDPI(2) : 0;
    RECT rcFace = { rc.left, rc.top + sink, rc.right, rc.bottom - ScaleDPI(1) + sink };

    COLORREF fill = isDown ? CLR_KEY_DOWN
                  : (isToggledOn ? RGB(26, 68, 58)
                  : (isHov ? CLR_KEY_HOVER : (isMod ? CLR_KEY_MOD : CLR_KEY_FACE)));
    COLORREF brd  = isDown ? CLR_CYAN
                  : (isToggledOn ? CLR_GREEN
                  : (isHov ? CLR_CYAN : CLR_KEY_BEVEL));
    DrawRoundBox(hdc, rcFace, rad, fill, brd, 1);

    // 3) Subtle 3D top specular highlight line
    if (!isDown) {
        HPEN hpTop = CreatePen(PS_SOLID, 1, isHov ? RGB(130, 225, 255) : RGB(78, 88, 118));
        HPEN op = (HPEN)SelectObject(hdc, hpTop);
        MoveToEx(hdc, rcFace.left + ScaleDPI(6), rcFace.top + 1, NULL);
        LineTo(hdc, rcFace.right - ScaleDPI(6), rcFace.top + 1);
        SelectObject(hdc, op);
        DeleteObject(hpTop);
    }
}

static void PaintKeyboardWindow(HWND hwnd, HDC hdcReal) {
    RECT rcClient = {};
    GetClientRect(hwnd, &rcClient);
    int W = rcClient.right, H = rcClient.bottom;
    if (W <= 0 || H <= 0) return;

    HDC hdc = CreateCompatibleDC(hdcReal);
    HBITMAP hBuf = CreateCompatibleBitmap(hdcReal, W, H);
    HBITMAP hOldBuf = (HBITMAP)SelectObject(hdc, hBuf);

    // Outer rounded chassis
    HBRUSH brBg = CreateSolidBrush(CLR_CHASSIS);
    FillRect(hdc, &rcClient, brBg);
    DeleteObject(brBg);
    DrawRoundBox(hdc, rcClient, ScaleDPI(12), CLR_CHASSIS, RGB(54, 62, 92), 1);

    SetBkMode(hdc, TRANSPARENT);
    g_hits.clear();

    HFONT fHdr  = MakeFont(9, FW_BOLD);
    HFONT fPill = MakeFont(9, FW_SEMIBOLD);
    HFONT fKey  = MakeFont(13, FW_SEMIBOLD);
    HFONT fMod  = MakeFont(9, FW_SEMIBOLD);
    HFONT fHint = MakeFont(8, FW_NORMAL);

    int pad = ScaleDPI(8);

    // ------------------------------------------------------------------------
    // ROW A: Top Draggable Header Bar (0 .. 38)
    // ------------------------------------------------------------------------
    int hdrH = ScaleDPI(38);
    RECT rcHdr = { 1, 1, W - 1, hdrH };
    HBRUSH brHdr = CreateSolidBrush(CLR_HEADER);
    FillRect(hdc, &rcHdr, brHdr);
    DeleteObject(brHdr);

    // Close button [✕] + Minimize to 3D Floating Orb [🟣 شناور سه‌بعدی] + Live HW Toggle
    RECT rcClose = { pad, ScaleDPI(6), pad + ScaleDPI(32), hdrH - ScaleDPI(6) };
    DrawRoundBox(hdc, rcClose, ScaleDPI(7), g_hoverHit == HID_BTN_CLOSE ? CLR_RED_BTN : RGB(46, 30, 38), RGB(120, 55, 68));
    SelectObject(hdc, fHdr);
    SetTextColor(hdc, CLR_TEXT_BRIGHT);
    DrawTextW(hdc, L"✕", -1, &rcClose, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    g_hits.push_back({ HID_BTN_CLOSE, rcClose });

    RECT rcMinOrb = { rcClose.right + ScaleDPI(6), ScaleDPI(6), rcClose.right + ScaleDPI(176), hdrH - ScaleDPI(6) };
    DrawRoundBox(hdc, rcMinOrb, ScaleDPI(7), g_hoverHit == HID_BTN_MINIMIZE_ORB ? RGB(132, 106, 255) : CLR_ACCENT, CLR_CYAN);
    SetTextColor(hdc, RGB(255, 255, 255));
    DrawTextW(hdc, L"🟣 مینیمایز به گوی سه‌بعدی", -1, &rcMinOrb, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
    g_hits.push_back({ HID_BTN_MINIMIZE_ORB, rcMinOrb });

    RECT rcHwTop = { rcMinOrb.right + ScaleDPI(6), ScaleDPI(6), rcMinOrb.right + ScaleDPI(208), hdrH - ScaleDPI(6) };
    DrawRoundBox(hdc, rcHwTop, ScaleDPI(7),
                 g_hwHookEnabled ? RGB(20, 62, 48) : RGB(52, 36, 32),
                 g_hwHookEnabled ? CLR_GREEN : CLR_GOLD);
    SelectObject(hdc, fPill);
    SetTextColor(hdc, g_hwHookEnabled ? RGB(145, 255, 212) : CLR_GOLD);
    DrawTextW(hdc, g_hwHookEnabled ? L"⚡ کیبورد فیزیکی: فعال ✓ (F9)" : L"○ کیبورد فیزیکی: خاموش (F9)",
              -1, &rcHwTop, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
    g_hits.push_back({ HID_BTN_HW_TOGGLE_TOP, rcHwTop });

    RECT rcAllFonts = { rcHwTop.right + ScaleDPI(6), ScaleDPI(6), rcHwTop.right + ScaleDPI(128), hdrH - ScaleDPI(6) };
    DrawRoundBox(hdc, rcAllFonts, ScaleDPI(7),
                 g_hoverHit == HID_BTN_ALL_FONTS_MENU ? RGB(68, 56, 128) : RGB(38, 32, 72),
                 CLR_GOLD);
    SetTextColor(hdc, CLR_GOLD);
    DrawTextW(hdc, L"🎨 همه ۱۶ فونت ▾", -1, &rcAllFonts, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
    g_hits.push_back({ HID_BTN_ALL_FONTS_MENU, rcAllFonts });

    // Right side: Live Active Font Indicator (Drag area!)
    RECT rcTitle = { rcAllFonts.right + ScaleDPI(10), 0, W - pad - ScaleDPI(4), hdrH };
    SelectObject(hdc, fHdr);
    SetTextColor(hdc, CLR_CYAN);
    std::wstring statusRight = std::wstring(L"⌨️ فونت فعال:  ") + g_presets[g_activePreset].samplePreview + L"   (بکشید = جابه‌جایی)";
    DrawTextW(hdc, statusRight.c_str(), -1, &rcTitle, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_RTLREADING);

    // ------------------------------------------------------------------------
    // ROW B: Live Font Selector Pills + Luxury Ornaments (hdrH .. hdrH + 38)
    // ------------------------------------------------------------------------
    int stripTop = hdrH + ScaleDPI(4);
    int stripH   = ScaleDPI(34);

    // Quick ornament keys on left (6 compact luxury symbols)
    int ox = pad;
    int ornW = ScaleDPI(28);
    SelectObject(hdc, fPill);
    for (int i = 0; i < 6; ++i) {
        RECT ro = { ox, stripTop + ScaleDPI(2), ox + ornW, stripTop + stripH - ScaleDPI(2) };
        int hid = HID_ORN_BASE + i;
        DrawRoundBox(hdc, ro, ScaleDPI(6), g_hoverHit == hid ? CLR_KEY_HOVER : CLR_KEY_MOD, CLR_KEY_BEVEL);
        SetTextColor(hdc, CLR_GOLD);
        DrawTextW(hdc, g_ornaments[i], -1, &ro, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        g_hits.push_back({ hid, ro });
        ox = ro.right + ScaleDPI(3);
    }

    // Font Carousel: [◀] + 5 visible Font Preset Pills + [▶]
    int navW = ScaleDPI(28);
    RECT rcPrevF = { ox + ScaleDPI(6), stripTop + ScaleDPI(2), ox + ScaleDPI(6) + navW, stripTop + stripH - ScaleDPI(2) };
    RECT rcNextF = { W - pad - navW, stripTop + ScaleDPI(2), W - pad, stripTop + stripH - ScaleDPI(2) };
    DrawRoundBox(hdc, rcPrevF, ScaleDPI(6), g_hoverHit == HID_FONT_PREV ? CLR_KEY_HOVER : CLR_KEY_MOD, CLR_KEY_BEVEL);
    DrawRoundBox(hdc, rcNextF, ScaleDPI(6), g_hoverHit == HID_FONT_NEXT ? CLR_KEY_HOVER : CLR_KEY_MOD, CLR_KEY_BEVEL);
    SetTextColor(hdc, CLR_TEXT_BRIGHT);
    DrawTextW(hdc, L"◀", -1, &rcPrevF, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawTextW(hdc, L"▶", -1, &rcNextF, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    g_hits.push_back({ HID_FONT_PREV, rcPrevF });
    g_hits.push_back({ HID_FONT_NEXT, rcNextF });

    int pillsAreaX1 = rcPrevF.right + ScaleDPI(5);
    int pillsAreaX2 = rcNextF.left - ScaleDPI(5);
    int visPills = 4;
    int pillGap = ScaleDPI(5);
    int pillW = (pillsAreaX2 - pillsAreaX1 - pillGap * (visPills - 1)) / visPills;

    for (int v = 0; v < visPills; ++v) {
        int pidx = (g_fontPageOffset + v) % 16;
        int px1 = pillsAreaX1 + v * (pillW + pillGap);
        RECT rp = { px1, stripTop + ScaleDPI(1), px1 + pillW, stripTop + stripH - ScaleDPI(1) };
        int hid = HID_FONT_BASE + pidx;
        bool sel = (pidx == g_activePreset);
        DrawRoundBox(hdc, rp, ScaleDPI(8),
                     sel ? RGB(48, 38, 98) : (g_hoverHit == hid ? CLR_KEY_HOVER : CLR_KEY_FACE),
                     sel ? CLR_CYAN : CLR_KEY_BEVEL, sel ? 2 : 1);
        SetTextColor(hdc, sel ? RGB(255, 255, 255) : CLR_TEXT_SUB);
        DrawTextW(hdc, g_presets[pidx].samplePreview, -1, &rp,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | DT_RTLREADING);
        g_hits.push_back({ hid, rp });
    }

    // ------------------------------------------------------------------------
    // ROWS 1..5: 3D Tactile Virtual Keyboard Keys
    // ------------------------------------------------------------------------
    const VKeySpec* rows[5] = { g_row1, g_row2, g_row3, g_row4, g_row5 };
    const int rowCounts[5]  = {
        (int)(sizeof(g_row1)/sizeof(g_row1[0])),
        (int)(sizeof(g_row2)/sizeof(g_row2[0])),
        (int)(sizeof(g_row3)/sizeof(g_row3[0])),
        (int)(sizeof(g_row4)/sizeof(g_row4[0])),
        (int)(sizeof(g_row5)/sizeof(g_row5[0]))
    };

    int kbdTop = stripTop + stripH + ScaleDPI(6);
    int kbdBot = H - ScaleDPI(8);
    int rowGap = ScaleDPI(5);
    int keyGap = ScaleDPI(5);
    int rowH   = (kbdBot - kbdTop - rowGap * 4) / 5;
    bool upperActive = (g_shiftLatch ^ g_capsLock);

    for (int r = 0; r < 5; ++r) {
        int cnt = rowCounts[r];
        const VKeySpec* rspec = rows[r];
        float totalWeight = 0.0f;
        for (int c = 0; c < cnt; ++c) totalWeight += rspec[c].widthWeight;

        int availW = W - pad * 2 - keyGap * (cnt - 1);
        int curX = pad;
        int ry1 = kbdTop + r * (rowH + rowGap);
        int ry2 = ry1 + rowH;

        for (int c = 0; c < cnt; ++c) {
            const VKeySpec& ks = rspec[c];
            int kw = (c == cnt - 1) ? (W - pad - curX) : (int)(availW * (ks.widthWeight / totalWeight) + 0.5f);
            RECT rk = { curX, ry1, curX + kw, ry2 };
            int hid = HID_VKEY_BASE + r * 32 + c;

            bool isMod = (ks.action != KA_CHAR);
            bool toggled = (ks.action == KA_CAPS && g_capsLock) ||
                           (ks.action == KA_SHIFT && g_shiftLatch) ||
                           (ks.action == KA_HW_HOOK_TOGGLE && g_hwHookEnabled);
            bool isDown = (g_downHit == hid) || (g_flashKeyHit == hid);

            Draw3DKeycap(hdc, rk, isMod, g_hoverHit == hid, isDown, toggled);
            g_hits.push_back({ hid, rk });

            if (ks.action == KA_CHAR) {
                wchar_t baseCh = g_isPersianLayout
                    ? (g_shiftLatch ? ks.faShift : ks.faNormal)
                    : (upperActive ? ks.enShift : ks.enNormal);
                wchar_t hintCh = g_isPersianLayout ? ks.enShift : ks.faNormal;

                // Small secondary corner hint
                if (hintCh != 0) {
                    RECT rHint = { rk.left + ScaleDPI(5), rk.top + ScaleDPI(2), rk.right - ScaleDPI(4), rk.top + ScaleDPI(16) };
                    SelectObject(hdc, fHint);
                    SetTextColor(hdc, CLR_TEXT_HINT);
                    wchar_t hb[2] = { hintCh, 0 };
                    DrawTextW(hdc, hb, 1, &rHint, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
                }

                // Primary big glyph in the EXACT active Unicode Font!
                std::wstring disp = FormatKeycapLabel(baseCh, g_activePreset);
                SelectObject(hdc, fKey);
                SetTextColor(hdc, CLR_TEXT_BRIGHT);
                RECT rMain = { rk.left + 2, rk.top + ScaleDPI(6), rk.right - 2, rk.bottom - 2 };
                DrawTextW(hdc, disp.c_str(), -1, &rMain, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            } else {
                SelectObject(hdc, fMod);
                SetTextColor(hdc, toggled ? RGB(150, 255, 215) : (ks.action == KA_LANG_TOGGLE ? CLR_CYAN : CLR_TEXT_SUB));
                const wchar_t* lbl = ks.fixedLabel;
                std::wstring dynLbl;
                if (ks.action == KA_LANG_TOGGLE) {
                    dynLbl = g_isPersianLayout ? L"🇮🇷 فارسی (FA)" : L"🇬🇧 English (EN)";
                    lbl = dynLbl.c_str();
                } else if (ks.action == KA_HW_HOOK_TOGGLE) {
                    dynLbl = g_hwHookEnabled ? L"⚡ تایپ زنده: روشن" : L"○ تایپ زنده: خاموش";
                    lbl = dynLbl.c_str();
                }
                DrawTextW(hdc, lbl, -1, &rk, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_RTLREADING);
            }

            curX += kw + keyGap;
        }
    }

    BitBlt(hdcReal, 0, 0, W, H, hdc, 0, 0, SRCCOPY);

    DeleteObject(fHdr);
    DeleteObject(fPill);
    DeleteObject(fKey);
    DeleteObject(fMod);
    DeleteObject(fHint);
    SelectObject(hdc, hOldBuf);
    DeleteObject(hBuf);
    DeleteDC(hdc);
}

// ============================================================================
//  Execute Virtual Key Click (Focus stays 100% inside the user's chat box!)
// ============================================================================
static int HitTestKbd(POINT pt) {
    for (int i = (int)g_hits.size() - 1; i >= 0; --i) {
        if (PtInRect(&g_hits[i].rc, pt)) return g_hits[i].id;
    }
    return HID_NONE;
}

static void ShowFontPresetMenuPreservingFocus(HWND ownerWnd, bool includeOrbControls) {
    HWND prevFg = GetForegroundWindow();
    POINT pt = {};
    GetCursorPos(&pt);
    HMENU hm = CreatePopupMenu();
    if (includeOrbControls) {
        AppendMenuW(hm, MF_STRING, 1, L"⌨️ باز کردن کیبورد فونت‌ساز");
        AppendMenuW(hm, MF_STRING, 2, g_hwHookEnabled ? L"⚡ خاموش کردن تایپ زنده فیزیکی (F9)" : L"⚡ روشن کردن تایپ زنده فیزیکی (F9)");
        AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
    }
    for (int i = 0; i < 16; ++i) {
        UINT fl = MF_STRING | (i == g_activePreset ? MF_CHECKED : 0);
        std::wstring label = std::wstring(g_presets[i].name) + L"   —   " + g_presets[i].samplePreview;
        AppendMenuW(hm, fl, 100 + i, label.c_str());
    }
    if (includeOrbControls) {
        AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hm, MF_STRING, 99, L"❌ خروج کامل");
    }
    SetForegroundWindow(ownerWnd);
    int cmd = TrackPopupMenu(hm, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, ownerWnd, NULL);
    DestroyMenu(hm);

    // Immediately return focus back to the user's chat box (Chrome / Arena / Telegram)!
    if (prevFg && prevFg != ownerWnd && prevFg != g_hwndKbd && prevFg != g_hwndOrb && IsWindow(prevFg)) {
        SetForegroundWindow(prevFg);
    }

    if (cmd == 1) RestoreKeyboardFromOrb();
    else if (cmd == 2) {
        g_hwHookEnabled = !g_hwHookEnabled;
        ResetLiveContext();
        if (g_hwndOrb) RenderFloatingOrb3D();
        if (g_hwndKbd) InvalidateRect(g_hwndKbd, NULL, FALSE);
    } else if (cmd >= 100 && cmd < 116) {
        g_activePreset = cmd - 100;
        g_fontPageOffset = (g_activePreset / 4) * 4;
        ResetLiveContext();
        if (g_hwndKbd) InvalidateRect(g_hwndKbd, NULL, FALSE);
    } else if (cmd == 99) {
        DestroyWindow(g_hwndKbd);
    }
}

static void TriggerHitAction(HWND hwnd, int hid) {
    if (hid == HID_NONE) return;

    if (hid == HID_BTN_CLOSE) {
        DestroyWindow(hwnd);
        return;
    }
    if (hid == HID_BTN_MINIMIZE_ORB) {
        SwitchToFloatingOrb();
        return;
    }
    if (hid == HID_BTN_HW_TOGGLE_TOP) {
        g_hwHookEnabled = !g_hwHookEnabled;
        ResetLiveContext();
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    if (hid == HID_BTN_ALL_FONTS_MENU) {
        ShowFontPresetMenuPreservingFocus(hwnd, false);
        return;
    }
    if (hid == HID_FONT_PREV) {
        g_fontPageOffset = (g_fontPageOffset + 16 - 2) % 16;
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    if (hid == HID_FONT_NEXT) {
        g_fontPageOffset = (g_fontPageOffset + 2) % 16;
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    if (hid >= HID_FONT_BASE && hid < HID_FONT_BASE + 16) {
        g_activePreset = hid - HID_FONT_BASE;
        ResetLiveContext();
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    if (hid >= HID_ORN_BASE && hid < HID_ORN_BASE + 10) {
        ResetLiveContext();
        InjectUnicodeSequence(0, g_ornaments[hid - HID_ORN_BASE]);
        return;
    }
    if (hid >= HID_VKEY_BASE) {
        int rel = hid - HID_VKEY_BASE;
        int r = rel / 32, c = rel % 32;
        const VKeySpec* rows[5] = { g_row1, g_row2, g_row3, g_row4, g_row5 };
        const int rowCounts[5] = { 15, 14, 13, 12, 8 };
        if (r < 0 || r >= 5 || c < 0 || c >= rowCounts[r]) return;

        const VKeySpec& ks = rows[r][c];
        switch (ks.action) {
            case KA_CHAR: {
                bool upper = (g_shiftLatch ^ g_capsLock);
                wchar_t ch = g_isPersianLayout
                    ? (g_shiftLatch ? ks.faShift : ks.faNormal)
                    : (upper ? ks.enShift : ks.enNormal);
                if (g_shiftLatch) {
                    g_shiftLatch = false;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                if (ch != 0) ProcessAndInjectCharacter(ch);
                break;
            }
            case KA_SPACE:
                ProcessAndInjectCharacter(L' ');
                break;
            case KA_ZWNJ:
                InjectUnicodeSequence(0, L"\x200C");
                break;
            case KA_BACKSPACE:
                ResetLiveContext();
                SendRawVirtualKey(VK_BACK);
                break;
            case KA_RETURN:
                ResetLiveContext();
                SendRawVirtualKey(VK_RETURN);
                break;
            case KA_TAB:
                ResetLiveContext();
                SendRawVirtualKey(VK_TAB);
                break;
            case KA_ESC:
                ResetLiveContext();
                SendRawVirtualKey(VK_ESCAPE);
                break;
            case KA_LEFT:  ResetLiveContext(); SendRawVirtualKey(VK_LEFT);  break;
            case KA_DOWN:  ResetLiveContext(); SendRawVirtualKey(VK_DOWN);  break;
            case KA_UP:    ResetLiveContext(); SendRawVirtualKey(VK_UP);    break;
            case KA_RIGHT: ResetLiveContext(); SendRawVirtualKey(VK_RIGHT); break;
            case KA_CAPS:
                g_capsLock = !g_capsLock;
                InvalidateRect(hwnd, NULL, FALSE);
                break;
            case KA_SHIFT:
                g_shiftLatch = !g_shiftLatch;
                InvalidateRect(hwnd, NULL, FALSE);
                break;
            case KA_LANG_TOGGLE:
                g_isPersianLayout = !g_isPersianLayout;
                ResetLiveContext();
                InvalidateRect(hwnd, NULL, FALSE);
                break;
            case KA_HW_HOOK_TOGGLE:
                g_hwHookEnabled = !g_hwHookEnabled;
                ResetLiveContext();
                InvalidateRect(hwnd, NULL, FALSE);
                break;
        }
    }
}

// ============================================================================
//  Floating 3D Orb Window Procedure
// ============================================================================
static LRESULT CALLBACK OrbWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;

        case WM_SETCURSOR:
            SetCursor(LoadCursorW(NULL, g_orbDragging ? IDC_SIZEALL : IDC_HAND));
            return TRUE;

        case WM_MOUSEMOVE: {
            if (!g_orbHover) {
                g_orbHover = true;
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                RenderFloatingOrb3D();
            }
            if (g_orbPressed) {
                POINT cur = {};
                GetCursorPos(&cur);
                int dx = cur.x - g_orbDragMouse0.x;
                int dy = cur.y - g_orbDragMouse0.y;
                if (!g_orbDragging && (abs(dx) > 5 || abs(dy) > 5)) g_orbDragging = true;
                if (g_orbDragging) {
                    g_orbX = g_orbDragWin0.x + dx;
                    g_orbY = g_orbDragWin0.y + dy;
                    SetWindowPos(hwnd, HWND_TOPMOST, g_orbX, g_orbY, g_orbSizePx, g_orbSizePx,
                                 SWP_NOACTIVATE | SWP_NOSIZE);
                }
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            g_orbHover = false;
            RenderFloatingOrb3D();
            return 0;

        case WM_LBUTTONDOWN:
            g_orbPressed = true;
            g_orbDragging = false;
            GetCursorPos(&g_orbDragMouse0);
            g_orbDragWin0 = { g_orbX, g_orbY };
            SetCapture(hwnd);
            RenderFloatingOrb3D();
            return 0;

        case WM_LBUTTONUP: {
            bool wasDrag = g_orbDragging;
            bool wasPress = g_orbPressed;
            g_orbPressed = false;
            g_orbDragging = false;
            ReleaseCapture();
            if (wasDrag) {
                ClampOrbToScreen();
                RenderFloatingOrb3D();
            } else if (wasPress) {
                RestoreKeyboardFromOrb();
            }
            return 0;
        }

        case WM_RBUTTONUP: {
            ShowFontPresetMenuPreservingFocus(hwnd, true);
            return 0;
        }

        case WM_TIMER:
            if (wParam == TIMER_ORB_PULSE && g_isMinimizedToOrb) {
                g_orbPhase += 0.14f;
                if (g_orbPhase > 6.283185f) g_orbPhase -= 6.283185f;
                RenderFloatingOrb3D();
            }
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ============================================================================
//  Virtual Keyboard Window Procedure (Never Steals Chat Focus!)
// ============================================================================
static LRESULT CALLBACK KbdWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            RegisterHotKey(hwnd, HOTKEY_ORB_TOGGLE, MOD_CONTROL | MOD_SHIFT, 'F');
            g_nid.cbSize = sizeof(g_nid);
            g_nid.hWnd = hwnd;
            g_nid.uID = 1;
            g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
            g_nid.uCallbackMessage = WM_TRAY_MSG;
            g_nid.hIcon = Create3DOrbIcon(32);
            wcscpy(g_nid.szTip, L"کیبورد فونت‌ساز سه‌بعدی (کلیک = نمایش / مخفی)");
            g_trayAdded = Shell_NotifyIconW(NIM_ADD, &g_nid) != FALSE;
            return 0;
        }

        case WM_MOUSEACTIVATE:
            // CRITICAL: Clicking our virtual keyboard NEVER steals focus from Chrome / Telegram / Arena chat!
            return MA_NOACTIVATE;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps = {};
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintKeyboardWindow(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (g_draggingKbd) {
                POINT cur = {};
                GetCursorPos(&cur);
                int nx = g_kbdDragStartWin.x + (cur.x - g_kbdDragStartMouse.x);
                int ny = g_kbdDragStartWin.y + (cur.y - g_kbdDragStartMouse.y);
                SetWindowPos(hwnd, HWND_TOPMOST, nx, ny, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
                return 0;
            }
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            int hh = HitTestKbd(pt);
            if (hh != g_hoverHit) {
                g_hoverHit = hh;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            SetCursor(LoadCursorW(NULL, (hh != HID_NONE) ? IDC_HAND : (pt.y < ScaleDPI(38) ? IDC_SIZEALL : IDC_ARROW)));
            return 0;
        }

        case WM_LBUTTONDOWN: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            int hh = HitTestKbd(pt);
            if (hh == HID_NONE && pt.y < ScaleDPI(40)) {
                g_draggingKbd = true;
                GetCursorPos(&g_kbdDragStartMouse);
                RECT wr = {};
                GetWindowRect(hwnd, &wr);
                g_kbdDragStartWin = { wr.left, wr.top };
                SetCapture(hwnd);
                return 0;
            }
            g_downHit = hh;
            SetCapture(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }

        case WM_LBUTTONUP: {
            if (g_draggingKbd) {
                g_draggingKbd = false;
                ReleaseCapture();
                return 0;
            }
            ReleaseCapture();
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            int upH = HitTestKbd(pt);
            int prevDown = g_downHit;
            g_downHit = HID_NONE;
            InvalidateRect(hwnd, NULL, FALSE);
            if (upH != HID_NONE && upH == prevDown) {
                TriggerHitAction(hwnd, upH);
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            int d = GET_WHEEL_DELTA_WPARAM(wParam);
            g_fontPageOffset = (g_fontPageOffset + 16 + (d < 0 ? 1 : -1)) % 16;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }

        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_MINIMIZE) {
                SwitchToFloatingOrb();
                return 0;
            }
            break;

        case WM_HOTKEY:
            if (wParam == HOTKEY_ORB_TOGGLE) {
                if (g_isMinimizedToOrb) RestoreKeyboardFromOrb();
                else SwitchToFloatingOrb();
                return 0;
            }
            break;

        case WM_TRAY_MSG:
            if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
                if (g_isMinimizedToOrb) RestoreKeyboardFromOrb();
                else SwitchToFloatingOrb();
            } else if (lParam == WM_RBUTTONUP) {
                SendMessageW(g_hwndOrb, WM_RBUTTONUP, 0, 0);
            }
            return 0;

        case WM_DESTROY:
            UnregisterHotKey(hwnd, HOTKEY_ORB_TOGGLE);
            if (g_trayAdded) Shell_NotifyIconW(NIM_DELETE, &g_nid);
            if (g_hwndOrb) DestroyWindow(g_hwndOrb);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ============================================================================
//  Entry Point
// ============================================================================
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int) {
    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    if (hUser) {
        typedef BOOL (WINAPI *SetDpiCtxFn)(HANDLE);
        SetDpiCtxFn pSetCtx = (SetDpiCtxFn)GetProcAddress(hUser, "SetProcessDpiAwarenessContext");
        if (pSetCtx) pSetCtx((HANDLE)-4);
    }

    // Dark popup menus on Windows 11
    HMODULE hUx = LoadLibraryW(L"uxtheme.dll");
    if (hUx) {
        typedef int  (WINAPI *SetModeFn)(int);
        typedef void (WINAPI *FlushFn)(void);
        SetModeFn pS = (SetModeFn)GetProcAddress(hUx, MAKEINTRESOURCEA(135));
        FlushFn   pF = (FlushFn)GetProcAddress(hUx, MAKEINTRESOURCEA(136));
        if (pS) pS(2);
        if (pF) pF();
    }

    g_hInst = hInstance;
    HDC sc = GetDC(NULL);
    g_dpi = GetDeviceCaps(sc, LOGPIXELSX);
    ReleaseDC(NULL, sc);
    if (g_dpi <= 0) g_dpi = 96;

    g_orbSizePx = ScaleDPI(94);
    InitOrbGlyphMask();

    WNDCLASSEXW wcKbd = {};
    wcKbd.cbSize = sizeof(wcKbd);
    wcKbd.style = CS_HREDRAW | CS_VREDRAW;
    wcKbd.lpfnWndProc = KbdWndProc;
    wcKbd.hInstance = hInstance;
    wcKbd.hIcon = Create3DOrbIcon(64);
    wcKbd.hIconSm = Create3DOrbIcon(16);
    wcKbd.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wcKbd.lpszClassName = L"FontKeyboard3DWnd";
    RegisterClassExW(&wcKbd);

    WNDCLASSEXW wcOrb = {};
    wcOrb.cbSize = sizeof(wcOrb);
    wcOrb.style = CS_DBLCLKS;
    wcOrb.lpfnWndProc = OrbWndProc;
    wcOrb.hInstance = hInstance;
    wcOrb.hCursor = LoadCursorW(NULL, IDC_HAND);
    wcOrb.lpszClassName = L"FontKeyboard3DOrb";
    RegisterClassExW(&wcOrb);

    RECT wa = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int winW = std::min((int)(wa.right - wa.left - ScaleDPI(40)), ScaleDPI(990));
    int winH = ScaleDPI(348);
    // Position right above the bottom browser/Telegram chat input box (just like the user's screenshot!)
    int winX = wa.left + ((wa.right - wa.left) - winW) / 2;
    int winY = wa.bottom - winH - ScaleDPI(78);

    g_hwndKbd = CreateWindowExW(
        WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_APPWINDOW,
        L"FontKeyboard3DWnd",
        L"کیبورد فونت‌ساز زنده سه‌بعدی (فارسی و انگلیسی)",
        WS_POPUP,
        winX, winY, winW, winH,
        NULL, NULL, hInstance, NULL);

    // Enable native Windows 11 rounded corners & drop shadow on our borderless keyboard!
    HMODULE hDwm = LoadLibraryW(L"dwmapi.dll");
    if (hDwm && g_hwndKbd) {
        typedef HRESULT (WINAPI *DwmSetAttrFn)(HWND, DWORD, LPCVOID, DWORD);
        DwmSetAttrFn pSet = (DwmSetAttrFn)GetProcAddress(hDwm, "DwmSetWindowAttribute");
        if (pSet) {
            DWORD roundPref = 2; // DWMWCP_ROUND
            pSet(g_hwndKbd, DWMWA_WINDOW_CORNER_PREFERENCE, &roundPref, sizeof(roundPref));
        }
    }

    g_hwndOrb = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"FontKeyboard3DOrb",
        L"FontKeyboard3DOrb",
        WS_POPUP,
        0, 0, g_orbSizePx, g_orbSizePx,
        NULL, NULL, hInstance, NULL);

    // Install Live Physical Keyboard Hook (WH_KEYBOARD_LL) + Outside-Click Context Reset Hook
    g_hKbdHook   = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKbdProc, hInstance, 0);
    g_hMouseHook = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, hInstance, 0);

    ShowWindow(g_hwndKbd, SW_SHOWNOACTIVATE);
    UpdateWindow(g_hwndKbd);

    MSG msg = {};
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_hMouseHook) UnhookWindowsHookEx(g_hMouseHook);
    if (g_hKbdHook) UnhookWindowsHookEx(g_hKbdHook);
    return (int)msg.wParam;
}
