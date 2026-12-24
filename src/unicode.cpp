#include "unicode.hpp"

#include <algorithm>
#include <iterator>

namespace clige::detail {

namespace {

struct Range {
    char32_t first;
    char32_t last;
};

// Sorted, non-overlapping.
constexpr Range zero_width[] = {
    {0x0300, 0x036F}, {0x0483, 0x0489}, {0x0591, 0x05BD}, {0x0610, 0x061A}, {0x064B, 0x065F},
    {0x0E31, 0x0E31}, {0x0E34, 0x0E3A}, {0x0E47, 0x0E4E}, {0x1AB0, 0x1AFF}, {0x1DC0, 0x1DFF},
    {0x200B, 0x200F}, {0x2028, 0x202E}, {0x2060, 0x2064}, {0x20D0, 0x20FF}, {0xFE00, 0xFE0F},
    {0xFE20, 0xFE2F}, {0xFEFF, 0xFEFF}, {0xE0100, 0xE01EF},
};

// Sorted, non-overlapping.
constexpr Range wide[] = {
    {0x1100, 0x115F},   {0x231A, 0x231B},   {0x2329, 0x232A},   {0x23E9, 0x23EC},   {0x23F0, 0x23F0},
    {0x23F3, 0x23F3},   {0x25FD, 0x25FE},   {0x2614, 0x2615},   {0x2648, 0x2653},   {0x267F, 0x267F},
    {0x2693, 0x2693},   {0x26A1, 0x26A1},   {0x26AA, 0x26AB},   {0x26BD, 0x26BE},   {0x26C4, 0x26C5},
    {0x26CE, 0x26CE},   {0x26D4, 0x26D4},   {0x26EA, 0x26EA},   {0x26F2, 0x26F3},   {0x26F5, 0x26F5},
    {0x26FA, 0x26FA},   {0x26FD, 0x26FD},   {0x2705, 0x2705},   {0x270A, 0x270B},   {0x2728, 0x2728},
    {0x274C, 0x274C},   {0x274E, 0x274E},   {0x2753, 0x2755},   {0x2757, 0x2757},   {0x2795, 0x2797},
    {0x27B0, 0x27B0},   {0x27BF, 0x27BF},   {0x2B1B, 0x2B1C},   {0x2B50, 0x2B50},   {0x2B55, 0x2B55},
    {0x2E80, 0x303E},   {0x3041, 0x33FF},   {0x3400, 0x4DBF},   {0x4E00, 0x9FFF},   {0xA000, 0xA4CF},
    {0xA960, 0xA97F},   {0xAC00, 0xD7A3},   {0xF900, 0xFAFF},   {0xFE10, 0xFE19},   {0xFE30, 0xFE6F},
    {0xFF00, 0xFF60},   {0xFFE0, 0xFFE6},   {0x1F004, 0x1F004}, {0x1F0CF, 0x1F0CF}, {0x1F18E, 0x1F18E},
    {0x1F191, 0x1F19A}, {0x1F200, 0x1F2FF}, {0x1F300, 0x1F64F}, {0x1F680, 0x1F6FF}, {0x1F900, 0x1F9FF},
    {0x1FA70, 0x1FAFF}, {0x20000, 0x3FFFD},
};

template <std::size_t N>
bool in_table(const Range (&table)[N], char32_t ch) noexcept {
    const Range* it = std::upper_bound(std::begin(table), std::end(table), ch,
                                       [](char32_t value, const Range& range) { return value < range.first; });
    return it != std::begin(table) && ch <= std::prev(it)->last;
}

bool is_continuation(unsigned char byte) noexcept {
    return (byte & 0xC0) == 0x80;
}

}  // namespace

int char_width(char32_t ch) noexcept {
    if (ch < 0x20 || (ch >= 0x7F && ch < 0xA0)) return 0;  // control characters
    if (ch < 0x300) return 1;                              // fast path: Latin
    if (ch > 0x10FFFF) return 0;
    if (in_table(zero_width, ch)) return 0;
    if (in_table(wide, ch)) return 2;
    return 1;
}

char32_t decode_utf8(std::string_view str, std::size_t& index) noexcept {
    constexpr char32_t replacement = 0xFFFD;

    const auto byte = [&](std::size_t offset) { return static_cast<unsigned char>(str[index + offset]); };
    const unsigned char lead = byte(0);

    if (lead < 0x80) {
        index += 1;
        return lead;
    }

    int length = 0;
    char32_t value = 0;
    char32_t smallest = 0;  // rejects "overlong" encodings
    if ((lead & 0xE0) == 0xC0) {
        length = 2, value = lead & 0x1F, smallest = 0x80;
    } else if ((lead & 0xF0) == 0xE0) {
        length = 3, value = lead & 0x0F, smallest = 0x800;
    } else if ((lead & 0xF8) == 0xF0) {
        length = 4, value = lead & 0x07, smallest = 0x10000;
    } else {
        index += 1;
        return replacement;
    }

    if (index + static_cast<std::size_t>(length) > str.size()) {
        index += 1;
        return replacement;
    }
    for (int i = 1; i < length; ++i) {
        const unsigned char next = byte(static_cast<std::size_t>(i));
        if (!is_continuation(next)) {
            index += 1;
            return replacement;
        }
        value = (value << 6) | (next & 0x3F);
    }

    index += static_cast<std::size_t>(length);
    if (value < smallest || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) return replacement;
    return value;
}

void append_utf8(std::string& out, char32_t ch) {
    if (ch < 0x80) {
        out += static_cast<char>(ch);
    } else if (ch < 0x800) {
        out += static_cast<char>(0xC0 | (ch >> 6));
        out += static_cast<char>(0x80 | (ch & 0x3F));
    } else if (ch < 0x10000) {
        out += static_cast<char>(0xE0 | (ch >> 12));
        out += static_cast<char>(0x80 | ((ch >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (ch & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (ch >> 18));
        out += static_cast<char>(0x80 | ((ch >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((ch >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (ch & 0x3F));
    }
}

std::u32string characters_of(std::string_view text) {
    std::u32string characters;
    std::size_t index = 0;
    while (index < text.size()) characters += decode_utf8(text, index);
    return characters;
}

std::string utf8_of(std::u32string_view characters) {
    std::string text;
    for (const char32_t ch : characters) append_utf8(text, ch);
    return text;
}

}  // namespace clige::detail
