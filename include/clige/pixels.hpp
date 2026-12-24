// Pixels: a finer drawing grid for smooth shapes.

#pragma once

#include <initializer_list>
#include <optional>
#include <span>

#include <clige/color.hpp>
#include <clige/core.hpp>
#include <clige/input.hpp>

namespace clige {

/// A pixel grid laid over a canvas. Get one from `canvas.pixels()`.
///
///     auto px = screen.pixels();
///     px.circle(60, 20, 12, Color::red);
///
/// Coordinates are in pixels, with (0, 0) at the top-left corner. It is a
/// cheap handle: make a new one whenever you need it.
class Pixels {
public:
    /// Size in pixels.
    int width() const noexcept { return this->_area.width * (this->_mode == PixelMode::braille ? 2 : 1); }
    int height() const noexcept { return this->_area.height * (this->_mode == PixelMode::braille ? 4 : 2); }

    PixelMode mode() const noexcept { return this->_mode; }

    /// Which pixel of this grid a mouse event happened on - or nothing when
    /// it happened outside of the grid, or is not a mouse event at all.
    ///
    ///     if (auto at = px.where(*event)) px.point(at->x, at->y, Color::red);
    ///
    /// A terminal normally only says which cell the pointer is in, and then
    /// this is the pixel in the middle of that cell. After
    /// `screen.mouse_precise()` succeeded it is the pixel under the pointer.
    std::optional<Point> where(const Event& event) const noexcept;

    void point(int x, int y, Color color);
    void line(int x0, int y0, int x1, int y1, Color color);

    void rect(int x, int y, int w, int h, Color color);
    void fill_rect(int x, int y, int w, int h, Color color);

    void circle(int cx, int cy, int r, Color color);
    void fill_circle(int cx, int cy, int r, Color color);

    void ellipse(int cx, int cy, int rx, int ry, Color color);
    void fill_ellipse(int cx, int cy, int rx, int ry, Color color);

    void triangle(int x0, int y0, int x1, int y1, int x2, int y2, Color color);
    void fill_triangle(int x0, int y0, int x1, int y1, int x2, int y2, Color color);

    void polygon(std::span<const Point> points, Color color);
    void fill_polygon(std::span<const Point> points, Color color);

    /// So you can write `px.polygon({{0, 0}, {8, 0}, {4, 6}}, Color::red)`.
    void polygon(std::initializer_list<Point> points, Color color) {
        this->polygon(std::span<const Point>(points.begin(), points.size()), color);
    }
    void fill_polygon(std::initializer_list<Point> points, Color color) {
        this->fill_polygon(std::span<const Point>(points.begin(), points.size()), color);
    }

private:
    friend class Canvas;

    Pixels(detail::Area area, PixelMode mode) noexcept : _area(area), _mode(mode) {}

    detail::Area _area;
    PixelMode _mode;
};

}  // namespace clige
