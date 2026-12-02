#include "saynaa/gui/desktop.hpp"
#include "saynaa/fs/pathutil.hpp"
#include "saynaa/hal/font8x8.hpp"
#include "saynaa/hal/keyboard.hpp"
#include "saynaa/userspace/programs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace saynaa::gui {

namespace {

constexpr int kTaskbarHeight = 44;
constexpr int kTitlebarHeight = 32;
constexpr int kMinWindowW = 340;
constexpr int kMinWindowH = 230;

constexpr std::array<std::uint32_t, 5> kAccentPalette = {
    0xFF06B6D4u, // Cyan
    0xFF10B981u, // Emerald
    0xFF8B5CF6u, // Violet
    0xFFF59E0Bu, // Amber
    0xFFF43F5Eu  // Rose
};

#pragma pack(push, 1)
struct SmallBmpFileHeader {
    std::uint16_t bfType{0x4D42};
    std::uint32_t bfSize{0};
    std::uint16_t bfReserved1{0};
    std::uint16_t bfReserved2{0};
    std::uint32_t bfOffBits{54};
};

struct SmallBmpInfoHeader {
    std::uint32_t biSize{40};
    std::int32_t  biWidth{0};
    std::int32_t  biHeight{0};
    std::uint16_t biPlanes{1};
    std::uint16_t biBitCount{32};
    std::uint32_t biCompression{0};
    std::uint32_t biSizeImage{0};
    std::int32_t  biXPelsPerMeter{2835};
    std::int32_t  biYPelsPerMeter{2835};
    std::uint32_t biClrUsed{0};
    std::uint32_t biClrImportant{0};
};
#pragma pack(pop)

std::string truncateText(std::string_view s, std::size_t maxChars) {
    if (s.size() <= maxChars) {
        return std::string(s);
    }
    if (maxChars <= 3) {
        return std::string(s.substr(0, maxChars));
    }
    return std::string(s.substr(0, maxChars - 2)) + "..";
}

std::vector<std::string> splitLines(std::string_view text) {
    std::vector<std::string> lines;
    std::string cur;
    for (char ch : text) {
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            lines.push_back(std::move(cur));
            cur.clear();
        } else {
            cur.push_back(ch);
        }
    }
    lines.push_back(std::move(cur));
    return lines;
}

std::string currentClockText() {
    const std::time_t now = std::time(nullptr);
    std::tm localTm{};
#ifdef _WIN32
    localtime_s(&localTm, &now);
#else
    localtime_r(&now, &localTm);
#endif
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", localTm.tm_hour, localTm.tm_min, localTm.tm_sec);
    return std::string(buf);
}

void drawButton(
    Canvas& c,
    Rect r,
    std::string_view label,
    bool hovered,
    bool activeAccent,
    std::uint32_t accent) {
    const std::uint32_t bg = activeAccent
                                 ? accent
                                 : (hovered ? Canvas::rgba(51, 65, 85, 240)
                                            : Canvas::rgba(30, 41, 59, 230));
    const std::uint32_t border = activeAccent
                                     ? Canvas::rgba(255, 255, 255, 90)
                                     : (hovered ? accent : Canvas::rgba(71, 85, 105, 200));
    const std::uint32_t fg = activeAccent ? 0xFF081018u : 0xFFF1F5F9u;

    c.fillRoundedRect(r, 5, bg);
    c.drawRoundedBorder(r, 5, border);
    c.drawTextCentered(r, label, fg, 1);
}

} // namespace

DesktopEnvironment::DesktopEnvironment(Kernel& kernel)
    : kernel_(kernel),
      canvas_(kernel.framebuffer().width(), kernel.framebuffer().height()) {
    // Initialize desktop icons along the left side
    const std::array<std::pair<AppId, const char*>, 7> iconDefs = {{
        {AppId::Terminal,   "Terminal"},
        {AppId::Files,      "Files"},
        {AppId::SysMonitor, "SysMonitor"},
        {AppId::Notepad,    "Notepad"},
        {AppId::Calculator, "Calculator"},
        {AppId::PixelArt,   "PixelArt"},
        {AppId::Settings,   "Settings"}
    }};

    for (std::size_t i = 0; i < iconDefs.size(); ++i) {
        DesktopIcon di{};
        di.app = iconDefs[i].first;
        di.icon = static_cast<IconKind>(iconDefs[i].first);
        di.label = iconDefs[i].second;
        di.bounds = Rect{20, 22 + static_cast<int>(i) * 90, 82, 78};
        desktopIcons_.push_back(std::move(di));
    }

    // Seed initial telemetry waveform
    for (std::size_t i = 0; i < activityGraph_.size(); ++i) {
        activityGraph_[i] = 18 + static_cast<int>((i * 7) % 26);
    }

    // Seed PixelArt with a neat Saynaa diamond emblem
    artGrid_.fill(0);
    for (int r = 2; r < kArtRows - 2; ++r) {
        for (int col = 6; col < kArtCols - 6; ++col) {
            const int dist = std::abs(col - kArtCols / 2) + std::abs(r - kArtRows / 2);
            if (dist <= 6) {
                artGrid_[static_cast<std::size_t>(r * kArtCols + col)] =
                    static_cast<std::uint8_t>((dist <= 2) ? 14 : (dist <= 4 ? 11 : 3));
            }
        }
    }

    // Seed Notepad starter script
    notepadText_ =
        "# Saynaa OS Script Studio\n"
        "echo Hello from Graphical Notepad!\n"
        "uname -a\n"
        "ls -l /home/user\n";

    // Seed Terminal welcome banner
    termLines_.push_back("Saynaa OS v0.2.0 Graphical Desktop Shell");
    termLines_.push_back("Connected to VFS (ext2 + RamFS + DevFS) & RR Scheduler.");
    termLines_.push_back("Click quick buttons above or type any command ('help').");
    termLines_.push_back("");

    rebuildWallpaperUnlocked();
    refreshFileExplorerUnlocked();

    // Open System Monitor + Terminal + File Explorer on initial boot for an immediate rich desktop experience
    {
        DesktopWindow mon{};
        mon.id = nextWindowId_++;
        mon.app = AppId::SysMonitor;
        mon.title = "System Monitor - Kernel & PMM";
        mon.icon = IconKind::SysMonitor;
        mon.bounds = Rect{745, 24, 510, 315};
        mon.savedBounds = mon.bounds;
        windows_.push_back(std::move(mon));

        DesktopWindow filesWin{};
        filesWin.id = nextWindowId_++;
        filesWin.app = AppId::Files;
        filesWin.title = "File Explorer - VFS & Ext2";
        filesWin.icon = IconKind::Files;
        filesWin.bounds = Rect{690, 352, 565, 305};
        filesWin.savedBounds = filesWin.bounds;
        windows_.push_back(std::move(filesWin));

        DesktopWindow term{};
        term.id = nextWindowId_++;
        term.app = AppId::Terminal;
        term.title = "Saynaa Terminal (/bin/shell)";
        term.icon = IconKind::Terminal;
        term.bounds = Rect{122, 34, 552, 430};
        term.savedBounds = term.bounds;
        windows_.push_back(std::move(term));
    }

    showToastUnlocked("Welcome to Saynaa OS Graphical Desktop! Click icons or Start menu.");
}

void DesktopEnvironment::rebuildWallpaperUnlocked() {
    const int w = static_cast<int>(canvas_.width());
    const int h = static_cast<int>(canvas_.height());
    Canvas bg(canvas_.width(), canvas_.height());

    switch (wallpaperIdx_ % 4) {
    case 0: // Riva Aurora (Deep Navy + Cyan/Indigo Aurora + Geometric Horizon)
        bg.fillGradientV(Rect{0, 0, w, h}, Canvas::rgba(9, 16, 32), Canvas::rgba(19, 38, 66));
        for (int x = 0; x < w; ++x) {
            const double nx = static_cast<double>(x) / static_cast<double>(w);
            const int wave1 = static_cast<int>(160.0 + 55.0 * std::sin(nx * 6.28318 * 1.4));
            const int wave2 = static_cast<int>(240.0 + 45.0 * std::cos(nx * 6.28318 * 2.1 + 0.8));
            bg.fillRectAlpha(Rect{x, wave1, 1, 95}, Canvas::rgba(6, 182, 212, 26));
            bg.fillRectAlpha(Rect{x, wave2, 1, 85}, Canvas::rgba(99, 102, 241, 24));

            // Distant stylized mountain silhouette
            const int mtnY = h - kTaskbarHeight - static_cast<int>(
                75.0 + 42.0 * std::sin(nx * 5.2 + 0.4) + 22.0 * std::cos(nx * 11.5));
            bg.fillRectAlpha(Rect{x, mtnY, 1, h - mtnY}, Canvas::rgba(8, 13, 24, 185));
        }
        break;

    case 1: // Cyber Sunset (Indigo -> Violet -> Warm Dusk)
        bg.fillGradientV(Rect{0, 0, w, h}, Canvas::rgba(22, 12, 46), Canvas::rgba(88, 28, 86));
        for (int y = h / 2; y < h; y += 22) {
            bg.fillRectAlpha(Rect{0, y, w, 1}, Canvas::rgba(244, 114, 182, 38));
        }
        for (int x = 0; x < w; x += 48) {
            bg.drawLine(w / 2, h / 2 - 20, x, h - kTaskbarHeight, Canvas::rgba(232, 121, 249, 34));
        }
        break;

    case 2: // Emerald Matrix Studio
        bg.fillGradientV(Rect{0, 0, w, h}, Canvas::rgba(6, 20, 16), Canvas::rgba(12, 42, 32));
        for (int x = 0; x < w; x += 40) {
            bg.fillRectAlpha(Rect{x, 0, 1, h}, Canvas::rgba(16, 185, 129, 18));
        }
        for (int y = 0; y < h; y += 40) {
            bg.fillRectAlpha(Rect{0, y, w, 1}, Canvas::rgba(16, 185, 129, 18));
        }
        break;

    default: // Classic Midnight Slate
        bg.fillGradientV(Rect{0, 0, w, h}, Canvas::rgba(15, 23, 42), Canvas::rgba(9, 13, 22));
        break;
    }

    // Subtle watermark badge in bottom-left desktop corner above taskbar
    bg.drawText(
        130,
        h - kTaskbarHeight - 20,
        "Saynaa OS v0.2.0 Desktop Edition",
        Canvas::rgba(226, 232, 240, 95),
        1);

    wallpaperCache_ = bg.pixels();
    dirty_ = true;
}

void DesktopEnvironment::showToastUnlocked(std::string message) {
    toastText_ = std::move(message);
    toastTicksRemaining_ = 95; // ~3.2 seconds at 30 Hz
    dirty_ = true;
}

void DesktopEnvironment::focusWindowIndexUnlocked(std::size_t idx) {
    if (idx >= windows_.size()) {
        return;
    }
    windows_[idx].minimized = false;
    if (idx + 1 < windows_.size()) {
        DesktopWindow target = std::move(windows_[idx]);
        windows_.erase(windows_.begin() + static_cast<std::ptrdiff_t>(idx));
        windows_.push_back(std::move(target));
    }
    dirty_ = true;
}

