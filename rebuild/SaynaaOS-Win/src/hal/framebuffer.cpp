#include "saynaa/hal/framebuffer.hpp"
#include "saynaa/hal/font8x8.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>

namespace saynaa::hal {

namespace {

#pragma pack(push, 1)
struct BmpFileHeader {
    std::uint16_t bfType{0x4D42}; // "BM"
    std::uint32_t bfSize{0};
    std::uint16_t bfReserved1{0};
    std::uint16_t bfReserved2{0};
    std::uint32_t bfOffBits{54};
};

struct BmpInfoHeader {
    std::uint32_t biSize{40};
    std::int32_t  biWidth{0};
    std::int32_t  biHeight{0};
    std::uint16_t biPlanes{1};
    std::uint16_t biBitCount{32};
    std::uint32_t biCompression{0};
    std::uint32_t biSizeImage{0};
    std::int32_t  biXPelsPerMeter{3780};
    std::int32_t  biYPelsPerMeter{3780};
    std::uint32_t biClrUsed{0};
    std::uint32_t biClrImportant{0};
};
#pragma pack(pop)

static_assert(sizeof(BmpFileHeader) == 14, "BmpFileHeader must be 14 bytes");
static_assert(sizeof(BmpInfoHeader) == 40, "BmpInfoHeader must be 40 bytes");

void renderStringDirect(
    std::vector<std::uint32_t>& px,
    std::uint32_t fbW,
    std::uint32_t fbH,
    int x,
    int y,
    std::string_view str,
    std::uint32_t fg,
    int scale) {
    int cx = x;
    for (char ch : str) {
        const auto idx = static_cast<unsigned char>(ch) & 0x7Fu;
        const auto& glyph = kFont8x8[idx];
        for (int ly = 0; ly < kGlyphHeight; ++ly) {
            const std::uint8_t row = glyph[static_cast<std::size_t>(ly)];
            for (int lx = 0; lx < kGlyphWidth; ++lx) {
                if (((row >> lx) & 1u) != 0u) {
                    for (int sy = 0; sy < scale; ++sy) {
                        for (int sx = 0; sx < scale; ++sx) {
                            const int pxX = cx + lx * scale + sx;
                            const int pxY = y + ly * scale + sy;
                            if (pxX >= 0 && pxY >= 0 &&
                                static_cast<std::uint32_t>(pxX) < fbW &&
                                static_cast<std::uint32_t>(pxY) < fbH) {
                                px[static_cast<std::size_t>(pxY) * fbW + static_cast<std::size_t>(pxX)] = fg;
                            }
                        }
                    }
                }
            }
        }
        cx += kGlyphWidth * scale;
    }
}

} // namespace

Framebuffer::Framebuffer(std::uint32_t width, std::uint32_t height)
    : width_(width),
      height_(height),
      pixels_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), vgaToColor(0)) {
    clearUnlocked();
}

void Framebuffer::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    clearUnlocked();
    revision_.fetch_add(1, std::memory_order_release);
}

void Framebuffer::clearUnlocked() {
    externalFrameActive_ = false;
    std::fill(pixels_.begin(), pixels_.end(), bgColor_);
    drawHeaderBannerUnlocked();
    posX_ = marginX_;
    posY_ = topBarHeight_ + 10;
}

void Framebuffer::drawHeaderBannerUnlocked() {
    const std::uint32_t barBg = 0xFF151C28u;
    for (int y = 0; y < topBarHeight_ && static_cast<std::uint32_t>(y) < height_; ++y) {
        for (std::uint32_t x = 0; x < width_; ++x) {
            pixels_[static_cast<std::size_t>(y) * width_ + x] = barBg;
        }
    }
    if (static_cast<std::uint32_t>(topBarHeight_) < height_) {
        for (std::uint32_t x = 0; x < width_; ++x) {
            pixels_[static_cast<std::size_t>(topBarHeight_) * width_ + x] = accentColor_;
        }
    }

    renderStringDirect(
        pixels_,
        width_,
        height_,
        12,
        10,
        "SAYNAA OS v0.2.0  |  VBE 1280x720x32  |  Classic Console Mode",
        0xFFE2E8F0u,
        1);

    const std::string_view hint = "F2: Graphical Desktop  |  F11: Fullscreen";
    const int hintWidth = static_cast<int>(hint.size()) * kGlyphWidth;
    if (static_cast<int>(width_) > hintWidth + 16) {
        renderStringDirect(
            pixels_,
            width_,
            height_,
            static_cast<int>(width_) - hintWidth - 12,
            10,
            hint,
            accentColor_,
            1);
    }
}

void Framebuffer::setTextColor(std::uint32_t fg, std::uint32_t bg) {
    std::lock_guard<std::mutex> lock(mutex_);
    fgColor_ = fg;
    bgColor_ = bg;
    revision_.fetch_add(1, std::memory_order_release);
}

