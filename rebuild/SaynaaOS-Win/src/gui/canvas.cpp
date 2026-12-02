#include "saynaa/gui/canvas.hpp"
#include "saynaa/hal/font8x8.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace saynaa::gui {

namespace {

constexpr std::uint32_t lerpColor(std::uint32_t c0, std::uint32_t c1, int num, int den) noexcept {
    if (den <= 0) {
        return c0;
    }
    const int r0 = static_cast<int>((c0 >> 16u) & 0xFFu);
    const int g0 = static_cast<int>((c0 >> 8u) & 0xFFu);
    const int b0 = static_cast<int>(c0 & 0xFFu);

    const int r1 = static_cast<int>((c1 >> 16u) & 0xFFu);
    const int g1 = static_cast<int>((c1 >> 8u) & 0xFFu);
    const int b1 = static_cast<int>(c1 & 0xFFu);

    const int r = r0 + ((r1 - r0) * num) / den;
    const int g = g0 + ((g1 - g0) * num) / den;
    const int b = b0 + ((b1 - b0) * num) / den;

    return 0xFF000000u |
           (static_cast<std::uint32_t>(std::clamp(r, 0, 255)) << 16u) |
           (static_cast<std::uint32_t>(std::clamp(g, 0, 255)) << 8u) |
           static_cast<std::uint32_t>(std::clamp(b, 0, 255));
}

bool insideRoundedRect(int px, int py, const Rect& r, int radius) noexcept {
    if (!r.contains(px, py)) {
        return false;
    }
    if (radius <= 0) {
        return true;
    }
    const int rad = std::min({radius, r.w / 2, r.h / 2});
    int cx = px;
    int cy = py;

    if (px < r.x + rad) {
        cx = r.x + rad;
    } else if (px >= r.x + r.w - rad) {
        cx = r.x + r.w - rad - 1;
    }

    if (py < r.y + rad) {
        cy = r.y + rad;
    } else if (py >= r.y + r.h - rad) {
        cy = r.y + r.h - rad - 1;
    }

    const int dx = px - cx;
    const int dy = py - cy;
    return (dx * dx + dy * dy) <= (rad * rad);
}

} // namespace

Canvas::Canvas(std::uint32_t width, std::uint32_t height)
    : width_(width),
      height_(height),
      clip_{0, 0, static_cast<int>(width), static_cast<int>(height)},
      pixels_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0xFF0C1017u) {}