DesktopWindow* DesktopEnvironment::activeWindowUnlocked() noexcept {
    for (auto it = windows_.rbegin(); it != windows_.rend(); ++it) {
        if (!it->minimized) {
            return &(*it);
        }
    }
    return nullptr;
}

void DesktopEnvironment::openApp(AppId app) {
    std::lock_guard<std::mutex> lock(mutex_);
    // If already open, unminimize & bring to front
    for (std::size_t i = 0; i < windows_.size(); ++i) {
        if (windows_[i].app == app) {
            focusWindowIndexUnlocked(i);
            startMenuOpen_ = false;
            contextMenuOpen_ = false;
            return;
        }
    }

    DesktopWindow win{};
    win.id = nextWindowId_++;
    win.app = app;
    win.icon = static_cast<IconKind>(app);

    const int cascade = static_cast<int>((windows_.size() % 5) * 26);
    switch (app) {
    case AppId::Terminal:
        win.title = "Saynaa Terminal (/bin/shell)";
        win.bounds = Rect{130 + cascade, 48 + cascade, 560, 430};
        break;
    case AppId::Files:
        win.title = "File Explorer - VFS & Ext2";
        win.bounds = Rect{180 + cascade, 70 + cascade, 600, 390};
        refreshFileExplorerUnlocked();
        break;
    case AppId::SysMonitor:
        win.title = "System Monitor - Kernel & PMM";
        win.bounds = Rect{240 + cascade, 60 + cascade, 520, 330};
        break;
    case AppId::Notepad:
        win.title = "Notepad & Script Studio";
        win.bounds = Rect{210 + cascade, 68 + cascade, 540, 390};
        break;
    case AppId::Calculator:
        win.title = "Saynaa Calculator";
        win.bounds = Rect{420 + cascade, 95 + cascade, 340, 395};
        break;
    case AppId::PixelArt:
        win.title = "VGA Pixel Art Studio";
        win.bounds = Rect{230 + cascade, 64 + cascade, 560, 410};
        break;
    case AppId::Settings:
        win.title = "Desktop Settings & Control Panel";
        win.bounds = Rect{260 + cascade, 78 + cascade, 540, 395};
        break;
    }
    win.savedBounds = win.bounds;
    windows_.push_back(std::move(win));
    startMenuOpen_ = false;
    contextMenuOpen_ = false;
    dirty_ = true;
}

bool DesktopEnvironment::isClassicConsoleMode() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return classicConsoleMode_;
}

void DesktopEnvironment::setClassicConsoleMode(bool classic) {
    std::lock_guard<std::mutex> lock(mutex_);
    classicConsoleMode_ = classic;
    dirty_ = true;
}

void DesktopEnvironment::toggleClassicConsoleMode() {
    std::lock_guard<std::mutex> lock(mutex_);
    classicConsoleMode_ = !classicConsoleMode_;
    if (!classicConsoleMode_) {
        showToastUnlocked("Switched to Graphical Desktop Mode (Press F2 anytime)");
    } else {
        // Trigger a fresh prompt redraw in classic VBE framebuffer
        kernel_.framebuffer().clear();
        kernel_.kprintf("Saynaa OS Classic VBE Console Mode (Press F2 for Graphical Desktop)\n");
        kernel_.keyboard().pushChar('\n');
    }
    dirty_ = true;
}

CursorShape DesktopEnvironment::desiredCursor() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return classicConsoleMode_ ? CursorShape::IBeam : cursorShape_;
}

std::size_t DesktopEnvironment::openWindowCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return windows_.size();
}

void DesktopEnvironment::setWallpaper(int index) {
    std::lock_guard<std::mutex> lock(mutex_);
    wallpaperIdx_ = std::abs(index) % 4;
    rebuildWallpaperUnlocked();
}

void DesktopEnvironment::setAccentIndex(int index) {
    std::lock_guard<std::mutex> lock(mutex_);
    accentIdx_ = std::abs(index) % static_cast<int>(kAccentPalette.size());
    accentColor_ = kAccentPalette[static_cast<std::size_t>(accentIdx_)];
    dirty_ = true;
}

void DesktopEnvironment::tick() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (classicConsoleMode_) {
        return;
    }
    ++tickCount_;
    if (tickCount_ % 15 == 0) {
        caretVisible_ = !caretVisible_;
        dirty_ = true;
    }
    if (tickCount_ % 20 == 0) {
        // Sample activity metric from scheduler & PMM frames
        const auto mem = kernel_.pmm().stats();
        const int baseLoad = 12 + static_cast<int>((windows_.size() * 7) % 35);
        const int wave = static_cast<int>((tickCount_ / 20 * 13 + mem.usedFrames) % 24);
        activityGraph_[graphHead_] = std::clamp(baseLoad + wave, 8, 92);
        graphHead_ = (graphHead_ + 1) % activityGraph_.size();
        dirty_ = true;
    }
    if (toastTicksRemaining_ > 0) {
        --toastTicksRemaining_;
        if (toastTicksRemaining_ == 0) {
            toastText_.clear();
            dirty_ = true;
        }
    }
}

// -------------------- Mouse & Keyboard Handling --------------------

void DesktopEnvironment::onMouseMove(int x, int y) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (classicConsoleMode_) {
        return;
    }
    const int w = static_cast<int>(canvas_.width());
    const int h = static_cast<int>(canvas_.height());
    mouseX_ = std::clamp(x, 0, w - 1);
    mouseY_ = std::clamp(y, 0, h - 1);

    if (dragWindowId_ != 0) {
        for (auto& win : windows_) {
            if (win.id == dragWindowId_ && !win.maximized) {
                win.bounds.x = std::clamp(mouseX_ - dragOffsetX_, -win.bounds.w + 80, w - 80);
                win.bounds.y = std::clamp(mouseY_ - dragOffsetY_, 0, h - kTaskbarHeight - kTitlebarHeight);
                dirty_ = true;
                break;
            }
        }
        cursorShape_ = CursorShape::Hand;
        return;
    }

    if (resizeWindowId_ != 0) {
        for (auto& win : windows_) {
            if (win.id == resizeWindowId_ && !win.maximized) {
                const int newW = std::max(kMinWindowW, resizeStartBounds_.w + (mouseX_ - resizeStartMouseX_));
                const int newH = std::max(kMinWindowH, resizeStartBounds_.h + (mouseY_ - resizeStartMouseY_));
                win.bounds.w = std::min(newW, w - win.bounds.x);
                win.bounds.h = std::min(newH, h - kTaskbarHeight - win.bounds.y);
                dirty_ = true;
                break;
            }
        }
        cursorShape_ = CursorShape::ResizeNWSE;
        return;
    }

    if (artPainting_ || artErasing_) {
        if (auto* top = activeWindowUnlocked(); top && top->app == AppId::PixelArt) {
            const Rect content{top->bounds.x + 1, top->bounds.y + kTitlebarHeight,
                               top->bounds.w - 2, top->bounds.h - kTitlebarHeight - 1};
            clickOrDragPixelArtUnlocked(content, mouseX_, mouseY_, artErasing_);
        }
        return;
    }

    // Update hover cursor hint & hover highlights
    CursorShape nextShape = CursorShape::Arrow;
    for (auto it = windows_.rbegin(); it != windows_.rend(); ++it) {
        if (it->minimized) {
            continue;
        }
        if (it->bounds.contains(mouseX_, mouseY_)) {
            const Rect resizeGrip{it->bounds.x + it->bounds.w - 16, it->bounds.y + it->bounds.h - 16, 16, 16};
            if (!it->maximized && resizeGrip.contains(mouseX_, mouseY_)) {
                nextShape = CursorShape::ResizeNWSE;
            } else if (mouseY_ < it->bounds.y + kTitlebarHeight) {
                nextShape = CursorShape::Hand;
            } else if (it->app == AppId::Terminal || it->app == AppId::Notepad) {
                nextShape = CursorShape::IBeam;
            }
            break;
        }
    }
    if (nextShape == CursorShape::Arrow) {
        for (const auto& icon : desktopIcons_) {
            if (icon.bounds.contains(mouseX_, mouseY_)) {
                nextShape = CursorShape::Hand;
                break;
            }
        }
    }
    cursorShape_ = nextShape;
    dirty_ = true;
}

