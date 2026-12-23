// Turning cells into terminal bytes: color detection, color conversion,
// style codes, the frame diff and plain rows.

#include "ansi.hpp"
#include "test.hpp"

using clige::Color;
using clige::Style;
using clige::detail::ColorMode;
using clige::detail::Environment;
using clige::detail::Grid;

namespace {

std::string style_code(const Style& style, ColorMode mode) {
    std::string out;
    clige::detail::append_style(out, style, mode);
    return out;
}

std::string frame(const Grid* previous, const Grid& next, ColorMode mode = ColorMode::truecolor) {
    std::string out;
    clige::detail::render_frame(previous, next, mode, out);
    return out;
}

std::string as_rows(const Grid& grid, ColorMode mode) {
    std::string out;
    clige::detail::render_rows(grid, mode, out);
    return out;
}

// Write text into a grid through the same path the public API uses.
void write(Grid& grid, int x, int y, std::string_view text, const Style& style = {}) {
    const clige::detail::Area area{&grid, 0, 0, grid.width, grid.height};
    std::size_t index = 0;
    while (index < text.size()) {
        const char32_t ch = clige::detail::decode_utf8(text, index);
        clige::detail::put(area, x, y, ch, style);
        x += clige::detail::char_width(ch);
    }
}

const std::string erase = "\x1b[0m\x1b[2J";

}  // namespace

// ---- what can the terminal show ------------------------------------------------------

TEST(output_that_is_not_a_terminal_gets_plain_text) {
    CHECK(detect_color_mode(false, Environment{.colorterm = "truecolor", .term = "xterm-256color"}) ==
          ColorMode::plain);
}

TEST(a_dumb_terminal_gets_plain_text) {
    CHECK(detect_color_mode(true, Environment{.term = "dumb"}) == ColorMode::plain);
}

TEST(no_color_turns_colors_off_but_keeps_styles) {
    CHECK(detect_color_mode(true, Environment{.no_color = "1", .colorterm = "truecolor", .term = "xterm"}) ==
          ColorMode::mono);
}

TEST(truecolor_is_detected_several_ways) {
    CHECK(detect_color_mode(true, Environment{.colorterm = "truecolor", .term = "xterm"}) == ColorMode::truecolor);
    CHECK(detect_color_mode(true, Environment{.colorterm = "24bit", .term = "xterm"}) == ColorMode::truecolor);
    CHECK(detect_color_mode(true, Environment{.term = "xterm", .wt_session = "abc"}) == ColorMode::truecolor);
    CHECK(detect_color_mode(true, Environment{.term = "xterm-kitty"}) == ColorMode::truecolor);
    CHECK(detect_color_mode(true, Environment{.term = "xterm-direct"}) == ColorMode::truecolor);
}

TEST(a_256_color_terminal_is_detected_from_its_name) {
    CHECK(detect_color_mode(true, Environment{.term = "xterm-256color"}) == ColorMode::ansi256);
    CHECK(detect_color_mode(true, Environment{.term = "screen-256color"}) == ColorMode::ansi256);
}

TEST(any_other_terminal_gets_16_colors) {
    CHECK(detect_color_mode(true, Environment{.term = "xterm"}) == ColorMode::ansi16);
    CHECK(detect_color_mode(true, Environment{}) == ColorMode::ansi16);
}

// ---- color conversion ------------------------------------------------------------------

TEST(colors_map_to_the_256_palette) {
    using clige::detail::to_ansi256;
    CHECK_EQ(to_ansi256(Color::rgb(0, 0, 0)), 16);
    CHECK_EQ(to_ansi256(Color::rgb(255, 255, 255)), 231);
    CHECK_EQ(to_ansi256(Color::rgb(255, 0, 0)), 196);
    CHECK_EQ(to_ansi256(Color::rgb(0, 255, 0)), 46);
    CHECK_EQ(to_ansi256(Color::rgb(0, 0, 255)), 21);
    CHECK_EQ(to_ansi256(Color::rgb(95, 135, 175)), 67);   // exactly on the cube
    CHECK_EQ(to_ansi256(Color::rgb(100, 130, 180)), 67);  // near it
}

TEST(grays_map_to_the_gray_ramp) {
    using clige::detail::to_ansi256;
    CHECK_EQ(to_ansi256(Color::rgb(128, 128, 128)), 244);
    CHECK_EQ(to_ansi256(Color::rgb(8, 8, 8)), 232);
    CHECK_EQ(to_ansi256(Color::rgb(238, 238, 238)), 255);
    CHECK_EQ(to_ansi256(Color::rgb(60, 60, 60)), 237);  // 58 is the nearest step
}

