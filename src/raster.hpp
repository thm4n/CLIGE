// Internal: shape algorithms, shared by the cell grid and the pixel grid.
//
// Every function takes the size of the drawing surface (width, height) and a
// `plot(int x, int y)` callable. Loops are limited to the visible part where
// that is cheap, and `plot` is only ever called with visible coordinates.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include <clige/core.hpp>

namespace clige::detail::raster {

using i64 = long long;

// A horizontal run of points, clipped.
template <class Plot>
void hspan(int width, int height, i64 y, i64 xa, i64 xb, Plot&& plot) {
    if (y < 0 || y >= height) return;
    if (xa > xb) std::swap(xa, xb);
    xa = std::max<i64>(xa, 0);
    xb = std::min<i64>(xb, width - 1);
    for (i64 x = xa; x <= xb; ++x) plot(static_cast<int>(x), static_cast<int>(y));
}

// A vertical run of points, clipped.
template <class Plot>
void vspan(int width, int height, i64 x, i64 ya, i64 yb, Plot&& plot) {
    if (x < 0 || x >= width) return;
    if (ya > yb) std::swap(ya, yb);
    ya = std::max<i64>(ya, 0);
    yb = std::min<i64>(yb, height - 1);
    for (i64 y = ya; y <= yb; ++y) plot(static_cast<int>(x), static_cast<int>(y));
}

// Every point of a line (Bresenham), not clipped. The points are the same
// whichever end you start from.
template <class Visit>
void walk(i64 x0, i64 y0, i64 x1, i64 y1, Visit&& visit) {
    if (y0 > y1 || (y0 == y1 && x0 > x1)) {
        std::swap(x0, x1);
        std::swap(y0, y1);
    }
    const i64 dx = x1 > x0 ? x1 - x0 : x0 - x1;
    const i64 step_x = x0 < x1 ? 1 : -1;
    const i64 dy = -(y1 - y0);
    i64 error = dx + dy;
    for (;;) {
        visit(x0, y0);
        if (x0 == x1 && y0 == y1) break;
        const i64 doubled = 2 * error;
        if (doubled >= dy) {
            error += dy;
            x0 += step_x;
        }
        if (doubled <= dx) {
            error += dx;
            y0 += 1;
        }
    }
}

template <class Plot>
void line(int width, int height, i64 x0, i64 y0, i64 x1, i64 y1, Plot&& plot) {
    // Entirely off one side: nothing to draw.
    if ((x0 < 0 && x1 < 0) || (y0 < 0 && y1 < 0)) return;
    if ((x0 >= width && x1 >= width) || (y0 >= height && y1 >= height)) return;

    if (y0 == y1) return hspan(width, height, y0, x0, x1, plot);
    if (x0 == x1) return vspan(width, height, x0, y0, y1, plot);

    walk(x0, y0, x1, y1, [&](i64 x, i64 y) {
        if (x >= 0 && y >= 0 && x < width && y < height) plot(static_cast<int>(x), static_cast<int>(y));
    });
}

template <class Plot>
void rect(int width, int height, i64 x, i64 y, i64 w, i64 h, Plot&& plot) {
    if (w <= 0 || h <= 0) return;
    hspan(width, height, y, x, x + w - 1, plot);
    if (h > 1) hspan(width, height, y + h - 1, x, x + w - 1, plot);
    if (h > 2) {
        vspan(width, height, x, y + 1, y + h - 2, plot);
        if (w > 1) vspan(width, height, x + w - 1, y + 1, y + h - 2, plot);
    }
}

template <class Plot>
void fill_rect(int width, int height, i64 x, i64 y, i64 w, i64 h, Plot&& plot) {
    if (w <= 0 || h <= 0) return;
    const i64 top = std::max<i64>(y, 0);
    const i64 bottom = std::min<i64>(y + h - 1, height - 1);
    for (i64 row = top; row <= bottom; ++row) hspan(width, height, row, x, x + w - 1, plot);
}

// How far an ellipse reaches left and right of its center on the row `dy`
// below the center. The radii are widened by half a point, which is what
// makes small circles look round instead of pointy.
inline i64 ellipse_reach(i64 rx, i64 ry, i64 dy) noexcept {
    const double a = static_cast<double>(rx) + 0.5;
    const double b = static_cast<double>(ry) + 0.5;
    const double t = 1.0 - (static_cast<double>(dy) * static_cast<double>(dy)) / (b * b);
    if (t < 0.0) return -1;
    return static_cast<i64>(std::floor(a * std::sqrt(t) + 1e-9));
}

template <class Plot>
void fill_ellipse(int width, int height, i64 cx, i64 cy, i64 rx, i64 ry, Plot&& plot) {
    if (rx < 0 || ry < 0) return;
    const i64 first = std::max<i64>(-ry, -cy);
    const i64 last = std::min<i64>(ry, height - 1 - cy);
    for (i64 dy = first; dy <= last; ++dy) {
        const i64 reach = ellipse_reach(rx, ry, dy);
        hspan(width, height, cy + dy, cx - reach, cx + reach, plot);
    }
}

// The outline is exactly the edge of the filled ellipse: on each row, the
// points that have nothing above or below them.
template <class Plot>
void ellipse(int width, int height, i64 cx, i64 cy, i64 rx, i64 ry, Plot&& plot) {
    if (rx < 0 || ry < 0) return;
    const i64 first = std::max<i64>(-ry, -cy);
    const i64 last = std::min<i64>(ry, height - 1 - cy);
    for (i64 dy = first; dy <= last; ++dy) {
        const i64 reach = ellipse_reach(rx, ry, dy);
        const i64 above = dy - 1 >= -ry ? ellipse_reach(rx, ry, dy - 1) : -1;
        const i64 below = dy + 1 <= ry ? ellipse_reach(rx, ry, dy + 1) : -1;
        const i64 start = std::min(std::min(above, below) + 1, reach);
        if (start <= 0) {
            hspan(width, height, cy + dy, cx - reach, cx + reach, plot);
        } else {
            hspan(width, height, cy + dy, cx - reach, cx - start, plot);
            hspan(width, height, cy + dy, cx + start, cx + reach, plot);
        }
    }
}

template <class Plot>
void triangle(int width, int height, i64 x0, i64 y0, i64 x1, i64 y1, i64 x2, i64 y2, Plot&& plot) {
    line(width, height, x0, y0, x1, y1, plot);
    line(width, height, x1, y1, x2, y2, plot);
    line(width, height, x2, y2, x0, y0, plot);
}

// Fills between the leftmost and rightmost edge point of every row, so the
// filled triangle always covers its own outline exactly.
template <class Plot>
void fill_triangle(int width, int height, i64 x0, i64 y0, i64 x1, i64 y1, i64 x2, i64 y2, Plot&& plot) {
    const i64 top = std::max<i64>(std::min({y0, y1, y2}), 0);
    const i64 bottom = std::min<i64>(std::max({y0, y1, y2}), height - 1);
    if (top > bottom) return;

    struct Row {
        i64 left = std::numeric_limits<i64>::max();
        i64 right = std::numeric_limits<i64>::min();
    };
    std::vector<Row> rows(static_cast<std::size_t>(bottom - top + 1));

    const auto visit = [&](i64 x, i64 y) {
        if (y < top || y > bottom) return;
        Row& row = rows[static_cast<std::size_t>(y - top)];
        row.left = std::min(row.left, x);
        row.right = std::max(row.right, x);
    };
    walk(x0, y0, x1, y1, visit);
    walk(x1, y1, x2, y2, visit);
    walk(x2, y2, x0, y0, visit);

    for (i64 y = top; y <= bottom; ++y) {
        const Row& row = rows[static_cast<std::size_t>(y - top)];
        if (row.left <= row.right) hspan(width, height, y, row.left, row.right, plot);
    }
}

template <class Plot>
void polygon(int width, int height, std::span<const Point> points, Plot&& plot) {
    const std::size_t count = points.size();
    if (count == 0) return;
    if (count == 1) return hspan(width, height, points[0].y, points[0].x, points[0].x, plot);
    for (std::size_t i = 0; i + 1 < count; ++i) {
        line(width, height, points[i].x, points[i].y, points[i + 1].x, points[i + 1].y, plot);
    }
    if (count > 2) line(width, height, points[count - 1].x, points[count - 1].y, points[0].x, points[0].y, plot);
}

// Even-odd scanline fill of the inside, plus the outline.
template <class Plot>
void fill_polygon(int width, int height, std::span<const Point> points, Plot&& plot) {
    const std::size_t count = points.size();
    if (count >= 3) {
        i64 top = points[0].y;
        i64 bottom = points[0].y;
        for (const Point& p : points) {
            top = std::min<i64>(top, p.y);
            bottom = std::max<i64>(bottom, p.y);
        }
        top = std::max<i64>(top, 0);
        bottom = std::min<i64>(bottom, height - 1);

        std::vector<double> crossings;
        for (i64 y = top; y <= bottom; ++y) {
            crossings.clear();
            for (std::size_t i = 0; i < count; ++i) {
                const Point& p = points[i];
                const Point& q = points[(i + 1) % count];
                if (p.y == q.y) continue;
                const i64 low = std::min(p.y, q.y);
                const i64 high = std::max(p.y, q.y);
                if (y < low || y >= high) continue;
                const double t = static_cast<double>(y - p.y) / static_cast<double>(q.y - p.y);
                crossings.push_back(p.x + t * (static_cast<double>(q.x) - p.x));
            }
            std::sort(crossings.begin(), crossings.end());
            for (std::size_t i = 0; i + 1 < crossings.size(); i += 2) {
                const i64 from = static_cast<i64>(std::ceil(crossings[i] - 1e-9));
                const i64 to = static_cast<i64>(std::floor(crossings[i + 1] + 1e-9));
                if (from <= to) hspan(width, height, y, from, to, plot);
            }
        }
    }
    polygon(width, height, points, plot);
}

}  // namespace clige::detail::raster
