#pragma once
#include <stdint.h>

struct EmbeddedFontMeta {
    const char* fileName;
    const wchar_t* familyName;
    const wchar_t* displayName;
    const wchar_t* categoryTag;
    int isPersian;
    uint32_t offset;
    uint32_t length;
};

static const uint32_t g_fontRawTotalSize = 3707824u;
static const uint32_t g_fontCompSize = 1831665u;
static const int g_embeddedFontCount = 16;

static const EmbeddedFontMeta g_embeddedFonts[] = {
    {"NotoNastaliq.ttf", L"Noto Nastaliq Urdu", L"نستعلیق اصیل ایرانی", L"خوشنویسی نستعلیق", 1, 0u, 690304u},
    {"Lalezar.ttf", L"Lalezar", L"لاله‌زار گرافیکی", L"تیتر ضخیم فارسی", 1, 690304u, 290016u},
    {"Katibeh.ttf", L"Katibeh", L"کتیبه سلطنتی", L"خوشنویسی کلاسیک", 1, 980320u, 189124u},
    {"ArefRuqaa.ttf", L"Aref Ruqaa", L"رقعه دست‌نویس", L"تحریری و شکسته", 1, 1169444u, 123852u},
    {"ReemKufi.ttf", L"Reem Kufi", L"کوفی هنری مدرن", L"هندسی و خاص", 1, 1293296u, 127152u},
    {"MirzaBold.ttf", L"Mirza", L"میرزا قاجاری", L"چاپ سنگی اصیل", 1, 1420448u, 177052u},
    {"Rakkas.ttf", L"Rakkas", L"رقاص پوستری", L"فانتزی تندوتیز", 1, 1597500u, 146824u},
    {"Vazirmatn.ttf", L"Vazirmatn", L"وزیرمتن مدرن", L"مدرن و تمیز", 1, 1744324u, 241328u},
    {"AmiriBold.ttf", L"Amiri", L"امیری تذهیبی", L"نسخ سلطنتی", 1, 1985652u, 413480u},
    {"Marhey.ttf", L"Marhey Light", L"مرحه فانتزی شاد", L"دست‌نویس نرم", 1, 2399132u, 198704u},
    {"GreatVibes.ttf", L"Great Vibes", L"Great Vibes Script", L"کالیگرافی لوکس", 0, 2597836u, 457588u},
    {"DancingScript.ttf", L"Dancing Script", L"Dancing Script", L"دست‌نویس انگلیسی", 0, 3055424u, 133636u},
    {"Unifraktur.ttf", L"UnifrakturMaguntia", L"Gothic Fraktur", L"گوتیک قرون‌وسطی", 0, 3189060u, 88508u},
    {"CinzelDeco.ttf", L"Cinzel Decorative", L"Cinzel Imperial", L"امپراتوری رومی", 0, 3277568u, 62300u},
    {"Orbitron.ttf", L"Orbitron", L"Orbitron Cyber", L"سایبرپانک گیمینگ", 0, 3339868u, 38576u},
    {"Pacifico.ttf", L"Pacifico", L"Pacifico Brush", L"براش فانتزی", 0, 3378444u, 329380u},
};

extern "C" const uint8_t g_fontCompBlob[];
