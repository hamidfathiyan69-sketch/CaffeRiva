#include "saynaa/platform/win32_window.hpp"
#include "saynaa/gui/desktop.hpp"
#include "saynaa/hal/keyboard.hpp"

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

#include <algorithm>
#include <cstdint>
#include <thread>
#include <vector>

namespace saynaa::platform {

namespace {

enum MenuCmd : UINT {
    kCmdOpenTerminal   = 1001,
    kCmdOpenFiles      = 1002,
    kCmdOpenMonitor    = 1003,
    kCmdOpenNotepad    = 1004,
    kCmdOpenCalc       = 1005,
    kCmdOpenPixelArt   = 1006,
    kCmdOpenSettings   = 1007,
    kCmdExportRamdisk  = 1010,
    kCmdSaveScreenshot = 1011,
    kCmdExit           = 1012,

    kCmdWallAurora     = 2001,
    kCmdWallSunset     = 2002,
    kCmdWallEmerald    = 2003,
    kCmdWallMidnight   = 2004,
    kCmdAccentCyan     = 2011,
    kCmdAccentEmerald  = 2012,
    kCmdAccentViolet   = 2013,
    kCmdAccentAmber    = 2014,
    kCmdAccentRose     = 2015,
    kCmdToggleConsole  = 2020,
    kCmdFullscreen     = 2021,

    kCmdAbout          = 3001
};

constexpr UINT_PTR kFrameTimerId = 1;
constexpr UINT kFrameIntervalMs = 30; // ~33 Hz telemetry & caret timer

struct WindowContext {
    Kernel kernel;
    gui::DesktopEnvironment desktop;
    std::thread rawShellThread;
    bool rawShellStarted{false};
    std::vector<std::uint32_t> frameBufferCopy;
    std::uint64_t lastFbRev{0};
    bool isFullscreen{false};
    WINDOWPLACEMENT savedPlacement{};

    explicit WindowContext(KernelConfig cfg)
        : kernel(std::move(cfg)),
          desktop(kernel) {
        savedPlacement.length = static_cast<UINT>(sizeof(WINDOWPLACEMENT));
    }

    void ensureRawShellRunning() {
        if (!rawShellStarted) {
            rawShellStarted = true;
            kernel.framebuffer().setEchoCallback(nullptr);
            rawShellThread = std::thread([this]() {
                kernel.runShell();
            });
        }
    }

    void flushGuiFrame(HWND hwnd) {
        if (!desktop.isClassicConsoleMode()) {
            if (desktop.renderFrameIfNeeded(false)) {
                lastFbRev = kernel.framebuffer().frameRevision();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        } else {
            ensureRawShellRunning();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
    }
};

void enablePerMonitorDpiAwareness() {
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
        auto fn = reinterpret_cast<SetDpiCtxFn>(
            reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
        if (fn) {
            fn(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4)));
        }
    }
}

HMENU buildMainMenu() {
    HMENU menuBar = CreateMenu();

    HMENU appMenu = CreatePopupMenu();
    AppendMenuW(appMenu, MF_STRING, kCmdOpenTerminal, L"Open &Terminal");
    AppendMenuW(appMenu, MF_STRING, kCmdOpenFiles, L"Open &File Explorer");
    AppendMenuW(appMenu, MF_STRING, kCmdOpenMonitor, L"Open System &Monitor");
    AppendMenuW(appMenu, MF_STRING, kCmdOpenNotepad, L"Open &Notepad Studio");
    AppendMenuW(appMenu, MF_STRING, kCmdOpenCalc, L"Open &Calculator");
    AppendMenuW(appMenu, MF_STRING, kCmdOpenPixelArt, L"Open VGA &Pixel Art Studio");
    AppendMenuW(appMenu, MF_STRING, kCmdOpenSettings, L"Open &Settings");
    AppendMenuW(appMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(appMenu, MF_STRING, kCmdExportRamdisk, L"&Export Ext2 Ramdisk (disk.img)");
    AppendMenuW(appMenu, MF_STRING, kCmdSaveScreenshot, L"Save Desktop &Screenshot (.bmp)");
    AppendMenuW(appMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(appMenu, MF_STRING, kCmdExit, L"E&xit");

    HMENU viewMenu = CreatePopupMenu();
    AppendMenuW(viewMenu, MF_STRING, kCmdWallAurora, L"Wallpaper: &Riva Aurora");
    AppendMenuW(viewMenu, MF_STRING, kCmdWallSunset, L"Wallpaper: Cyber &Sunset");
    AppendMenuW(viewMenu, MF_STRING, kCmdWallEmerald, L"Wallpaper: &Emerald Grid");
    AppendMenuW(viewMenu, MF_STRING, kCmdWallMidnight, L"Wallpaper: &Midnight Slate");
    AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(viewMenu, MF_STRING, kCmdAccentCyan, L"Accent: Cyan");
    AppendMenuW(viewMenu, MF_STRING, kCmdAccentEmerald, L"Accent: Emerald");
    AppendMenuW(viewMenu, MF_STRING, kCmdAccentViolet, L"Accent: Violet");
    AppendMenuW(viewMenu, MF_STRING, kCmdAccentAmber, L"Accent: Amber");
    AppendMenuW(viewMenu, MF_STRING, kCmdAccentRose, L"Accent: Rose");
    AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(viewMenu, MF_STRING, kCmdToggleConsole, L"Toggle Classic VBE Console\tF2");
    AppendMenuW(viewMenu, MF_STRING, kCmdFullscreen, L"Toggle &Fullscreen\tF11");

    HMENU helpMenu = CreatePopupMenu();
    AppendMenuW(helpMenu, MF_STRING, kCmdAbout, L"&About Saynaa OS Desktop Edition");

    AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(appMenu), L"&Apps");
    AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(viewMenu), L"&Desktop");
    AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(helpMenu), L"&Help");
    return menuBar;
}

void computeViewport(HWND hwnd, int& dstX, int& dstY, int& dstW, int& dstH) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int clientW = std::max(1, static_cast<int>(rc.right - rc.left));
    const int clientH = std::max(1, static_cast<int>(rc.bottom - rc.top));