void Canvas::setClip(Rect clip) noexcept {
    const int x0 = std::clamp(clip.x, 0, static_cast<int>(width_));
    const int y0 = std::clamp(clip.y, 0, static_cast<int>(height_));
    const int x1 = std::clamp(clip.x + clip.w, 0, static_cast<int>(width_));
    const int y1 = std::clamp(clip.y + clip.h, 0, static_cast<int>(height_));
    clip_ = Rect{x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
}

void Canvas::resetClip() noexcept {
    clip_ = Rect{0, 0, static_cast<int>(width_), static_cast<int>(height_)};
}

void Canvas::clear(std::uint32_t color) {
    std::fill(pixels_.begin(), pixels_.end(), color);
}

void Canvas::blitBuffer(const std::vector<std::uint32_t>& src) {
    if (src.size() == pixels_.size()) {
        std::memcpy(pixels_.data(), src.data(), pixels_.size() * sizeof(std::uint32_t));
    }
}

void Canvas::putPixel(int x, int y, std::uint32_t color) {
    if (clip_.contains(x, y)) {
        pixels_[static_cast<std::size_t>(y) * width_ + static_cast<std::size_t>(x)] = color;
    }
}

void Canvas::blendPixel(int x, int y, std::uint32_t argb) {
    if (!clip_.contains(x, y)) {
        return;
    }
    const std::uint32_t alpha = (argb >> 24u) & 0xFFu;
    if (alpha == 0u) {
        return;
    }
    auto& dst = pixels_[static_cast<std::size_t>(y) * width_ + static_cast<std::size_t>(x)];
    if (alpha == 255u) {
        dst = argb | 0xFF000000u;
        return;
    }
    const std::uint32_t invA = 255u - alpha;
    const std::uint32_t sr = (argb >> 16u) & 0xFFu;
    const std::uint32_t sg = (argb >> 8u) & 0xFFu;
    const std::uint32_t sb = argb & 0xFFu;

    const std::uint32_t dr = (dst >> 16u) & 0xFFu;
    const std::uint32_t dg = (dst >> 8u) & 0xFFu;
    const std::uint32_t db = dst & 0xFFu;

    const std::uint32_t rr = (sr * alpha + dr * invA) / 255u;
    const std::uint32_t rg = (sg * alpha + dg * invA) / 255u;
    const std::uint32_t rb = (sb * alpha + db * invA) / 255u;
    dst = 0xFF000000u | (rr << 16u) | (rg << 8u) | rb;
}

void Canvas::fillRect(Rect r, std::uint32_t color) {
    const int x0 = std::max(clip_.x, r.x);
    const int y0 = std::max(clip_.y, r.y);
    const int x1 = std::min(clip_.x + clip_.w, r.x + r.w);
    const int y1 = std::min(clip_.y + clip_.h, r.y + r.h);
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    for (int y = y0; y < y1; ++y) {
        auto* row = pixels_.data() + static_cast<std::size_t>(y) * width_;
        std::fill(row + x0, row + x1, color | 0xFF000000u);
    }
}

void Canvas::fillRectAlpha(Rect r, std::uint32_t argb) {
    const int x0 = std::max(clip_.x, r.x);
    const int y0 = std::max(clip_.y, r.y);
    const int x1 = std::min(clip_.x + clip_.w, r.x + r.w);
    const int y1 = std::min(clip_.y + clip_.h, r.y + r.h);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            blendPixel(x, y, argb);
        }
    }
}

void Canvas::drawRectBorder(Rect r, std::uint32_t color, int thickness) {
    if (r.w <= 0 || r.h <= 0 || thickness <= 0) {
        return;
    }
    fillRectAlpha(Rect{r.x, r.y, r.w, thickness}, color);
    fillRectAlpha(Rect{r.x, r.y + r.h - thickness, r.w, thickness}, color);
    fillRectAlpha(Rect{r.x, r.y + thickness, thickness, r.h - 2 * thickness}, color);
    fillRectAlpha(Rect{r.x + r.w - thickness, r.y + thickness, thickness, r.h - 2 * thickness}, color);
}

void Canvas::fillRoundedRect(Rect r, int radius, std::uint32_t argb) {
    const int x0 = std::max(clip_.x, r.x);
    const int y0 = std::max(clip_.y, r.y);
    const int x1 = std::min(clip_.x + clip_.w, r.x + r.w);
    const int y1 = std::min(clip_.y + clip_.h, r.y + r.h);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            if (insideRoundedRect(x, y, r, radius)) {
                blendPixel(x, y, argb);
            }
        }
    }
}

void Canvas::drawRoundedBorder(Rect r, int radius, std::uint32_t argb) {
    if (r.w <= 2 || r.h <= 2) {
        return;
    }
    const Rect inner{r.x + 1, r.y + 1, r.w - 2, r.h - 2};
    const int x0 = std::max(clip_.x, r.x);
    const int y0 = std::max(clip_.y, r.y);
    const int x1 = std::min(clip_.x + clip_.w, r.x + r.w);
    const int y1 = std::min(clip_.y + clip_.h, r.y + r.h);
    const int innerRad = std::max(0, radius - 1);

    // Only iterate near edges for speed
    for (int y = y0; y < y1; ++y) {
        const bool middleY = (y >= r.y + radius + 1 && y < r.y + r.h - radius - 1);
        if (middleY) {
            blendPixel(r.x, y, argb);
            blendPixel(r.x + r.w - 1, y, argb);
            continue;
        }
        for (int x = x0; x < x1; ++x) {
            if (insideRoundedRect(x, y, r, radius) && !insideRoundedRect(x, y, inner, innerRad)) {
                blendPixel(x, y, argb);
            }
        }
    }
}

