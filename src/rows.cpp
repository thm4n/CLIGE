// Menu and List: a column of rows, one of them selected. The two differ only
// in what a click does and in whether a scroll bar is shown, so they share
// everything here.

#include <clige/widgets.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include "text_fit.hpp"

namespace clige {

namespace {

// The fields of a Menu or a List, under one name.
struct Rows {
    const std::vector<std::string>& items;
    int& selected;
    int& top;
    Pane& drawn;
    bool focused;
    const Style& style;
    const Style& highlight;
};

int count(const Rows& rows) noexcept {
    const std::size_t most = static_cast<std::size_t>(std::numeric_limits<int>::max());
    return static_cast<int>(std::min(rows.items.size(), most));
}

// The selected row is always one of the rows there are (row 0 when there are none).
void keep_selected_inside(Rows& rows) noexcept {
    rows.selected = std::clamp(rows.selected, 0, std::max(0, count(rows) - 1));
}

// The first row shown never leaves room unused below the last row.
void keep_top_inside(Rows& rows, int height) noexcept {
    rows.top = std::clamp(rows.top, 0, std::max(0, count(rows) - height));
}

// Scroll just far enough for the selected row to be in view.
void show_selected(Rows& rows, int height) noexcept {
    keep_top_inside(rows, height);
    if (height <= 0) return;
    if (rows.selected < rows.top) rows.top = rows.selected;
    if (rows.selected >= rows.top + height) rows.top = rows.selected - height + 1;
}

// True when the key picked the selected row.
bool handle_key(Rows& rows, const Event& event) noexcept {
    // Keys held with Ctrl or Alt are left for the program.
    if (!rows.focused || event.ctrl || event.alt) return false;

    const int last = count(rows) - 1;
    // A page is as many rows as are shown.
    const int page = std::max(1, rows.drawn.height());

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
    const int height = rows.drawn.height();

    if (event.mouse == Mouse::scroll_up || event.mouse == Mouse::scroll_down) {
        rows.top += event.mouse == Mouse::scroll_up ? -1 : 1;
        keep_top_inside(rows, height);
        // The selected row comes along when it would leave the view.
        rows.selected = std::clamp(rows.selected, rows.top, rows.top + height - 1);
        keep_selected_inside(rows);
        return false;
    }

    if (event.mouse != Mouse::press || event.button != Button::left) return false;

    keep_top_inside(rows, height);
    const int row = rows.top + at->y;
    if (row >= count(rows)) return false;  // below the last row

    const bool was_selected = row == rows.selected;
    rows.selected = row;
    return a_click_picks || was_selected;
}

bool handle(Rows rows, const Event& event, bool a_click_picks) noexcept {
    keep_selected_inside(rows);
    if (event.mouse != Mouse::none) return handle_mouse(rows, event, a_click_picks);
    return handle_key(rows, event);
}

// The bar on the right edge that shows which part of the rows is in view.
void draw_scroll_bar(Canvas& canvas, const Rows& rows) {
    const int height = canvas.height();
    const int hidden = count(rows) - height;  // how far the rows can scroll; more than 0

    // The thumb is as large a part of the bar as the rows in view are of all rows.
    const long long in_view = static_cast<long long>(height) * height / count(rows);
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

void draw(Rows rows, Canvas& canvas, bool with_scroll_bar) {
    const int width = canvas.width();
    const int height = canvas.height();

    // Remembered for handle(): a click is on the row it was drawn on.
    rows.drawn = canvas.pane(0, 0, width, height);
    keep_selected_inside(rows);
    show_selected(rows, height);
    if (width <= 0 || height <= 0) return;

    const int total = count(rows);
    const bool scroll_bar = with_scroll_bar && total > height && width >= 2;
    const int text_width = scroll_bar ? width - 1 : width;

    const Style selected_look = rows.focused ? rows.highlight : without_focus(rows.highlight);

    for (int y = 0; y < height; ++y) {
        const int row = rows.top + y;
        const bool has_row = row < total;

        if (has_row && row == rows.selected) {
            // A bar from edge to edge, with the text on it.
            canvas.fill_rect(0, y, text_width, 1, U' ', selected_look);
            detail::put_fitted(canvas, 0, y, rows.items[static_cast<std::size_t>(row)], text_width, selected_look);
            continue;
        }

        // Other rows only cover what is behind them when they have a background.
        if (rows.style.bg) canvas.fill_rect(0, y, text_width, 1, U' ', Style{.bg = rows.style.bg});
        if (has_row) {
            detail::put_fitted(canvas, 0, y, rows.items[static_cast<std::size_t>(row)], text_width, rows.style);
        }
    }

    if (scroll_bar) draw_scroll_bar(canvas, rows);
}

}  // namespace

bool Menu::handle(const Event& event) {
    const Rows rows{this->items, this->selected, this->top, this->drawn, this->focused, this->style, this->highlight};
    return clige::handle(rows, event, true);
}

void Menu::draw(Canvas& canvas) {
    const Rows rows{this->items, this->selected, this->top, this->drawn, this->focused, this->style, this->highlight};
    clige::draw(rows, canvas, false);
}

bool List::handle(const Event& event) {
    const Rows rows{this->items, this->selected, this->top, this->drawn, this->focused, this->style, this->highlight};
    return clige::handle(rows, event, false);
}

void List::draw(Canvas& canvas) {
    const Rows rows{this->items, this->selected, this->top, this->drawn, this->focused, this->style, this->highlight};
    clige::draw(rows, canvas, true);
}

}  // namespace clige
