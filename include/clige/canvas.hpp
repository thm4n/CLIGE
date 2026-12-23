// Canvas: anything you can draw on, plus the two canvases that are not the
// terminal itself - Pane (a part of another canvas) and Buffer (off-screen).

#pragma once

#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <clige/color.hpp>
#include <clige/core.hpp>
#include <clige/input.hpp>
#include <clige/pixels.hpp>

namespace clige {

class Pane;
class Buffer;

/// The common base of `Screen`, `Pane` and `Buffer`.
///
/// Coordinates are in character cells: x is the column, y is the row, and
/// (0, 0) is the top-left corner. Drawing outside the canvas is always safe;
/// the outside part is dropped.
///
/// Write your own drawing functions against `Canvas&` and they work on all
/// three.
class Canvas {
public:
    /// Size in cells.
    int width() const noexcept { return this->_area.width; }
    int height() const noexcept { return this->_area.height; }

    /// Reset every cell to an empty one.
    void clear();

    // ---- text and boxes ----------------------------------------------------

    /// One character.
    void put(int x, int y, char32_t ch, Style style = {});

    /// A line of UTF-8 text.
    void text(int x, int y, std::string_view str, Style style = {});

    /// Straight lines made of line-drawing characters: ─ and │.
    void hline(int x, int y, int length, Style style = {});
    void vline(int x, int y, int length, Style style = {});

    /// A border frame.
    void box(int x, int y, int w, int h, Style style = {}, Border border = Border::light);

    /// Stamp a buffer with its top-left corner at (x, y). Cells of the buffer
    /// that were never drawn are see-through.
    void draw(int x, int y, const Buffer& source);

    // ---- more than one drawing area ----------------------------------------

    /// A rectangular part of this canvas, with its own (0, 0). The part that
    /// would stick out of this canvas is cut off.
    Pane pane(int x, int y, int w, int h);

    /// Split into two panes: the first `n` columns (or rows) and the rest.
    /// A negative `n` is measured from the other edge.
    std::pair<Pane, Pane> split_x(int n);
    std::pair<Pane, Pane> split_y(int n);

    /// A finer grid over this canvas, for smooth shapes.
    Pixels pixels(PixelMode mode = PixelMode::half);

    /// Where on this canvas a mouse event happened, in the canvas's own
    /// coordinates - or nothing when it happened outside of it, or is not a
    /// mouse event at all. This is how you tell which pane was clicked:
    ///
    ///     if (auto at = sidebar.where(*event)) select_row(at->y);
    ///
    /// Meant for the screen and its panes; a buffer is not on the screen.
    std::optional<Point> where(const Event& event) const noexcept;

    // ---- shapes ------------------------------------------------------------
    //
    // Drawn as solid cells, or with the character you pass before the style:
    //
    //     canvas.circle(40, 12, 6);                    // solid, default color
    //     canvas.circle(40, 12, 6, Color::red);        // solid red
    //     canvas.circle(40, 12, 6, U'o', Color::red);  // made of red o
    //
    // A solid cell is filled with the style's color (`bg` if given, otherwise
    // `fg`), so text drawn on top of it keeps that color as its background.
    //
    // A cell is about twice as tall as it is wide, so cell shapes look
    // stretched. Use `pixels()` when proportions matter.

    void point(int x, int y, char32_t ch, Style style = {});
    void line(int x0, int y0, int x1, int y1, char32_t ch, Style style = {});

    void rect(int x, int y, int w, int h, char32_t ch, Style style = {});
    void fill_rect(int x, int y, int w, int h, char32_t ch, Style style = {});

    void circle(int cx, int cy, int r, char32_t ch, Style style = {});
    void fill_circle(int cx, int cy, int r, char32_t ch, Style style = {});

    void ellipse(int cx, int cy, int rx, int ry, char32_t ch, Style style = {});
    void fill_ellipse(int cx, int cy, int rx, int ry, char32_t ch, Style style = {});

    void triangle(int x0, int y0, int x1, int y1, int x2, int y2, char32_t ch, Style style = {});
    void fill_triangle(int x0, int y0, int x1, int y1, int x2, int y2, char32_t ch, Style style = {});

