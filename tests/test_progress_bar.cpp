// The ProgressBar widget: a bar that fills up from the left.

#include <cmath>
#include <limits>

#include "test.hpp"

using clige::Buffer;
using clige::Color;
using clige::ProgressBar;
using clige::Style;

namespace {

// How much of a row is filled, in eighths of a cell: a full block counts 8,
// the narrower ones what they cover.
int eighths(const clige::Canvas& canvas, int y = 0) {
    int total = 0;
    for (int x = 0; x < canvas.width(); ++x) {
        const char32_t ch = test::ch(canvas, x, y);
        if (ch == U'█') total += 8;
        if (ch >= U'▉' && ch <= U'▏') total += static_cast<int>(U'▐' - ch);
    }
    return total;
}

// A bar of this many cells showing this value, as its characters.
std::string bar(int width, float value) {
    Buffer buffer(width, 1);
    ProgressBar{.value = value}.draw(buffer);
    return test::rows(buffer)[0];
}

const Color back = ProgressBar{}.back;

}  // namespace

TEST(an_empty_bar_shows_only_its_background) {
    Buffer buffer(6, 1);
    ProgressBar{.value = 0.0f}.draw(buffer);
    CHECK_ROWS(buffer, "      ");
    for (int x = 0; x < 6; ++x) CHECK_EQ(test::style(buffer, x, 0).bg, std::optional<Color>(back));
}

TEST(a_full_bar_is_filled_from_edge_to_edge) {
    CHECK_EQ(bar(6, 1.0f), "██████");
}

TEST(a_bar_fills_up_from_the_left) {
    CHECK_EQ(bar(10, 0.5f), "█████     ");
    CHECK_EQ(bar(10, 0.2f), "██        ");
    CHECK_EQ(bar(10, 0.9f), "█████████ ");
    CHECK_EQ(bar(4, 0.25f), "█   ");
}

TEST(the_end_of_the_bar_moves_in_eighths_of_a_cell) {
    CHECK_EQ(bar(1, 1.0f / 8), "▏");
    CHECK_EQ(bar(1, 2.0f / 8), "▎");
    CHECK_EQ(bar(1, 3.0f / 8), "▍");
    CHECK_EQ(bar(1, 4.0f / 8), "▌");
    CHECK_EQ(bar(1, 5.0f / 8), "▋");
    CHECK_EQ(bar(1, 6.0f / 8), "▊");
    CHECK_EQ(bar(1, 7.0f / 8), "▉");
    CHECK_EQ(bar(1, 8.0f / 8), "█");
}

TEST(full_cells_come_first_and_then_the_part_of_a_cell) {
    // 4 cells are 32 eighths; 0.6 of that is 19.2, so 19: two cells and three eighths.
    CHECK_EQ(bar(4, 0.6f), "██▍ ");
    CHECK_EQ(bar(10, 0.55f), "█████▌    ");
}

TEST(the_value_is_rounded_to_the_nearest_eighth) {
    CHECK_EQ(bar(1, 0.06f), " ");   // nearer to nothing than to one eighth
    CHECK_EQ(bar(1, 0.07f), "▏");
    CHECK_EQ(bar(1, 0.93f), "▉");
    CHECK_EQ(bar(1, 0.94f), "█");
}

TEST(a_value_outside_zero_to_one_is_the_nearest_end) {
    CHECK_EQ(bar(4, -0.5f), "    ");
    CHECK_EQ(bar(4, -1000.0f), "    ");
    CHECK_EQ(bar(4, 1.5f), "████");
    CHECK_EQ(bar(4, 1000.0f), "████");
    CHECK_EQ(bar(4, std::numeric_limits<float>::infinity()), "████");
    CHECK_EQ(bar(4, -std::numeric_limits<float>::infinity()), "    ");
}

TEST(a_value_that_is_not_a_number_shows_an_empty_bar) {
    CHECK_EQ(bar(4, std::nanf("")), "    ");
}

TEST(a_larger_value_never_shows_a_shorter_bar) {
    for (const int width : {1, 3, 10, 37}) {
        int before = 0;
        for (int step = 0; step <= 1000; ++step) {
            Buffer buffer(width, 1);
            ProgressBar{.value = static_cast<float>(step) / 1000.0f}.draw(buffer);
            const int now = eighths(buffer);
            CHECK(now >= before);
            before = now;
        }
        CHECK_EQ(before, width * 8);
    }
}

TEST(the_bar_is_never_more_than_half_an_eighth_off) {
    const int width = 20;
    for (int step = 0; step <= 400; ++step) {
        const float value = static_cast<float>(step) / 400.0f;
        Buffer buffer(width, 1);
        ProgressBar{.value = value}.draw(buffer);
        CHECK(std::fabs(static_cast<float>(eighths(buffer)) - value * width * 8) <= 0.5001f);
    }
}

