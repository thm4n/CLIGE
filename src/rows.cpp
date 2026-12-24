// Menu and List, and what they share with Table: a column of rows, one of
// them selected.

#include "rows.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include <clige/widgets.hpp>

#include "text_fit.hpp"

namespace clige {

namespace detail {

namespace {

// The selected row is always one of the rows there are (row 0 when there are none).
void keep_selected_inside(Rows& rows) noexcept {
    rows.selected = std::clamp(rows.selected, 0, std::max(0, rows.count - 1));
}

// The first row shown never leaves room unused below the last row.
void keep_top_inside(Rows& rows, int height) noexcept {
    rows.top = std::clamp(rows.top, 0, std::max(0, rows.count - height));
}

// Scroll just far enough for the selected row to be in view.
void show_selected(Rows& rows, int height) noexcept {
    keep_top_inside(rows, height);
    if (height <= 0) return;
    if (rows.selected < rows.top) rows.top = rows.selected;
    if (rows.selected >= rows.top + height) rows.top = rows.selected - height + 1;
}

// How many rows were shown when the widget was last drawn.
int rows_in_view(const Rows& rows) noexcept {
    return std::max(0, rows.drawn.height() - rows.titles);
}

// True when the key picked the selected row.
bool handle_key(Rows& rows, const Event& event) noexcept {
    // Keys held with Ctrl or Alt are left for the program.
    if (!rows.focused || event.ctrl || event.alt) return false;

    const int last = rows.count - 1;
    // A page is as many rows as are shown.
    const int page = std::max(1, rows_in_view(rows));

    switch (event.key) {
        case Key::up:
            rows.selected -= 1;
            break;
        case Key::down:
            rows.selected += 1;
            break;
        case Key::page_up:
            rows.selected = rows.selected > page ? rows.selected - page : 0;
            break;
        case Key::page_down:
            rows.selected = rows.selected < last - page ? rows.selected + page : last;
            break;
        case Key::home:
            rows.selected = 0;
            break;
        case Key::end:
            rows.selected = last;
            break;
        case Key::enter:
            return last >= 0;
        default:
            return false;
    }
    keep_selected_inside(rows);
    return false;
}

// True when the mouse picked a row.
bool handle_mouse(Rows& rows, const Event& event, bool a_click_picks) noexcept {
    const auto at = rows.drawn.where(event);
    if (!at) return false;
    const int height = rows_in_view(rows);

    if (event.mouse == Mouse::scroll_up || event.mouse == Mouse::scroll_down) {
        if (height <= 0) return false;
        rows.top += event.mouse == Mouse::scroll_up ? -1 : 1;
        keep_top_inside(rows, height);
        // The selected row comes along when it would leave the view.
        rows.selected = std::clamp(rows.selected, rows.top, rows.top + height - 1);
        keep_selected_inside(rows);
        return false;
    }

    if (event.mouse != Mouse::press || event.button != Button::left) return false;
    if (at->y < rows.titles) return false;  // on a title

    keep_top_inside(rows, height);
    const int row = rows.top + at->y - rows.titles;
    if (row >= rows.count) return false;  // below the last row

    const bool was_selected = row == rows.selected;
    rows.selected = row;
    return a_click_picks || was_selected;
}

// The bar on the right edge that shows which part of the rows is in view.
void draw_scroll_bar(Canvas& canvas, const Rows& rows) {
    const int height = canvas.height();
    const int hidden = rows.count - height;  // how far the rows can scroll; more than 0

    // The thumb is as large a part of the bar as the rows in view are of all rows.
    const long long in_view = static_cast<long long>(height) * height / rows.count;
    const int thumb = std::max(1, static_cast<int>(in_view));
    const int room = height - thumb;  // how far the thumb can move
    const int thumb_top = static_cast<int>((static_cast<long long>(rows.top) * room + hidden / 2) / hidden);

    // Both hug the right edge and leave half a cell free, so the bar of the
    // selected row does not run into the thumb.
    const Style track{.fg = rows.style.fg, .bg = rows.style.bg, .dim = true};
    const Style thumb_style{.fg = rows.style.fg, .bg = rows.style.bg};
    const int x = canvas.width() - 1;
    for (int y = 0; y < height; ++y) {
        const bool on_thumb = y >= thumb_top && y < thumb_top + thumb;
        canvas.put(x, y, on_thumb ? U'▐' : U'▕', on_thumb ? thumb_style : track);
    }
}

// How the selected row looks while the widget does not have the keyboard: its
// bar turns gray. The colors are spelled out, because dimming a bar (above
// all a reversed one) changes nothing in some terminals.
Style without_focus(Style highlight) noexcept {
    const bool has_a_bar = highlight.reverse || highlight.bg.has_value();
    if (!has_a_bar) {
        highlight.dim = true;  // only text: that can be dimmed everywhere
        return highlight;
    }
    highlight.fg = Color::white;
    highlight.bg = Color::rgb(88, 88, 88);
    highlight.reverse = false;
    return highlight;
}

}  // namespace

bool needs_scroll_bar(int count, int width, int height) noexcept {
    return count > height && height > 0 && width >= 2;
}

bool handle_rows(Rows rows, const Event& event, bool a_click_picks) noexcept {
    keep_selected_inside(rows);
    if (event.mouse != Mouse::none) return handle_mouse(rows, event, a_click_picks);
    return handle_key(rows, event);
}

void draw_rows(Rows rows, Canvas& canvas, bool with_scroll_bar, const DrawRow& draw_row) {
    const int width = canvas.width();
    const int height = std::max(0, canvas.height() - rows.titles);

    // Remembered for handle_rows(): a click is on the row it was drawn on.
    rows.drawn = canvas.pane(0, 0, width, canvas.height());
    keep_selected_inside(rows);
    show_selected(rows, height);
    if (width <= 0 || height <= 0) return;

    // The rows are below the titles.
    Pane body = canvas.pane(0, rows.titles, width, height);
    const bool scroll_bar = with_scroll_bar && needs_scroll_bar(rows.count, width, height);
    const int text_width = scroll_bar ? width - 1 : width;

    const Style selected_look = rows.focused ? rows.highlight : without_focus(rows.highlight);

    for (int y = 0; y < height; ++y) {
        const int row = rows.top + y;
        const bool has_row = row < rows.count;

        if (has_row && row == rows.selected) {
            // A bar from edge to edge, with the text on it.
            body.fill_rect(0, y, text_width, 1, U' ', selected_look);
            draw_row(body, row, y, text_width, selected_look);
            continue;
        }

        // Other rows only cover what is behind them when they have a background.
        if (rows.style.bg) body.fill_rect(0, y, text_width, 1, U' ', Style{.bg = rows.style.bg});
        if (has_row) draw_row(body, row, y, text_width, rows.style);
    }

    if (scroll_bar) draw_scroll_bar(body, rows);
}

}  // namespace detail

namespace {

int count(const std::vector<std::string>& items) noexcept {
    const std::size_t most = static_cast<std::size_t>(std::numeric_limits<int>::max());
    return static_cast<int>(std::min(items.size(), most));
}

// One row of a menu or a list: its text, cut when it is too long.
detail::DrawRow text_of(const std::vector<std::string>& items) {
    return [&items](Canvas& body, int row, int y, int width, const Style& look) {
        detail::put_fitted(body, 0, y, items[static_cast<std::size_t>(row)], width, look);
    };
}

// The fields of a menu or a list, as the shared code wants them.
template <typename Widget>
detail::Rows rows_of(Widget& widget) noexcept {
    return {count(widget.items), 0,              widget.selected, widget.top,
            widget.drawn,        widget.focused, widget.style,    widget.highlight};
}

}  // namespace

bool Menu::handle(const Event& event) {
    const detail::Rows rows = rows_of(*this);
    return detail::handle_rows(rows, event, true);
}

void Menu::draw(Canvas& canvas) {
    const detail::Rows rows = rows_of(*this);
    detail::draw_rows(rows, canvas, false, text_of(this->items));
}

bool List::handle(const Event& event) {
    const detail::Rows rows = rows_of(*this);
    return detail::handle_rows(rows, event, false);
}

void List::draw(Canvas& canvas) {
    const detail::Rows rows = rows_of(*this);
    detail::draw_rows(rows, canvas, true, text_of(this->items));
}

}  // namespace clige