void Framebuffer::applyTheme(ColorTheme theme) {
    std::lock_guard<std::mutex> lock(mutex_);
    switch (theme) {
    case ColorTheme::ClassicWhite:
        fgColor_ = 0xFFF8FAFCu;
        bgColor_ = 0xFF0C1017u;
        accentColor_ = 0xFF06B6D4u;
        break;
    case ColorTheme::PhosphorGreen:
        fgColor_ = 0xFF4ADE80u;
        bgColor_ = 0xFF07120Bu;
        accentColor_ = 0xFF22C55Eu;
        break;
    case ColorTheme::AmberRetro:
        fgColor_ = 0xFFFBBF24u;
        bgColor_ = 0xFF140E05u;
        accentColor_ = 0xFFF59E0Bu;
        break;
    case ColorTheme::RivaCyan:
        fgColor_ = 0xFF67E8F9u;
        bgColor_ = 0xFF08141Eu;
        accentColor_ = 0xFF38BDF8u;
        break;
    }
    drawHeaderBannerUnlocked();
    revision_.fetch_add(1, std::memory_order_release);
}

void Framebuffer::setFontScale(int scale) {
    std::lock_guard<std::mutex> lock(mutex_);
    fontScale_ = std::clamp(scale, 1, 3);
    clearUnlocked();
    revision_.fetch_add(1, std::memory_order_release);
}

int Framebuffer::fontScale() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return fontScale_;
}

void Framebuffer::drawPixel(int x, int y, std::uint32_t color) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (x >= 0 && y >= 0 &&
        static_cast<std::uint32_t>(x) < width_ &&
        static_cast<std::uint32_t>(y) < height_) {
        pixels_[static_cast<std::size_t>(y) * width_ + static_cast<std::size_t>(x)] = color;
        revision_.fetch_add(1, std::memory_order_release);
    }
}

void Framebuffer::drawRect(int x, int y, int w, int h, std::uint32_t color) {
    std::lock_guard<std::mutex> lock(mutex_);
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(static_cast<int>(width_), x + w);
    const int y1 = std::min(static_cast<int>(height_), y + h);
    for (int py = y0; py < y1; ++py) {
        auto* row = pixels_.data() + static_cast<std::size_t>(py) * width_;
        for (int px = x0; px < x1; ++px) {
            row[px] = color;
        }
    }
    revision_.fetch_add(1, std::memory_order_release);
}

void Framebuffer::drawLineHor(int x, int y, int w, std::uint32_t color) {
    drawRect(x, y, w, 1, color);
}

void Framebuffer::drawLineVer(int x, int y, int h, std::uint32_t color) {
    drawRect(x, y, 1, h, color);
}

void Framebuffer::scrollUpUnlocked(int pixelRows) {
    const int scrollTop = topBarHeight_ + 2;
    const int usableHeight = static_cast<int>(height_) - scrollTop;
    if (pixelRows <= 0 || usableHeight <= 0) {
        return;
    }
    if (pixelRows >= usableHeight) {
        for (int y = scrollTop; y < static_cast<int>(height_); ++y) {
            auto* row = pixels_.data() + static_cast<std::size_t>(y) * width_;
            std::fill(row, row + width_, bgColor_);
        }
        posY_ = scrollTop + 8;
        return;
    }

    const int copyRows = usableHeight - pixelRows;
    std::memmove(
        pixels_.data() + static_cast<std::size_t>(scrollTop) * width_,
        pixels_.data() + static_cast<std::size_t>(scrollTop + pixelRows) * width_,
        static_cast<std::size_t>(copyRows) * width_ * sizeof(std::uint32_t));

    for (int y = scrollTop + copyRows; y < static_cast<int>(height_); ++y) {
        auto* row = pixels_.data() + static_cast<std::size_t>(y) * width_;
        std::fill(row, row + width_, bgColor_);
    }
    posY_ -= pixelRows;
}

void Framebuffer::renderGlyphUnlocked(char c) {
    const auto idx = static_cast<unsigned char>(c) & 0x7Fu;
    const auto& bitmap = kFont8x8[idx];
    const int lineHeight = (kGlyphHeight + 2) * fontScale_;

    if (posY_ + lineHeight > static_cast<int>(height_) - 6) {
        scrollUpUnlocked(lineHeight);
    }

    for (int ly = 0; ly < kGlyphHeight; ++ly) {
        const std::uint8_t row = bitmap[static_cast<std::size_t>(ly)];
        for (int lx = 0; lx < kGlyphWidth; ++lx) {
            const std::uint32_t color = (((row >> lx) & 1u) != 0u) ? fgColor_ : bgColor_;
            for (int sy = 0; sy < fontScale_; ++sy) {
                for (int sx = 0; sx < fontScale_; ++sx) {
                    const int pxX = posX_ + lx * fontScale_ + sx;
                    const int pxY = posY_ + ly * fontScale_ + sy;
                    if (pxX >= 0 && pxY >= 0 &&
                        static_cast<std::uint32_t>(pxX) < width_ &&
                        static_cast<std::uint32_t>(pxY) < height_) {
                        pixels_[static_cast<std::size_t>(pxY) * width_ + static_cast<std::size_t>(pxX)] = color;
                    }
                }
            }
        }
    }
}

