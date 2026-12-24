// The Label widget: text that is aligned and wrapped.

#include "test.hpp"

using clige::Align;
using clige::Buffer;
using clige::Color;
using clige::Label;
using clige::Style;
using clige::detail::wide_tail;

TEST(a_label_draws_its_text_in_the_top_left_corner) {
    Buffer buffer(8, 2);
    Label{.text = "hello"}.draw(buffer);
    CHECK_ROWS(buffer, "hello   ", "        ");
}

TEST(a_label_with_no_text_draws_nothing) {
    Buffer buffer(4, 2);
    Label{}.draw(buffer);
    CHECK_ROWS(buffer, "    ", "    ");
}

TEST(a_label_can_be_kept_and_changed) {
    Buffer buffer(6, 1);
    Label label{.text = "one"};
    label.draw(buffer);
    CHECK_ROWS(buffer, "one   ");

    buffer.clear();
    label.text = "two";
    label.align = Align::right;
    label.draw(buffer);
    CHECK_ROWS(buffer, "   two");
}

// ---- line breaks and wrapping ---------------------------------------------------------------

TEST(a_line_break_starts_a_new_row) {
    Buffer buffer(6, 3);
    Label{.text = "one\ntwo\nthree"}.draw(buffer);
    CHECK_ROWS(buffer, "one   ", "two   ", "three ");
}

TEST(an_empty_line_leaves_a_row_empty) {
    Buffer buffer(4, 3);
    Label{.text = "a\n\nb"}.draw(buffer);
    CHECK_ROWS(buffer, "a   ", "    ", "b   ");
}

TEST(a_long_line_continues_on_the_next_row_between_words) {
    Buffer buffer(10, 3);
    Label{.text = "the quick brown fox"}.draw(buffer);
    CHECK_ROWS(buffer, "the quick ", "brown fox ", "          ");
}

TEST(a_row_takes_as_many_words_as_fit) {
    Buffer buffer(9, 3);
    Label{.text = "aa bb cc dd ee"}.draw(buffer);
    CHECK_ROWS(buffer, "aa bb cc ", "dd ee    ", "         ");
}

TEST(a_word_that_ends_exactly_at_the_edge_stays_on_its_row) {
    Buffer buffer(5, 2);
    Label{.text = "hello world"}.draw(buffer);
    CHECK_ROWS(buffer, "hello", "world");
}

TEST(a_word_longer_than_a_row_is_broken_where_the_row_ends) {
    Buffer buffer(4, 3);
    Label{.text = "abcdefghij"}.draw(buffer);
    CHECK_ROWS(buffer, "abcd", "efgh", "ij  ");
}

TEST(a_long_word_after_a_short_one_starts_on_its_own_row) {
    Buffer buffer(6, 3);
    Label{.text = "a bcdefghij"}.draw(buffer);
    CHECK_ROWS(buffer, "a     ", "bcdefg", "hij   ");
}

TEST(the_spaces_where_a_row_is_broken_are_not_drawn) {
    Buffer buffer(5, 2);
    Label{.text = "one     two"}.draw(buffer);
    CHECK_ROWS(buffer, "one  ", "two  ");
}

TEST(several_spaces_inside_a_row_are_kept) {
    Buffer buffer(10, 1);
    Label{.text = "a   b  c"}.draw(buffer);
    CHECK_ROWS(buffer, "a   b  c  ");
}

TEST(spaces_at_the_start_of_a_line_are_kept) {
    Buffer buffer(8, 2);
    Label{.text = "  one\n two"}.draw(buffer);
    CHECK_ROWS(buffer, "  one   ", " two    ");
}

TEST(spaces_at_the_start_of_a_line_stay_with_a_long_first_word) {
    // There is no earlier word to end the row after, so the word is broken where the row ends.
    Buffer buffer(5, 3);
    Label{.text = "  abcdefg"}.draw(buffer);
    CHECK_ROWS(buffer, "  abc", "defg ", "     ");
}

TEST(a_line_of_only_spaces_is_one_empty_row) {
    Buffer buffer(3, 3);
    Label{.text = "a\n          \nb"}.draw(buffer);
    CHECK_ROWS(buffer, "a  ", "   ", "b  ");
}

TEST(each_line_is_wrapped_by_itself) {
    Buffer buffer(6, 4);
    Label{.text = "aa bb cc\ndd ee ff"}.draw(buffer);
    CHECK_ROWS(buffer, "aa bb ", "cc    ", "dd ee ", "ff    ");
}

TEST(rows_that_do_not_fit_are_left_out) {
    Buffer buffer(3, 2);
    Label{.text = "one two six ten"}.draw(buffer);
    CHECK_ROWS(buffer, "one", "two");

    Buffer lines(3, 2);
    Label{.text = "a\nb\nc\nd"}.draw(lines);
    CHECK_ROWS(lines, "a  ", "b  ");
}

