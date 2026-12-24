// Internal: making text fit the room a widget has for it.

#pragma once

#include <string>
#include <string_view>

#include <clige/canvas.hpp>
#include <clige/color.hpp>
#include <clige/widgets.hpp>

namespace clige::detail {

// How many cells these characters take.
int width_of(std::u32string_view text) noexcept;

// A line that is too long for `width` cells: its start, ending with "…".
std::u32string cut_line(std::u32string_view line, int width);

// One line of UTF-8 text as the characters to show in `width` cells. Text that
// needs more is cut and ends with "…".
std::u32string fitted(std::string_view text, int width);

// Draw one line of UTF-8 text in the `width` cells that start at (x, y). Text
// that needs more is cut and ends with "…"; text that needs less goes to the
// side `align` says.
void put_fitted(Canvas& canvas, int x, int y, std::string_view text, int width, const Style& style,
                Align align = Align::left);

}  // namespace clige::detail
