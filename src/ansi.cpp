#include "ansi.hpp"

#include <algorithm>
#include <cstdlib>

#include "unicode.hpp"

namespace clige::detail {

namespace {

std::string_view env(const char* name) noexcept {
    const char* value = std::getenv(name);
    return value != nullptr ? std::string_view(value) : std::string_view();
}

bool contains(std::string_view text, std::string_view part) noexcept {
    return text.find(part) != std::string_view::npos;
}

int distance(Color a, Color b) noexcept {
    const int dr = a.r - b.r;
    const int dg = a.g - b.g;
    const int db = a.b - b.b;
    return dr * dr + dg * dg + db * db;
}

// The 16 classic colors as xterm shows them.
constexpr Color ansi16_palette[16] = {
    {0, 0, 0},       {205, 0, 0},   {0, 205, 0},   {205, 205, 0},
    {0, 0, 238},     {205, 0, 205}, {0, 205, 205}, {229, 229, 229},
    {127, 127, 127}, {255, 0, 0},   {0, 255, 0},   {255, 255, 0},
    {92, 92, 255},   {255, 0, 255}, {0, 255, 255}, {255, 255, 255},
};

// The six brightness steps of the 6 x 6 x 6 color cube in the 256 palette.
constexpr int cube_levels[6] = {0, 95, 135, 175, 215, 255};

int nearest_cube_level(int value) noexcept {
    int best = 0;
    for (int i = 1; i < 6; ++i) {
        if (std::abs(cube_levels[i] - value) < std::abs(cube_levels[best] - value)) best = i;
    }
    return best;
}

void append_number(std::string& out, int value) {
    out += std::to_string(value);
}

void append_color(std::string& out, Color color, bool background, ColorMode mode) {
    switch (mode) {
        case ColorMode::truecolor:
            out += background ? ";48;2;" : ";38;2;";
            append_number(out, color.r);
            out += ';';
            append_number(out, color.g);
            out += ';';
            append_number(out, color.b);
            break;
        case ColorMode::ansi256:
            out += background ? ";48;5;" : ";38;5;";
            append_number(out, to_ansi256(color));
            break;
        case ColorMode::ansi16: {
            const int index = to_ansi16(color);
            const int base = index < 8 ? (background ? 40 : 30) : (background ? 100 : 90);
            out += ';';
            append_number(out, base + index % 8);
            break;
        }
        case ColorMode::mono:
        case ColorMode::plain:
            break;
    }
}

void append_move(std::string& out, int x, int y) {
    out += "\x1b[";
    append_number(out, y + 1);
    out += ';';
    append_number(out, x + 1);
    out += 'H';
}

}  // namespace

Environment read_environment() noexcept {
    return {env("NO_COLOR"), env("COLORTERM"), env("TERM"), env("WT_SESSION")};
}

ColorMode detect_color_mode(bool is_terminal, const Environment& e) noexcept {
    if (!is_terminal || e.term == "dumb") return ColorMode::plain;
    if (!e.no_color.empty()) return ColorMode::mono;

    if (e.colorterm == "truecolor" || e.colorterm == "24bit") return ColorMode::truecolor;
    if (!e.wt_session.empty()) return ColorMode::truecolor;  // Windows Terminal
    for (std::string_view name : {"direct", "truecolor", "kitty", "alacritty", "foot", "wezterm", "ghostty"}) {
        if (contains(e.term, name)) return ColorMode::truecolor;
    }

    if (contains(e.term, "256")) return ColorMode::ansi256;
    return ColorMode::ansi16;
}

int to_ansi256(Color color) noexcept {
    // Best match in the color cube...
    const int r = nearest_cube_level(color.r);
    const int g = nearest_cube_level(color.g);
    const int b = nearest_cube_level(color.b);
    const Color cube{static_cast<std::uint8_t>(cube_levels[r]), static_cast<std::uint8_t>(cube_levels[g]),
                     static_cast<std::uint8_t>(cube_levels[b])};

    // ...against the best match on the 24-step gray ramp (8, 18, ..., 238).
    const int average = (color.r + color.g + color.b) / 3;
    const int step = std::clamp((average - 8 + 5) / 10, 0, 23);
    const auto level = static_cast<std::uint8_t>(8 + 10 * step);
    const Color gray{level, level, level};

    if (distance(color, gray) < distance(color, cube)) return 232 + step;
    return 16 + 36 * r + 6 * g + b;
}

int to_ansi16(Color color) noexcept {
    int best = 0;
    for (int i = 1; i < 16; ++i) {
        if (distance(color, ansi16_palette[i]) < distance(color, ansi16_palette[best])) best = i;
    }
    return best;
}

void append_style(std::string& out, const Style& style, ColorMode mode) {
    if (mode == ColorMode::plain) return;

    out += "\x1b[0";
    if (style.bold) out += ";1";
    if (style.dim) out += ";2";
    if (style.italic) out += ";3";
    if (style.underline) out += ";4";
    if (style.reverse) out += ";7";
    if (style.strike) out += ";9";
    if (style.fg) append_color(out, *style.fg, false, mode);
    if (style.bg) append_color(out, *style.bg, true, mode);
    out += 'm';
}

void render_frame(const Grid* previous, const Grid& next, ColorMode mode, std::string& out) {
    static const Cell empty{};
    const Style plain_style{};

    const bool from_nothing =
        previous == nullptr || previous->width != next.width || previous->height != next.height;
    if (from_nothing) out += "\x1b[0m\x1b[2J";

    // Where the terminal's cursor is and which style it is using, as far as
    // we know. A frame always starts and ends in the plain style.
    Style pen{};
    int cursor_x = -1;
    int cursor_y = -1;

    for (int y = 0; y < next.height; ++y) {
        for (int x = 0; x < next.width; ++x) {
            const Cell& cell = next.at(x, y);
            if (cell.ch == wide_tail) continue;
            if (cell == (from_nothing ? empty : previous->at(x, y))) continue;

            if (cursor_x != x || cursor_y != y) append_move(out, x, y);
            if (!(pen == cell.style)) {
                append_style(out, cell.style, mode);
                pen = cell.style;
            }
            append_utf8(out, cell.ch);

            cursor_x = x + char_width(cell.ch);
            cursor_y = y;
            // At the right edge terminals disagree on where the cursor ends up.
            if (cursor_x >= next.width) cursor_x = -1;
        }
    }

    if (!(pen == plain_style)) out += "\x1b[0m";
}

void render_rows(const Grid& grid, ColorMode mode, std::string& out) {
    static const Cell empty{};
    const Style plain_style{};

    for (int y = 0; y < grid.height; ++y) {
        // Nothing is printed for the empty cells at the end of a row.
        int end = grid.width;
        while (end > 0 && grid.at(end - 1, y) == empty) --end;

        Style pen{};
        for (int x = 0; x < end; ++x) {
            const Cell& cell = grid.at(x, y);
            if (cell.ch == wide_tail) continue;
            if (!(pen == cell.style)) {
                append_style(out, cell.style, mode);
                pen = cell.style;
            }
            append_utf8(out, cell.ch);
        }
        if (mode != ColorMode::plain && !(pen == plain_style)) out += "\x1b[0m";
        out += '\n';
    }
}

}  // namespace clige::detail