void DesktopEnvironment::onMouseDown(int x, int y, bool rightButton) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (classicConsoleMode_) {
        return;
    }
    const int w = static_cast<int>(canvas_.width());
    const int h = static_cast<int>(canvas_.height());
    mouseX_ = std::clamp(x, 0, w - 1);
    mouseY_ = std::clamp(y, 0, h - 1);
    dirty_ = true;

    if (rightButton) {
        rightDown_ = true;
        startMenuOpen_ = false;
        // Check if right-clicking inside PixelArt canvas to erase pixel
        if (auto* top = activeWindowUnlocked();
            top && top->app == AppId::PixelArt && top->bounds.contains(mouseX_, mouseY_)) {
            const Rect content{top->bounds.x + 1, top->bounds.y + kTitlebarHeight,
                               top->bounds.w - 2, top->bounds.h - kTitlebarHeight - 1};
            artErasing_ = true;
            clickOrDragPixelArtUnlocked(content, mouseX_, mouseY_, true);
            return;
        }
        // Otherwise open Desktop Context Menu
        contextMenuOpen_ = true;
        contextMenuX_ = std::min(mouseX_, w - 220);
        contextMenuY_ = std::min(mouseY_, h - kTaskbarHeight - 196);
        return;
    }

    leftDown_ = true;

    // 1. Handle open Context Menu click
    if (contextMenuOpen_) {
        const Rect menuRect{contextMenuX_, contextMenuY_, 212, 190};
        contextMenuOpen_ = false;
        if (menuRect.contains(mouseX_, mouseY_)) {
            const int itemIdx = (mouseY_ - (menuRect.y + 6)) / 30;
            switch (itemIdx) {
            case 0: mutex_.unlock(); openApp(AppId::Terminal); mutex_.lock(); return;
            case 1: mutex_.unlock(); openApp(AppId::Files); mutex_.lock(); return;
            case 2: mutex_.unlock(); openApp(AppId::Notepad); mutex_.lock(); return;
            case 3:
                wallpaperIdx_ = (wallpaperIdx_ + 1) % 4;
                rebuildWallpaperUnlocked();
                showToastUnlocked("Switched Desktop Wallpaper");
                return;
            case 4:
                accentIdx_ = (accentIdx_ + 1) % static_cast<int>(kAccentPalette.size());
                accentColor_ = kAccentPalette[static_cast<std::size_t>(accentIdx_)];
                showToastUnlocked("Updated Accent Theme Color");
                return;
            case 5:
                renderDesktopUnlocked();
                kernel_.framebuffer().presentExternalFrame(canvas_.pixels());
                if (kernel_.framebuffer().saveBmp("saynaa-desktop.bmp")) {
                    showToastUnlocked("Saved 'saynaa-desktop.bmp'");
                }
                return;
            default:
                break;
            }
        }
    }

    // 2. Handle Start Menu click if open
    const Rect startBtn{8, h - kTaskbarHeight + 6, 112, kTaskbarHeight - 12};
    if (startMenuOpen_) {
        const Rect smRect{10, h - kTaskbarHeight - 386, 290, 378};
        if (smRect.contains(mouseX_, mouseY_)) {
            // App items 0..6
            const int relY = mouseY_ - (smRect.y + 44);
            if (relY >= 0 && relY < 7 * 38) {
                const int appIdx = relY / 38;
                startMenuOpen_ = false;
                const auto targetApp = static_cast<AppId>(appIdx);
                mutex_.unlock();
                openApp(targetApp);
                mutex_.lock();
                return;
            }
            // Bottom quick action buttons inside Start Menu
            const Rect consoleBtn{smRect.x + 12, smRect.y + 324, 128, 36};
            const Rect powerBtn{smRect.x + 150, smRect.y + 324, 128, 36};
            if (consoleBtn.contains(mouseX_, mouseY_)) {
                startMenuOpen_ = false;
                classicConsoleMode_ = true;
                kernel_.framebuffer().clear();
                kernel_.kprintf("Switched to Classic VBE Console (Press F2 for Desktop GUI)\n");
                kernel_.keyboard().pushChar('\n');
                return;
            }
            if (powerBtn.contains(mouseX_, mouseY_)) {
                startMenuOpen_ = false;
                kernel_.requestShutdown();
                return;
            }
            return;
        }
        if (!startBtn.contains(mouseX_, mouseY_)) {
            startMenuOpen_ = false;
        }
    }

    // 3. Handle Taskbar clicks
    if (mouseY_ >= h - kTaskbarHeight) {
        if (startBtn.contains(mouseX_, mouseY_)) {
            startMenuOpen_ = !startMenuOpen_;
            return;
        }
        // Tray CLI/GUI switch button
        const Rect modeBtn{w - 196, h - kTaskbarHeight + 8, 92, kTaskbarHeight - 16};
        if (modeBtn.contains(mouseX_, mouseY_)) {
            classicConsoleMode_ = true;
            kernel_.framebuffer().clear();
            kernel_.kprintf("Switched to Classic VBE Console (Press F2 for Desktop GUI)\n");
            kernel_.keyboard().pushChar('\n');
            return;
        }

        // Window taskbar pills
        int pillX = 130;
        for (std::size_t i = 0; i < windows_.size(); ++i) {
            const Rect pill{pillX, h - kTaskbarHeight + 6, 132, kTaskbarHeight - 12};
            if (pill.contains(mouseX_, mouseY_)) {
                const bool isTopActive = (!windows_[i].minimized && i + 1 == windows_.size());
                if (isTopActive) {
                    windows_[i].minimized = true;
                } else {
                    focusWindowIndexUnlocked(i);
                }
                return;
            }
            pillX += 138;
            if (pillX + 132 > w - 210) {
                break;
            }
        }
        return;
    }

    // 4. Hit-test Windows from front (back of vector) to bottom
    for (std::size_t rev = windows_.size(); rev > 0; --rev) {
        const std::size_t idx = rev - 1;
        if (windows_[idx].minimized) {
            continue;
        }
        if (!windows_[idx].bounds.contains(mouseX_, mouseY_)) {
            continue;
        }

        focusWindowIndexUnlocked(idx);
        auto& win = windows_.back();

        // Titlebar buttons: Minimize, Maximize/Restore, Close
        const Rect closeRect{win.bounds.x + win.bounds.w - 32, win.bounds.y + 5, 24, 22};
        const Rect maxRect{win.bounds.x + win.bounds.w - 60, win.bounds.y + 5, 24, 22};
        const Rect minRect{win.bounds.x + win.bounds.w - 88, win.bounds.y + 5, 24, 22};

        if (closeRect.contains(mouseX_, mouseY_)) {
            windows_.pop_back();
            return;
        }
        if (maxRect.contains(mouseX_, mouseY_)) {
            if (!win.maximized) {
                win.savedBounds = win.bounds;
                win.bounds = Rect{0, 0, w, h - kTaskbarHeight};
                win.maximized = true;
            } else {
                win.bounds = win.savedBounds;
                win.maximized = false;
            }
            return;
        }
        if (minRect.contains(mouseX_, mouseY_)) {
            win.minimized = true;
            return;
        }

        // Resize corner grip (bottom-right 16x16)
        const Rect resizeGrip{win.bounds.x + win.bounds.w - 16, win.bounds.y + win.bounds.h - 16, 16, 16};
        if (!win.maximized && resizeGrip.contains(mouseX_, mouseY_)) {
            resizeWindowId_ = win.id;
            resizeStartBounds_ = win.bounds;
            resizeStartMouseX_ = mouseX_;
            resizeStartMouseY_ = mouseY_;
            return;
        }

        // Titlebar drag
        if (mouseY_ < win.bounds.y + kTitlebarHeight) {
            if (!win.maximized) {
                dragWindowId_ = win.id;
                dragOffsetX_ = mouseX_ - win.bounds.x;
                dragOffsetY_ = mouseY_ - win.bounds.y;
            }
            return;
        }

        // Dispatch click into window client area
        const Rect content{
            win.bounds.x + 1,
            win.bounds.y + kTitlebarHeight,
            win.bounds.w - 2,
            win.bounds.h - kTitlebarHeight - 1};

        switch (win.app) {
        case AppId::Terminal:   clickTerminalAppUnlocked(content, mouseX_, mouseY_); break;
        case AppId::Files:      clickFilesAppUnlocked(content, mouseX_, mouseY_); break;
        case AppId::SysMonitor: clickSysMonitorAppUnlocked(content, mouseX_, mouseY_); break;
        case AppId::Notepad:    clickNotepadAppUnlocked(content, mouseX_, mouseY_); break;
        case AppId::Calculator: clickCalculatorAppUnlocked(content, mouseX_, mouseY_); break;
        case AppId::PixelArt:
            artPainting_ = true;
            clickOrDragPixelArtUnlocked(content, mouseX_, mouseY_, false);
            break;
        case AppId::Settings:   clickSettingsAppUnlocked(content, mouseX_, mouseY_); break;
        }
        return;
    }

    // 5. Hit-test Desktop Icons
    for (const auto& icon : desktopIcons_) {
        if (icon.bounds.contains(mouseX_, mouseY_)) {
            const AppId targetApp = icon.app;
            mutex_.unlock();
            openApp(targetApp);
            mutex_.lock();
            return;
        }
    }
}

void DesktopEnvironment::onMouseUp(int /*x*/, int /*y*/, bool rightButton) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (rightButton) {
        rightDown_ = false;
        artErasing_ = false;
    } else {
        leftDown_ = false;
        dragWindowId_ = 0;
        resizeWindowId_ = 0;
        artPainting_ = false;
    }
    dirty_ = true;
}

void DesktopEnvironment::onKeyChar(char ch) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (classicConsoleMode_) {
        kernel_.keyboard().pushChar(static_cast<unsigned char>(ch));
        return;
    }

    auto* active = activeWindowUnlocked();
    if (!active) {
        return;
    }
    dirty_ = true;

    if (active->app == AppId::Terminal) {
        if (ch == '\n' || ch == '\r') {
            std::string cmd = termInput_;
            termInput_.clear();
            if (!cmd.empty() && (termHistory_.empty() || termHistory_.back() != cmd)) {
                termHistory_.push_back(cmd);
            }
            termHistPos_ = termHistory_.size();
            execInGuiTerminalUnlocked(cmd);
        } else if (ch == '\b' || ch == 127) {
            if (!termInput_.empty()) {
                termInput_.pop_back();
            }
        } else if (ch == '\t') {
            for (const auto& [progName, _] : kernel_.programs().listPrograms()) {
                if (!termInput_.empty() && progName.rfind(termInput_, 0) == 0) {
                    termInput_ = progName + " ";
                    break;
                }
            }
        } else if (static_cast<unsigned char>(ch) >= 32u && termInput_.size() < 160) {
            termInput_.push_back(ch);
        }
    } else if (active->app == AppId::Notepad) {
        if (ch == '\r') {
            notepadText_.push_back('\n');
        } else if (ch == '\n') {
            notepadText_.push_back('\n');
        } else if (ch == '\b' || ch == 127) {
            if (!notepadText_.empty()) {
                notepadText_.pop_back();
            }
        } else if (static_cast<unsigned char>(ch) >= 32u && notepadText_.size() < 4000) {
            notepadText_.push_back(ch);
        }
    } else if (active->app == AppId::Calculator) {
        if ((ch >= '0' && ch <= '9') || ch == '.') {
            const char s[2] = {ch, '\0'};
            pressCalcButtonUnlocked(s);
        } else if (ch == '+' || ch == '-' || ch == '*' || ch == '/' || ch == '%') {
            const char s[2] = {ch, '\0'};
            pressCalcButtonUnlocked(s);
        } else if (ch == '\n' || ch == '\r' || ch == '=') {
            pressCalcButtonUnlocked("=");
        } else if (ch == '\b') {
            pressCalcButtonUnlocked("Back");
        } else if (ch == 'c' || ch == 'C') {
            pressCalcButtonUnlocked("C");
        }
    }
}

void DesktopEnvironment::onSpecialKey(int keyCode) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (classicConsoleMode_) {
        kernel_.keyboard().pushChar(keyCode);
        return;
    }
    auto* active = activeWindowUnlocked();
    if (!active) {
        return;
    }
    if (active->app == AppId::Terminal) {
        if (keyCode == hal::kKeyArrowUp && !termHistory_.empty() && termHistPos_ > 0) {
            --termHistPos_;
            termInput_ = termHistory_[termHistPos_];
            dirty_ = true;
        } else if (keyCode == hal::kKeyArrowDown && termHistPos_ < termHistory_.size()) {
            ++termHistPos_;
            termInput_ = (termHistPos_ < termHistory_.size()) ? termHistory_[termHistPos_] : "";
            dirty_ = true;
        }
    } else if (active->app == AppId::Files) {
        if (keyCode == hal::kKeyArrowUp && filesSelectedIdx_ > 0) {
            --filesSelectedIdx_;
            dirty_ = true;
        } else if (keyCode == hal::kKeyArrowDown &&
                   filesSelectedIdx_ + 1 < static_cast<int>(filesEntries_.size())) {
            ++filesSelectedIdx_;
            dirty_ = true;
        }
    }
}

// -------------------- Per-App Logic & Rendering --------------------

void DesktopEnvironment::execInGuiTerminalUnlocked(std::string_view cmdLine) {
    std::string cwd;
    kernel_.syscalls().sysGetCwd(cwd);
    termLines_.push_back("[" + std::to_string(termLastStatus_) + "] user@saynaa:" + cwd + "$ " + std::string(cmdLine));

    if (cmdLine.empty()) {
        return;
    }

    std::string captured;
    bool cleared = false;
    kernel_.framebuffer().setEchoCallback([&captured, &cleared](char c) {
        if (c == '\f') {
            cleared = true;
            captured.clear();
        } else if (c != '\r') {
            captured.push_back(c);
        }
    });

    bool shouldExit = false;
    termLastStatus_ = userspace::executeShellLine(kernel_.syscalls(), cmdLine, shouldExit);
    kernel_.framebuffer().setEchoCallback(nullptr);

    if (cleared) {
        termLines_.clear();
    }

    if (!captured.empty()) {
        auto outLines = splitLines(captured);
        if (!outLines.empty() && outLines.back().empty()) {
            outLines.pop_back();
        }
        for (auto& ln : outLines) {
            termLines_.push_back(std::move(ln));
        }
    }

    while (termLines_.size() > 160) {
        termLines_.erase(termLines_.begin());
    }

    refreshFileExplorerUnlocked();

    if (shouldExit) {
        kernel_.requestShutdown();
    }
}