// ---- colors ----------------------------------------------------------------------------------

TEST(a_bar_has_its_colors_without_being_told) {
    CHECK_EQ(ProgressBar{}.color, Color::green);
    CHECK(!(ProgressBar{}.back == ProgressBar{}.color));
    CHECK_EQ(ProgressBar{}.value, 0.0f);
    CHECK(ProgressBar{}.text.empty());
}

TEST(the_filled_part_has_the_color_of_the_bar) {
    Buffer buffer(4, 1);
    ProgressBar{.value = 0.5f, .color = Color::red, .back = Color::blue}.draw(buffer);
    for (int x = 0; x < 2; ++x) {
        // A block in the color on the color: it shows with and without colors.
        CHECK_EQ(test::ch(buffer, x, 0), U'█');
        CHECK_EQ(test::style(buffer, x, 0).fg, std::optional<Color>(Color::red));
        CHECK_EQ(test::style(buffer, x, 0).bg, std::optional<Color>(Color::red));
    }
}

TEST(the_empty_part_has_the_background_color) {
    Buffer buffer(4, 1);
    ProgressBar{.value = 0.5f, .color = Color::red, .back = Color::blue}.draw(buffer);
    for (int x = 2; x < 4; ++x) {
        CHECK_EQ(test::ch(buffer, x, 0), U' ');
        CHECK_EQ(test::style(buffer, x, 0).bg, std::optional<Color>(Color::blue));
    }
}

TEST(the_cell_where_the_bar_ends_has_both_colors) {
    Buffer buffer(2, 1);
    ProgressBar{.value = 0.75f, .color = Color::red, .back = Color::blue}.draw(buffer);
    CHECK_EQ(test::ch(buffer, 1, 0), U'▌');
    CHECK_EQ(test::style(buffer, 1, 0).fg, std::optional<Color>(Color::red));
    CHECK_EQ(test::style(buffer, 1, 0).bg, std::optional<Color>(Color::blue));
}

TEST(a_bar_covers_what_was_drawn_before) {
    Buffer buffer(4, 1);
    buffer.text(0, 0, "abcd", {.fg = Color::yellow, .bold = true, .underline = true});
    ProgressBar{.value = 0.5f}.draw(buffer);
    CHECK_ROWS(buffer, "██  ");
    for (int x = 0; x < 4; ++x) {
        CHECK(!test::style(buffer, x, 0).bold);
        CHECK(!test::style(buffer, x, 0).underline);
    }
    CHECK(!test::style(buffer, 3, 0).fg.has_value());
}

// ---- size ------------------------------------------------------------------------------------

TEST(a_bar_fills_every_row_of_its_canvas) {
    Buffer buffer(4, 3);
    ProgressBar{.value = 0.5f}.draw(buffer);
    CHECK_ROWS(buffer, "██  ", "██  ", "██  ");
    for (int y = 0; y < 3; ++y) CHECK_EQ(test::style(buffer, 3, y).bg, std::optional<Color>(back));
}

TEST(a_bar_fills_the_pane_it_is_given_and_nothing_else) {
    Buffer buffer(8, 3);
    auto pane = buffer.pane(2, 1, 4, 1);
    ProgressBar{.value = 0.5f}.draw(pane);
    CHECK_ROWS(buffer, "        ", "  ██    ", "        ");
    CHECK(test::style(buffer, 1, 1) == Style{});
    CHECK(test::style(buffer, 6, 1) == Style{});
    CHECK(test::style(buffer, 2, 0) == Style{});
    CHECK(test::style(buffer, 2, 2) == Style{});
    CHECK_EQ(test::style(buffer, 5, 1).bg, std::optional<Color>(back));
}

TEST(a_bar_can_be_drawn_into_a_pane_made_on_the_spot) {
    Buffer buffer(6, 1);
    const ProgressBar half{.value = 0.5f};
    half.draw(buffer.pane(1, 0, 4, 1));
    CHECK_ROWS(buffer, " ██   ");
}

TEST(a_bar_on_a_canvas_without_room_draws_nothing) {
    Buffer buffer(4, 2);
    ProgressBar{.value = 1.0f, .text = "done"}.draw(buffer.pane(1, 1, 0, 1));
    ProgressBar{.value = 1.0f, .text = "done"}.draw(buffer.pane(1, 1, 2, 0));
    ProgressBar{.value = 1.0f, .text = "done"}.draw(buffer.pane(9, 9, 3, 3));
    CHECK_ROWS(buffer, "    ", "    ");
    CHECK(test::style(buffer, 1, 1) == Style{});
}