void Framebuffer::putChar(char c) {
    std::function<void(char)> cbCopy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cbCopy = echoCallback_;

        const int charW = kGlyphWidth * fontScale_;
        const int lineH = (kGlyphHeight + 2) * fontScale_;

        if (c == '\f') {
            clearUnlocked();
        } else if (c == '\n') {
            posX_ = marginX_;
            posY_ += lineH;
            if (posY_ + lineH > static_cast<int>(height_) - 6) {
                scrollUpUnlocked(lineH);
            }
        } else if (c == '\r') {
            posX_ = marginX_;
        } else if (c == '\t') {
            for (int i = 0; i < 4; ++i) {
                renderGlyphUnlocked(' ');
                posX_ += charW;
                if (posX_ + charW >= static_cast<int>(width_) - marginX_) {
                    posX_ = marginX_;
                    posY_ += lineH;
                }
            }
        } else if (c == '\b') {
            if (posX_ >= marginX_ + charW) {
                posX_ -= charW;
                for (int ly = 0; ly < kGlyphHeight * fontScale_; ++ly) {
                    for (int lx = 0; lx < charW; ++lx) {
                        const int pxX = posX_ + lx;
                        const int pxY = posY_ + ly;
                        if (pxX >= 0 && pxY >= 0 &&
                            static_cast<std::uint32_t>(pxX) < width_ &&
                            static_cast<std::uint32_t>(pxY) < height_) {
                            pixels_[static_cast<std::size_t>(pxY) * width_ + static_cast<std::size_t>(pxX)] = bgColor_;
                        }
                    }
                }
            }
        } else if (static_cast<unsigned char>(c) >= 32u) {
            renderGlyphUnlocked(c);
            posX_ += charW;
            if (posX_ + charW >= static_cast<int>(width_) - marginX_) {
                posX_ = marginX_;
                posY_ += lineH;
                if (posY_ + lineH > static_cast<int>(height_) - 6) {
                    scrollUpUnlocked(lineH);
                }
            }
        }

        revision_.fetch_add(1, std::memory_order_release);
    }

    if (cbCopy) {
        cbCopy(c);
    }
}

void Framebuffer::write(std::string_view text) {
    for (char c : text) {
        putChar(c);
    }
}

void Framebuffer::setEchoCallback(std::function<void(char)> cb) {
    std::lock_guard<std::mutex> lock(mutex_);
    echoCallback_ = std::move(cb);
}

void Framebuffer::snapshotPixels(std::vector<std::uint32_t>& out, bool drawCursor) const {
    std::lock_guard<std::mutex> lock(mutex_);
    out = pixels_;

    if (drawCursor && !externalFrameActive_) {
        const int curW = kGlyphWidth * fontScale_;
        const int curH = std::max(2, fontScale_ * 2);
        const int curY = posY_ + (kGlyphHeight * fontScale_) - curH;
        for (int dy = 0; dy < curH; ++dy) {
            for (int dx = 0; dx < curW; ++dx) {
                const int pxX = posX_ + dx;
                const int pxY = curY + dy;
                if (pxX >= 0 && pxY >= 0 &&
                    static_cast<std::uint32_t>(pxX) < width_ &&
                    static_cast<std::uint32_t>(pxY) < height_) {
                    out[static_cast<std::size_t>(pxY) * width_ + static_cast<std::size_t>(pxX)] = accentColor_;
                }
            }
        }
    }
}

void Framebuffer::presentExternalFrame(const std::vector<std::uint32_t>& framePixels) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (framePixels.size() == pixels_.size()) {
        externalFrameActive_ = true;
        std::memcpy(pixels_.data(), framePixels.data(), pixels_.size() * sizeof(std::uint32_t));
        revision_.fetch_add(1, std::memory_order_release);
    }
}

bool Framebuffer::saveBmp(const std::string& filePath) const {
    std::vector<std::uint32_t> snap;
    snapshotPixels(snap, true);

    std::ofstream out(filePath, std::ios::binary);
    if (!out) {
        return false;
    }

    const std::uint32_t imageBytes = width_ * height_ * 4u;
    BmpFileHeader fh{};
    fh.bfSize = sizeof(BmpFileHeader) + sizeof(BmpInfoHeader) + imageBytes;
    fh.bfOffBits = sizeof(BmpFileHeader) + sizeof(BmpInfoHeader);

    BmpInfoHeader ih{};
    ih.biWidth = static_cast<std::int32_t>(width_);
    // Negative height = top-down DIB matching our top-to-bottom framebuffer scanline order
    ih.biHeight = -static_cast<std::int32_t>(height_);
    ih.biSizeImage = imageBytes;

    out.write(reinterpret_cast<const char*>(&fh), sizeof(fh));
    out.write(reinterpret_cast<const char*>(&ih), sizeof(ih));
    out.write(reinterpret_cast<const char*>(snap.data()), static_cast<std::streamsize>(imageBytes));
    return out.good();
}

} // namespace saynaa::hal