void DesktopEnvironment::renderTerminalAppUnlocked(const DesktopWindow& /*win*/, Rect content, bool isActive) {
    canvas_.fillRect(content, Canvas::rgba(10, 14, 22));

    // Quick-action command chips bar
    const Rect bar{content.x, content.y, content.w, 30};
    canvas_.fillRect(bar, Canvas::rgba(19, 26, 39));
    canvas_.fillRect(Rect{bar.x, bar.y + bar.h - 1, bar.w, 1}, Canvas::rgba(51, 65, 85));

    const std::array<const char*, 6> chips = {"help", "sysinfo", "ls -l /", "tree /", "ps", "clear"};
    int cx = content.x + 8;
    for (const char* chip : chips) {
        const int bw = static_cast<int>(std::strlen(chip)) * 8 + 18;
        if (cx + bw > content.x + content.w - 6) {
            break;
        }
        const Rect br{cx, content.y + 4, bw, 22};
        drawButton(canvas_, br, chip, br.contains(mouseX_, mouseY_), false, accentColor_);
        cx += bw + 6;
    }

    // Terminal text viewport
    const int textTop = content.y + 36;
    const int lineH = 14;
    const int maxVisibleLines = std::max(1, (content.h - 42) / lineH - 1);
    const std::size_t startIdx = (termLines_.size() > static_cast<std::size_t>(maxVisibleLines))
                                     ? (termLines_.size() - static_cast<std::size_t>(maxVisibleLines))
                                     : 0u;
    const std::size_t maxCols = static_cast<std::size_t>(std::max(10, (content.w - 16) / 8));

    int ty = textTop;
    for (std::size_t i = startIdx; i < termLines_.size(); ++i) {
        const std::string& ln = termLines_[i];
        const bool isPromptLine = !ln.empty() && ln.front() == '[';
        const std::uint32_t col = isPromptLine ? accentColor_ : 0xFFE2E8F0u;
        canvas_.drawText(content.x + 8, ty, truncateText(ln, maxCols), col, 1);
        ty += lineH;
    }

    // Active input prompt row
    std::string cwd;
    kernel_.syscalls().sysGetCwd(cwd);
    std::string prompt = "[" + std::to_string(termLastStatus_) + "] user@saynaa:" + cwd + "$ " + termInput_;
    if (prompt.size() > maxCols - 1) {
        prompt = prompt.substr(prompt.size() - (maxCols - 1));
    }
    canvas_.drawText(content.x + 8, ty, prompt, 0xFF4ADE80u, 1);

    if (isActive && caretVisible_) {
        const int curX = content.x + 8 + static_cast<int>(prompt.size()) * 8;
        canvas_.fillRect(Rect{curX, ty, 8, 10}, accentColor_);
    }
}

void DesktopEnvironment::clickTerminalAppUnlocked(Rect content, int mx, int my) {
    const std::array<const char*, 6> chips = {"help", "sysinfo", "ls -l /", "tree /", "ps", "clear"};
    int cx = content.x + 8;
    for (const char* chip : chips) {
        const int bw = static_cast<int>(std::strlen(chip)) * 8 + 18;
        if (cx + bw > content.x + content.w - 6) {
            break;
        }
        const Rect br{cx, content.y + 4, bw, 22};
        if (br.contains(mx, my)) {
            execInGuiTerminalUnlocked(chip);
            return;
        }
        cx += bw + 6;
    }
}

void DesktopEnvironment::refreshFileExplorerUnlocked() {
    filesEntries_.clear();
    for (std::uint32_t i = 0;; ++i) {
        fs::Dirent d{};
        if (!kernel_.vfs().readdir(filesCwd_, i, d)) {
            break;
        }
        std::string full;
        if (!fs::makeAbsPath(filesCwd_, d.name, full)) {
            continue;
        }
        fs::Stat st{};
        const bool ok = kernel_.vfs().stat(full, st);
        FileEntryItem item{};
        item.name = d.name;
        item.isDir = ok ? ((st.flags & kNodeDir) != 0) : ((d.flags & kNodeDir) != 0);
        item.isDev = ok ? ((st.flags & kNodeDev) != 0) : ((d.flags & kNodeDev) != 0);
        item.size = ok ? st.size : d.size;
        item.inode = d.inode;
        filesEntries_.push_back(std::move(item));
    }

    // Sort directories first, then alphabetical
    std::sort(filesEntries_.begin(), filesEntries_.end(), [](const FileEntryItem& a, const FileEntryItem& b) {
        if (a.isDir != b.isDir) {
            return a.isDir > b.isDir;
        }
        return a.name < b.name;
    });

    if (filesSelectedIdx_ >= static_cast<int>(filesEntries_.size())) {
        filesSelectedIdx_ = std::max(0, static_cast<int>(filesEntries_.size()) - 1);
    }

    // Update preview pane for currently selected entry
    filesPreviewLines_.clear();
    if (!filesEntries_.empty() && filesSelectedIdx_ >= 0 &&
        filesSelectedIdx_ < static_cast<int>(filesEntries_.size())) {
        const auto& sel = filesEntries_[static_cast<std::size_t>(filesSelectedIdx_)];
        std::string full;
        if (fs::makeAbsPath(filesCwd_, sel.name, full)) {
            filesPreviewTitle_ = full;
            if (sel.isDir) {
                filesPreviewLines_.push_back("[Directory]");
                filesPreviewLines_.push_back("Inode: " + std::to_string(sel.inode));
                filesPreviewLines_.push_back("Click entry in list to open folder.");
            } else {
                std::uint8_t buf[384]{};
                const SSize n = kernel_.vfs().pread(full, 0, sizeof(buf), buf);
                if (n <= 0) {
                    filesPreviewLines_.push_back("(Empty or stream device)");
                } else if (n >= 4 && buf[0] == 0x7Fu && buf[1] == 'E' && buf[2] == 'L' && buf[3] == 'F') {
                    filesPreviewLines_.push_back("[32-bit x86 ELF Binary]");
                    for (SSize r = 0; r < std::min<SSize>(n, 96); r += 8) {
                        std::ostringstream oss;
                        oss << std::hex << std::uppercase << std::setfill('0');
                        for (SSize k = 0; k < 8 && r + k < n; ++k) {
                            oss << std::setw(2) << static_cast<unsigned>(buf[r + k]) << ' ';
                        }
                        filesPreviewLines_.push_back(oss.str());
                    }
                } else {
                    std::string txt(reinterpret_cast<const char*>(buf), static_cast<std::size_t>(n));
                    filesPreviewLines_ = splitLines(txt);
                }
            }
        }
    } else {
        filesPreviewTitle_ = filesCwd_;
        filesPreviewLines_.push_back("(Empty directory)");
    }
}

void DesktopEnvironment::renderFilesAppUnlocked(const DesktopWindow& /*win*/, Rect content) {
    canvas_.fillRect(content, Canvas::rgba(15, 23, 42));

    // Toolbar
    const Rect bar{content.x, content.y, content.w, 34};
    canvas_.fillRect(bar, Canvas::rgba(23, 33, 53));
    canvas_.fillRect(Rect{bar.x, bar.y + bar.h - 1, bar.w, 1}, Canvas::rgba(51, 65, 85));

    const std::array<std::pair<const char*, int>, 6> btns = {{
        {"Up", 42},
        {"/home", 56},
        {"+File", 56},
        {"+Dir", 50},
        {"Delete", 62},
        {"Edit", 50}
    }};

    int bx = content.x + 8;
    for (const auto& [label, bw] : btns) {
        const Rect br{bx, content.y + 6, bw, 22};
        drawButton(canvas_, br, label, br.contains(mouseX_, mouseY_), false, accentColor_);
        bx += bw + 6;
    }

    // Current path pill
    const std::string pathTxt = "Path: " + filesCwd_;
    if (bx + 80 < content.x + content.w) {
        canvas_.drawText(
            bx + 6,
            content.y + 13,
            truncateText(pathTxt, static_cast<std::size_t>((content.x + content.w - bx - 14) / 8)),
            accentColor_,
            1);
    }

    const int bodyY = content.y + 35;
    const int bodyH = content.h - 35;
    const int listW = (content.w * 52) / 100;

    // Left list pane
    const Rect listRect{content.x, bodyY, listW, bodyH};
    canvas_.fillRect(listRect, Canvas::rgba(13, 19, 33));
    canvas_.fillRect(Rect{listRect.x + listRect.w - 1, listRect.y, 1, listRect.h}, Canvas::rgba(51, 65, 85));

    const int rowH = 24;
    const int maxRows = std::max(1, bodyH / rowH);
    for (int i = 0; i < static_cast<int>(filesEntries_.size()) && i < maxRows; ++i) {
        const auto& e = filesEntries_[static_cast<std::size_t>(i)];
        const Rect row{listRect.x + 4, bodyY + 4 + i * rowH, listW - 10, rowH - 2};
        const bool selected = (i == filesSelectedIdx_);
        const bool hovered = row.contains(mouseX_, mouseY_);
        if (selected) {
            canvas_.fillRoundedRect(row, 4, Canvas::rgba(6, 182, 212, 65));
            canvas_.drawRoundedBorder(row, 4, accentColor_);
        } else if (hovered) {
            canvas_.fillRoundedRect(row, 4, Canvas::rgba(51, 65, 85, 120));
        }

        // Mini folder or file badge
        if (e.isDir) {
            canvas_.fillRoundedRect(Rect{row.x + 6, row.y + 5, 14, 11}, 2, 0xFFFBBF24u);
        } else {
            canvas_.fillRoundedRect(Rect{row.x + 7, row.y + 4, 11, 13}, 2, e.isDev ? 0xFF34D399u : 0xFF93C5FDu);
        }

        const std::string label = e.name + (e.isDir ? "/" : "");
        canvas_.drawText(
            row.x + 26,
            row.y + 7,
            truncateText(label, static_cast<std::size_t>(std::max(6, (row.w - 86) / 8))),
            e.isDir ? 0xFFFDE68Au : 0xFFF1F5F9u,
            1);

        if (!e.isDir) {
            const std::string szStr = std::to_string(e.size) + "B";
            canvas_.drawText(row.x + row.w - static_cast<int>(szStr.size()) * 8 - 6, row.y + 7, szStr, 0xFF94A3B8u, 1);
        }
    }

    // Right preview pane
    const Rect prevRect{content.x + listW + 8, bodyY + 6, content.w - listW - 14, bodyH - 12};
    canvas_.drawText(
        prevRect.x,
        prevRect.y,
        truncateText(filesPreviewTitle_, static_cast<std::size_t>(std::max(8, prevRect.w / 8))),
        accentColor_,
        1);
    canvas_.fillRect(Rect{prevRect.x, prevRect.y + 13, prevRect.w, 1}, Canvas::rgba(51, 65, 85));

    const std::size_t prevCols = static_cast<std::size_t>(std::max(8, prevRect.w / 8));
    int py = prevRect.y + 20;
    for (const auto& pl : filesPreviewLines_) {
        if (py + 12 > prevRect.y + prevRect.h) {
            break;
        }
        canvas_.drawText(prevRect.x, py, truncateText(pl, prevCols), 0xFFCBD5E1u, 1);
        py += 14;
    }
}

