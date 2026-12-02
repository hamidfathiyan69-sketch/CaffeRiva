#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace saynaa {

using SSize = std::int64_t;

inline constexpr std::uint32_t kDefaultFbWidth = 1280;
inline constexpr std::uint32_t kDefaultFbHeight = 720;
inline constexpr std::uint32_t kDefaultFbBpp = 32;
inline constexpr std::uint32_t kPageSize = 4096;
inline constexpr std::uint32_t kDefaultRamBytes = 32u * 1024u * 1024u; // 32 MiB simulated physical RAM
inline constexpr std::size_t kMaxPathLen = 256;
inline constexpr std::size_t kMaxNameLen = 128;

inline constexpr const char* kOsName = "Saynaa OS";
inline constexpr const char* kOsVersion = "0.2.0-desktop-cpp20";

struct ArgbColor {
    std::uint8_t a{0xFF};
    std::uint8_t r{0x00};
    std::uint8_t g{0x00};
    std::uint8_t b{0x00};

    [[nodiscard]] constexpr std::uint32_t toPixel() const noexcept {
        return (static_cast<std::uint32_t>(a) << 24u) |
               (static_cast<std::uint32_t>(r) << 16u) |
               (static_cast<std::uint32_t>(g) << 8u) |
               static_cast<std::uint32_t>(b);
    }
};

[[nodiscard]] constexpr std::uint32_t vgaToColor(std::uint8_t vga) noexcept {
    switch (vga & 0x0Fu) {
    case 0:  return 0xFF0C1017u; // Rich obsidian black (easier on desktop eyes than pure #000)
    case 1:  return 0xFF1E5AE8u; // Blue
    case 2:  return 0xFF23C55Eu; // Green
    case 3:  return 0xFF06B6D4u; // Cyan
    case 4:  return 0xFFEF4444u; // Red
    case 5:  return 0xFFD946EFu; // Magenta
    case 6:  return 0xFFB45309u; // Brown / Amber
    case 7:  return 0xFFD4D8E2u; // Light Gray
    case 8:  return 0xFF6B7280u; // Dark Gray
    case 9:  return 0xFF38BDF8u; // Light Blue
    case 10: return 0xFF4ADE80u; // Bright Green
    case 11: return 0xFF67E8F9u; // Bright Cyan
    case 12: return 0xFFF87171u; // Light Red
    case 13: return 0xFFF0ABFCu; // Pink / Bright Magenta
    case 14: return 0xFFFACC15u; // Yellow
    case 15: return 0xFFF8FAFCu; // Crisp White
    default: return 0xFF0C1017u;
    }
}

enum class ColorTheme : std::uint8_t {
    ClassicWhite = 0,
    PhosphorGreen = 1,
    AmberRetro = 2,
    RivaCyan = 3
};

enum NodeFlags : std::uint32_t {
    kNodeFile = 0x01u,
    kNodeDir  = 0x02u,
    kNodeDev  = 0x04u
};

} // namespace saynaa