    const int fbW = static_cast<int>(kDefaultFbWidth);
    const int fbH = static_cast<int>(kDefaultFbHeight);

    dstW = clientW;
    dstH = (clientW * fbH) / fbW;
    if (dstH > clientH) {
        dstH = clientH;
        dstW = (clientH * fbW) / fbH;
    }
    dstX = (clientW - dstW) / 2;
    dstY = (clientH - dstH) / 2;
}

void mapClientToDesktop(HWND hwnd, LPARAM lParam, int& outX, int& outY) {
    const int cx = static_cast<short>(LOWORD(lParam));
    const int cy = static_cast<short>(HIWORD(lParam));
    int dstX = 0, dstY = 0, dstW = 1, dstH = 1;
    computeViewport(hwnd, dstX, dstY, dstW, dstH);

    outX = ((cx - dstX) * static_cast<int>(kDefaultFbWidth)) / std::max(1, dstW);
    outY = ((cy - dstY) * static_cast<int>(kDefaultFbHeight)) / std::max(1, dstH);
    outX = std::clamp(outX, 0, static_cast<int>(kDefaultFbWidth) - 1);
    outY = std::clamp(outY, 0, static_cast<int>(kDefaultFbHeight) - 1);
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
                ctx.desktop.onKeyChar(*p);
            }
            GlobalUnlock(hData);
        }
    }
    CloseClipboard();
    ctx.flushGuiFrame(hwnd);
}