TEST(colors_map_to_the_16_classic_colors) {
    using clige::detail::to_ansi16;
    CHECK_EQ(to_ansi16(Color::rgb(0, 0, 0)), 0);
    CHECK_EQ(to_ansi16(Color::rgb(200, 10, 10)), 1);
    CHECK_EQ(to_ansi16(Color::rgb(0, 205, 0)), 2);
    CHECK_EQ(to_ansi16(Color::rgb(0, 0, 238)), 4);
    CHECK_EQ(to_ansi16(Color::rgb(127, 127, 127)), 8);
    CHECK_EQ(to_ansi16(Color::rgb(255, 0, 0)), 9);
    CHECK_EQ(to_ansi16(Color::rgb(100, 100, 255)), 12);
    CHECK_EQ(to_ansi16(Color::rgb(255, 255, 255)), 15);
}

// ---- style codes -------------------------------------------------------------------------

TEST(the_plain_style_is_a_reset) {
    CHECK_EQ(style_code({}, ColorMode::truecolor), std::string("\x1b[0m"));
}

TEST(each_attribute_has_its_code) {
    CHECK_EQ(style_code({.bold = true}, ColorMode::truecolor), std::string("\x1b[0;1m"));
    CHECK_EQ(style_code({.dim = true}, ColorMode::truecolor), std::string("\x1b[0;2m"));
    CHECK_EQ(style_code({.italic = true}, ColorMode::truecolor), std::string("\x1b[0;3m"));
    CHECK_EQ(style_code({.underline = true}, ColorMode::truecolor), std::string("\x1b[0;4m"));
    CHECK_EQ(style_code({.reverse = true}, ColorMode::truecolor), std::string("\x1b[0;7m"));
    CHECK_EQ(style_code({.strike = true}, ColorMode::truecolor), std::string("\x1b[0;9m"));
    CHECK_EQ(style_code({.bold = true, .dim = true, .italic = true, .underline = true, .reverse = true, .strike = true},
                        ColorMode::truecolor),
             std::string("\x1b[0;1;2;3;4;7;9m"));
}

TEST(colors_in_truecolor_mode) {
    CHECK_EQ(style_code({.fg = Color::rgb(1, 2, 3)}, ColorMode::truecolor), std::string("\x1b[0;38;2;1;2;3m"));
    CHECK_EQ(style_code({.bg = Color::rgb(4, 5, 6)}, ColorMode::truecolor), std::string("\x1b[0;48;2;4;5;6m"));
    CHECK_EQ(style_code({.fg = Color::rgb(1, 2, 3), .bg = Color::rgb(4, 5, 6), .bold = true}, ColorMode::truecolor),
             std::string("\x1b[0;1;38;2;1;2;3;48;2;4;5;6m"));
}

TEST(colors_in_256_mode) {
    CHECK_EQ(style_code({.fg = Color::rgb(255, 0, 0), .bg = Color::rgb(0, 0, 0)}, ColorMode::ansi256),
             std::string("\x1b[0;38;5;196;48;5;16m"));
}

TEST(colors_in_16_mode) {
    CHECK_EQ(style_code({.fg = Color::rgb(205, 0, 0)}, ColorMode::ansi16), std::string("\x1b[0;31m"));
    CHECK_EQ(style_code({.fg = Color::rgb(255, 0, 0)}, ColorMode::ansi16), std::string("\x1b[0;91m"));
    CHECK_EQ(style_code({.bg = Color::rgb(0, 0, 238)}, ColorMode::ansi16), std::string("\x1b[0;44m"));
    CHECK_EQ(style_code({.bg = Color::rgb(255, 255, 255)}, ColorMode::ansi16), std::string("\x1b[0;107m"));
}

TEST(mono_mode_drops_colors_and_keeps_attributes) {
    CHECK_EQ(style_code({.fg = Color::red, .bg = Color::blue, .bold = true}, ColorMode::mono),
             std::string("\x1b[0;1m"));
}

TEST(plain_mode_writes_no_codes_at_all) {
    CHECK_EQ(style_code({.fg = Color::red, .bold = true}, ColorMode::plain), std::string());
}

// ---- the frame diff ------------------------------------------------------------------------

TEST(the_first_frame_erases_and_draws_what_is_not_empty) {
    Grid next(3, 2);
    write(next, 1, 1, "a");
    CHECK_EQ(frame(nullptr, next), erase + "\x1b[2;2H" + "a");
}

TEST(an_empty_first_frame_only_erases) {
    Grid next(3, 2);
    CHECK_EQ(frame(nullptr, next), erase);
}

TEST(an_unchanged_frame_sends_nothing) {
    Grid previous(5, 3);
    write(previous, 0, 0, "hello", Color::red);
    Grid next = previous;
    CHECK_EQ(frame(&previous, next), std::string());
}

TEST(one_changed_cell_sends_one_move_and_one_character) {
    Grid previous(5, 3);
    write(previous, 0, 0, "hello");
    Grid next = previous;
    write(next, 2, 1, "x");
    CHECK_EQ(frame(&previous, next), std::string("\x1b[2;3Hx"));
}

TEST(changed_cells_next_to_each_other_share_one_move) {
    Grid previous(5, 1);
    Grid next = previous;
    write(next, 1, 0, "abc");
    CHECK_EQ(frame(&previous, next), std::string("\x1b[1;2Habc"));
}

