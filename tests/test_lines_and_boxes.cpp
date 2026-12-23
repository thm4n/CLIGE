// Canvas: hline(), vline() and box().

#include "test.hpp"

using clige::Border;
using clige::Buffer;
using clige::Color;
using clige::Style;

TEST(hline_draws_a_horizontal_line) {
    Buffer buffer(6, 2);
    buffer.hline(1, 0, 3);
    CHECK_ROWS(buffer, " ───  ", "      ");
}

TEST(hline_is_clipped_on_both_sides) {
    Buffer buffer(4, 1);
    buffer.hline(-2, 0, 5);  // columns -2 .. 2
    CHECK_ROWS(buffer, "─── ");
    buffer.clear();
    buffer.hline(2, 0, 100);
    CHECK_ROWS(buffer, "  ──");
}

TEST(hline_with_no_length_draws_nothing) {
    Buffer buffer(4, 1);
    buffer.hline(0, 0, 0);
    buffer.hline(0, 0, -3);
    CHECK_ROWS(buffer, "    ");
}

TEST(hline_outside_the_canvas_draws_nothing) {
    Buffer buffer(4, 2);
    buffer.hline(0, -1, 4);
    buffer.hline(0, 2, 4);
    buffer.hline(10, 0, 4);
    CHECK_ROWS(buffer, "    ", "    ");
}

TEST(hline_uses_the_style) {
    Buffer buffer(3, 1);
    buffer.hline(0, 0, 3, Color::cyan);
    CHECK_EQ(test::style(buffer, 2, 0).fg, std::optional<Color>(Color::cyan));
}

TEST(vline_draws_a_vertical_line) {
    Buffer buffer(3, 4);
    buffer.vline(1, 0, 3);
    CHECK_ROWS(buffer, " │ ", " │ ", " │ ", "   ");
}

TEST(vline_is_clipped_on_both_sides) {
    Buffer buffer(1, 3);
    buffer.vline(0, -5, 7);  // rows -5 .. 1
    CHECK_ROWS(buffer, "│", "│", " ");
    buffer.clear();
    buffer.vline(0, 1, 100);
    CHECK_ROWS(buffer, " ", "│", "│");
}

TEST(vline_with_no_length_draws_nothing) {
    Buffer buffer(1, 2);
    buffer.vline(0, 0, 0);
    buffer.vline(0, 0, -1);
    CHECK_ROWS(buffer, " ", " ");
}

TEST(vline_uses_the_style) {
    Buffer buffer(1, 2);
    buffer.vline(0, 0, 2, {.fg = Color::red, .bold = true});
    CHECK_EQ(test::style(buffer, 0, 1).fg, std::optional<Color>(Color::red));
    CHECK(test::style(buffer, 0, 1).bold);
}

TEST(box_draws_a_light_border_by_default) {
    Buffer buffer(4, 3);
    buffer.box(0, 0, 4, 3);
    CHECK_ROWS(buffer, "┌──┐", "│  │", "└──┘");
}

TEST(box_draws_every_border_kind) {
    Buffer buffer(4, 3);

    buffer.box(0, 0, 4, 3, {}, Border::light);
    CHECK_ROWS(buffer, "┌──┐", "│  │", "└──┘");

    buffer.box(0, 0, 4, 3, {}, Border::heavy);
    CHECK_ROWS(buffer, "┏━━┓", "┃  ┃", "┗━━┛");

    buffer.box(0, 0, 4, 3, {}, Border::double_);
    CHECK_ROWS(buffer, "╔══╗", "║  ║", "╚══╝");

    buffer.box(0, 0, 4, 3, {}, Border::rounded);
    CHECK_ROWS(buffer, "╭──╮", "│  │", "╰──╯");

    buffer.box(0, 0, 4, 3, {}, Border::ascii);
    CHECK_ROWS(buffer, "+--+", "|  |", "+--+");
}

TEST(box_at_an_offset) {
    Buffer buffer(6, 4);
    buffer.box(1, 1, 4, 3);
    CHECK_ROWS(buffer, "      ", " ┌──┐ ", " │  │ ", " └──┘ ");
}

TEST(the_smallest_box_is_four_corners) {
    Buffer buffer(2, 2);
    buffer.box(0, 0, 2, 2);
    CHECK_ROWS(buffer, "┌┐", "└┘");
}

TEST(a_box_one_cell_thin_is_a_line) {
    Buffer flat(4, 1);
    flat.box(0, 0, 4, 1);
    CHECK_ROWS(flat, "────");

    Buffer tall(1, 3);
    tall.box(0, 0, 1, 3);
    CHECK_ROWS(tall, "│", "│", "│");
}

TEST(a_box_with_no_size_draws_nothing) {
    Buffer buffer(3, 3);
    buffer.box(0, 0, 0, 3);
    buffer.box(0, 0, 3, 0);
    buffer.box(0, 0, -2, -2);
    CHECK_ROWS(buffer, "   ", "   ", "   ");
}

TEST(a_box_that_sticks_out_is_clipped) {
    Buffer buffer(3, 2);
    buffer.box(1, 0, 4, 3);
    CHECK_ROWS(buffer, " ┌─", " │ ");

    buffer.clear();
    buffer.box(-1, -1, 3, 3);
    CHECK_ROWS(buffer, " │ ", "─┘ ");
}

TEST(a_huge_box_does_not_hang) {
    Buffer buffer(3, 3);
    buffer.box(-1000000000, -1000000000, 2000000000, 2000000000);
    buffer.box(1, 1, 2147483647, 2147483647);
    CHECK_EQ(test::ch(buffer, 1, 1), U'┌');
}

TEST(box_leaves_the_inside_alone) {
    Buffer buffer(4, 3);
    buffer.put(1, 1, U'x', Color::red);
    buffer.box(0, 0, 4, 3);
    CHECK_ROWS(buffer, "┌──┐", "│x │", "└──┘");
    CHECK_EQ(test::style(buffer, 1, 1).fg, std::optional<Color>(Color::red));
}

TEST(box_uses_the_style_on_the_border_only) {
    Buffer buffer(3, 3);
    buffer.box(0, 0, 3, 3, Color::cyan, Border::rounded);
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::cyan));
    CHECK_EQ(test::style(buffer, 1, 0).fg, std::optional<Color>(Color::cyan));
    CHECK_EQ(test::style(buffer, 2, 2).fg, std::optional<Color>(Color::cyan));
    CHECK(test::style(buffer, 1, 1) == Style{});
}
