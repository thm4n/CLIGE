#include <clige/pixels.hpp>

#include <optional>

#include "grid.hpp"
#include "raster.hpp"

namespace clige {

namespace {

constexpr char32_t upper_half = U'▀';
constexpr char32_t lower_half = U'▄';
constexpr char32_t full_block = U'█';

constexpr char32_t braille_first = 0x2800;
constexpr char32_t braille_last = 0x28FF;

// Which braille dot is at (column, row) inside one cell.
constexpr unsigned char braille_dot[4][2] = {
    {0x01, 0x08},
    {0x02, 0x10},
    {0x04, 0x20},
    {0x40, 0x80},
};

// One cell holds two pixels, one above the other. The cell remembers them as
// a half-block character plus its foreground and background colors.
void set_half(const detail::Area& area, int x, int y, Color color) {
    const int cell_y = y / 2;
    const detail::Cell* cell = detail::peek(area, x, cell_y);
    if (cell == nullptr) return;

    // What the two pixels of this cell show right now.
    std::optional<Color> top;
    std::optional<Color> bottom;
    if (cell->ch == upper_half) {
        top = cell->style.fg;
        bottom = cell->style.bg;
    } else if (cell->ch == lower_half) {
        top = cell->style.bg;
        bottom = cell->style.fg;
    } else if (cell->ch == full_block) {
        top = bottom = cell->style.fg;
    } else {
        top = bottom = cell->style.bg;
    }

    (y % 2 == 0 ? top : bottom) = color;

    Style style;
    char32_t ch = upper_half;
    if (top && bottom && *top == *bottom) {
        ch = full_block;
        style.fg = top;
        style.bg = top;
    } else if (top) {
        style.fg = top;
        style.bg = bottom;
    } else {
        ch = lower_half;
        style.fg = bottom;
    }
    detail::put_exact(area, x, cell_y, ch, style);
}

// One cell holds 2 x 4 dots of a braille character, all in one color.
void set_braille(const detail::Area& area, int x, int y, Color color) {
    const int cell_x = x / 2;
    const int cell_y = y / 4;
    const detail::Cell* cell = detail::peek(area, cell_x, cell_y);
    if (cell == nullptr) return;

    char32_t ch = (cell->ch >= braille_first && cell->ch <= braille_last) ? cell->ch : braille_first;
    ch |= braille_dot[y % 4][x % 2];

    Style style;
    style.fg = color;
    style.bg = cell->style.bg;
    detail::put_exact(area, cell_x, cell_y, ch, style);
}

}  // namespace

void Pixels::point(int x, int y, Color color) {
    if (x < 0 || y < 0 || x >= this->width() || y >= this->height()) return;
    if (this->_mode == PixelMode::braille) {
        set_braille(this->_area, x, y, color);
    } else {
        set_half(this->_area, x, y, color);
    }
}

// Every shape is the shared algorithm plus "set this pixel".

void Pixels::line(int x0, int y0, int x1, int y1, Color color) {
    const auto plot = [&](int px, int py) { this->point(px, py, color); };
    detail::raster::line(this->width(), this->height(), x0, y0, x1, y1, plot);
}

void Pixels::rect(int x, int y, int w, int h, Color color) {
    const auto plot = [&](int px, int py) { this->point(px, py, color); };
    detail::raster::rect(this->width(), this->height(), x, y, w, h, plot);
}

void Pixels::fill_rect(int x, int y, int w, int h, Color color) {
    const auto plot = [&](int px, int py) { this->point(px, py, color); };
    detail::raster::fill_rect(this->width(), this->height(), x, y, w, h, plot);
}

void Pixels::circle(int cx, int cy, int r, Color color) {
    const auto plot = [&](int px, int py) { this->point(px, py, color); };
    detail::raster::ellipse(this->width(), this->height(), cx, cy, r, r, plot);
}

void Pixels::fill_circle(int cx, int cy, int r, Color color) {
    const auto plot = [&](int px, int py) { this->point(px, py, color); };
    detail::raster::fill_ellipse(this->width(), this->height(), cx, cy, r, r, plot);
}

void Pixels::ellipse(int cx, int cy, int rx, int ry, Color color) {
    const auto plot = [&](int px, int py) { this->point(px, py, color); };
    detail::raster::ellipse(this->width(), this->height(), cx, cy, rx, ry, plot);
}

void Pixels::fill_ellipse(int cx, int cy, int rx, int ry, Color color) {
    const auto plot = [&](int px, int py) { this->point(px, py, color); };
    detail::raster::fill_ellipse(this->width(), this->height(), cx, cy, rx, ry, plot);
}

void Pixels::triangle(int x0, int y0, int x1, int y1, int x2, int y2, Color color) {
    const auto plot = [&](int px, int py) { this->point(px, py, color); };
    detail::raster::triangle(this->width(), this->height(), x0, y0, x1, y1, x2, y2, plot);
}

void Pixels::fill_triangle(int x0, int y0, int x1, int y1, int x2, int y2, Color color) {
    const auto plot = [&](int px, int py) { this->point(px, py, color); };
    detail::raster::fill_triangle(this->width(), this->height(), x0, y0, x1, y1, x2, y2, plot);
}

void Pixels::polygon(std::span<const Point> points, Color color) {
    const auto plot = [&](int px, int py) { this->point(px, py, color); };
    detail::raster::polygon(this->width(), this->height(), points, plot);
}

void Pixels::fill_polygon(std::span<const Point> points, Color color) {
    const auto plot = [&](int px, int py) { this->point(px, py, color); };
    detail::raster::fill_polygon(this->width(), this->height(), points, plot);
}

}  // namespace clige