TEST(changed_cells_apart_get_their_own_moves) {
    Grid previous(6, 1);
    Grid next = previous;
    write(next, 0, 0, "a");
    write(next, 4, 0, "b");
    CHECK_EQ(frame(&previous, next), std::string("\x1b[1;1Ha\x1b[1;5Hb"));
}

TEST(a_styled_cell_sets_its_style_and_resets_at_the_end) {
    Grid previous(3, 1);
    Grid next = previous;
    write(next, 0, 0, "a", Color::rgb(255, 0, 0));
    CHECK_EQ(frame(&previous, next), std::string("\x1b[1;1H\x1b[0;38;2;255;0;0ma\x1b[0m"));
}

TEST(cells_with_the_same_style_share_one_style_code) {
    Grid previous(4, 1);
    Grid next = previous;
    write(next, 0, 0, "ab", {.bold = true});
    write(next, 2, 0, "c");
    CHECK_EQ(frame(&previous, next), std::string("\x1b[1;1H\x1b[0;1mab\x1b[0mc"));
}

TEST(a_cell_that_only_changes_style_is_sent_again) {
    Grid previous(2, 1);
    write(previous, 0, 0, "a");
    Grid next = previous;
    write(next, 0, 0, "a", {.underline = true});
    CHECK_EQ(frame(&previous, next), std::string("\x1b[1;1H\x1b[0;4ma\x1b[0m"));
}

TEST(an_erased_cell_is_sent_as_a_space) {
    Grid previous(3, 1);
    write(previous, 0, 0, "abc");
    Grid next(3, 1);
    write(next, 0, 0, "a");
    write(next, 2, 0, "c");
    CHECK_EQ(frame(&previous, next), std::string("\x1b[1;2H "));
}

TEST(a_new_size_draws_from_nothing) {
    Grid previous(3, 1);
    write(previous, 0, 0, "abc");
    Grid next(4, 1);
    write(next, 0, 0, "abc");
    CHECK_EQ(frame(&previous, next), erase + "\x1b[1;1H" + "abc");
}

TEST(a_wide_character_moves_the_cursor_two_cells) {
    Grid previous(4, 1);
    Grid next = previous;
    write(next, 0, 0, "漢a");
    CHECK_EQ(frame(&previous, next), std::string("\x1b[1;1H漢a"));
}

TEST(after_the_last_column_the_cursor_is_placed_again) {
    Grid previous(2, 2);
    Grid next = previous;
    write(next, 0, 0, "ab");
    write(next, 0, 1, "cd");
    CHECK_EQ(frame(&previous, next), std::string("\x1b[1;1Hab\x1b[2;1Hcd"));
}

TEST(the_frame_uses_the_color_mode) {
    Grid previous(1, 1);
    Grid next = previous;
    write(next, 0, 0, "a", Color::rgb(255, 0, 0));
    CHECK_EQ(frame(&previous, next, ColorMode::ansi256), std::string("\x1b[1;1H\x1b[0;38;5;196ma\x1b[0m"));
    CHECK_EQ(frame(&previous, next, ColorMode::ansi16), std::string("\x1b[1;1H\x1b[0;91ma\x1b[0m"));
    CHECK_EQ(frame(&previous, next, ColorMode::mono), std::string("\x1b[1;1H\x1b[0ma\x1b[0m"));
}

// ---- plain rows (for print) ------------------------------------------------------------------

TEST(rows_in_plain_mode_are_just_text) {
    Grid grid(5, 3);
    write(grid, 0, 0, "hi", {.fg = Color::red, .bold = true});
    write(grid, 2, 2, "漢!");
    CHECK_EQ(as_rows(grid, ColorMode::plain), std::string("hi\n\n  漢!\n"));
}

TEST(rows_drop_the_empty_cells_at_the_end_only) {
    Grid grid(6, 1);
    write(grid, 1, 0, "a b");
    CHECK_EQ(as_rows(grid, ColorMode::plain), std::string(" a b\n"));
}

TEST(rows_with_color_set_and_reset_the_style_per_row) {
    Grid grid(4, 2);
    write(grid, 0, 0, "ab", Color::rgb(255, 0, 0));
    write(grid, 2, 0, "c");
    write(grid, 0, 1, "d", {.bold = true});
    CHECK_EQ(as_rows(grid, ColorMode::truecolor),
             std::string("\x1b[0;38;2;255;0;0mab\x1b[0mc\n\x1b[0;1md\x1b[0m\n"));
}

TEST(a_background_only_cell_at_the_end_of_a_row_is_kept) {
    Grid grid(3, 1);
    write(grid, 1, 0, " ", {.bg = Color::rgb(0, 0, 255)});
    CHECK_EQ(as_rows(grid, ColorMode::truecolor), std::string(" \x1b[0;48;2;0;0;255m \x1b[0m\n"));
}
