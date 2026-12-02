#include "saynaa/platform/win32_window.hpp"

#ifdef _WIN32

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#endif

#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

namespace saynaa::platform {

namespace {

enum MenuCmd : UINT {
    kCmdClearScreen    = 1001,
    kCmdExportRamdisk  = 1002,
    kCmdSaveScreenshot = 1003,
    kCmdExit           = 1004,

    kCmdScale1x        = 2001,
    kCmdScale2x        = 2002,
    kCmdScale3x        = 2003,
    kCmdThemeWhite     = 2010,
    kCmdThemeGreen     = 2011,
    kCmdThemeAmber     = 2012,
    kCmdThemeCyan      = 2013,
    kCmdFullscreen     = 2020,

    kCmdRunSysinfo     = 3001,
    kCmdAbout          = 3002
};

constexpr UINT_PTR kFrameTimerId = 1;
constexpr UINT kFrameIntervalMs = 33; // ~30 Hz UI refresh check

struct WindowContext {
    Kernel kernel;
    std::thread shellThread;
    std::vector<std::uint32_t> frameBufferCopy;
    std::uint64_t lastRevision{0};
    bool cursorVisible{true};
    UINT tickCounter{0};
    bool isFullscreen{false};
    WINDOWPLACEMENT savedPlacement{};

    explicit WindowContext(KernelConfig cfg) : kernel(std::move(cfg)) {
        savedPlacement.length = static_cast<UINT>(sizeof(WINDOWPLACEMENT));
    }
};

void enablePerMonitorDpiAwareness() {
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
        auto fn = reinterpret_cast<SetDpiCtxFn>(
            reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
        if (fn) {
            // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 == ((HANDLE)-4)
            fn(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4)));
        }
    }
}

HMENU buildMainMenu() {
    HMENU menuBar = CreateMenu();

    HMENU sysMenu = CreatePopupMenu();
    AppendMenuW(sysMenu, MF_STRING, kCmdClearScreen, L"&Clear Screen\tCtrl+L");
    AppendMenuW(sysMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(sysMenu, MF_STRING, kCmdExportRamdisk, L"&Export Ext2 Ramdisk (disk.img)");
    AppendMenuW(sysMenu, MF_STRING, kCmdSaveScreenshot, L"Save &Screenshot (saynaa-screen.bmp)");
    AppendMenuW(sysMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(sysMenu, MF_STRING, kCmdExit, L"E&xit");

    HMENU viewMenu = CreatePopupMenu();
    AppendMenuW(viewMenu, MF_STRING, kCmdScale1x, L"Font Scale &1x (8x8)");
    AppendMenuW(viewMenu, MF_STRING, kCmdScale2x, L"Font Scale &2x (16x16 Default)");
    AppendMenuW(viewMenu, MF_STRING, kCmdScale3x, L"Font Scale &3x (24x24)");
    AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(viewMenu, MF_STRING, kCmdThemeWhite, L"Theme: Classic &White");
    AppendMenuW(viewMenu, MF_STRING, kCmdThemeGreen, L"Theme: Phosphor &Green");
    AppendMenuW(viewMenu, MF_STRING, kCmdThemeAmber, L"Theme: Retro &Amber");
    AppendMenuW(viewMenu, MF_STRING, kCmdThemeCyan, L"Theme: Riva &Cyan");
    AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(viewMenu, MF_STRING, kCmdFullscreen, L"Toggle &Fullscreen\tF11");

    HMENU helpMenu = CreatePopupMenu();
    AppendMenuW(helpMenu, MF_STRING, kCmdRunSysinfo, L"Print &System Diagnostics");
    AppendMenuW(helpMenu, MF_STRING, kCmdAbout, L"&About Saynaa OS");

    AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(sysMenu), L"&System");
    AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(viewMenu), L"&View");
    AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(helpMenu), L"&Help");
    return menuBar;
}