    void polygon(std::span<const Point> points, char32_t ch, Style style = {});
    void fill_polygon(std::span<const Point> points, char32_t ch, Style style = {});

    // The same shapes without a character: drawn as solid cells.

    void point(int x, int y, Style style = {}) { this->point(x, y, detail::solid, style); }
    void line(int x0, int y0, int x1, int y1, Style style = {}) { this->line(x0, y0, x1, y1, detail::solid, style); }

    void rect(int x, int y, int w, int h, Style style = {}) { this->rect(x, y, w, h, detail::solid, style); }
    void fill_rect(int x, int y, int w, int h, Style style = {}) { this->fill_rect(x, y, w, h, detail::solid, style); }

    void circle(int cx, int cy, int r, Style style = {}) { this->circle(cx, cy, r, detail::solid, style); }
    void fill_circle(int cx, int cy, int r, Style style = {}) { this->fill_circle(cx, cy, r, detail::solid, style); }

    void ellipse(int cx, int cy, int rx, int ry, Style style = {}) {
        this->ellipse(cx, cy, rx, ry, detail::solid, style);
    }
    void fill_ellipse(int cx, int cy, int rx, int ry, Style style = {}) {
        this->fill_ellipse(cx, cy, rx, ry, detail::solid, style);
    }

    void triangle(int x0, int y0, int x1, int y1, int x2, int y2, Style style = {}) {
        this->triangle(x0, y0, x1, y1, x2, y2, detail::solid, style);
    }
    void fill_triangle(int x0, int y0, int x1, int y1, int x2, int y2, Style style = {}) {
        this->fill_triangle(x0, y0, x1, y1, x2, y2, detail::solid, style);
    }

    void polygon(std::span<const Point> points, Style style = {}) { this->polygon(points, detail::solid, style); }
    void fill_polygon(std::span<const Point> points, Style style = {}) {
        this->fill_polygon(points, detail::solid, style);
    }

    // So you can write `canvas.polygon({{0, 0}, {8, 0}, {4, 6}}, Color::red)`.

    void polygon(std::initializer_list<Point> points, char32_t ch, Style style = {}) {
        this->polygon(std::span<const Point>(points.begin(), points.size()), ch, style);
    }
    void fill_polygon(std::initializer_list<Point> points, char32_t ch, Style style = {}) {
        this->fill_polygon(std::span<const Point>(points.begin(), points.size()), ch, style);
    }
    void polygon(std::initializer_list<Point> points, Style style = {}) { this->polygon(points, detail::solid, style); }
    void fill_polygon(std::initializer_list<Point> points, Style style = {}) {
        this->fill_polygon(points, detail::solid, style);
    }

protected:
    friend struct detail::Access;

    Canvas() = default;
    explicit Canvas(detail::Area area) noexcept : _area(area) {}
    ~Canvas() = default;

    Canvas(const Canvas&) = default;
    Canvas& operator=(const Canvas&) = default;

    detail::Area _area;
};

/// A rectangular part of another canvas. Get one from `pane()`, `split_x()`
/// or `split_y()`.
///
/// It is a cheap handle: make panes inside the frame loop and the layout
/// follows the terminal size. A pane must not outlive the canvas it came from.
class Pane final : public Canvas {
public:
    Pane() = default;

private:
    friend class Canvas;

    explicit Pane(detail::Area area) noexcept : Canvas(area) {}
};

/// An off-screen canvas. Draw into it once, then stamp it with
/// `canvas.draw(x, y, buffer)` or print it with `clige::print(buffer)`.
class Buffer final : public Canvas {
public:
    Buffer(int width, int height);
    ~Buffer();

    Buffer(Buffer&& other) noexcept;
    Buffer& operator=(Buffer&& other) noexcept;

private:
    std::unique_ptr<detail::Grid> _grid;
};

/// Print a buffer at the cursor like normal output. No `Screen` needed.
void print(const Buffer& buffer);

/// How many cells a UTF-8 string takes on screen. Wide characters (CJK,
/// emoji) count as two.
int text_width(std::string_view str) noexcept;

/// One character as UTF-8 text, to add a typed character to a string:
/// `name += clige::to_utf8(event->ch);`. Character 0 gives an empty string.
std::string to_utf8(char32_t ch);

}  // namespace clige