TEST(a_label_one_cell_wide_puts_one_character_on_each_row) {
    Buffer buffer(1, 4);
    Label{.text = "ab c"}.draw(buffer);
    CHECK_ROWS(buffer, "a", "b", "c", " ");
}

// ---- without wrapping ------------------------------------------------------------------------

TEST(without_wrapping_a_long_line_is_cut_and_ends_with_dots) {
    Buffer buffer(8, 2);
    Label{.text = "the quick brown fox", .wrap = false}.draw(buffer);
    CHECK_ROWS(buffer, "the qui…", "        ");
}

TEST(without_wrapping_a_line_that_just_fits_is_not_cut) {
    Buffer buffer(5, 1);
    Label{.text = "hello", .wrap = false}.draw(buffer);
    CHECK_ROWS(buffer, "hello");

    Buffer narrower(4, 1);
    Label{.text = "hello", .wrap = false}.draw(narrower);
    CHECK_ROWS(narrower, "hel…");
}

TEST(without_wrapping_line_breaks_still_start_new_rows) {
    Buffer buffer(5, 3);
    Label{.text = "abcdefgh\nxy\nabcdefgh", .wrap = false}.draw(buffer);
    CHECK_ROWS(buffer, "abcd…", "xy   ", "abcd…");
}

TEST(without_wrapping_one_cell_shows_only_the_dots) {
    Buffer buffer(1, 1);
    Label{.text = "hello", .wrap = false}.draw(buffer);
    CHECK_ROWS(buffer, "…");
}

// ---- alignment -------------------------------------------------------------------------------

TEST(a_label_can_be_centered) {
    Buffer buffer(9, 1);
    Label{.text = "abc", .align = Align::center}.draw(buffer);
    CHECK_ROWS(buffer, "   abc   ");
}

TEST(when_it_cannot_be_exactly_centered_the_spare_cell_is_on_the_right) {
    Buffer buffer(8, 1);
    Label{.text = "abc", .align = Align::center}.draw(buffer);
    CHECK_ROWS(buffer, "  abc   ");
}

TEST(a_label_can_be_right_aligned) {
    Buffer buffer(8, 1);
    Label{.text = "abc", .align = Align::right}.draw(buffer);
    CHECK_ROWS(buffer, "     abc");
}

TEST(every_row_is_aligned_by_itself) {
    Buffer centered(9, 3);
    Label{.text = "a\nbbb\nccccc", .align = Align::center}.draw(centered);
    CHECK_ROWS(centered, "    a    ", "   bbb   ", "  ccccc  ");

    Buffer right(11, 2);
    Label{.text = "the quick brown", .align = Align::right}.draw(right);
    CHECK_ROWS(right, "  the quick", "      brown");
}

TEST(spaces_at_the_end_of_a_wrapped_row_do_not_push_it_off_the_edge) {
    Buffer buffer(6, 2);
    Label{.text = "abc    def", .align = Align::right}.draw(buffer);
    CHECK_ROWS(buffer, "   abc", "   def");
}

TEST(a_cut_line_is_aligned_like_any_other) {
    Buffer buffer(6, 2);
    Label{.text = "abcdefghij\nxy", .align = Align::right, .wrap = false}.draw(buffer);
    CHECK_ROWS(buffer, "abcde…", "    xy");
}

// ---- other characters ------------------------------------------------------------------------

TEST(a_label_handles_utf8) {
    Buffer buffer(7, 1);
    Label{.text = "héllo ★", .align = Align::right}.draw(buffer);
    CHECK_ROWS(buffer, "héllo ★");
    CHECK_EQ(test::ch(buffer, 1, 0), U'é');
}

TEST(wide_characters_count_as_two_cells_when_wrapping) {
    Buffer buffer(5, 2);
    Label{.text = "漢字漢字"}.draw(buffer);
    // Two fit on a row; the third would need a sixth cell.
    CHECK_EQ(test::ch(buffer, 0, 0), U'漢');
    CHECK_EQ(test::ch(buffer, 1, 0), wide_tail);
    CHECK_EQ(test::ch(buffer, 2, 0), U'字');
    CHECK_EQ(test::ch(buffer, 4, 0), U' ');
    CHECK_EQ(test::ch(buffer, 0, 1), U'漢');
    CHECK_EQ(test::ch(buffer, 2, 1), U'字');
}

TEST(wide_characters_count_as_two_cells_when_aligning_and_cutting) {
    Buffer right(6, 1);
    Label{.text = "漢字", .align = Align::right}.draw(right);
    CHECK_EQ(test::ch(right, 1, 0), U' ');
    CHECK_EQ(test::ch(right, 2, 0), U'漢');
    CHECK_EQ(test::ch(right, 4, 0), U'字');

    Buffer cut(4, 1);
    Label{.text = "漢字漢", .wrap = false}.draw(cut);
    // One wide character, the dots, and a cell to spare: a second one would not leave room for the dots.
    CHECK_EQ(test::ch(cut, 0, 0), U'漢');
    CHECK_EQ(test::ch(cut, 2, 0), U'…');
    CHECK_EQ(test::ch(cut, 3, 0), U' ');
}