void Canvas::drawDropShadow(Rect r, int spread) {
    for (int i = spread; i >= 1; --i) {
        const std::uint8_t alpha = static_cast<std::uint8_t>((18 * (spread - i + 1)) / std::max(1, spread));
        const Rect sr{r.x - i, r.y - i + 4, r.w + i * 2, r.h + i * 2};
        drawRectBorder(sr, rgba(0, 0, 0, alpha), 1);
    }
}

void Canvas::fillGradientV(Rect r, std::uint32_t topColor, std::uint32_t bottomColor) {
    if (r.w <= 0 || r.h <= 0) {
        return;
    }
    const int x0 = std::max(clip_.x, r.x);
    const int y0 = std::max(clip_.y, r.y);
    const int x1 = std::min(clip_.x + clip_.w, r.x + r.w);
    const int y1 = std::min(clip_.y + clip_.h, r.y + r.h);
    const int den = std::max(1, r.h - 1);
    for (int y = y0; y < y1; ++y) {
        const std::uint32_t c = lerpColor(topColor, bottomColor, y - r.y, den);
        auto* row = pixels_.data() + static_cast<std::size_t>(y) * width_;
        std::fill(row + x0, row + x1, c);
    }
}

void Canvas::fillGradientH(Rect r, std::uint32_t leftColor, std::uint32_t rightColor) {
    if (r.w <= 0 || r.h <= 0) {
        return;
    }
    const int x0 = std::max(clip_.x, r.x);
    const int y0 = std::max(clip_.y, r.y);
    const int x1 = std::min(clip_.x + clip_.w, r.x + r.w);
    const int y1 = std::min(clip_.y + clip_.h, r.y + r.h);
    const int den = std::max(1, r.w - 1);
    for (int y = y0; y < y1; ++y) {
        auto* row = pixels_.data() + static_cast<std::size_t>(y) * width_;
        for (int x = x0; x < x1; ++x) {
            row[x] = lerpColor(leftColor, rightColor, x - r.x, den);
        }
    }
}

