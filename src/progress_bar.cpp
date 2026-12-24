#include <clige/widgets.hpp>

#include <cmath>
#include <cstddef>

#include "unicode.hpp"

namespace clige {

namespace {

// A cell is drawn in eighths: the characters ▏▎▍▌▋▊▉ fill 1 to 7 eighths of
// a cell from its left edge. They sit in Unicode in the opposite order, just
// before this number.
constexpr int eighths_per_cell = 8;
constexpr char32_t after_the_partial_blocks = 0x2590;
constexpr char32_t full_block = U'█';

// Black or white, whichever is easier to read on this color.
Color readable_on(Color behind) noexcept {
    const int brightness = (299 * behind.r + 587 * behind.g + 114 * behind.b) / 1000;
    return brightness >= 128 ? Color::black : Color::white;
}

}  // namespace

void ProgressBar::draw(Canvas& canvas) const {
    const int width = canvas.width();
    const int height = canvas.height();
    if (width <= 0 || height <= 0) return;

    // Written so that "not a number" ends up as empty.
    double part = this->value > 0.0f ? static_cast<double>(this->value) : 0.0;
    if (part > 1.0) part = 1.0;

    const long long eighths = std::llround(part * width * eighths_per_cell);
    const int full = static_cast<int>(eighths / eighths_per_cell);
    const int rest = static_cast<int>(eighths % eighths_per_cell);

    // The filled cells are a block in the bar's color on that same color, so
    // the bar still shows where colors are not available.
    const Style filled{.fg = this->color, .bg = this->color};
    const Style partly{.fg = this->color, .bg = this->back};
    const Style empty{.bg = this->back};

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (x < full) {
                canvas.put(x, y, full_block, filled);
            } else if (x == full && rest > 0) {
                canvas.put(x, y, after_the_partial_blocks - static_cast<char32_t>(rest), partly);
            } else {
                canvas.put(x, y, U' ', empty);
            }
        }
    }

    if (this->text.empty()) return;

    // The text, in the middle. Each character picks its color by what is
    // behind it. A cell cannot show a character and a part of the bar, so
    // the cell where the bar ends counts as filled when half of it is.
    const int filled_cells = rest * 2 >= eighths_per_cell ? full + 1 : full;
    const int text_width = clige::text_width(this->text);
    int x = text_width < width ? (width - text_width) / 2 : 0;
    const int y = (height - 1) / 2;

    std::size_t index = 0;
    while (index < this->text.size() && x < width) {
        const char32_t ch = detail::decode_utf8(this->text, index);
        const int ch_width = detail::char_width(ch);
        if (ch_width == 0) continue;

        const Color behind = x < filled_cells ? this->color : this->back;
        canvas.put(x, y, ch, Style{.fg = readable_on(behind), .bg = behind});
        x += ch_width;
    }
}

}  // namespace clige
