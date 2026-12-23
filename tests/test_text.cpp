// Canvas: clear(), put() and text().

#include "test.hpp"

using clige::Buffer;
using clige::Color;
using clige::Style;
using clige::detail::wide_tail;

TEST(a_new_buffer_is_empty) {
    Buffer buffer(4, 2);
    CHECK_ROWS(buffer, "    ", "    ");
    CHECK(test::style(buffer, 0, 0) == Style{});
}

TEST(put_places_one_character) {
    Buffer buffer(5, 2);
    buffer.put(1, 0, U'x');
    buffer.put(4, 1, U'★');
    CHECK_ROWS(buffer, " x   ", "    ★");
}

TEST(put_outside_the_canvas_is_ignored) {
    Buffer buffer(3, 2);
    buffer.put(-1, 0, U'x');
    buffer.put(0, -1, U'x');
    buffer.put(3, 0, U'x');
    buffer.put(0, 2, U'x');
    buffer.put(1000000, 1000000, U'x');
    CHECK_ROWS(buffer, "   ", "   ");
}

TEST(put_stores_the_style) {
    Buffer buffer(2, 1);
    buffer.put(0, 0, U'a', {.fg = Color::red, .bg = Color::blue, .bold = true, .underline = true});
    const Style style = test::style(buffer, 0, 0);
    CHECK_EQ(style.fg, std::optional<Color>(Color::red));
    CHECK_EQ(style.bg, std::optional<Color>(Color::blue));
    CHECK(style.bold);
    CHECK(style.underline);
    CHECK(!style.italic);
}

TEST(put_without_background_keeps_the_one_in_the_cell) {
    Buffer buffer(2, 1);
    buffer.put(0, 0, U' ', {.bg = Color::blue});
    buffer.put(0, 0, U'a', Color::red);
    CHECK_EQ(test::ch(buffer, 0, 0), U'a');
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::red));
    CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(Color::blue));
}

TEST(put_with_background_replaces_the_one_in_the_cell) {
    Buffer buffer(2, 1);
    buffer.put(0, 0, U' ', {.bg = Color::blue});
    buffer.put(0, 0, U'a', {.bg = Color::green});
    CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(Color::green));
}

TEST(put_without_foreground_resets_it) {
    Buffer buffer(1, 1);
    buffer.put(0, 0, U'a', Color::red);
    buffer.put(0, 0, U'b');
    CHECK(!test::style(buffer, 0, 0).fg);
}

TEST(put_ignores_characters_that_cannot_be_drawn) {
    Buffer buffer(2, 1);
    buffer.put(0, 0, U'a');
    buffer.put(0, 0, U'\n');
    buffer.put(0, 0, char32_t{0x0301});  // combining accent
    CHECK_ROWS(buffer, "a ");
}

TEST(a_wide_character_takes_two_cells) {
    Buffer buffer(4, 1);
    buffer.put(0, 0, U'漢', Color::red);
    CHECK_EQ(test::ch(buffer, 0, 0), U'漢');
    CHECK_EQ(test::ch(buffer, 1, 0), wide_tail);
    CHECK_EQ(test::ch(buffer, 2, 0), U' ');
    CHECK_EQ(test::style(buffer, 1, 0).fg, std::optional<Color>(Color::red));
}

TEST(a_wide_character_that_does_not_fit_becomes_a_space) {
    Buffer buffer(3, 1);
    buffer.put(2, 0, U'漢');
    CHECK_EQ(test::ch(buffer, 2, 0), U' ');
}

TEST(overwriting_half_of_a_wide_character_blanks_the_other_half) {
    Buffer buffer(4, 1);

    buffer.put(0, 0, U'漢');
    buffer.put(1, 0, U'a');  // on the second half
    CHECK_EQ(test::ch(buffer, 0, 0), U' ');
    CHECK_EQ(test::ch(buffer, 1, 0), U'a');

    buffer.put(2, 0, U'漢');
    buffer.put(2, 0, U'b');  // on the first half
    CHECK_EQ(test::ch(buffer, 2, 0), U'b');
    CHECK_EQ(test::ch(buffer, 3, 0), U' ');
}

