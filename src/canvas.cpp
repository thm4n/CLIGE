#include <clige/canvas.hpp>

#include <algorithm>
#include <cstdio>
#include <string>

#include "access.hpp"
#include "ansi.hpp"
#include "grid.hpp"
#include "raster.hpp"
#include "terminal.hpp"
#include "unicode.hpp"

namespace clige {

namespace {

struct BorderChars {
    char32_t horizontal, vertical;
    char32_t top_left, top_right, bottom_left, bottom_right;
};

constexpr BorderChars border_chars(Border border) noexcept {
    switch (border) {
        case Border::heavy:   return {U'━', U'┃', U'┏', U'┓', U'┗', U'┛'};
        case Border::double_: return {U'═', U'║', U'╔', U'╗', U'╚', U'╝'};
        case Border::rounded: return {U'─', U'│', U'╭', U'╮', U'╰', U'╯'};
        case Border::ascii:   return {U'-', U'|', U'+', U'+', U'+', U'+'};
        case Border::light:   break;
    }
    return {U'─', U'│', U'┌', U'┐', U'└', U'┘'};
}

// Where a split cuts a side that is `total` long: `n` from the start, or for
// a negative `n` that many from the end. Never outside 0 .. total.
int split_point(int n, int total) noexcept {
    const long long count = n;
    const long long from_start = count >= 0 ? count : total + count;
    return static_cast<int>(std::clamp<long long>(from_start, 0, total));
}

}  // namespace

// ---- Canvas: text and boxes ------------------------------------------------

void Canvas::clear() {
    detail::clear(this->_area);
}

void Canvas::put(int x, int y, char32_t ch, Style style) {
    detail::put(this->_area, x, y, ch, style);
}

void Canvas::text(int x, int y, std::string_view str, Style style) {
    if (y < 0 || y >= this->_area.height) return;

    long long column = x;
    std::size_t index = 0;
    while (index < str.size() && column < this->_area.width) {
        const char32_t ch = detail::decode_utf8(str, index);
        const int width = detail::char_width(ch);
        if (width == 0) continue;
        if (column >= 0) detail::put(this->_area, static_cast<int>(column), y, ch, style);
        column += width;
    }
}

void Canvas::hline(int x, int y, int length, Style style) {
    if (length <= 0) return;
    detail::raster::hspan(this->_area.width, this->_area.height, y, x, static_cast<long long>(x) + length - 1,
                          [&](int px, int py) { detail::put(this->_area, px, py, U'─', style); });
}

void Canvas::vline(int x, int y, int length, Style style) {
    if (length <= 0) return;
    detail::raster::vspan(this->_area.width, this->_area.height, x, y, static_cast<long long>(y) + length - 1,
                          [&](int px, int py) { detail::put(this->_area, px, py, U'│', style); });
}

void Canvas::box(int x, int y, int w, int h, Style style, Border border) {
    if (w <= 0 || h <= 0) return;

    const BorderChars chars = border_chars(border);
    const long long right = static_cast<long long>(x) + w - 1;
    const long long bottom = static_cast<long long>(y) + h - 1;

    const auto horizontal = [&](long long row, long long from, long long to) {
        detail::raster::hspan(this->_area.width, this->_area.height, row, from, to,
                              [&](int px, int py) { detail::put(this->_area, px, py, chars.horizontal, style); });
    };
    const auto vertical = [&](long long column, long long from, long long to) {
        detail::raster::vspan(this->_area.width, this->_area.height, column, from, to,
                              [&](int px, int py) { detail::put(this->_area, px, py, chars.vertical, style); });
    };
    const auto corner = [&](long long column, long long row, char32_t ch) {
        if (column < 0 || row < 0 || column >= this->_area.width || row >= this->_area.height) return;
        detail::put(this->_area, static_cast<int>(column), static_cast<int>(row), ch, style);
    };

    // Too thin for corners: just a line.
    if (h == 1) return horizontal(y, x, right);
    if (w == 1) return vertical(x, y, bottom);

    if (w > 2) {
        horizontal(y, x + 1LL, right - 1);
        horizontal(bottom, x + 1LL, right - 1);
    }
    if (h > 2) {
        vertical(x, y + 1LL, bottom - 1);
        vertical(right, y + 1LL, bottom - 1);
    }
    corner(x, y, chars.top_left);
    corner(right, y, chars.top_right);
    corner(x, bottom, chars.bottom_left);
    corner(right, bottom, chars.bottom_right);
}

void Canvas::draw(int x, int y, const Buffer& source) {
    const detail::Area& from = source._area;
    if (from.grid == nullptr || from.grid == this->_area.grid) return;

    static const detail::Cell empty{};

    // Only the part of the buffer that lands inside this canvas.
    const long long first_column = std::max<long long>(0, -static_cast<long long>(x));
    const long long last_column = std::min<long long>(from.width, static_cast<long long>(this->_area.width) - x);
    const long long first_row = std::max<long long>(0, -static_cast<long long>(y));
    const long long last_row = std::min<long long>(from.height, static_cast<long long>(this->_area.height) - y);

    for (long long row = first_row; row < last_row; ++row) {
        for (long long column = first_column; column < last_column; ++column) {
            const detail::Cell* cell = detail::peek(from, static_cast<int>(column), static_cast<int>(row));
            if (cell == nullptr || cell->ch == detail::wide_tail || *cell == empty) continue;
            detail::put(this->_area, static_cast<int>(x + column), static_cast<int>(y + row), cell->ch, cell->style);
        }
    }
}

// ---- Canvas: panes and pixels ----------------------------------------------

Pane Canvas::pane(int x, int y, int w, int h) {
    const long long left = std::max<long long>(x, 0);
    const long long top = std::max<long long>(y, 0);
    const long long right = std::min<long long>(static_cast<long long>(x) + w, this->_area.width);
    const long long bottom = std::min<long long>(static_cast<long long>(y) + h, this->_area.height);

    if (right <= left || bottom <= top) return Pane{detail::Area{this->_area.grid, this->_area.x, this->_area.y, 0, 0}};

    return Pane{detail::Area{
        this->_area.grid,
        this->_area.x + static_cast<int>(left),
        this->_area.y + static_cast<int>(top),
        static_cast<int>(right - left),
        static_cast<int>(bottom - top),
    }};
}

std::pair<Pane, Pane> Canvas::split_x(int n) {
    const int width = this->_area.width;
    const int height = this->_area.height;
    const int at = split_point(n, width);
    return {this->pane(0, 0, at, height), this->pane(at, 0, width - at, height)};
}

std::pair<Pane, Pane> Canvas::split_y(int n) {
    const int width = this->_area.width;
    const int height = this->_area.height;
    const int at = split_point(n, height);
    return {this->pane(0, 0, width, at), this->pane(0, at, width, height - at)};
}

Pixels Canvas::pixels(PixelMode mode) {
    return Pixels{this->_area, mode};
}

std::optional<Point> Canvas::where(const Event& event) const noexcept {
    if (event.mouse == Mouse::none) return std::nullopt;

    // The event is in screen cells; make it count from this canvas's corner.
    const long long x = static_cast<long long>(event.x) - this->_area.x;
    const long long y = static_cast<long long>(event.y) - this->_area.y;
    if (x < 0 || y < 0 || x >= this->_area.width || y >= this->_area.height) return std::nullopt;
    return Point{static_cast<int>(x), static_cast<int>(y)};
}

// ---- Canvas: shapes --------------------------------------------------------

void Canvas::point(int x, int y, char32_t ch, Style style) {
    detail::put(this->_area, x, y, ch, style);
}

void Canvas::line(int x0, int y0, int x1, int y1, char32_t ch, Style style) {
    detail::raster::line(this->_area.width, this->_area.height, x0, y0, x1, y1,
                         [&](int px, int py) { detail::put(this->_area, px, py, ch, style); });
}

void Canvas::rect(int x, int y, int w, int h, char32_t ch, Style style) {
    detail::raster::rect(this->_area.width, this->_area.height, x, y, w, h,
                         [&](int px, int py) { detail::put(this->_area, px, py, ch, style); });
}

void Canvas::fill_rect(int x, int y, int w, int h, char32_t ch, Style style) {
    detail::raster::fill_rect(this->_area.width, this->_area.height, x, y, w, h,
                              [&](int px, int py) { detail::put(this->_area, px, py, ch, style); });
}

void Canvas::circle(int cx, int cy, int r, char32_t ch, Style style) {
    detail::raster::ellipse(this->_area.width, this->_area.height, cx, cy, r, r,
                            [&](int px, int py) { detail::put(this->_area, px, py, ch, style); });
}

void Canvas::fill_circle(int cx, int cy, int r, char32_t ch, Style style) {
    detail::raster::fill_ellipse(this->_area.width, this->_area.height, cx, cy, r, r,
                                 [&](int px, int py) { detail::put(this->_area, px, py, ch, style); });
}

void Canvas::ellipse(int cx, int cy, int rx, int ry, char32_t ch, Style style) {
    detail::raster::ellipse(this->_area.width, this->_area.height, cx, cy, rx, ry,
                            [&](int px, int py) { detail::put(this->_area, px, py, ch, style); });
}

void Canvas::fill_ellipse(int cx, int cy, int rx, int ry, char32_t ch, Style style) {
    detail::raster::fill_ellipse(this->_area.width, this->_area.height, cx, cy, rx, ry,
                                 [&](int px, int py) { detail::put(this->_area, px, py, ch, style); });
}

void Canvas::triangle(int x0, int y0, int x1, int y1, int x2, int y2, char32_t ch, Style style) {
    detail::raster::triangle(this->_area.width, this->_area.height, x0, y0, x1, y1, x2, y2,
                             [&](int px, int py) { detail::put(this->_area, px, py, ch, style); });
}

void Canvas::fill_triangle(int x0, int y0, int x1, int y1, int x2, int y2, char32_t ch, Style style) {
    detail::raster::fill_triangle(this->_area.width, this->_area.height, x0, y0, x1, y1, x2, y2,
                                  [&](int px, int py) { detail::put(this->_area, px, py, ch, style); });
}

void Canvas::polygon(std::span<const Point> points, char32_t ch, Style style) {
    detail::raster::polygon(this->_area.width, this->_area.height, points,
                            [&](int px, int py) { detail::put(this->_area, px, py, ch, style); });
}

void Canvas::fill_polygon(std::span<const Point> points, char32_t ch, Style style) {
    detail::raster::fill_polygon(this->_area.width, this->_area.height, points,
                                 [&](int px, int py) { detail::put(this->_area, px, py, ch, style); });
}

// ---- Buffer ----------------------------------------------------------------

Buffer::Buffer(int width, int height) : _grid(std::make_unique<detail::Grid>(width, height)) {
    this->_area = detail::Area{this->_grid.get(), 0, 0, this->_grid->width, this->_grid->height};
}

Buffer::~Buffer() = default;

Buffer::Buffer(Buffer&& other) noexcept : Canvas(other), _grid(std::move(other._grid)) {
    other._area = {};
}

Buffer& Buffer::operator=(Buffer&& other) noexcept {
    if (this != &other) {
        this->_grid = std::move(other._grid);
        this->_area = other._area;
        other._area = {};
    }
    return *this;
}

// ---- free functions --------------------------------------------------------

void print(const Buffer& buffer) {
    const detail::Area& area = detail::Access::area(buffer);
    if (area.grid == nullptr) return;

    const detail::ColorMode mode =
        detail::detect_color_mode(detail::terminal::is_terminal(), detail::read_environment());

    std::string out;
    detail::render_rows(*area.grid, mode, out);
    std::fwrite(out.data(), 1, out.size(), stdout);
    std::fflush(stdout);
}

int text_width(std::string_view str) noexcept {
    int total = 0;
    std::size_t index = 0;
    while (index < str.size()) total += detail::char_width(detail::decode_utf8(str, index));
    return total;
}

std::string to_utf8(char32_t ch) {
    std::string text;
    if (ch == 0) return text;

    // Numbers that are not characters (too large, or half of a UTF-16 pair).
    const bool not_a_character = ch > 0x10FFFF || (ch >= 0xD800 && ch <= 0xDFFF);
    detail::append_utf8(text, not_a_character ? U'\uFFFD' : ch);
    return text;
}

}  // namespace clige
