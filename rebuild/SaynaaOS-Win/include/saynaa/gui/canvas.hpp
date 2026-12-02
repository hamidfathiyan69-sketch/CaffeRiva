#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace saynaa::gui {

struct Rect {
    int x{0};
    int y{0};
    int w{0};
    int h{0};

    [[nodiscard]] constexpr bool contains(int px, int py) const noexcept {
        return px >= x && py >= y && px < (x + w) && py < (y + h);
    }
};

enum class IconKind : std::uint8_t {
    Terminal = 0,
    Files = 1,
    SysMonitor = 2,
    Notepad = 3,
    Calculator = 4,
    PixelArt = 5,
    Settings = 6
};

class Canvas {
public:
    Canvas(std::uint32_t width, std::uint32_t height);

    [[nodiscard]] std::uint32_t width() const noexcept { return width_; }
    [[nodiscard]] std::uint32_t height() const noexcept { return height_; }
    [[nodiscard]] std::vector<std::uint32_t>& pixels() noexcept { return pixels_; }
    [[nodiscard]] const std::vector<std::uint32_t>& pixels() const noexcept { return pixels_; }

    void setClip(Rect clip) noexcept;
    void resetClip() noexcept;

    void clear(std::uint32_t color);
    void blitBuffer(const std::vector<std::uint32_t>& src);

    void putPixel(int x, int y, std::uint32_t color);
    void blendPixel(int x, int y, std::uint32_t argb);

    void fillRect(Rect r, std::uint32_t color);
    void fillRectAlpha(Rect r, std::uint32_t argb);
    void drawRectBorder(Rect r, std::uint32_t color, int thickness = 1);
    void fillRoundedRect(Rect r, int radius, std::uint32_t argb);
    void drawRoundedBorder(Rect r, int radius, std::uint32_t argb);
    void drawDropShadow(Rect r, int spread);

    void fillGradientV(Rect r, std::uint32_t topColor, std::uint32_t bottomColor);
    void fillGradientH(Rect r, std::uint32_t leftColor, std::uint32_t rightColor);
    void drawLine(int x0, int y0, int x1, int y1, std::uint32_t color);

    void drawText(int x, int y, std::string_view text, std::uint32_t color, int scale = 1);
    void drawTextCentered(Rect r, std::string_view text, std::uint32_t color, int scale = 1);

    void drawAppIcon(int x, int y, int size, IconKind kind, std::uint32_t accentColor);

    [[nodiscard]] static constexpr std::uint32_t rgba(
        std::uint8_t r,
        std::uint8_t g,
        std::uint8_t b,
        std::uint8_t a = 255) noexcept {
        return (static_cast<std::uint32_t>(a) << 24u) |
               (static_cast<std::uint32_t>(r) << 16u) |
               (static_cast<std::uint32_t>(g) << 8u) |
               static_cast<std::uint32_t>(b);
    }

private:
    std::uint32_t width_;
    std::uint32_t height_;
    Rect clip_;
    std::vector<std::uint32_t> pixels_;
};

} // namespace saynaa::gui