void toggleFullscreen(HWND hwnd, WindowContext& ctx) {
    const DWORD style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE));
    if (!ctx.isFullscreen) {
        MONITORINFO mi{};
        mi.cbSize = static_cast<DWORD>(sizeof(mi));
        if (GetWindowPlacement(hwnd, &ctx.savedPlacement) &&
            GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongPtrW(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(
                hwnd,
                HWND_TOP,
                mi.rcMonitor.left,
                mi.rcMonitor.top,
                mi.rcMonitor.right - mi.rcMonitor.left,
                mi.rcMonitor.bottom - mi.rcMonitor.top,
                SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            ctx.isFullscreen = true;
        }
    } else {
        SetWindowLongPtrW(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd, &ctx.savedPlacement);
        SetWindowPos(
            hwnd,
            nullptr,
            0,
            0,
            0,
            0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        ctx.isFullscreen = false;
    }
}

void pasteFromClipboard(HWND hwnd, WindowContext& ctx) {
    if (!OpenClipboard(hwnd)) {
        return;
    }
    if (HANDLE hData = GetClipboardData(CF_TEXT)) {
        if (const char* text = static_cast<const char*>(GlobalLock(hData))) {
            for (const char* p = text; *p != '\0'; ++p) {
                if (*p == '\r') {
                    continue;
                }
                ctx.kernel.keyboard().pushChar(static_cast<unsigned char>(*p));
            }
            GlobalUnlock(hData);
        }
    }
    CloseClipboard();
}

void paintFramebuffer(HWND hwnd, WindowContext& ctx) {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd, &ps);

    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int clientW = rc.right - rc.left;
    const int clientH = rc.bottom - rc.top;

    if (clientW > 0 && clientH > 0) {
        HDC memDc = CreateCompatibleDC(hdc);
        HBITMAP memBmp = CreateCompatibleBitmap(hdc, clientW, clientH);
        HGDIOBJ oldBmp = SelectObject(memDc, memBmp);

        // Fill letterbox background
        HBRUSH bgBrush = CreateSolidBrush(RGB(12, 16, 23));
        FillRect(memDc, &rc, bgBrush);
        DeleteObject(bgBrush);

        ctx.kernel.framebuffer().snapshotPixels(ctx.frameBufferCopy, ctx.cursorVisible);

        const int fbW = static_cast<int>(ctx.kernel.framebuffer().width());
        const int fbH = static_cast<int>(ctx.kernel.framebuffer().height());

        // Compute aspect-ratio-preserving destination rectangle
        int dstW = clientW;
        int dstH = (clientW * fbH) / fbW;
        if (dstH > clientH) {
            dstH = clientH;
            dstW = (clientH * fbW) / fbH;
        }
        const int dstX = (clientW - dstW) / 2;
        const int dstY = (clientH - dstH) / 2;

        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = fbW;
        bmi.bmiHeader.biHeight = -fbH; // top-down scanlines
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        SetStretchBltMode(memDc, COLORONCOLOR);
        StretchDIBits(
            memDc,
            dstX,
            dstY,
            dstW,
            dstH,
            0,
            0,
            fbW,
            fbH,
            ctx.frameBufferCopy.data(),
            &bmi,
            DIB_RGB_COLORS,
            SRCCOPY);

        BitBlt(hdc, 0, 0, clientW, clientH, memDc, 0, 0, SRCCOPY);

        SelectObject(memDc, oldBmp);
        DeleteObject(memBmp);
        DeleteDC(memDc);
    }

    EndPaint(hwnd, &ps);
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* ctx = reinterpret_cast<WindowContext*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
    case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        SetTimer(hwnd, kFrameTimerId, kFrameIntervalMs, nullptr);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1; // Prevent flicker; WM_PAINT double-buffers the entire client area

    case WM_PAINT:
        if (ctx) {
            paintFramebuffer(hwnd, *ctx);
            return 0;
        }
        break;

    case WM_TIMER:
        if (ctx && wParam == kFrameTimerId) {
            if (!ctx->kernel.isRunning()) {
                KillTimer(hwnd, kFrameTimerId);
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            ++ctx->tickCounter;
            bool needRepaint = false;
            if (ctx->tickCounter % 15 == 0) { // ~500 ms cursor blink
                ctx->cursorVisible = !ctx->cursorVisible;
                needRepaint = true;
            }
            const std::uint64_t rev = ctx->kernel.framebuffer().frameRevision();
            if (rev != ctx->lastRevision) {
                ctx->lastRevision = rev;
                needRepaint = true;
            }
            if (needRepaint) {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        break;

    case WM_KEYDOWN:
        if (ctx) {
            const bool ctrlDown = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (wParam == VK_F11) {
                toggleFullscreen(hwnd, *ctx);
                return 0;
            }
            if (ctrlDown && wParam == 'V') {
                pasteFromClipboard(hwnd, *ctx);
                return 0;
            }
            if (ctrlDown && wParam == 'L') {
                ctx->kernel.framebuffer().clear();
                ctx->kernel.keyboard().pushChar('\n');
                return 0;
            }
            switch (wParam) {
            case VK_UP:     ctx->kernel.keyboard().pushChar(hal::kKeyArrowUp); return 0;
            case VK_DOWN:   ctx->kernel.keyboard().pushChar(hal::kKeyArrowDown); return 0;
            case VK_LEFT:   ctx->kernel.keyboard().pushChar(hal::kKeyArrowLeft); return 0;
            case VK_RIGHT:  ctx->kernel.keyboard().pushChar(hal::kKeyArrowRight); return 0;
            case VK_HOME:   ctx->kernel.keyboard().pushChar(hal::kKeyHome); return 0;
            case VK_END:    ctx->kernel.keyboard().pushChar(hal::kKeyEnd); return 0;
            case VK_DELETE: ctx->kernel.keyboard().pushChar(hal::kKeyDelete); return 0;
            default: break;
            }
        }
        break;

    case WM_CHAR:
        if (ctx) {
            const wchar_t wc = static_cast<wchar_t>(wParam);
            if (wc == L'\r') {
                ctx->kernel.keyboard().pushChar('\n');
            } else if (wc == L'\b') {
                ctx->kernel.keyboard().pushChar('\b');
            } else if (wc == L'\t') {
                ctx->kernel.keyboard().pushChar('\t');
            } else if (wc >= 32 && wc < 127) {
                ctx->kernel.keyboard().pushChar(static_cast<int>(wc));
            }
            return 0;
        }
        break;

    case WM_COMMAND:
        if (ctx) {
            switch (LOWORD(wParam)) {
            case kCmdClearScreen:
                ctx->kernel.framebuffer().clear();
                ctx->kernel.keyboard().pushChar('\n');
                return 0;
            case kCmdExportRamdisk:
                if (ctx->kernel.exportRamdiskImage("disk.img")) {
                    MessageBoxW(hwnd, L"Exported ext2 ramdisk image to 'disk.img' in the working directory.",
                                L"Saynaa OS - Export Complete", MB_OK | MB_ICONINFORMATION);
                } else {
                    MessageBoxW(hwnd, L"Failed to write 'disk.img'.",
                                L"Saynaa OS - Error", MB_OK | MB_ICONERROR);
                }
                return 0;
            case kCmdSaveScreenshot:
                if (ctx->kernel.framebuffer().saveBmp("saynaa-screen.bmp")) {
                    MessageBoxW(hwnd, L"Saved 1024x768x32bpp screenshot to 'saynaa-screen.bmp'.",
                                L"Saynaa OS - Screenshot Saved", MB_OK | MB_ICONINFORMATION);
                } else {
                    MessageBoxW(hwnd, L"Failed to save 'saynaa-screen.bmp'.",
                                L"Saynaa OS - Error", MB_OK | MB_ICONERROR);
                }
                return 0;
            case kCmdExit:
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            case kCmdScale1x:
                ctx->kernel.framebuffer().setFontScale(1);
                ctx->kernel.keyboard().pushChar('\n');
                return 0;
            case kCmdScale2x:
                ctx->kernel.framebuffer().setFontScale(2);
                ctx->kernel.keyboard().pushChar('\n');
                return 0;
            case kCmdScale3x:
                ctx->kernel.framebuffer().setFontScale(3);
                ctx->kernel.keyboard().pushChar('\n');
                return 0;
            case kCmdThemeWhite:
                ctx->kernel.framebuffer().applyTheme(ColorTheme::ClassicWhite);
                return 0;
            case kCmdThemeGreen:
                ctx->kernel.framebuffer().applyTheme(ColorTheme::PhosphorGreen);
                return 0;
            case kCmdThemeAmber:
                ctx->kernel.framebuffer().applyTheme(ColorTheme::AmberRetro);
                return 0;
            case kCmdThemeCyan:
                ctx->kernel.framebuffer().applyTheme(ColorTheme::RivaCyan);
                return 0;
            case kCmdFullscreen:
                toggleFullscreen(hwnd, *ctx);
                return 0;
            case kCmdRunSysinfo:
                ctx->kernel.keyboard().pushString("sysinfo\n");
                return 0;
            case kCmdAbout:
                MessageBoxW(
                    hwnd,
                    L"Saynaa OS v0.0.6 - Windows Native C++20 Edition\n\n"
                    L"- Display: 1024x768x32bpp VBE Framebuffer (Win32 GDI)\n"
                    L"- Filesystem: Ext2 Ramdisk + DevFS + Writable RamFS\n"
                    L"- Scheduler: Circular Round-Robin Process Scheduler\n"
                    L"- License: MIT License",
                    L"About Saynaa OS",
                    MB_OK | MB_ICONINFORMATION);
                return 0;
            default:
                break;
            }
        }
        break;

    case WM_CLOSE:
        if (ctx) {
            ctx->kernel.requestShutdown();
        }
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, kFrameTimerId);
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

int runWin32DesktopWindow(KernelConfig config) {
    enablePerMonitorDpiAwareness();

    WindowContext ctx(std::move(config));
    if (!ctx.kernel.boot()) {
        MessageBoxW(nullptr, L"Saynaa OS kernel failed to mount root ext2 ramdisk.",
                    L"Saynaa OS Boot Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    const HINSTANCE hInst = GetModuleHandleW(nullptr);
    const wchar_t* kClassName = L"SaynaaOSWin32WindowClass";

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));   // IDI_APPLICATION
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32513)); // IDC_IBEAM
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kClassName;
    wc.hIconSm = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));

    if (!RegisterClassExW(&wc)) {
        return 1;
    }

    RECT desiredRect{0, 0, static_cast<LONG>(kDefaultFbWidth), static_cast<LONG>(kDefaultFbHeight)};
    AdjustWindowRectEx(&desiredRect, WS_OVERLAPPEDWINDOW, TRUE, 0);

    HWND hwnd = CreateWindowExW(
        0,
        kClassName,
        L"Saynaa OS v0.0.6 \u2014 Windows Native C++20 Edition",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        desiredRect.right - desiredRect.left,
        desiredRect.bottom - desiredRect.top,
        nullptr,
        buildMainMenu(),
        hInst,
        &ctx);

    if (!hwnd) {
        ctx.kernel.requestShutdown();
        return 1;
    }

    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    ctx.shellThread = std::thread([&ctx]() {
        ctx.kernel.runShell();
    });

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    ctx.kernel.requestShutdown();
    if (ctx.shellThread.joinable()) {
        ctx.shellThread.join();
    }
    return static_cast<int>(msg.wParam);
}

} // namespace saynaa::platform

#else // !_WIN32

#include <iostream>

namespace saynaa::platform {

int runWin32DesktopWindow(KernelConfig /*config*/) {
    std::cerr << "[SaynaaOS] Win32 GUI mode requires Windows. "
              << "Use '--console' or '-c \"<commands>\"' on Linux/macOS.\n";
    return 1;
}

} // namespace saynaa::platform

#endif
