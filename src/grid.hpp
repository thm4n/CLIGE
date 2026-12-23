// Internal: the cell storage behind every canvas, and the few functions
// through which every drawing call writes to it.

#pragma once

#include <cstddef>
#include <vector>

#include <clige/color.hpp>
#include <clige/core.hpp>

namespace clige::detail {

// A wide character (CJK, emoji) takes two cells: the first holds the
// character, the second holds this marker.
inline constexpr char32_t wide_tail = 0;

struct Cell {
    char32_t ch = U' ';
    Style style{};

    friend bool operator==(const Cell&, const Cell&) = default;
};

// A width x height block of cells, stored row by row.
struct Grid {
    int width = 0;
    int height = 0;
    std::vector<Cell> cells;

    Grid() = default;
    Grid(int w, int h) { this->resize(w, h); }

    // Change the size. Every cell becomes empty.
    void resize(int w, int h) {
        this->width = w < 0 ? 0 : w;
        this->height = h < 0 ? 0 : h;
        this->cells.assign(static_cast<std::size_t>(this->width) * static_cast<std::size_t>(this->height), Cell{});
    }

    Cell& at(int x, int y) noexcept { return this->cells[this->index(x, y)]; }
    const Cell& at(int x, int y) const noexcept { return this->cells[this->index(x, y)]; }

private:
    std::size_t index(int x, int y) const noexcept {
        return static_cast<std::size_t>(y) * static_cast<std::size_t>(this->width) + static_cast<std::size_t>(x);
    }
};

// The cell at (x, y) of an area, or nullptr when that is outside the area.
const Cell* peek(const Area& area, int x, int y) noexcept;

// Draw one character the way the public API promises: outside is dropped, a
// style without `bg` keeps the cell's background, wide characters take two
// cells, and `solid` paints the whole cell.
void put(const Area& area, int x, int y, char32_t ch, const Style& style);

// Like `put`, but the style is stored exactly as given.
void put_exact(const Area& area, int x, int y, char32_t ch, const Style& style);

// Make every cell of the area empty.
void clear(const Area& area);

}  // namespace clige::detail
