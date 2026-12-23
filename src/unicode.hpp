// Internal: just enough Unicode to put text in cells.

#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace clige::detail {

// How many cells a character takes: 0 (control or combining, not drawn),
// 1, or 2 (wide: CJK, most emoji). An approximation of the Unicode tables,
// not the full thing.
int char_width(char32_t ch) noexcept;

// Read the character that starts at str[index] and move index past it.
// Broken UTF-8 gives U+FFFD and moves on by one byte.
char32_t decode_utf8(std::string_view str, std::size_t& index) noexcept;

void append_utf8(std::string& out, char32_t ch);

}  // namespace clige::detail