void DesktopEnvironment::clickFilesAppUnlocked(Rect content, int mx, int my) {
    const std::array<std::pair<const char*, int>, 6> btns = {{
        {"Up", 42},
        {"/home", 56},
        {"+File", 56},
        {"+Dir", 50},
        {"Delete", 62},
        {"Edit", 50}
    }};

    int bx = content.x + 8;
    for (std::size_t bi = 0; bi < btns.size(); ++bi) {
        const int bw = btns[bi].second;
        const Rect br{bx, content.y + 6, bw, 22};
        if (br.contains(mx, my)) {
            if (bi == 0) { // Up
                std::string parent, base;
                if (fs::splitParentAndName(filesCwd_, parent, base)) {
                    filesCwd_ = parent;
                } else {
                    filesCwd_ = "/";
                }
                filesSelectedIdx_ = 0;
                refreshFileExplorerUnlocked();
            } else if (bi == 1) { // /home/user
                filesCwd_ = "/home/user";
                filesSelectedIdx_ = 0;
                refreshFileExplorerUnlocked();
            } else if (bi == 2) { // +File
                if (filesCwd_.rfind("/home", 0) != 0 && filesCwd_.rfind("/tmp", 0) != 0) {
                    filesCwd_ = "/home/user";
                }
                const std::string fname = "file" + std::to_string(newFileCounter_++) + ".txt";
                std::string full;
                if (fs::makeAbsPath(filesCwd_, fname, full)) {
                    const std::string body = "Created inside Saynaa OS File Explorer!\nPath: " + full + "\n";
                    if (kernel_.vfs().writeFile(full, std::vector<std::uint8_t>(body.begin(), body.end()))) {
                        showToastUnlocked("Created " + full);
                    }
                }
                refreshFileExplorerUnlocked();
            } else if (bi == 3) { // +Dir
                if (filesCwd_.rfind("/home", 0) != 0 && filesCwd_.rfind("/tmp", 0) != 0) {
                    filesCwd_ = "/home/user";
                }
                const std::string dname = "folder" + std::to_string(newFileCounter_++);
                std::string full;
                if (fs::makeAbsPath(filesCwd_, dname, full) && kernel_.vfs().makeDir(full)) {
                    showToastUnlocked("Created folder " + full);
                }
                refreshFileExplorerUnlocked();
            } else if (bi == 4) { // Delete
                if (filesSelectedIdx_ >= 0 && filesSelectedIdx_ < static_cast<int>(filesEntries_.size())) {
                    std::string full;
                    if (fs::makeAbsPath(filesCwd_, filesEntries_[static_cast<std::size_t>(filesSelectedIdx_)].name, full)) {
                        if (kernel_.vfs().unlinkPath(full)) {
                            showToastUnlocked("Deleted " + full);
                        } else {
                            showToastUnlocked("Read-only ext2 item (only /home & /tmp are writable)");
                        }
                    }
                    refreshFileExplorerUnlocked();
                }
            } else if (bi == 5) { // Edit in Notepad
                if (filesSelectedIdx_ >= 0 && filesSelectedIdx_ < static_cast<int>(filesEntries_.size())) {
                    const auto& sel = filesEntries_[static_cast<std::size_t>(filesSelectedIdx_)];
                    if (!sel.isDir) {
                        std::string full;
                        if (fs::makeAbsPath(filesCwd_, sel.name, full)) {
                            std::uint8_t buf[2048]{};
                            const SSize n = kernel_.vfs().pread(full, 0, sizeof(buf), buf);
                            if (n >= 0) {
                                notepadPath_ = full;
                                notepadText_.assign(reinterpret_cast<const char*>(buf), static_cast<std::size_t>(n));
                                mutex_.unlock();
                                openApp(AppId::Notepad);
                                mutex_.lock();
                                return;
                            }
                        }
                    }
                }
            }
            return;
        }
        bx += bw + 6;
    }

    // List item click
    const int bodyY = content.y + 35;
    const int listW = (content.w * 52) / 100;
    const int rowH = 24;
    if (mx >= content.x && mx < content.x + listW && my >= bodyY + 4) {
        const int idx = (my - (bodyY + 4)) / rowH;
        if (idx >= 0 && idx < static_cast<int>(filesEntries_.size())) {
            const auto& item = filesEntries_[static_cast<std::size_t>(idx)];
            if (item.isDir && idx == filesSelectedIdx_) {
                // Second click on selected folder enters it; also enter immediately on single click for snappy UX!
            }
            if (item.isDir) {
                std::string nextDir;
                if (fs::makeAbsPath(filesCwd_, item.name, nextDir)) {
                    filesCwd_ = nextDir;
                    filesSelectedIdx_ = 0;
                    refreshFileExplorerUnlocked();
                }
            } else {
                filesSelectedIdx_ = idx;
                refreshFileExplorerUnlocked();
            }
        }
    }
}

void DesktopEnvironment::renderSysMonitorAppUnlocked(const DesktopWindow& /*win*/, Rect content) {
    canvas_.fillRect(content, Canvas::rgba(13, 19, 31));

    const auto mem = kernel_.pmm().stats();
    const auto& ext = kernel_.ext2Info();

    // Top telemetry graph box
    const Rect graphBox{content.x + 12, content.y + 10, content.w - 24, 92};
    canvas_.fillRoundedRect(graphBox, 6, Canvas::rgba(8, 13, 22));
    canvas_.drawRoundedBorder(graphBox, 6, Canvas::rgba(51, 65, 85));
    canvas_.drawText(graphBox.x + 10, graphBox.y + 8, "Kernel Scheduler & Syscall Activity", accentColor_, 1);

    const int gx0 = graphBox.x + 10;
    const int gyBottom = graphBox.y + graphBox.h - 10;
    const int gw = graphBox.w - 20;
    const int gh = graphBox.h - 32;

    int prevX = gx0;
    int prevY = gyBottom;
    for (std::size_t i = 0; i < activityGraph_.size(); ++i) {
        const int val = activityGraph_[(graphHead_ + i) % activityGraph_.size()];
        const int px = gx0 + static_cast<int>((i * static_cast<std::size_t>(gw)) / (activityGraph_.size() - 1));
        const int py = gyBottom - (val * gh) / 100;
        if (i > 0) {
            canvas_.drawLine(prevX, prevY, px, py, accentColor_);
        }
        prevX = px;
        prevY = py;
    }

    // Memory & Ext2 usage bars
    const int barY = graphBox.y + graphBox.h + 12;
    const int barW = (content.w - 36) / 2;

    const Rect ramCard{content.x + 12, barY, barW, 54};
    canvas_.fillRoundedRect(ramCard, 6, Canvas::rgba(20, 29, 47));
    std::ostringstream ramTitle;
    ramTitle << "PMM RAM: " << (mem.usedFrames * 4u) << " / " << (mem.totalBytes / 1024u) << " KiB";
    canvas_.drawText(ramCard.x + 8, ramCard.y + 8, ramTitle.str(), 0xFFE2E8F0u, 1);
    const Rect ramTrack{ramCard.x + 8, ramCard.y + 28, ramCard.w - 16, 14};
    canvas_.fillRoundedRect(ramTrack, 4, Canvas::rgba(10, 15, 26));
    const int ramFillW = static_cast<int>((static_cast<std::uint64_t>(ramTrack.w) * mem.usedFrames) /
                                          std::max<std::uint32_t>(1u, mem.totalFrames));
    canvas_.fillRoundedRect(Rect{ramTrack.x, ramTrack.y, std::max(6, ramFillW), ramTrack.h}, 4, 0xFF22C55Eu);

    const Rect fsCard{content.x + 24 + barW, barY, barW, 54};
    canvas_.fillRoundedRect(fsCard, 6, Canvas::rgba(20, 29, 47));
    std::ostringstream fsTitle;
    fsTitle << "Ext2 '" << ext.volumeName << "': " << ext.blocksCount << " blks";
    canvas_.drawText(fsCard.x + 8, fsCard.y + 8, fsTitle.str(), 0xFFE2E8F0u, 1);
    const Rect fsTrack{fsCard.x + 8, fsCard.y + 28, fsCard.w - 16, 14};
    canvas_.fillRoundedRect(fsTrack, 4, Canvas::rgba(10, 15, 26));
    canvas_.fillRoundedRect(Rect{fsTrack.x, fsTrack.y, std::max(8, fsTrack.w / 5), fsTrack.h}, 4, accentColor_);

    // Active Process list + Spawn Demo Task button
    const int tableY = barY + 66;
    canvas_.drawText(content.x + 14, tableY + 4, "PID   STATE   CWD           PROCESS", 0xFF94A3B8u, 1);

    const Rect spawnBtn{content.x + content.w - 146, tableY - 2, 134, 22};
    drawButton(canvas_, spawnBtn, "Run /bin/hello", spawnBtn.contains(mouseX_, mouseY_), false, accentColor_);

    int py = tableY + 24;
    for (const auto& p : kernel_.scheduler().snapshotProcesses()) {
        if (py + 14 > content.y + content.h - 4) {
            break;
        }
        std::ostringstream row;
        row << std::left << std::setw(6) << p.pid
            << std::setw(8) << (p.state == sys::ProcessState::Running ? "RUN" : "READY")
            << std::setw(14) << truncateText(p.cwd, 12)
            << p.name;
        canvas_.drawText(content.x + 14, py, row.str(), 0xFFF1F5F9u, 1);
        py += 16;
    }
}

void DesktopEnvironment::clickSysMonitorAppUnlocked(Rect content, int mx, int my) {
    const int barY = content.y + 10 + 92 + 12;
    const int tableY = barY + 66;
    const Rect spawnBtn{content.x + content.w - 146, tableY - 2, 134, 22};
    if (spawnBtn.contains(mx, my)) {
        execInGuiTerminalUnlocked("hello");
        showToastUnlocked("Executed /bin/hello via Syscall INT 0x30");
    }
}