void Canvas::drawLine(int x0, int y0, int x1, int y1, std::uint32_t color) {
    int dx = std::abs(x1 - x0);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -std::abs(y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (true) {
        blendPixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void Canvas::drawText(int x, int y, std::string_view text, std::uint32_t color, int scale) {
    const int sc = std::clamp(scale, 1, 4);
    int cx = x;
    for (char ch : text) {
        if (ch == '\n') {
            cx = x;
            y += (hal::kGlyphHeight + 3) * sc;
            continue;
        }
        const auto idx = static_cast<unsigned char>(ch) & 0x7Fu;
        const auto& glyph = hal::kFont8x8[idx];
        if (cx + hal::kGlyphWidth * sc >= clip_.x && cx < clip_.x + clip_.w &&
            y + hal::kGlyphHeight * sc >= clip_.y && y < clip_.y + clip_.h) {
            for (int ly = 0; ly < hal::kGlyphHeight; ++ly) {
                const std::uint8_t row = glyph[static_cast<std::size_t>(ly)];
                for (int lx = 0; lx < hal::kGlyphWidth; ++lx) {
                    if (((row >> lx) & 1u) != 0u) {
                        for (int sy = 0; sy < sc; ++sy) {
                            for (int sx = 0; sx < sc; ++sx) {
                                blendPixel(cx + lx * sc + sx, y + ly * sc + sy, color);
                            }
                        }
                    }
                }
            }
        }
        cx += hal::kGlyphWidth * sc;
    }
}

void Canvas::drawTextCentered(Rect r, std::string_view text, std::uint32_t color, int scale) {
    const int sc = std::clamp(scale, 1, 4);
    const int tw = static_cast<int>(text.size()) * hal::kGlyphWidth * sc;
    const int th = hal::kGlyphHeight * sc;
    const int tx = r.x + (r.w - tw) / 2;
    const int ty = r.y + (r.h - th) / 2;
    drawText(tx, ty, text, color, sc);
}

void Canvas::drawAppIcon(int x, int y, int size, IconKind kind, std::uint32_t accentColor) {
    const Rect box{x, y, size, size};
    switch (kind) {
    case IconKind::Terminal:
        fillRoundedRect(box, 8, rgba(17, 24, 39, 245));
        drawRoundedBorder(box, 8, accentColor);
        drawText(x + size / 5, y + size / 3, ">_", accentColor, size >= 40 ? 2 : 1);
        break;

    case IconKind::Files:
        fillRoundedRect(box, 8, rgba(30, 58, 138, 235));
        drawRoundedBorder(box, 8, rgba(96, 165, 250, 255));
        fillRoundedRect(Rect{x + 6, y + 8, size / 2 - 2, 6}, 2, rgba(250, 204, 21, 255));
        fillRoundedRect(Rect{x + 6, y + 12, size - 12, size - 18}, 4, rgba(251, 191, 36, 255));
        break;

    case IconKind::SysMonitor:
        fillRoundedRect(box, 8, rgba(6, 78, 59, 235));
        drawRoundedBorder(box, 8, rgba(52, 211, 153, 255));
        drawLine(x + 6, y + size / 2 + 4, x + size / 3, y + size / 2 + 4, rgba(74, 222, 128, 255));
        drawLine(x + size / 3, y + size / 2 + 4, x + size / 2 - 2, y + 9, rgba(74, 222, 128, 255));
        drawLine(x + size / 2 - 2, y + 9, x + (size * 2) / 3, y + size - 9, rgba(74, 222, 128, 255));
        drawLine(x + (size * 2) / 3, y + size - 9, x + size - 6, y + size / 2, rgba(74, 222, 128, 255));
        break;

    case IconKind::Notepad:
        fillRoundedRect(box, 8, rgba(30, 41, 59, 240));
        drawRoundedBorder(box, 8, rgba(148, 163, 184, 255));
        fillRoundedRect(Rect{x + 8, y + 6, size - 16, size - 12}, 3, rgba(248, 250, 252, 255));
        fillRect(Rect{x + 11, y + 12, size - 22, 2}, rgba(59, 130, 246, 255));
        fillRect(Rect{x + 11, y + 17, size - 24, 2}, rgba(100, 116, 139, 255));
        fillRect(Rect{x + 11, y + 22, size - 26, 2}, rgba(100, 116, 139, 255));
        break;

    case IconKind::Calculator:
        fillRoundedRect(box, 8, rgba(88, 28, 135, 235));
        drawRoundedBorder(box, 8, rgba(192, 132, 252, 255));
        drawTextCentered(box, "+=", rgba(243, 232, 255, 255), size >= 40 ? 2 : 1);
        break;

    case IconKind::PixelArt:
        fillRoundedRect(box, 8, rgba(124, 45, 18, 235));
        drawRoundedBorder(box, 8, rgba(251, 146, 60, 255));
        fillRect(Rect{x + 8, y + 8, 8, 8}, rgba(248, 113, 113, 255));
        fillRect(Rect{x + 18, y + 8, 8, 8}, rgba(74, 222, 128, 255));
        fillRect(Rect{x + 8, y + 18, 8, 8}, rgba(56, 189, 248, 255));
        fillRect(Rect{x + 18, y + 18, 8, 8}, rgba(250, 204, 21, 255));
        break;

    case IconKind::Settings:
        fillRoundedRect(box, 8, rgba(39, 39, 42, 240));
        drawRoundedBorder(box, 8, accentColor);
        drawTextCentered(box, "*", accentColor, size >= 40 ? 2 : 1);
        break;
    }
}

} // namespace saynaa::gui