TEST(a_wide_character_in_a_label_one_cell_wide_does_not_hang) {
    Buffer buffer(1, 3);
    Label{.text = "漢a字"}.draw(buffer);
    CHECK_EQ(test::ch(buffer, 0, 1), U'a');
}

TEST(characters_that_cannot_be_drawn_are_left_out) {
    Buffer buffer(6, 2);
    Label{.text = "a\tb\r\nc\x01" "d"}.draw(buffer);
    CHECK_ROWS(buffer, "ab    ", "cd    ");
}

TEST(a_label_survives_broken_utf8) {
    Buffer buffer(4, 1);
    Label{.text = "a\xFFz"}.draw(buffer);
    CHECK_EQ(test::ch(buffer, 0, 0), U'a');
    CHECK_EQ(test::ch(buffer, 1, 0), char32_t{0xFFFD});
    CHECK_EQ(test::ch(buffer, 2, 0), U'z');
}

// ---- style -----------------------------------------------------------------------------------

TEST(the_style_is_applied_to_the_text) {
    Buffer buffer(6, 1);
    Label{.text = "ab", .align = Align::right, .style = {.fg = Color::green, .bold = true}}.draw(buffer);
    for (int x = 4; x < 6; ++x) {
        CHECK_EQ(test::style(buffer, x, 0).fg, std::optional<Color>(Color::green));
        CHECK(test::style(buffer, x, 0).bold);
    }
    CHECK(test::style(buffer, 0, 0) == Style{});
}

TEST(a_color_is_enough_for_a_style) {
    Buffer buffer(2, 1);
    Label{.text = "a", .style = Color::red}.draw(buffer);
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::red));
}

TEST(without_a_background_only_the_cells_of_the_text_are_touched) {
    Buffer buffer(6, 2);
    buffer.fill_rect(0, 0, 6, 2, U'.', {.bg = Color::blue});
    Label{.text = "ab", .align = Align::center, .style = Color::white}.draw(buffer);
    CHECK_ROWS(buffer, "..ab..", "......");
    // The text sits on the background that was there.
    CHECK_EQ(test::style(buffer, 2, 0).bg, std::optional<Color>(Color::blue));
    CHECK_EQ(test::style(buffer, 2, 0).fg, std::optional<Color>(Color::white));
}

TEST(with_a_background_the_whole_canvas_is_filled_with_it) {
    Buffer buffer(6, 2);
    buffer.fill_rect(0, 0, 6, 2, U'.', {.bg = Color::blue});
    Label{.text = "ab", .align = Align::center, .style = {.fg = Color::black, .bg = Color::yellow}}.draw(buffer);
    CHECK_ROWS(buffer, "  ab  ", "      ");
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 6; ++x) CHECK_EQ(test::style(buffer, x, y).bg, std::optional<Color>(Color::yellow));
    }
    CHECK_EQ(test::style(buffer, 2, 0).fg, std::optional<Color>(Color::black));
    // The filled cells carry the background only.
    CHECK(!test::style(buffer, 0, 0).fg.has_value());
}

// ---- where it is drawn -----------------------------------------------------------------------

TEST(a_label_fills_the_pane_it_is_given_and_nothing_else) {
    Buffer buffer(10, 4);
    auto pane = buffer.pane(2, 1, 5, 2);
    Label{.text = "one two three four", .style = {.bg = Color::blue}}.draw(pane);
    CHECK_ROWS(buffer, "          ", "  one     ", "  two     ", "          ");
    CHECK(!test::style(buffer, 1, 1).bg.has_value());
    CHECK(!test::style(buffer, 7, 1).bg.has_value());
    CHECK(!test::style(buffer, 2, 0).bg.has_value());
    CHECK(!test::style(buffer, 2, 3).bg.has_value());
    CHECK_EQ(test::style(buffer, 6, 2).bg, std::optional<Color>(Color::blue));
}

TEST(a_label_can_be_drawn_into_a_pane_made_on_the_spot) {
    Buffer buffer(8, 2);
    const Label label{.text = "hi", .align = Align::right};
    label.draw(buffer.pane(1, 1, 4, 1));
    CHECK_ROWS(buffer, "        ", "   hi   ");
}

TEST(a_label_on_a_canvas_without_room_draws_nothing) {
    Buffer buffer(4, 2);
    Label{.text = "hello", .style = {.bg = Color::red}}.draw(buffer.pane(1, 1, 0, 1));
    Label{.text = "hello", .style = {.bg = Color::red}}.draw(buffer.pane(1, 1, 2, 0));
    Label{.text = "hello", .wrap = false}.draw(buffer.pane(9, 9, 3, 3));
    CHECK_ROWS(buffer, "    ", "    ");
    CHECK(test::style(buffer, 1, 1) == Style{});
}
