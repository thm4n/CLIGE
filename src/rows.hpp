// Internal: what Menu, List and Table have in common. Each is a column of
// rows with one of them selected; they differ in what a row looks like, in
// what a click does, and in whether there is a scroll bar or a title row.

#pragma once

#include <functional>

#include <clige/canvas.hpp>
#include <clige/color.hpp>
#include <clige/input.hpp>

namespace clige::detail {

// The fields of such a widget, under one name.
struct Rows {
    int count;   // how many rows there are
    int titles;  // how many rows at the top of the widget are not rows: 1 for a table with titles
    int& selected;
    int& top;
    Pane& drawn;
    bool focused;
    const Style& style;
    const Style& highlight;
};

// Draws the text of one row: row number `row`, on row `y` of `body`, in the
// first `width` cells, looking like `look`.
using DrawRow = std::function<void(Canvas& body, int row, int y, int width, const Style& look)>;

// True when there are more rows than fit in `height` and there is room for a bar.
bool needs_scroll_bar(int count, int width, int height) noexcept;

// Give the widget a key press or a mouse event. True when a row was picked:
// Enter, a click on the selected row, or (if `a_click_picks`) a click on any row.
bool handle_rows(Rows rows, const Event& event, bool a_click_picks) noexcept;

// Draw the rows below the title rows of `canvas`, and remember where for
// handle_rows(). The title rows themselves are left for the caller to draw.
void draw_rows(Rows rows, Canvas& canvas, bool with_scroll_bar, const DrawRow& draw_row);

}  // namespace clige::detail
