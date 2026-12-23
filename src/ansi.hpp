// Internal: turning cells into the bytes a terminal understands.

#pragma once

#include <string>
#include <string_view>

#include <clige/color.hpp>

#include "grid.hpp"

namespace clige::detail {

// How much the output device can show.
enum class ColorMode {
    plain,      // no escape codes at all (output is a file or a pipe)
    mono,       // bold, underline, ... but no colors (NO_COLOR)
    ansi16,     // the 16 classic colors
    ansi256,    // the 256-color palette
    truecolor,  // 24-bit color
};

// The environment variables that say what a terminal can do.
struct Environment {
    std::string_view no_color{};
    std::string_view colorterm{};
    std::string_view term{};
    std::string_view wt_session{};
};

Environment read_environment() noexcept;
ColorMode detect_color_mode(bool is_terminal, const Environment& env) noexcept;

// Nearest entry of the 256-color palette, and of the 16 classic colors.
int to_ansi256(Color color) noexcept;
int to_ansi16(Color color) noexcept;

// The escape code that switches the terminal to exactly this style.
void append_style(std::string& out, const Style& style, ColorMode mode);

// The bytes that turn a screen showing `previous` into one showing `next`.
// Only cells that differ are sent. Without a `previous` of the same size the
// screen is erased and drawn from nothing.
void render_frame(const Grid* previous, const Grid& next, ColorMode mode, std::string& out);

// The grid as ordinary lines of text, for printing into normal output.
void render_rows(const Grid& grid, ColorMode mode, std::string& out);

}  // namespace clige::detail