TEST(a_bar_can_be_kept_and_changed) {
    Buffer buffer(4, 1);
    ProgressBar loading;
    loading.draw(buffer);
    CHECK_ROWS(buffer, "    ");
    loading.value = 0.75f;
    loading.draw(buffer);
    CHECK_ROWS(buffer, "███ ");
    loading.value = 0.25f;  // going back takes the fill away again
    loading.draw(buffer);
    CHECK_ROWS(buffer, "█   ");
}

// ---- text ------------------------------------------------------------------------------------

TEST(the_text_is_in_the_middle_of_the_bar) {
    Buffer buffer(10, 1);
    ProgressBar{.value = 0.0f, .text = "40%"}.draw(buffer);
    CHECK_ROWS(buffer, "   40%    ");
}

TEST(the_text_is_on_the_middle_row) {
    Buffer three(5, 3);
    ProgressBar{.value = 0.0f, .text = "abc"}.draw(three);
    CHECK_ROWS(three, "     ", " abc ", "     ");

    Buffer two(5, 2);
    ProgressBar{.value = 0.0f, .text = "abc"}.draw(two);
    CHECK_ROWS(two, " abc ", "     ");
}

TEST(the_text_replaces_the_bar_where_it_is_and_keeps_its_colors_behind) {
    Buffer buffer(6, 1);
    ProgressBar{.value = 0.5f, .text = "ab", .color = Color::red, .back = Color::blue}.draw(buffer);
    CHECK_ROWS(buffer, "██ab  ");
    CHECK_EQ(test::style(buffer, 2, 0).bg, std::optional<Color>(Color::red));   // on the filled part
    CHECK_EQ(test::style(buffer, 3, 0).bg, std::optional<Color>(Color::blue));  // on the empty part
}

TEST(under_the_text_the_cell_where_the_bar_ends_takes_the_color_it_has_most_of) {
    // One cell with a character on it cannot also show a part of the bar.
    for (int eighth = 0; eighth <= 8; ++eighth) {
        Buffer buffer(1, 1);
        ProgressBar{.value = static_cast<float>(eighth) / 8.0f, .text = "a", .color = Color::red, .back = Color::blue}
            .draw(buffer);
        CHECK_EQ(test::ch(buffer, 0, 0), U'a');
        CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(eighth >= 4 ? Color::red : Color::blue));
    }
}

TEST(the_text_is_black_on_a_light_color_and_white_on_a_dark_one) {
    Buffer buffer(4, 1);
    ProgressBar{.value = 0.5f, .text = "abcd", .color = Color::yellow, .back = Color::rgb(20, 20, 60)}.draw(buffer);
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::black));
    CHECK_EQ(test::style(buffer, 1, 0).fg, std::optional<Color>(Color::black));
    CHECK_EQ(test::style(buffer, 2, 0).fg, std::optional<Color>(Color::white));
    CHECK_EQ(test::style(buffer, 3, 0).fg, std::optional<Color>(Color::white));

    // The other way around.
    Buffer other(4, 1);
    ProgressBar{.value = 0.5f, .text = "abcd", .color = Color::rgb(20, 20, 60), .back = Color::white}.draw(other);
    CHECK_EQ(test::style(other, 0, 0).fg, std::optional<Color>(Color::white));
    CHECK_EQ(test::style(other, 3, 0).fg, std::optional<Color>(Color::black));
}

TEST(the_text_can_be_read_on_the_colors_a_bar_starts_with) {
    Buffer buffer(2, 1);
    ProgressBar{.value = 0.5f, .text = "ab"}.draw(buffer);
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::black));  // on green
    CHECK_EQ(test::style(buffer, 1, 0).fg, std::optional<Color>(Color::white));  // on dark gray
}

TEST(text_longer_than_the_bar_starts_at_the_left_and_is_cut) {
    Buffer buffer(4, 1);
    ProgressBar{.value = 0.0f, .text = "loading"}.draw(buffer);
    CHECK_ROWS(buffer, "load");
}

TEST(text_as_long_as_the_bar_covers_it) {
    Buffer buffer(4, 1);
    ProgressBar{.value = 1.0f, .text = "done"}.draw(buffer);
    CHECK_ROWS(buffer, "done");
}

TEST(the_text_handles_utf8_and_wide_characters) {
    Buffer buffer(8, 1);
    ProgressBar{.value = 0.0f, .text = "é漢"}.draw(buffer);
    // Three cells wide, so it starts at cell 2.
    CHECK_EQ(test::ch(buffer, 2, 0), U'é');
    CHECK_EQ(test::ch(buffer, 3, 0), U'漢');
    CHECK_EQ(test::ch(buffer, 5, 0), U' ');
}

TEST(characters_of_the_text_that_cannot_be_drawn_are_left_out) {
    Buffer buffer(6, 1);
    ProgressBar{.value = 0.0f, .text = "a\n\tb"}.draw(buffer);
    CHECK_ROWS(buffer, "  ab  ");
}
