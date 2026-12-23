// Colors and styles: how things look.

#pragma once

#include <cstdint>
#include <optional>

namespace clige {

struct Style;

/// A 24-bit color.
///
/// You always work in full color. CLIGE falls back to 256 or 16 colors by
/// itself when the terminal cannot show more.
///
///     Color::red
///     Color::rgb(255, 136, 0)
///     Color::hex(0x7FDBFF)
struct Color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;

    static constexpr Color rgb(std::uint8_t red, std::uint8_t green, std::uint8_t blue) noexcept {
        return {red, green, blue};
    }

    /// From a 0xRRGGBB number.
    static constexpr Color hex(std::uint32_t rrggbb) noexcept {
        return {
            static_cast<std::uint8_t>((rrggbb >> 16) & 0xFF),
            static_cast<std::uint8_t>((rrggbb >> 8) & 0xFF),
            static_cast<std::uint8_t>(rrggbb & 0xFF),
        };
    }

    static const Color black;
    static const Color white;
    static const Color gray;
    static const Color red;
    static const Color green;
    static const Color blue;
    static const Color yellow;
    static const Color cyan;
    static const Color magenta;
    static const Color orange;

    /// A color can be used anywhere a style is expected: it becomes the
    /// foreground color.
    constexpr operator Style() const noexcept;

    friend constexpr bool operator==(const Color&, const Color&) noexcept = default;
};

inline constexpr Color Color::black{0, 0, 0};
inline constexpr Color Color::white{255, 255, 255};
inline constexpr Color Color::gray{128, 128, 128};
inline constexpr Color Color::red{220, 50, 47};
inline constexpr Color Color::green{64, 192, 87};
inline constexpr Color Color::blue{38, 139, 210};
inline constexpr Color Color::yellow{250, 204, 21};
inline constexpr Color Color::cyan{42, 190, 200};
inline constexpr Color Color::magenta{211, 54, 130};
inline constexpr Color Color::orange{255, 136, 0};

/// How a cell is drawn. Name only the parts you care about:
///
///     {.fg = Color::black, .bg = Color::yellow, .bold = true}
///
/// A missing `fg` means the terminal's default text color. A missing `bg`
/// keeps the background that is already in the cell.
struct Style {
    std::optional<Color> fg{};
    std::optional<Color> bg{};
    bool bold = false;
    bool dim = false;
    bool italic = false;
    bool underline = false;
    bool reverse = false;
    bool strike = false;

    friend constexpr bool operator==(const Style&, const Style&) noexcept = default;
};

constexpr Color::operator Style() const noexcept {
    Style style;
    style.fg = *this;
    return style;
}

}  // namespace clige
