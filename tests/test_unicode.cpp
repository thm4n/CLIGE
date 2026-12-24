// UTF-8 reading and writing, character widths, text_width().

#include "test.hpp"

using clige::detail::append_utf8;
using clige::detail::char_width;
using clige::detail::decode_utf8;

namespace {

constexpr char32_t replacement = 0xFFFD;

// Decode the first character of a string; also report how many bytes it took.
char32_t first(std::string_view text, std::size_t* used = nullptr) {
    std::size_t index = 0;
    const char32_t ch = decode_utf8(text, index);
    if (used != nullptr) *used = index;
    return ch;
}

}  // namespace

TEST(decodes_one_byte_characters) {
    std::size_t used = 0;
    CHECK_EQ(first("a", &used), U'a');
    CHECK_EQ(used, std::size_t{1});
}

TEST(decodes_two_three_and_four_byte_characters) {
    std::size_t used = 0;
    CHECK_EQ(first("é", &used), U'é');
    CHECK_EQ(used, std::size_t{2});
    CHECK_EQ(first("★", &used), U'★');
    CHECK_EQ(used, std::size_t{3});
    CHECK_EQ(first("😀", &used), char32_t{0x1F600});
    CHECK_EQ(used, std::size_t{4});
}

TEST(decodes_a_whole_string_in_order) {
    const std::string_view text = "aé★";
    std::size_t index = 0;
    CHECK_EQ(decode_utf8(text, index), U'a');
    CHECK_EQ(decode_utf8(text, index), U'é');
    CHECK_EQ(decode_utf8(text, index), U'★');
    CHECK_EQ(index, text.size());
}

TEST(broken_utf8_becomes_a_replacement_and_moves_one_byte) {
    std::size_t used = 0;
    CHECK_EQ(first("\x80", &used), replacement);  // continuation byte with no start
    CHECK_EQ(used, std::size_t{1});
    CHECK_EQ(first("\xE2\x98", &used), replacement);  // cut off in the middle
    CHECK_EQ(used, std::size_t{1});
    CHECK_EQ(first("\xE2\x28\xA1", &used), replacement);  // wrong byte in the middle
    CHECK_EQ(used, std::size_t{1});
    CHECK_EQ(first("\xFF", &used), replacement);  // never valid
    CHECK_EQ(used, std::size_t{1});
}

TEST(overlong_and_surrogate_encodings_are_rejected) {
    CHECK_EQ(first("\xC0\xAF"), replacement);      // '/' written with two bytes
    CHECK_EQ(first("\xED\xA0\x80"), replacement);  // U+D800, half of a UTF-16 pair
    CHECK_EQ(first("\xF4\x90\x80\x80"), replacement);  // past the end of Unicode
}

TEST(encoding_then_decoding_gives_the_same_character) {
    for (const char32_t ch : {U'a', U'\u007F', U'\u0080', U'é', U'\u07FF', U'\u0800', U'★', U'\uFFFD',
                              char32_t{0x10000}, char32_t{0x1F600}, char32_t{0x10FFFF}}) {
        std::string bytes;
        append_utf8(bytes, ch);
        std::size_t used = 0;
        CHECK_EQ(first(bytes, &used), ch);
        CHECK_EQ(used, bytes.size());
    }
}

TEST(ordinary_characters_are_one_cell_wide) {
    CHECK_EQ(char_width(U'a'), 1);
    CHECK_EQ(char_width(U' '), 1);
    CHECK_EQ(char_width(U'é'), 1);
    CHECK_EQ(char_width(U'★'), 1);
    CHECK_EQ(char_width(U'─'), 1);
    CHECK_EQ(char_width(U'█'), 1);
    CHECK_EQ(char_width(char32_t{0x28FF}), 1);  // braille
}

TEST(control_and_combining_characters_take_no_cell) {
    CHECK_EQ(char_width(U'\n'), 0);
    CHECK_EQ(char_width(U'\t'), 0);
    CHECK_EQ(char_width(U'\x1b'), 0);
    CHECK_EQ(char_width(char32_t{0x7F}), 0);
    CHECK_EQ(char_width(char32_t{0x0301}), 0);  // combining acute accent
    CHECK_EQ(char_width(char32_t{0x200B}), 0);  // zero width space
    CHECK_EQ(char_width(char32_t{0xFE0F}), 0);  // variation selector
    CHECK_EQ(char_width(char32_t{0x110000}), 0);  // not a character at all
}

TEST(cjk_and_emoji_are_two_cells_wide) {
    CHECK_EQ(char_width(U'漢'), 2);
    CHECK_EQ(char_width(U'あ'), 2);
    CHECK_EQ(char_width(U'한'), 2);
    CHECK_EQ(char_width(char32_t{0x1F600}), 2);  // 😀
    CHECK_EQ(char_width(U'Ａ'), 2);              // full-width A
}

TEST(text_width_counts_cells_not_bytes) {
    CHECK_EQ(clige::text_width(""), 0);
    CHECK_EQ(clige::text_width("hello"), 5);
    CHECK_EQ(clige::text_width("héllo"), 5);
    CHECK_EQ(clige::text_width("漢字"), 4);
    CHECK_EQ(clige::text_width("a😀b"), 4);
    CHECK_EQ(clige::text_width("e\xCC\x81"), 1);  // e + combining accent
    CHECK_EQ(clige::text_width("a\nb"), 2);
}

TEST(to_utf8_turns_one_character_into_text) {
    CHECK_EQ(clige::to_utf8(U'a'), "a");
    CHECK_EQ(clige::to_utf8(U'é'), "é");
    CHECK_EQ(clige::to_utf8(U'漢'), "漢");
    CHECK_EQ(clige::to_utf8(U'😀'), "😀");
}

TEST(to_utf8_of_no_character_is_empty) {
    // Event::ch is 0 for keys that type nothing, so adding it to a string adds nothing.
    CHECK_EQ(clige::to_utf8(0), "");
}

TEST(to_utf8_of_a_number_that_is_not_a_character_is_a_replacement) {
    CHECK_EQ(clige::to_utf8(0xD800), "\xEF\xBF\xBD");
    CHECK_EQ(clige::to_utf8(0x110000), "\xEF\xBF\xBD");
}

TEST(to_utf8_and_text_width_agree) {
    CHECK_EQ(clige::text_width(clige::to_utf8(U'a')), 1);
    CHECK_EQ(clige::text_width(clige::to_utf8(U'漢')), 2);
}