void DesktopEnvironment::renderNotepadAppUnlocked(const DesktopWindow& /*win*/, Rect content, bool isActive) {
    canvas_.fillRect(content, Canvas::rgba(15, 20, 32));

    // Toolbar
    const Rect bar{content.x, content.y, content.w, 34};
    canvas_.fillRect(bar, Canvas::rgba(24, 33, 50));
    canvas_.fillRect(Rect{bar.x, bar.y + bar.h - 1, bar.w, 1}, Canvas::rgba(51, 65, 85));

    const std::array<std::pair<const char*, int>, 4> btns = {{
        {"Save VFS", 78},
        {"Load MOTD", 84},
        {"Run Script", 90},
        {"Clear", 56}
    }};

    int bx = content.x + 8;
    for (const auto& [label, bw] : btns) {
        const Rect br{bx, content.y + 6, bw, 22};
        drawButton(canvas_, br, label, br.contains(mouseX_, mouseY_), std::string_view(label) == "Run Script", accentColor_);
        bx += bw + 6;
    }

    if (bx + 60 < content.x + content.w) {
        canvas_.drawText(
            bx + 4,
            content.y + 13,
            truncateText(notepadPath_, static_cast<std::size_t>((content.x + content.w - bx - 10) / 8)),
            0xFF94A3B8u,
            1);
    }

    // Gutter + editor lines
    const int edY = content.y + 35;
    const int edH = content.h - 35;
    canvas_.fillRect(Rect{content.x, edY, 36, edH}, Canvas::rgba(19, 26, 40));

    const auto lines = splitLines(notepadText_);
    const int lineH = 16;
    const int maxRows = std::max(1, (edH - 10) / lineH);
    const std::size_t startRow = (lines.size() > static_cast<std::size_t>(maxRows))
                                     ? (lines.size() - static_cast<std::size_t>(maxRows))
                                     : 0u;
    const std::size_t maxCols = static_cast<std::size_t>(std::max(10, (content.w - 50) / 8));

    int ly = edY + 8;
    for (std::size_t i = startRow; i < lines.size(); ++i) {
        const std::string numStr = std::to_string(i + 1);
        canvas_.drawText(content.x + 8, ly, numStr, 0xFF64748Bu, 1);

        const std::string& ln = lines[i];
        const std::uint32_t fg = (!ln.empty() && ln.front() == '#') ? 0xFF38BDF8u : 0xFFF8FAFCu;
        canvas_.drawText(content.x + 44, ly, truncateText(ln, maxCols), fg, 1);

        if (isActive && caretVisible_ && i + 1 == lines.size()) {
            const int curX = content.x + 44 + static_cast<int>(std::min(ln.size(), maxCols)) * 8;
            canvas_.fillRect(Rect{curX, ly, 7, 11}, accentColor_);
        }
        ly += lineH;
    }
}

void DesktopEnvironment::clickNotepadAppUnlocked(Rect content, int mx, int my) {
    const std::array<std::pair<const char*, int>, 4> btns = {{
        {"Save VFS", 78},
        {"Load MOTD", 84},
        {"Run Script", 90},
        {"Clear", 56}
    }};

    int bx = content.x + 8;
    for (std::size_t i = 0; i < btns.size(); ++i) {
        const int bw = btns[i].second;
        const Rect br{bx, content.y + 6, bw, 22};
        if (br.contains(mx, my)) {
            if (i == 0) { // Save VFS
                if (notepadPath_.rfind("/home", 0) != 0 && notepadPath_.rfind("/tmp", 0) != 0) {
                    notepadPath_ = "/home/user/notes.txt";
                }
                const std::vector<std::uint8_t> data(notepadText_.begin(), notepadText_.end());
                if (kernel_.vfs().writeFile(notepadPath_, data)) {
                    refreshFileExplorerUnlocked();
                    showToastUnlocked("Saved file to " + notepadPath_);
                }
            } else if (i == 1) { // Load MOTD
                std::uint8_t buf[1024]{};
                const SSize n = kernel_.vfs().pread("/etc/motd", 0, sizeof(buf), buf);
                if (n > 0) {
                    notepadPath_ = "/home/user/motd-copy.txt";
                    notepadText_.assign(reinterpret_cast<const char*>(buf), static_cast<std::size_t>(n));
                    showToastUnlocked("Loaded /etc/motd into editor");
                }
            } else if (i == 2) { // Run Script in Terminal
                for (const auto& ln : splitLines(notepadText_)) {
                    if (!ln.empty() && ln.front() != '#') {
                        execInGuiTerminalUnlocked(ln);
                    }
                }
                showToastUnlocked("Executed script lines in Saynaa Terminal!");
                mutex_.unlock();
                openApp(AppId::Terminal);
                mutex_.lock();
                return;
            } else if (i == 3) { // Clear
                notepadText_.clear();
            }
            return;
        }
        bx += bw + 6;
    }
}

void DesktopEnvironment::pressCalcButtonUnlocked(std::string_view token) {
    auto applyOp = [](double a, double b, char op) -> double {
        switch (op) {
        case '+': return a + b;
        case '-': return a - b;
        case '*': return a * b;
        case '/': return (std::abs(b) > 1e-12) ? (a / b) : 0.0;
        case '%': return (std::abs(b) > 1e-12) ? std::fmod(a, b) : 0.0;
        default:  return b;
        }
    };

    auto formatNum = [](double v) -> std::string {
        std::ostringstream oss;
        oss << std::setprecision(10) << v;
        return oss.str();
    };

    if (token == "C") {
        calcDisplay_ = "0";
        calcAccumulator_ = 0.0;
        calcPendingOp_ = '\0';
        calcResetNext_ = true;
        return;
    }
    if (token == "Back") {
        if (!calcResetNext_ && calcDisplay_.size() > 1) {
            calcDisplay_.pop_back();
        } else {
            calcDisplay_ = "0";
            calcResetNext_ = true;
        }
        return;
    }
    if (token == "+/-") {
        if (!calcDisplay_.empty() && calcDisplay_ != "0") {
            if (calcDisplay_.front() == '-') {
                calcDisplay_.erase(calcDisplay_.begin());
            } else {
                calcDisplay_.insert(calcDisplay_.begin(), '-');
            }
        }
        return;
    }
    if (token.size() == 1 && ((token[0] >= '0' && token[0] <= '9') || token[0] == '.')) {
        const char ch = token[0];
        if (calcResetNext_) {
            calcDisplay_ = (ch == '.') ? "0." : std::string(1, ch);
            calcResetNext_ = false;
        } else {
            if (ch == '.' && calcDisplay_.find('.') != std::string::npos) {
                return;
            }
            if (calcDisplay_.size() < 16) {
                calcDisplay_.push_back(ch);
            }
        }
        return;
    }
    if (token == "=") {
        const double cur = std::strtod(calcDisplay_.c_str(), nullptr);
        if (calcPendingOp_ != '\0') {
            calcAccumulator_ = applyOp(calcAccumulator_, cur, calcPendingOp_);
            calcDisplay_ = formatNum(calcAccumulator_);
            calcPendingOp_ = '\0';
        }
        calcResetNext_ = true;
        return;
    }
    if (token.size() == 1) {
        const double cur = std::strtod(calcDisplay_.c_str(), nullptr);
        if (calcPendingOp_ != '\0' && !calcResetNext_) {
            calcAccumulator_ = applyOp(calcAccumulator_, cur, calcPendingOp_);
            calcDisplay_ = formatNum(calcAccumulator_);
        } else {
            calcAccumulator_ = cur;
        }
        calcPendingOp_ = token[0];
        calcResetNext_ = true;
    }
}

void DesktopEnvironment::renderCalculatorAppUnlocked(const DesktopWindow& /*win*/, Rect content) {
    canvas_.fillRect(content, Canvas::rgba(17, 24, 39));

    // Digital LCD display
    const Rect lcd{content.x + 12, content.y + 12, content.w - 24, 58};
    canvas_.fillRoundedRect(lcd, 8, Canvas::rgba(9, 13, 22));
    canvas_.drawRoundedBorder(lcd, 8, Canvas::rgba(71, 85, 105));

    if (calcPendingOp_ != '\0') {
        const char opStr[2] = {calcPendingOp_, '\0'};
        canvas_.drawText(lcd.x + 10, lcd.y + 8, opStr, accentColor_, 1);
    }

    const std::string disp = truncateText(calcDisplay_, static_cast<std::size_t>(std::max(6, (lcd.w - 24) / 16)));
    const int textW = static_cast<int>(disp.size()) * 16;
    canvas_.drawText(lcd.x + lcd.w - textW - 12, lcd.y + 24, disp, 0xFFF8FAFCu, 2);

    // 4x5 keypad grid
    static constexpr std::array<const char*, 20> kKeys = {
        "C", "+/-", "%", "/",
        "7", "8",   "9", "*",
        "4", "5",   "6", "-",
        "1", "2",   "3", "+",
        "0", ".", "Back", "="
    };

    const int gridTop = lcd.y + lcd.h + 12;
    const int availW = content.w - 24;
    const int availH = content.h - (gridTop - content.y) - 12;
    const int cellW = (availW - 3 * 8) / 4;
    const int cellH = std::max(28, (availH - 4 * 8) / 5);

    for (int r = 0; r < 5; ++r) {
        for (int col = 0; col < 4; ++col) {
            const char* label = kKeys[static_cast<std::size_t>(r * 4 + col)];
            const Rect btn{
                content.x + 12 + col * (cellW + 8),
                gridTop + r * (cellH + 8),
                cellW,
                cellH};
            const bool isEq = (std::string_view(label) == "=");
            drawButton(canvas_, btn, label, btn.contains(mouseX_, mouseY_), isEq, accentColor_);
        }
    }
}

void DesktopEnvironment::clickCalculatorAppUnlocked(Rect content, int mx, int my) {
    static constexpr std::array<const char*, 20> kKeys = {
        "C", "+/-", "%", "/",
        "7", "8",   "9", "*",
        "4", "5",   "6", "-",
        "1", "2",   "3", "+",
        "0", ".", "Back", "="
    };

    const int gridTop = content.y + 12 + 58 + 12;
    const int availW = content.w - 24;
    const int availH = content.h - (gridTop - content.y) - 12;
    const int cellW = (availW - 3 * 8) / 4;
    const int cellH = std::max(28, (availH - 4 * 8) / 5);

    for (int r = 0; r < 5; ++r) {
        for (int col = 0; col < 4; ++col) {
            const Rect btn{
                content.x + 12 + col * (cellW + 8),
                gridTop + r * (cellH + 8),
                cellW,
                cellH};
            if (btn.contains(mx, my)) {
                pressCalcButtonUnlocked(kKeys[static_cast<std::size_t>(r * 4 + col)]);
                return;
            }
        }
    }
}

bool DesktopEnvironment::savePixelArtBmpUnlocked(const std::string& hostPath) {
    constexpr int scale = 12;
    const int imgW = kArtCols * scale;
    const int imgH = kArtRows * scale;
    std::vector<std::uint32_t> px(static_cast<std::size_t>(imgW * imgH), 0xFF0C1017u);

    for (int r = 0; r < kArtRows; ++r) {
        for (int col = 0; col < kArtCols; ++col) {
            const std::uint32_t color = vgaToColor(artGrid_[static_cast<std::size_t>(r * kArtCols + col)]);
            for (int sy = 0; sy < scale; ++sy) {
                for (int sx = 0; sx < scale; ++sx) {
                    px[static_cast<std::size_t>((r * scale + sy) * imgW + (col * scale + sx))] = color;
                }
            }
        }
    }

    std::ofstream out(hostPath, std::ios::binary);
    if (!out) {
        return false;
    }
    const auto imageBytes = static_cast<std::uint32_t>(px.size() * 4u);
    SmallBmpFileHeader fh{};
    fh.bfSize = 54u + imageBytes;
    SmallBmpInfoHeader ih{};
    ih.biWidth = imgW;
    ih.biHeight = -imgH;
    ih.biSizeImage = imageBytes;

    out.write(reinterpret_cast<const char*>(&fh), sizeof(fh));
    out.write(reinterpret_cast<const char*>(&ih), sizeof(ih));
    out.write(reinterpret_cast<const char*>(px.data()), static_cast<std::streamsize>(imageBytes));
    return out.good();
}

