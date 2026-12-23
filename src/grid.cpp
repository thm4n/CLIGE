#include "grid.hpp"

#include <algorithm>

#include "unicode.hpp"

namespace clige::detail {

namespace {

// Also checks the grid's own size, so an area that went stale (for example a
// pane kept across a terminal resize) can never reach outside the storage.
Cell* cell_at(const Area& area, int x, int y) noexcept {
    if (area.grid == nullptr) return nullptr;
    if (x < 0 || y < 0 || x >= area.width || y >= area.height) return nullptr;
    const long long gx = static_cast<long long>(area.x) + x;
    const long long gy = static_cast<long long>(area.y) + y;
    if (gx < 0 || gy < 0 || gx >= area.grid->width || gy >= area.grid->height) return nullptr;
    return &area.grid->at(static_cast<int>(gx), static_cast<int>(gy));
}

// Call before overwriting a cell: if it is one half of a wide character, the
// other half becomes a space so no broken half is left behind.
void detach(Grid& grid, int gx, int gy) noexcept {
    Cell& cell = grid.at(gx, gy);
    if (cell.ch == wide_tail) {
        if (gx > 0) grid.at(gx - 1, gy).ch = U' ';
        cell.ch = U' ';
    } else if (gx + 1 < grid.width && grid.at(gx + 1, gy).ch == wide_tail) {
        grid.at(gx + 1, gy).ch = U' ';
    }
}

void store(const Area& area, int x, int y, char32_t ch, Style style, bool keep_background) {
    int width = char_width(ch);
    if (width == 0) return;

    Cell* cell = cell_at(area, x, y);
    if (cell == nullptr) return;

    // A wide character whose second half would be cut off becomes a space.
    if (width == 2 && cell_at(area, x + 1, y) == nullptr) {
        ch = U' ';
        width = 1;
    }

    Grid& grid = *area.grid;
    const int gx = area.x + x;
    const int gy = area.y + y;

    detach(grid, gx, gy);
    if (width == 2) detach(grid, gx + 1, gy);

    if (keep_background && !style.bg) style.bg = cell->style.bg;

    cell->ch = ch;
    cell->style = style;
    if (width == 2) {
        Cell& tail = grid.at(gx + 1, gy);
        tail.ch = wide_tail;
        tail.style = style;
    }
}

}  // namespace

const Cell* peek(const Area& area, int x, int y) noexcept {
    return cell_at(area, x, y);
}

void put(const Area& area, int x, int y, char32_t ch, const Style& style) {
    if (ch != solid) {
        store(area, x, y, ch, style, true);
        return;
    }

    // Paint the whole cell: with the style's color when it has one, otherwise
    // with a block in the terminal's default text color.
    Style paint = style;
    if (const auto color = paint.bg ? paint.bg : paint.fg) {
        paint.fg.reset();
        paint.bg = color;
        store(area, x, y, U' ', paint, false);
    } else {
        store(area, x, y, U'\u2588', paint, true);
    }
}

void put_exact(const Area& area, int x, int y, char32_t ch, const Style& style) {
    store(area, x, y, ch, style, false);
}

void clear(const Area& area) {
    if (area.grid == nullptr) return;
    Grid& grid = *area.grid;

    const int x0 = std::max(area.x, 0);
    const int y0 = std::max(area.y, 0);
    const long long x1 = std::min<long long>(static_cast<long long>(area.x) + area.width, grid.width);
    const long long y1 = std::min<long long>(static_cast<long long>(area.y) + area.height, grid.height);

    for (int gy = y0; gy < y1; ++gy) {
        for (int gx = x0; gx < x1; ++gx) {
            detach(grid, gx, gy);
            grid.at(gx, gy) = Cell{};
        }
    }
}

}  // namespace clige::detail
