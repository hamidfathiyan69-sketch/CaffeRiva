#pragma once

#include "saynaa/gui/canvas.hpp"
#include "saynaa/kernel.hpp"

#include <array>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace saynaa::gui {

enum class AppId : std::uint8_t {
    Terminal = 0,
    Files = 1,
    SysMonitor = 2,
    Notepad = 3,
    Calculator = 4,
    PixelArt = 5,
    Settings = 6
};

enum class CursorShape : std::uint8_t {
    Arrow = 0,
    Hand = 1,
    ResizeNWSE = 2,
    IBeam = 3
};

struct DesktopWindow {
    int id{0};
    AppId app{AppId::Terminal};
    std::string title;
    IconKind icon{IconKind::Terminal};
    Rect bounds{120, 60, 560, 400};
    Rect savedBounds{120, 60, 560, 400};
    bool minimized{false};
    bool maximized{false};
};

class DesktopEnvironment {
public:
    explicit DesktopEnvironment(Kernel& kernel);

    // Opens or focuses an application window
    void openApp(AppId app);

    // Input events (coordinates in 1280x720 framebuffer space)
    void onMouseMove(int x, int y);
    void onMouseDown(int x, int y, bool rightButton = false);
    void onMouseUp(int x, int y, bool rightButton = false);
    void onKeyChar(char ch);
    void onSpecialKey(int keyCode);

    // Periodic tick (~30 Hz) for clock, telemetry graph, cursor blink, and toast timer
    void tick();

    // Renders the complete desktop frame into `kernel_.framebuffer()` if dirty
    bool renderFrameIfNeeded(bool force = false);

    // Switch between Graphical Desktop GUI and Classic Fullscreen VBE Console (F2)
    [[nodiscard]] bool isClassicConsoleMode() const noexcept;
    void setClassicConsoleMode(bool classic);
    void toggleClassicConsoleMode();

    [[nodiscard]] CursorShape desiredCursor() const noexcept;

    // Inspection helpers for automated tests
    [[nodiscard]] std::size_t openWindowCount() const;
    void setWallpaper(int index);
    void setAccentIndex(int index);

private:
    struct DesktopIcon {
        AppId app;
        IconKind icon;
        std::string label;
        Rect bounds;
    };

    struct FileEntryItem {
        std::string name;
        bool isDir{false};
        bool isDev{false};
        std::uint32_t size{0};
        std::uint32_t inode{0};
    };

    void rebuildWallpaperUnlocked();
    void showToastUnlocked(std::string message);
    void focusWindowIndexUnlocked(std::size_t idx);
    DesktopWindow* activeWindowUnlocked() noexcept;

    // Rendering helpers
    void renderDesktopUnlocked();
    void renderDesktopIconsUnlocked();
    void renderWindowUnlocked(const DesktopWindow& win, bool isActive);
    void renderTaskbarUnlocked();
    void renderStartMenuUnlocked();
    void renderContextMenuUnlocked();
    void renderToastUnlocked();

    // Per-app content renderers & click handlers
    void renderTerminalAppUnlocked(const DesktopWindow& win, Rect content, bool isActive);
    void clickTerminalAppUnlocked(Rect content, int mx, int my);
    void execInGuiTerminalUnlocked(std::string_view cmdLine);

    void refreshFileExplorerUnlocked();
    void renderFilesAppUnlocked(const DesktopWindow& win, Rect content);
    void clickFilesAppUnlocked(Rect content, int mx, int my);

    void renderSysMonitorAppUnlocked(const DesktopWindow& win, Rect content);
    void clickSysMonitorAppUnlocked(Rect content, int mx, int my);

    void renderNotepadAppUnlocked(const DesktopWindow& win, Rect content, bool isActive);
    void clickNotepadAppUnlocked(Rect content, int mx, int my);

    void renderCalculatorAppUnlocked(const DesktopWindow& win, Rect content);
    void clickCalculatorAppUnlocked(Rect content, int mx, int my);
    void pressCalcButtonUnlocked(std::string_view token);

    void renderPixelArtAppUnlocked(const DesktopWindow& win, Rect content);
    void clickOrDragPixelArtUnlocked(Rect content, int mx, int my, bool eraseMode);
    bool savePixelArtBmpUnlocked(const std::string& hostPath);

    void renderSettingsAppUnlocked(const DesktopWindow& win, Rect content);
    void clickSettingsAppUnlocked(Rect content, int mx, int my);

    Kernel& kernel_;
    Canvas canvas_;
    std::vector<std::uint32_t> wallpaperCache_;
    std::vector<DesktopIcon> desktopIcons_;
    std::vector<DesktopWindow> windows_;
    int nextWindowId_{1};

    int wallpaperIdx_{0};
    int accentIdx_{0};
    std::uint32_t accentColor_{0xFF06B6D4u};
    bool classicConsoleMode_{false};

    // Pointer & window interaction state
    int mouseX_{640};
    int mouseY_{360};
    bool leftDown_{false};
    bool rightDown_{false};
    int dragWindowId_{0};
    int resizeWindowId_{0};
    int dragOffsetX_{0};
    int dragOffsetY_{0};
    Rect resizeStartBounds_{};
    int resizeStartMouseX_{0};
    int resizeStartMouseY_{0};
    CursorShape cursorShape_{CursorShape::Arrow};

    bool startMenuOpen_{false};
    bool contextMenuOpen_{false};
    int contextMenuX_{0};
    int contextMenuY_{0};

    // Toast notification
    std::string toastText_;
    int toastTicksRemaining_{0};

    // Cursor blink & telemetry history
    std::uint64_t tickCount_{0};
    bool caretVisible_{true};
    std::array<int, 60> activityGraph_{};
    std::size_t graphHead_{0};

    // App 1: GUI Terminal state
    std::vector<std::string> termLines_;
    std::string termInput_;
    std::vector<std::string> termHistory_;
    std::size_t termHistPos_{0};
    int termLastStatus_{0};

    // App 2: File Explorer state
    std::string filesCwd_{"/"};
    std::vector<FileEntryItem> filesEntries_;
    int filesSelectedIdx_{0};
    std::string filesPreviewTitle_;
    std::vector<std::string> filesPreviewLines_;
    int newFileCounter_{1};

    // App 4: Notepad state
    std::string notepadPath_{"/home/user/notes.txt"};
    std::string notepadText_;

    // App 5: Calculator state
    std::string calcDisplay_{"0"};
    double calcAccumulator_{0.0};
    char calcPendingOp_{'\0'};
    bool calcResetNext_{true};

    // App 6: PixelArt state (28x16 grid of VGA color indices 0..15)
    static constexpr int kArtCols = 28;
    static constexpr int kArtRows = 16;
    std::array<std::uint8_t, kArtCols * kArtRows> artGrid_{};
    std::uint8_t artSelectedColor_{11}; // Bright Cyan
    bool artPainting_{false};
    bool artErasing_{false};

    bool dirty_{true};
    mutable std::mutex mutex_;
};

} // namespace saynaa::gui