void DesktopEnvironment::renderPixelArtAppUnlocked(const DesktopWindow& /*win*/, Rect content) {
    canvas_.fillRect(content, Canvas::rgba(17, 22, 33));

    // Toolbar + 16-color VGA palette
    const Rect clearBtn{content.x + 10, content.y + 8, 62, 24};
    const Rect saveBtn{content.x + 78, content.y + 8, 92, 24};
    drawButton(canvas_, clearBtn, "Clear", clearBtn.contains(mouseX_, mouseY_), false, accentColor_);
    drawButton(canvas_, saveBtn, "Save BMP", saveBtn.contains(mouseX_, mouseY_), true, accentColor_);

    for (int i = 0; i < 16; ++i) {
        const Rect sw{content.x + 182 + i * 21, content.y + 8, 18, 24};
        if (sw.x + sw.w > content.x + content.w - 6) {
            break;
        }
        canvas_.fillRoundedRect(sw, 3, vgaToColor(static_cast<std::uint8_t>(i)));
        if (artSelectedColor_ == static_cast<std::uint8_t>(i)) {
            canvas_.drawRectBorder(Rect{sw.x - 1, sw.y - 1, sw.w + 2, sw.h + 2}, 0xFFFFFFFFu, 2);
        }
    }

    // Pixel grid
    const int gridX = content.x + 12;
    const int gridY = content.y + 40;
    const int cellSize = std::max(8, std::min((content.w - 24) / kArtCols, (content.h - 52) / kArtRows));

    for (int r = 0; r < kArtRows; ++r) {
        for (int col = 0; col < kArtCols; ++col) {
            const Rect cell{gridX + col * cellSize, gridY + r * cellSize, cellSize - 1, cellSize - 1};
            const std::uint8_t cIdx = artGrid_[static_cast<std::size_t>(r * kArtCols + col)];
            canvas_.fillRect(cell, vgaToColor(cIdx));
        }
    }
}

void DesktopEnvironment::clickOrDragPixelArtUnlocked(Rect content, int mx, int my, bool eraseMode) {
    const Rect clearBtn{content.x + 10, content.y + 8, 62, 24};
    const Rect saveBtn{content.x + 78, content.y + 8, 92, 24};
    if (!eraseMode && clearBtn.contains(mx, my)) {
        artGrid_.fill(0);
        dirty_ = true;
        return;
    }
    if (!eraseMode && saveBtn.contains(mx, my)) {
        if (savePixelArtBmpUnlocked("saynaa-pixelart.bmp")) {
            showToastUnlocked("Saved artwork to 'saynaa-pixelart.bmp'");
        }
        return;
    }
    if (!eraseMode) {
        for (int i = 0; i < 16; ++i) {
            const Rect sw{content.x + 182 + i * 21, content.y + 8, 18, 24};
            if (sw.contains(mx, my)) {
                artSelectedColor_ = static_cast<std::uint8_t>(i);
                dirty_ = true;
                return;
            }
        }
    }

    const int gridX = content.x + 12;
    const int gridY = content.y + 40;
    const int cellSize = std::max(8, std::min((content.w - 24) / kArtCols, (content.h - 52) / kArtRows));
    if (mx >= gridX && my >= gridY) {
        const int col = (mx - gridX) / cellSize;
        const int r = (my - gridY) / cellSize;
        if (col >= 0 && col < kArtCols && r >= 0 && r < kArtRows) {
            artGrid_[static_cast<std::size_t>(r * kArtCols + col)] = eraseMode ? 0u : artSelectedColor_;
            dirty_ = true;
        }
    }
}

void DesktopEnvironment::renderSettingsAppUnlocked(const DesktopWindow& /*win*/, Rect content) {
    canvas_.fillRect(content, Canvas::rgba(15, 23, 42));

    canvas_.drawText(content.x + 16, content.y + 14, "Desktop Wallpaper", 0xFFF8FAFCu, 1);
    const std::array<const char*, 4> wpNames = {"Riva Aurora", "Cyber Sunset", "Emerald Grid", "Midnight"};
    for (int i = 0; i < 4; ++i) {
        const Rect btn{content.x + 16 + i * 124, content.y + 34, 116, 30};
        if (btn.x + btn.w <= content.x + content.w - 10) {
            drawButton(canvas_, btn, wpNames[static_cast<std::size_t>(i)],
                       btn.contains(mouseX_, mouseY_), wallpaperIdx_ == i, accentColor_);
        }
    }

    canvas_.drawText(content.x + 16, content.y + 84, "System Accent Color", 0xFFF8FAFCu, 1);
    const std::array<const char*, 5> acNames = {"Cyan", "Emerald", "Violet", "Amber", "Rose"};
    for (int i = 0; i < 5; ++i) {
        const Rect sw{content.x + 16 + i * 98, content.y + 104, 90, 30};
        if (sw.x + sw.w <= content.x + content.w - 10) {
            drawButton(canvas_, sw, acNames[static_cast<std::size_t>(i)],
                       sw.contains(mouseX_, mouseY_), accentIdx_ == i, kAccentPalette[static_cast<std::size_t>(i)]);
        }
    }

    canvas_.drawText(content.x + 16, content.y + 156, "Kernel & Host Actions", 0xFFF8FAFCu, 1);

    const Rect expBtn{content.x + 16, content.y + 178, 228, 34};
    const Rect shotBtn{content.x + 256, content.y + 178, 228, 34};
    const Rect cliBtn{content.x + 16, content.y + 224, 468, 34};

    drawButton(canvas_, expBtn, "Export Ext2 Image (disk.img)", expBtn.contains(mouseX_, mouseY_), false, accentColor_);
    drawButton(canvas_, shotBtn, "Save Desktop Screenshot", shotBtn.contains(mouseX_, mouseY_), false, accentColor_);
    drawButton(canvas_, cliBtn, "Switch to Fullscreen Classic VBE Console (F2)", cliBtn.contains(mouseX_, mouseY_), true, accentColor_);

    canvas_.drawText(
        content.x + 16,
        content.y + 282,
        "Tip: Right-click anywhere on Desktop for quick actions.",
        0xFF94A3B8u,
        1);
}

void DesktopEnvironment::clickSettingsAppUnlocked(Rect content, int mx, int my) {
    for (int i = 0; i < 4; ++i) {
        const Rect btn{content.x + 16 + i * 124, content.y + 34, 116, 30};
        if (btn.contains(mx, my)) {
            wallpaperIdx_ = i;
            rebuildWallpaperUnlocked();
            showToastUnlocked("Applied Desktop Wallpaper");
            return;
        }
    }
    for (int i = 0; i < 5; ++i) {
        const Rect sw{content.x + 16 + i * 98, content.y + 104, 90, 30};
        if (sw.contains(mx, my)) {
            accentIdx_ = i;
            accentColor_ = kAccentPalette[static_cast<std::size_t>(i)];
            showToastUnlocked("Updated System Accent Color");
            return;
        }
    }

    const Rect expBtn{content.x + 16, content.y + 178, 228, 34};
    const Rect shotBtn{content.x + 256, content.y + 178, 228, 34};
    const Rect cliBtn{content.x + 16, content.y + 224, 468, 34};

    if (expBtn.contains(mx, my)) {
        if (kernel_.exportRamdiskImage("disk.img")) {
            showToastUnlocked("Exported ext2 ramdisk to 'disk.img'!");
        }
    } else if (shotBtn.contains(mx, my)) {
        renderDesktopUnlocked();
        kernel_.framebuffer().presentExternalFrame(canvas_.pixels());
        if (kernel_.framebuffer().saveBmp("saynaa-desktop.bmp")) {
            showToastUnlocked("Saved 'saynaa-desktop.bmp'!");
        }
    } else if (cliBtn.contains(mx, my)) {
        classicConsoleMode_ = true;
        kernel_.framebuffer().clear();
        kernel_.kprintf("Switched to Classic VBE Console (Press F2 for Graphical Desktop)\n");
        kernel_.keyboard().pushChar('\n');
    }
}

// -------------------- Compositor Frame Rendering --------------------

void DesktopEnvironment::renderDesktopIconsUnlocked() {
    for (const auto& icon : desktopIcons_) {
        const bool hovered = icon.bounds.contains(mouseX_, mouseY_);
        if (hovered) {
            canvas_.fillRoundedRect(icon.bounds, 8, Canvas::rgba(255, 255, 255, 28));
            canvas_.drawRoundedBorder(icon.bounds, 8, Canvas::rgba(255, 255, 255, 70));
        }

        const int iconSize = 44;
        const int ix = icon.bounds.x + (icon.bounds.w - iconSize) / 2;
        const int iy = icon.bounds.y + 6;
        canvas_.drawAppIcon(ix, iy, iconSize, icon.icon, accentColor_);

        const Rect labelRect{icon.bounds.x, iy + iconSize + 6, icon.bounds.w, 16};
        // Text drop shadow for readability over any wallpaper
        canvas_.drawTextCentered(Rect{labelRect.x + 1, labelRect.y + 1, labelRect.w, labelRect.h},
                                 icon.label, Canvas::rgba(0, 0, 0, 220), 1);
        canvas_.drawTextCentered(labelRect, icon.label, 0xFFF8FAFCu, 1);
    }
}