TEST(a_wide_character_over_two_others_replaces_both) {
    Buffer buffer(4, 1);
    buffer.text(0, 0, "abcd");
    buffer.put(1, 0, U'漢');
    CHECK_EQ(test::ch(buffer, 0, 0), U'a');
    CHECK_EQ(test::ch(buffer, 1, 0), U'漢');
    CHECK_EQ(test::ch(buffer, 2, 0), wide_tail);
    CHECK_EQ(test::ch(buffer, 3, 0), U'd');
}

TEST(text_draws_a_string) {
    Buffer buffer(6, 2);
    buffer.text(1, 0, "hi");
    buffer.text(0, 1, "there");
    CHECK_ROWS(buffer, " hi   ", "there ");
}

TEST(text_is_cut_at_the_right_edge) {
    Buffer buffer(4, 1);
    buffer.text(2, 0, "hello");
    CHECK_ROWS(buffer, "  he");
}

TEST(text_that_starts_left_of_the_canvas_shows_its_end) {
    Buffer buffer(4, 1);
    buffer.text(-2, 0, "hello");
    CHECK_ROWS(buffer, "llo ");
}

TEST(text_on_a_row_outside_the_canvas_is_ignored) {
    Buffer buffer(4, 2);
    buffer.text(0, -1, "up");
    buffer.text(0, 2, "down");
    CHECK_ROWS(buffer, "    ", "    ");
}

TEST(text_handles_utf8) {
    Buffer buffer(7, 1);
    buffer.text(0, 0, "héllo ★");
    CHECK_ROWS(buffer, "héllo ★");
    CHECK_EQ(test::ch(buffer, 1, 0), U'é');
    CHECK_EQ(test::ch(buffer, 6, 0), U'★');
}

TEST(text_gives_wide_characters_two_cells) {
    Buffer buffer(6, 1);
    buffer.text(0, 0, "漢字a");
    CHECK_EQ(test::ch(buffer, 0, 0), U'漢');
    CHECK_EQ(test::ch(buffer, 2, 0), U'字');
    CHECK_EQ(test::ch(buffer, 4, 0), U'a');
    CHECK_EQ(test::ch(buffer, 5, 0), U' ');
}

TEST(text_skips_characters_that_cannot_be_drawn) {
    Buffer buffer(4, 1);
    buffer.text(0, 0, "a\nb\tc");
    CHECK_ROWS(buffer, "abc ");
}

TEST(text_survives_broken_utf8) {
    Buffer buffer(4, 1);
    buffer.text(0, 0, "a\xFFz");
    CHECK_EQ(test::ch(buffer, 0, 0), U'a');
    CHECK_EQ(test::ch(buffer, 1, 0), char32_t{0xFFFD});
    CHECK_EQ(test::ch(buffer, 2, 0), U'z');
}

TEST(text_applies_the_style_to_every_cell) {
    Buffer buffer(4, 1);
    buffer.text(0, 0, "abc", {.fg = Color::green, .italic = true});
    for (int x = 0; x < 3; ++x) {
        CHECK_EQ(test::style(buffer, x, 0).fg, std::optional<Color>(Color::green));
        CHECK(test::style(buffer, x, 0).italic);
    }
    CHECK(test::style(buffer, 3, 0) == Style{});
}

TEST(text_without_background_sits_on_what_is_there) {
    Buffer buffer(4, 1);
    buffer.fill_rect(0, 0, 4, 1, {.bg = Color::blue});
    buffer.text(1, 0, "ab", Color::white);
    CHECK_EQ(test::style(buffer, 1, 0).bg, std::optional<Color>(Color::blue));
    CHECK_EQ(test::style(buffer, 2, 0).bg, std::optional<Color>(Color::blue));
    CHECK_EQ(test::style(buffer, 1, 0).fg, std::optional<Color>(Color::white));
}

TEST(clear_empties_every_cell) {
    Buffer buffer(3, 2);
    buffer.text(0, 0, "abc", {.fg = Color::red, .bg = Color::blue, .bold = true});
    buffer.put(1, 1, U'漢');
    buffer.clear();
    CHECK_ROWS(buffer, "   ", "   ");
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 3; ++x) CHECK(test::cell(buffer, x, y) == clige::detail::Cell{});
    }
}
