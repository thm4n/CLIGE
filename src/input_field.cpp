// Input: one line of text with a cursor.
//
// The text is kept as UTF-8, because that is what programs want back. The
// cursor counts characters, so every key press and every draw first turns the
// text into characters. A line of text is short enough for that.

#include <clige/widgets.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>

#include "text_fit.hpp"
#include "unicode.hpp"

namespace clige {

namespace {

int count(std::u32string_view chars) noexcept {
    const std::size_t most = static_cast<std::size_t>(std::numeric_limits<int>::max());
    return static_cast<int>(std::min(chars.size(), most));
}

// A character that takes no room (an accent that goes on the one before it,
// say) is never drawn. So the cursor does not stop on one: it moves over a
// character together with those that follow it.
bool takes_room(char32_t ch) noexcept {
    return detail::char_width(ch) > 0;
}

// Where the cursor goes with Right.
int after(std::u32string_view chars, int cursor) noexcept {
    const int size = count(chars);
    if (cursor < size) ++cursor;
    while (cursor < size && !takes_room(chars[static_cast<std::size_t>(cursor)])) ++cursor;
    return cursor;
}

// Where the cursor goes with Left.
int before(std::u32string_view chars, int cursor) noexcept {
    if (cursor > 0) --cursor;
    while (cursor > 0 && !takes_room(chars[static_cast<std::size_t>(cursor)])) --cursor;
    return cursor;
}

// What is drawn for a character: itself, or the mask.
char32_t shown(char32_t ch, char32_t mask) noexcept {
    return mask != 0 && takes_room(ch) ? mask : ch;
}

int shown_width(char32_t ch, char32_t mask) noexcept {
    return detail::char_width(shown(ch, mask));
}

// The first character from which everything up to `end` fits in `room` cells.
int first_that_fits(std::u32string_view chars, int end, int room, char32_t mask) noexcept {
    int first = end;
    int used = 0;
    while (first > 0) {
        const int width = shown_width(chars[static_cast<std::size_t>(first - 1)], mask);
        if (used + width > room) break;
        used += width;
        --first;
    }
    return first;
}

// What is drawn in the cell the cursor is on: the character the next key
// press would go in front of, or a space after the end of the text.
char32_t under_cursor(std::u32string_view chars, int cursor, char32_t mask) noexcept {
    for (int index = cursor; index < count(chars); ++index) {
        const char32_t ch = chars[static_cast<std::size_t>(index)];
        if (takes_room(ch)) return shown(ch, mask);
    }
    return U' ';
}

}  // namespace

bool Input::handle(const Event& event) {
    std::u32string chars = detail::characters_of(this->text);
    const int size = count(chars);
    this->cursor = std::clamp(this->cursor, 0, size);

    if (event.mouse != Mouse::none) {
        if (event.mouse != Mouse::press || event.button != Button::left) return false;
        const auto at = this->drawn.where(event);
        if (!at) return false;

        // Walk along what is shown until the cell that was clicked.
        int index = std::clamp(this->left, 0, size);
        int x = 0;
        while (index < size) {
            const int width = shown_width(chars[static_cast<std::size_t>(index)], this->mask);
            if (at->x < x + width) break;
            x += width;
            ++index;
        }
        this->cursor = index;
        return false;
    }

    // Keys held with Ctrl or Alt are left for the program.
    if (!this->focused || event.ctrl || event.alt) return false;

    const auto here = chars.begin() + this->cursor;
    switch (event.key) {
        case Key::character:
            if (event.ch < 0x20 || event.ch == 0x7F) return false;  // not something to show
            chars.insert(here, event.ch);
            this->cursor += 1;
            this->text = detail::utf8_of(chars);
            return false;
        case Key::backspace: {
            const int start = before(chars, this->cursor);
            if (start == this->cursor) return false;
            chars.erase(chars.begin() + start, here);
            this->cursor = start;
            this->text = detail::utf8_of(chars);
            return false;
        }
        case Key::delete_: {
            const int end = after(chars, this->cursor);
            if (end == this->cursor) return false;
            chars.erase(here, chars.begin() + end);
            this->text = detail::utf8_of(chars);
            return false;
        }
        case Key::left:
            this->cursor = before(chars, this->cursor);
            return false;
        case Key::right:
            this->cursor = after(chars, this->cursor);
            return false;
        case Key::home:
            this->cursor = 0;
            return false;
        case Key::end:
            this->cursor = size;
            return false;
        case Key::enter:
            return true;
        default:
            return false;
    }
}

void Input::draw(Canvas& canvas) {
    const int width = canvas.width();

    // An input is one row high. Remembered for handle(): a click puts the
    // cursor on the character that was drawn there.
    this->drawn = canvas.pane(0, 0, width, 1);

    const std::u32string chars = detail::characters_of(this->text);
    const int size = count(chars);
    this->cursor = std::clamp(this->cursor, 0, size);

    // Which part of the text is shown. No room is left unused while text is
    // hidden on the left (one cell stays free for the cursor after the last
    // character), and the cursor is always in view. That also brings back a
    // `left` that is outside the text.
    char32_t under = under_cursor(chars, this->cursor, this->mask);
    const int cursor_cells = std::max(1, detail::char_width(under));
    this->left = std::min(this->left, first_that_fits(chars, size, width - 1, this->mask));
    this->left = std::min(this->left, this->cursor);
    this->left = std::max(this->left, first_that_fits(chars, this->cursor, width - cursor_cells, this->mask));

    if (width <= 0 || canvas.height() <= 0) return;

    // The whole row is the field, also where there is no text.
    canvas.fill_rect(0, 0, width, 1, U' ', this->style);

    // While there is no text, the placeholder shows what belongs here.
    Style faint = this->style;
    faint.dim = true;
    const std::u32string hint = chars.empty() ? detail::fitted(this->placeholder, width) : std::u32string{};
    int hint_x = 0;
    for (const char32_t ch : hint) {
        canvas.put(hint_x, 0, ch, faint);
        hint_x += detail::char_width(ch);
    }

    int x = 0;
    int cursor_x = 0;
    for (int index = this->left; index < size; ++index) {
        if (index == this->cursor) cursor_x = x;
        const char32_t ch = shown(chars[static_cast<std::size_t>(index)], this->mask);
        const int ch_width = detail::char_width(ch);
        if (x + ch_width > width) break;  // the rest of the text is past the edge
        canvas.put(x, 0, ch, this->style);
        x += ch_width;
    }
    if (this->cursor >= size) cursor_x = x;

    if (!this->focused) return;

    // The cursor: the cell it is on, with its colors swapped. In an empty
    // field that cell holds the start of the placeholder.
    Style cursor_look = this->style;
    if (!hint.empty() && detail::char_width(hint.front()) > 0) {
        under = hint.front();
        cursor_look = faint;
    }
    cursor_look.reverse = !cursor_look.reverse;
    if (cursor_x + detail::char_width(under) <= width) canvas.put(cursor_x, 0, under, cursor_look);
}

}  // namespace clige