void DesktopEnvironment::renderWindowUnlocked(const DesktopWindow& win, bool isActive) {
    if (win.minimized) {
        return;
    }

    canvas_.resetClip();
    if (!win.maximized) {
        canvas_.drawDropShadow(win.bounds, isActive ? 8 : 4);
    }

    // Window frame & titlebar
    const std::uint32_t frameBorder = isActive ? accentColor_ : Canvas::rgba(71, 85, 105, 210);
    const std::uint32_t titleBg = isActive ? Canvas::rgba(22, 31, 48, 248) : Canvas::rgba(17, 24, 39, 242);

    canvas_.fillRoundedRect(win.bounds, win.maximized ? 0 : 8, Canvas::rgba(15, 23, 42, 250));
    canvas_.fillRoundedRect(Rect{win.bounds.x, win.bounds.y, win.bounds.w, kTitlebarHeight},
                            win.maximized ? 0 : 8, titleBg);
    canvas_.fillRect(Rect{win.bounds.x, win.bounds.y + kTitlebarHeight - 1, win.bounds.w, 1},
                     Canvas::rgba(51, 65, 85, 220));

    // Mini icon + Window Title
    canvas_.drawAppIcon(win.bounds.x + 8, win.bounds.y + 5, 22, win.icon, accentColor_);
    canvas_.drawText(
        win.bounds.x + 36,
        win.bounds.y + 12,
        truncateText(win.title, static_cast<std::size_t>(std::max(8, (win.bounds.w - 140) / 8))),
        isActive ? 0xFFF8FAFCu : 0xFF94A3B8u,
        1);

    // Window control buttons (Minimize, Maximize, Close)
    const Rect minRect{win.bounds.x + win.bounds.w - 88, win.bounds.y + 5, 24, 22};
    const Rect maxRect{win.bounds.x + win.bounds.w - 60, win.bounds.y + 5, 24, 22};
    const Rect closeRect{win.bounds.x + win.bounds.w - 32, win.bounds.y + 5, 24, 22};

    canvas_.fillRoundedRect(minRect, 4, minRect.contains(mouseX_, mouseY_) ? Canvas::rgba(71, 85, 105) : Canvas::rgba(30, 41, 59));
    canvas_.drawTextCentered(minRect, "-", 0xFFE2E8F0u, 1);

    canvas_.fillRoundedRect(maxRect, 4, maxRect.contains(mouseX_, mouseY_) ? Canvas::rgba(71, 85, 105) : Canvas::rgba(30, 41, 59));
    canvas_.drawTextCentered(maxRect, "+", 0xFFE2E8F0u, 1);

    canvas_.fillRoundedRect(closeRect, 4, closeRect.contains(mouseX_, mouseY_) ? Canvas::rgba(239, 68, 68) : Canvas::rgba(127, 29, 29));
    canvas_.drawTextCentered(closeRect, "X", 0xFFFFFFFFu, 1);

    // Clip to window client area and render app body
    const Rect content{
        win.bounds.x + 1,
        win.bounds.y + kTitlebarHeight,
        win.bounds.w - 2,
        win.bounds.h - kTitlebarHeight - 1};
    canvas_.setClip(content);

    switch (win.app) {
    case AppId::Terminal:   renderTerminalAppUnlocked(win, content, isActive); break;
    case AppId::Files:      renderFilesAppUnlocked(win, content); break;
    case AppId::SysMonitor: renderSysMonitorAppUnlocked(win, content); break;
    case AppId::Notepad:    renderNotepadAppUnlocked(win, content, isActive); break;
    case AppId::Calculator: renderCalculatorAppUnlocked(win, content); break;
    case AppId::PixelArt:   renderPixelArtAppUnlocked(win, content); break;
    case AppId::Settings:   renderSettingsAppUnlocked(win, content); break;
    }

    canvas_.resetClip();
    canvas_.drawRoundedBorder(win.bounds, win.maximized ? 0 : 8, frameBorder);

    // Diagonal resize grip indicator
    if (!win.maximized) {
        const int gx = win.bounds.x + win.bounds.w - 5;
        const int gy = win.bounds.y + win.bounds.h - 5;
        canvas_.drawLine(gx - 8, gy, gx, gy - 8, Canvas::rgba(148, 163, 184, 160));
        canvas_.drawLine(gx - 4, gy, gx, gy - 4, Canvas::rgba(148, 163, 184, 160));
    }
}

void DesktopEnvironment::renderTaskbarUnlocked() {
    const int w = static_cast<int>(canvas_.width());
    const int h = static_cast<int>(canvas_.height());
    const Rect bar{0, h - kTaskbarHeight, w, kTaskbarHeight};

    canvas_.fillRectAlpha(bar, Canvas::rgba(11, 16, 28, 236));
    canvas_.fillRect(Rect{0, bar.y, w, 1}, Canvas::rgba(51, 65, 85, 220));

    // Start Button
    const Rect startBtn{8, bar.y + 6, 112, kTaskbarHeight - 12};
    drawButton(canvas_, startBtn, ":: Saynaa", startBtn.contains(mouseX_, mouseY_), startMenuOpen_, accentColor_);

    // Open Window Taskbar Pills
    const DesktopWindow* topActive = activeWindowUnlocked();
    int pillX = 130;
    for (const auto& win : windows_) {
        const Rect pill{pillX, bar.y + 6, 132, kTaskbarHeight - 12};
        const bool active = (topActive && topActive->id == win.id);
        const bool hovered = pill.contains(mouseX_, mouseY_);

        canvas_.fillRoundedRect(
            pill,
            6,
            active ? Canvas::rgba(30, 41, 59, 250)
                   : (hovered ? Canvas::rgba(30, 41, 59, 180) : Canvas::rgba(17, 24, 39, 180)));
        canvas_.drawRoundedBorder(pill, 6, active ? accentColor_ : Canvas::rgba(51, 65, 85, 190));

        canvas_.drawAppIcon(pill.x + 6, pill.y + 6, 20, win.icon, accentColor_);
        canvas_.drawText(pill.x + 32, pill.y + 12, truncateText(win.title, 11),
                         win.minimized ? 0xFF94A3B8u : 0xFFF1F5F9u, 1);

        if (active) {
            canvas_.fillRect(Rect{pill.x + 28, pill.y + pill.h - 3, pill.w - 56, 2}, accentColor_);
        }

        pillX += 138;
        if (pillX + 132 > w - 210) {
            break;
        }
    }

    // System Tray: F2 Console button + Clock
    const Rect modeBtn{w - 196, bar.y + 8, 92, kTaskbarHeight - 16};
    drawButton(canvas_, modeBtn, "F2: Console", modeBtn.contains(mouseX_, mouseY_), false, accentColor_);

    const std::string clk = currentClockText();
    canvas_.drawText(w - 86, bar.y + 18, clk, 0xFFE2E8F0u, 1);
}

void DesktopEnvironment::renderStartMenuUnlocked() {
    if (!startMenuOpen_) {
        return;
    }
    const int h = static_cast<int>(canvas_.height());
    const Rect sm{10, h - kTaskbarHeight - 386, 290, 378};

    canvas_.drawDropShadow(sm, 8);
    canvas_.fillRoundedRect(sm, 10, Canvas::rgba(15, 23, 42, 248));
    canvas_.drawRoundedBorder(sm, 10, accentColor_);

    // Header user badge
    canvas_.fillRoundedRect(Rect{sm.x + 1, sm.y + 1, sm.w - 2, 38}, 10, Canvas::rgba(23, 33, 54, 250));
    canvas_.drawText(sm.x + 14, sm.y + 15, "user@saynaa  |  Saynaa OS v0.2", accentColor_, 1);

    static constexpr std::array<std::pair<const char*, const char*>, 7> kItems = {{
        {"Saynaa Terminal",  "Interactive /bin/shell & VFS"},
        {"File Explorer",    "Browse Ext2, /home & /dev"},
        {"System Monitor",   "Live PMM RAM & RR Scheduler"},
        {"Notepad Studio",   "Edit files & run scripts"},
        {"Calculator",       "Desktop math utility"},
        {"VGA Pixel Studio", "Draw 16-color pixel art"},
        {"Control Panel",    "Wallpapers, themes & export"}
    }};

    for (std::size_t i = 0; i < kItems.size(); ++i) {
        const Rect itemRect{sm.x + 8, sm.y + 44 + static_cast<int>(i) * 38, sm.w - 16, 34};
        if (itemRect.contains(mouseX_, mouseY_)) {
            canvas_.fillRoundedRect(itemRect, 6, Canvas::rgba(51, 65, 85, 190));
        }
        canvas_.drawAppIcon(itemRect.x + 6, itemRect.y + 4, 26, static_cast<IconKind>(i), accentColor_);
        canvas_.drawText(itemRect.x + 40, itemRect.y + 6, kItems[i].first, 0xFFF8FAFCu, 1);
        canvas_.drawText(itemRect.x + 40, itemRect.y + 19, kItems[i].second, 0xFF94A3B8u, 1);
    }

    canvas_.fillRect(Rect{sm.x + 12, sm.y + 316, sm.w - 24, 1}, Canvas::rgba(51, 65, 85));

    const Rect consoleBtn{sm.x + 12, sm.y + 324, 128, 36};
    const Rect powerBtn{sm.x + 150, sm.y + 324, 128, 36};
    drawButton(canvas_, consoleBtn, "Classic CLI", consoleBtn.contains(mouseX_, mouseY_), false, accentColor_);
    drawButton(canvas_, powerBtn, "Shutdown OS", powerBtn.contains(mouseX_, mouseY_), false, 0xFFEF4444u);
}

void DesktopEnvironment::renderContextMenuUnlocked() {
    if (!contextMenuOpen_) {
        return;
    }
    const Rect menu{contextMenuX_, contextMenuY_, 212, 190};
    canvas_.drawDropShadow(menu, 6);
    canvas_.fillRoundedRect(menu, 8, Canvas::rgba(15, 23, 42, 248));
    canvas_.drawRoundedBorder(menu, 8, accentColor_);

    static constexpr std::array<const char*, 6> kMenuLabels = {
        "Open Terminal",
        "Open File Explorer",
        "Open Notepad Studio",
        "Next Wallpaper",
        "Next Accent Color",
        "Save Screenshot (.bmp)"
    };

    for (std::size_t i = 0; i < kMenuLabels.size(); ++i) {
        const Rect row{menu.x + 6, menu.y + 6 + static_cast<int>(i) * 30, menu.w - 12, 28};
        if (row.contains(mouseX_, mouseY_)) {
            canvas_.fillRoundedRect(row, 5, Canvas::rgba(51, 65, 85, 210));
        }
        canvas_.drawText(row.x + 10, row.y + 10, kMenuLabels[i], 0xFFF1F5F9u, 1);
    }
}

void DesktopEnvironment::renderToastUnlocked() {
    if (toastTicksRemaining_ <= 0 || toastText_.empty()) {
        return;
    }
    const int w = static_cast<int>(canvas_.width());
    const int h = static_cast<int>(canvas_.height());
    const int boxW = std::min(w - 32, static_cast<int>(toastText_.size()) * 8 + 32);
    const Rect toast{w - boxW - 16, h - kTaskbarHeight - 46, boxW, 34};

    canvas_.drawDropShadow(toast, 5);
    canvas_.fillRoundedRect(toast, 8, Canvas::rgba(15, 23, 42, 244));
    canvas_.drawRoundedBorder(toast, 8, accentColor_);
    canvas_.drawTextCentered(toast, toastText_, 0xFFF8FAFCu, 1);
}

void DesktopEnvironment::renderDesktopUnlocked() {
    canvas_.resetClip();
    canvas_.blitBuffer(wallpaperCache_);

    renderDesktopIconsUnlocked();

    const DesktopWindow* active = activeWindowUnlocked();
    for (const auto& win : windows_) {
        renderWindowUnlocked(win, active && active->id == win.id);
    }

    renderTaskbarUnlocked();
    renderStartMenuUnlocked();
    renderContextMenuUnlocked();
    renderToastUnlocked();
}

bool DesktopEnvironment::renderFrameIfNeeded(bool force) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (classicConsoleMode_) {
        return false;
    }
    if (!dirty_ && !force) {
        return false;
    }
    renderDesktopUnlocked();
    kernel_.framebuffer().presentExternalFrame(canvas_.pixels());
    dirty_ = false;
    return true;
}

} // namespace saynaa::gui
