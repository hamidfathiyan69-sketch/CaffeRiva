#pragma once

#include "saynaa/types.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace saynaa::hal {

class Framebuffer {
public:
    Framebuffer(std::uint32_t width = kDefaultFbWidth, std::uint32_t height = kDefaultFbHeight);

    void clear();
    void setTextColor(std::uint32_t fg, std::uint32_t bg);
    void applyTheme(ColorTheme theme);
    void setFontScale(int scale);
    [[nodiscard]] int fontScale() const noexcept;

    void drawPixel(int x, int y, std::uint32_t color);
    void drawRect(int x, int y, int w, int h, std::uint32_t color);
    void drawLineHor(int x, int y, int w, std::uint32_t color);
    void drawLineVer(int x, int y, int h, std::uint32_t color);

    void putChar(char c);
    void write(std::string_view text);

    void setEchoCallback(std::function<void(char)> cb);

    // Copies the current pixel buffer (plus optional blinking cursor overlay) into `out`
    // for thread-safe Win32 GDI presentation.
    void snapshotPixels(std::vector<std::uint32_t>& out, bool drawCursor = true) const;

    // Copies a full composited GUI desktop frame into the framebuffer.
    void presentExternalFrame(const std::vector<std::uint32_t>& framePixels);

    // Saves current 32-bit framebuffer to a standard uncompressed BMP image file.
    [[nodiscard]] bool saveBmp(const std::string& filePath) const;

    [[nodiscard]] std::uint32_t width() const noexcept { return width_; }
    [[nodiscard]] std::uint32_t height() const noexcept { return height_; }
    [[nodiscard]] std::uint64_t frameRevision() const noexcept {
        return revision_.load(std::memory_order_acquire);
    }

private:
    void clearUnlocked();
    void scrollUpUnlocked(int pixelRows);
    void renderGlyphUnlocked(char c);
    void drawHeaderBannerUnlocked();

    std::uint32_t width_;
    std::uint32_t height_;
    int marginX_{12};
    int topBarHeight_{28};
    int posX_{12};
    int posY_{36};
    int fontScale_{2}; // Default 2x (16x16 crisp terminal font on 1024x768 desktop displays)
    std::uint32_t fgColor_{vgaToColor(15)};
    std::uint32_t bgColor_{vgaToColor(0)};
    std::uint32_t accentColor_{0xFF06B6D4u};
    std::vector<std::uint32_t> pixels_;
    bool externalFrameActive_{false};
    std::function<void(char)> echoCallback_;
    mutable std::mutex mutex_;
    std::atomic<std::uint64_t> revision_{1};
};

} // namespace saynaa::hal