void paintFramebuffer(HWND hwnd, WindowContext& ctx) {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd, &ps);

    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int clientW = rc.right - rc.left;
    const int clientH = rc.bottom - rc.top;

    if (clientW > 0 && clientH > 0) {
        if (!ctx.desktop.isClassicConsoleMode()) {
            ctx.desktop.renderFrameIfNeeded(false);
        }

        HDC memDc = CreateCompatibleDC(hdc);
        HBITMAP memBmp = CreateCompatibleBitmap(hdc, clientW, clientH);
        HGDIOBJ oldBmp = SelectObject(memDc, memBmp);

        HBRUSH bgBrush = CreateSolidBrush(RGB(9, 14, 24));
        FillRect(memDc, &rc, bgBrush);
        DeleteObject(bgBrush);

        ctx.kernel.framebuffer().snapshotPixels(
            ctx.frameBufferCopy,
            ctx.desktop.isClassicConsoleMode());

        const int fbW = static_cast<int>(ctx.kernel.framebuffer().width());
        const int fbH = static_cast<int>(ctx.kernel.framebuffer().height());
        int dstX = 0, dstY = 0, dstW = clientW, dstH = clientH;
        computeViewport(hwnd, dstX, dstY, dstW, dstH);

        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = fbW;
        bmi.bmiHeader.biHeight = -fbH; // Top-down 32-bit ARGB DIB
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
        return 1;

    case WM_SETCURSOR:
        if (ctx && LOWORD(lParam) == HTCLIENT) {
            LPCWSTR cursorId = MAKEINTRESOURCEW(32512); // IDC_ARROW
            switch (ctx->desktop.desiredCursor()) {
            case gui::CursorShape::Hand:
                cursorId = MAKEINTRESOURCEW(32649); // IDC_HAND
                break;
            case gui::CursorShape::ResizeNWSE:
                cursorId = MAKEINTRESOURCEW(32642); // IDC_SIZENWSE
                break;
            case gui::CursorShape::IBeam:
                cursorId = MAKEINTRESOURCEW(32513); // IDC_IBEAM
                break;
            case gui::CursorShape::Arrow:
            default:
                cursorId = MAKEINTRESOURCEW(32512); // IDC_ARROW
                break;
            }
            SetCursor(LoadCursorW(nullptr, cursorId));
            return TRUE;
        }
        break;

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
            if (ctx->desktop.isClassicConsoleMode()) {
                ctx->ensureRawShellRunning();
            } else {
                ctx->desktop.tick();
                ctx->desktop.renderFrameIfNeeded(false);
            }
            const std::uint64_t fbrev = ctx->kernel.framebuffer().frameRevision();
            if (fbrev != ctx->lastFbRev) {
                ctx->lastFbRev = fbrev;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        break;

    case WM_MOUSEMOVE:
        if (ctx) {
            int fx = 0, fy = 0;
            mapClientToDesktop(hwnd, lParam, fx, fy);
            ctx->desktop.onMouseMove(fx, fy);
            ctx->flushGuiFrame(hwnd);
            return 0;
        }
        break;

    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (ctx) {
            SetCapture(hwnd);
            int fx = 0, fy = 0;
            mapClientToDesktop(hwnd, lParam, fx, fy);
            ctx->desktop.onMouseDown(fx, fy, false);
            ctx->flushGuiFrame(hwnd);
            return 0;
        }
        break;

    case WM_LBUTTONUP:
        if (ctx) {
            ReleaseCapture();
            int fx = 0, fy = 0;
            mapClientToDesktop(hwnd, lParam, fx, fy);
            ctx->desktop.onMouseUp(fx, fy, false);
            ctx->flushGuiFrame(hwnd);
            return 0;
        }
        break;

    case WM_RBUTTONDOWN:
        if (ctx) {
            SetCapture(hwnd);
            int fx = 0, fy = 0;
            mapClientToDesktop(hwnd, lParam, fx, fy);
            ctx->desktop.onMouseDown(fx, fy, true);
            ctx->flushGuiFrame(hwnd);
            return 0;
        }
        break;

    case WM_RBUTTONUP:
        if (ctx) {
            ReleaseCapture();
            int fx = 0, fy = 0;
            mapClientToDesktop(hwnd, lParam, fx, fy);
            ctx->desktop.onMouseUp(fx, fy, true);
            ctx->flushGuiFrame(hwnd);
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
            if (wParam == VK_F2 || wParam == VK_F10) {
                ctx->desktop.toggleClassicConsoleMode();
                ctx->flushGuiFrame(hwnd);
                return 0;
            }
            if (ctrlDown && wParam == 'V') {
                pasteFromClipboard(hwnd, *ctx);
                return 0;
            }
            switch (wParam) {
            case VK_UP:     ctx->desktop.onSpecialKey(hal::kKeyArrowUp); ctx->flushGuiFrame(hwnd); return 0;
            case VK_DOWN:   ctx->desktop.onSpecialKey(hal::kKeyArrowDown); ctx->flushGuiFrame(hwnd); return 0;
            case VK_LEFT:   ctx->desktop.onSpecialKey(hal::kKeyArrowLeft); ctx->flushGuiFrame(hwnd); return 0;
            case VK_RIGHT:  ctx->desktop.onSpecialKey(hal::kKeyArrowRight); ctx->flushGuiFrame(hwnd); return 0;
            case VK_HOME:   ctx->desktop.onSpecialKey(hal::kKeyHome); ctx->flushGuiFrame(hwnd); return 0;
            case VK_END:    ctx->desktop.onSpecialKey(hal::kKeyEnd); ctx->flushGuiFrame(hwnd); return 0;
            case VK_DELETE: ctx->desktop.onSpecialKey(hal::kKeyDelete); ctx->flushGuiFrame(hwnd); return 0;
            default: break;
            }
        }
        break;

    case WM_CHAR:
        if (ctx) {
            const wchar_t wc = static_cast<wchar_t>(wParam);
            if (wc == L'\r') {
                ctx->desktop.onKeyChar('\n');
            } else if (wc == L'\b') {
                ctx->desktop.onKeyChar('\b');
            } else if (wc == L'\t') {
                ctx->desktop.onKeyChar('\t');
            } else if (wc >= 32 && wc < 127) {
                ctx->desktop.onKeyChar(static_cast<char>(wc));
            }
            ctx->flushGuiFrame(hwnd);
            return 0;
        }
        break;

    case WM_COMMAND:
        if (ctx) {
            switch (LOWORD(wParam)) {
            case kCmdOpenTerminal:  ctx->desktop.openApp(gui::AppId::Terminal); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdOpenFiles:     ctx->desktop.openApp(gui::AppId::Files); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdOpenMonitor:   ctx->desktop.openApp(gui::AppId::SysMonitor); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdOpenNotepad:   ctx->desktop.openApp(gui::AppId::Notepad); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdOpenCalc:      ctx->desktop.openApp(gui::AppId::Calculator); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdOpenPixelArt:  ctx->desktop.openApp(gui::AppId::PixelArt); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdOpenSettings:  ctx->desktop.openApp(gui::AppId::Settings); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdExportRamdisk:
                if (ctx->kernel.exportRamdiskImage("disk.img")) {
                    MessageBoxW(hwnd, L"Exported 512 KiB ext2 ramdisk image to 'disk.img'.",
                                L"Saynaa OS", MB_OK | MB_ICONINFORMATION);
                }
                return 0;
            case kCmdSaveScreenshot:
                ctx->desktop.renderFrameIfNeeded(true);
                if (ctx->kernel.framebuffer().saveBmp("saynaa-desktop.bmp")) {
                    MessageBoxW(hwnd, L"Saved 1280x720x32bpp desktop screenshot to 'saynaa-desktop.bmp'.",
                                L"Saynaa OS", MB_OK | MB_ICONINFORMATION);
                }
                return 0;
            case kCmdExit:
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            case kCmdWallAurora:   ctx->desktop.setWallpaper(0); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdWallSunset:   ctx->desktop.setWallpaper(1); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdWallEmerald:  ctx->desktop.setWallpaper(2); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdWallMidnight: ctx->desktop.setWallpaper(3); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdAccentCyan:    ctx->desktop.setAccentIndex(0); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdAccentEmerald: ctx->desktop.setAccentIndex(1); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdAccentViolet:  ctx->desktop.setAccentIndex(2); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdAccentAmber:   ctx->desktop.setAccentIndex(3); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdAccentRose:    ctx->desktop.setAccentIndex(4); ctx->flushGuiFrame(hwnd); return 0;
            case kCmdToggleConsole:
                ctx->desktop.toggleClassicConsoleMode();
                ctx->flushGuiFrame(hwnd);
                return 0;
            case kCmdFullscreen:
                toggleFullscreen(hwnd, *ctx);
                return 0;
            case kCmdAbout:
                MessageBoxW(
                    hwnd,
                    L"Saynaa OS v0.2.0 \u2014 Graphical Desktop C++20 Edition\n\n"
                    L"- 1280x720 (16:9 HD) 32-bpp Software Desktop Compositor + Win32 GDI\n"
                    L"- 7 Built-in GUI Apps: Terminal, File Explorer, System Monitor, Notepad, Calculator, VGA Pixel Studio, Settings\n"
                    L"- Real Ext2 Ramdisk + DevFS + Writable RamFS (/home, /tmp) + Round-Robin Scheduler\n"
                    L"- Press F2 to switch between Graphical Desktop and Classic VBE Console, F11 for Fullscreen",
                    L"About Saynaa OS Desktop Edition",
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
    ctx.desktop.renderFrameIfNeeded(true);

    const HINSTANCE hInst = GetModuleHandleW(nullptr);
    const wchar_t* kClassName = L"SaynaaOSWin32DesktopClass";

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));     // IDI_APPLICATION
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); // IDC_ARROW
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
        L"Saynaa OS v0.2.0 \u2014 Graphical Desktop Edition (C++20)",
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

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    ctx.kernel.requestShutdown();
    if (ctx.rawShellThread.joinable()) {
        ctx.rawShellThread.join();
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
