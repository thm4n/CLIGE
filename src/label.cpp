#include <clige/widgets.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "unicode.hpp"

namespace clige {

namespace {

// How many cells these characters take.
int width_of(std::u32string_view text) noexcept {
    int width = 0;
    for (const char32_t ch : text) width += detail::char_width(ch);
    return width;
}

// The text as lines of characters. A line break starts a new line.
// (Characters that cannot be drawn stay in: they take no room, and drawing
// them does nothing.)
std::vector<std::u32string> lines_of(std::string_view text) {
    std::vector<std::u32string> lines(1);
    std::size_t index = 0;
    while (index < text.size()) {
        const char32_t ch = detail::decode_utf8(text, index);
        if (ch == U'\n') {
            lines.emplace_back();
        } else {
            lines.back() += ch;
        }
    }
    return lines;
}

// A line that is too long for `width` cells: its start, ending with "…".
std::u32string cut_line(std::u32string_view line, int width) {
    std::u32string row;
    int used = 0;
    for (const char32_t ch : line) {
        const int ch_width = detail::char_width(ch);
        if (used + ch_width > width - 1) break;  // one cell is kept for the "…"
        row += ch;
        used += ch_width;
    }
    row += U'…';
    return row;
}

// Break a line into rows of at most `width` cells and add them to `rows`.
void wrap_line(std::u32string_view line, int width, std::vector<std::u32string>& rows) {
    std::size_t start = 0;
    do {
        // As many characters as fit on this row.
        std::size_t end = start;
        int used = 0;
        while (end < line.size() && used + detail::char_width(line[end]) <= width) {
            used += detail::char_width(line[end]);
            ++end;
        }
        // A character wider than the whole label gets a row all the same.
        if (end == start && end < line.size()) ++end;

        // The line goes on, and this row would end inside a word: end it
        // after the last whole word, if it has one.
        if (end < line.size() && line[end] != U' ') {
            const std::size_t space = line.rfind(U' ', end - 1);
            const std::size_t first_word = line.find_first_not_of(U' ', start);
            if (space != std::u32string_view::npos && space > start && first_word < space) end = space;
        }

        // Spaces where a row ends are not drawn...
        std::size_t row_end = end;
        while (row_end > start && line[row_end - 1] == U' ') --row_end;
        rows.emplace_back(line.substr(start, row_end - start));

        // ...and neither are the ones the next row would start with.
        start = end;
        while (start < line.size() && line[start] == U' ') ++start;
    } while (start < line.size());
}

}  // namespace

void Label::draw(Canvas& canvas) const {
    const int width = canvas.width();
    const int height = canvas.height();
    if (width <= 0 || height <= 0) return;

    if (this->style.bg) canvas.fill_rect(0, 0, width, height, U' ', Style{.bg = this->style.bg});

    std::vector<std::u32string> rows;
    for (const std::u32string& line : lines_of(this->text)) {
        if (rows.size() >= static_cast<std::size_t>(height)) break;
        if (this->wrap) {
            wrap_line(line, width, rows);
        } else {
            rows.push_back(width_of(line) > width ? cut_line(line, width) : line);
        }
    }

    const int shown = static_cast<int>(std::min(rows.size(), static_cast<std::size_t>(height)));
    for (int y = 0; y < shown; ++y) {
        const std::u32string& row = rows[static_cast<std::size_t>(y)];
        const int left_over = width - width_of(row);

        int x = 0;
        if (this->align == Align::center) x = left_over / 2;
        if (this->align == Align::right) x = left_over;

        for (const char32_t ch : row) {
            canvas.put(x, y, ch, this->style);
            x += detail::char_width(ch);
        }
    }
}

}  // namespace clige
