#include "text_fit.hpp"

#include "unicode.hpp"

namespace clige::detail {

int width_of(std::u32string_view text) noexcept {
    int width = 0;
    for (const char32_t ch : text) width += char_width(ch);
    return width;
}

std::u32string cut_line(std::u32string_view line, int width) {
    std::u32string row;
    int used = 0;
    for (const char32_t ch : line) {
        const int ch_width = char_width(ch);
        if (used + ch_width > width - 1) break;  // one cell is kept for the "…"
        row += ch;
        used += ch_width;
    }
    row += U'…';
    return row;
}

std::u32string fitted(std::string_view text, int width) {
    std::u32string line = characters_of(text);
    if (width_of(line) > width) line = cut_line(line, width);
    return line;
}

void put_fitted(Canvas& canvas, int x, int y, std::string_view text, int width, const Style& style, Align align) {
    if (width <= 0) return;

    const std::u32string line = fitted(text, width);
    const int left_over = width - width_of(line);
    if (align == Align::center) x += left_over / 2;
    if (align == Align::right) x += left_over;

    for (const char32_t ch : line) {
        canvas.put(x, y, ch, style);
        x += char_width(ch);
    }
}

}  // namespace clige::detail
