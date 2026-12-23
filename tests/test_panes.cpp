// Canvas: pane(), split_x() and split_y().

#include "test.hpp"

using clige::Buffer;
using clige::Canvas;
using clige::Color;
using clige::Pane;

namespace {

void mark_corners(Canvas& canvas, char32_t ch) {
    canvas.put(0, 0, ch);
    canvas.put(canvas.width() - 1, canvas.height() - 1, ch);
}

}  // namespace

TEST(a_pane_has_its_own_size_and_origin) {
    Buffer buffer(6, 4);
    Pane pane = buffer.pane(2, 1, 3, 2);
    CHECK_EQ(pane.width(), 3);
    CHECK_EQ(pane.height(), 2);

    pane.put(0, 0, U'a');
    pane.put(2, 1, U'z');
    CHECK_ROWS(buffer, "      ", "  a   ", "    z ", "      ");
}

TEST(drawing_in_a_pane_is_clipped_to_the_pane) {
    Buffer buffer(6, 3);
    Pane pane = buffer.pane(1, 1, 3, 1);
    pane.text(0, 0, "hello");
    pane.text(0, 1, "below");
    pane.put(-1, 0, U'x');
    pane.fill_rect(-9, 1, 99, 99, U'#');
    CHECK_ROWS(buffer, "      ", " hel  ", "      ");
}

TEST(a_pane_is_cut_to_fit_its_parent) {
    Buffer buffer(6, 4);

    Pane bottom_right = buffer.pane(4, 2, 10, 10);
    CHECK_EQ(bottom_right.width(), 2);
    CHECK_EQ(bottom_right.height(), 2);

    Pane top_left = buffer.pane(-1, -1, 3, 3);
    CHECK_EQ(top_left.width(), 2);
    CHECK_EQ(top_left.height(), 2);
    top_left.put(0, 0, U'a');  // its (0, 0) is the parent's (0, 0)
    CHECK_EQ(test::ch(buffer, 0, 0), U'a');
}

TEST(a_pane_outside_its_parent_is_empty_and_harmless) {
    Buffer buffer(3, 2);
    for (Pane pane : {buffer.pane(3, 0, 2, 2), buffer.pane(0, 5, 2, 2), buffer.pane(-5, 0, 2, 2),
                      buffer.pane(0, 0, 0, 2), buffer.pane(0, 0, 2, -1)}) {
        CHECK_EQ(pane.width(), 0);
        CHECK_EQ(pane.height(), 0);
        pane.put(0, 0, U'x');
        pane.text(0, 0, "hello");
        pane.fill_rect(0, 0, 5, 5, U'#');
        pane.pixels().fill_circle(0, 0, 5, Color::red);
        pane.clear();
    }
    CHECK_ROWS(buffer, "   ", "   ");
}

TEST(a_default_pane_is_empty_and_harmless) {
    Pane pane;
    CHECK_EQ(pane.width(), 0);
    CHECK_EQ(pane.height(), 0);
    pane.text(0, 0, "hello");
    pane.clear();
}

TEST(panes_nest) {
    Buffer buffer(8, 4);
    Pane outer = buffer.pane(2, 1, 5, 3);
    Pane inner = outer.pane(1, 1, 2, 1);
    inner.text(0, 0, "abcdef");
    CHECK_ROWS(buffer, "        ", "        ", "   ab   ", "        ");

    Pane too_big = outer.pane(3, 0, 10, 10);  // cut to the outer pane, not the buffer
    CHECK_EQ(too_big.width(), 2);
    CHECK_EQ(too_big.height(), 3);
}

TEST(clearing_a_pane_leaves_the_rest_alone) {
    Buffer buffer(4, 2);
    buffer.text(0, 0, "abcd");
    buffer.text(0, 1, "efgh");
    buffer.pane(1, 0, 2, 1).clear();
    CHECK_ROWS(buffer, "a  d", "efgh");
}

TEST(split_x_cuts_left_and_right) {
    Buffer buffer(6, 2);
    auto [left, right] = buffer.split_x(2);
    CHECK_EQ(left.width(), 2);
    CHECK_EQ(right.width(), 4);
    CHECK_EQ(left.height(), 2);
    CHECK_EQ(right.height(), 2);

    mark_corners(left, U'L');
    mark_corners(right, U'R');
    CHECK_ROWS(buffer, "L R   ", " L   R");
}

TEST(split_x_with_a_negative_count_measures_from_the_right) {
    Buffer buffer(6, 1);
    auto [rest, side] = buffer.split_x(-2);
    CHECK_EQ(rest.width(), 4);
    CHECK_EQ(side.width(), 2);
    side.put(0, 0, U's');
    CHECK_ROWS(buffer, "    s ");
}

TEST(split_x_never_takes_more_than_there_is) {
    Buffer buffer(6, 1);

    auto [all, nothing] = buffer.split_x(100);
    CHECK_EQ(all.width(), 6);
    CHECK_EQ(nothing.width(), 0);

    auto [none, everything] = buffer.split_x(-100);
    CHECK_EQ(none.width(), 0);
    CHECK_EQ(everything.width(), 6);

    auto [zero, whole] = buffer.split_x(0);
    CHECK_EQ(zero.width(), 0);
    CHECK_EQ(whole.width(), 6);
}

TEST(split_y_cuts_top_and_bottom) {
    Buffer buffer(3, 5);
    auto [top, bottom] = buffer.split_y(2);
    CHECK_EQ(top.height(), 2);
    CHECK_EQ(bottom.height(), 3);
    CHECK_EQ(top.width(), 3);
    CHECK_EQ(bottom.width(), 3);

    mark_corners(top, U'T');
    mark_corners(bottom, U'B');
    CHECK_ROWS(buffer, "T  ", "  T", "B  ", "   ", "  B");
}

TEST(split_y_with_a_negative_count_measures_from_the_bottom) {
    Buffer buffer(3, 4);
    auto [content, status] = buffer.split_y(-1);
    CHECK_EQ(content.height(), 3);
    CHECK_EQ(status.height(), 1);
    status.text(0, 0, "ok");
    CHECK_ROWS(buffer, "   ", "   ", "   ", "ok ");
}

TEST(split_y_never_takes_more_than_there_is) {
    Buffer buffer(2, 3);
    auto [all, nothing] = buffer.split_y(100);
    CHECK_EQ(all.height(), 3);
    CHECK_EQ(nothing.height(), 0);
    auto [none, everything] = buffer.split_y(-100);
    CHECK_EQ(none.height(), 0);
    CHECK_EQ(everything.height(), 3);
}

TEST(splits_can_be_split_again) {
    // The layout from the README: sidebar | (content over a status line).
    Buffer buffer(8, 3);
    auto [sidebar, rest] = buffer.split_x(3);
    auto [content, status] = rest.split_y(-1);

    sidebar.fill_rect(0, 0, 99, 99, U's');
    content.fill_rect(0, 0, 99, 99, U'c');
    status.fill_rect(0, 0, 99, 99, U'-');
    CHECK_ROWS(buffer, "sssccccc", "sssccccc", "sss-----");
}

TEST(one_drawing_function_works_on_buffers_and_panes) {
    Buffer buffer(6, 2);
    Pane pane = buffer.pane(3, 1, 3, 1);
    const auto label = [](Canvas& where) { where.text(0, 0, "hi"); };
    label(buffer);
    label(pane);
    CHECK_ROWS(buffer, "hi    ", "   hi ");
}

TEST(a_pane_left_over_from_a_bigger_canvas_cannot_write_outside) {
    // This is what happens to a pane kept across a terminal resize.
    Buffer buffer(8, 4);
    Pane pane = buffer.pane(4, 2, 4, 2);

    clige::detail::Access::area(buffer).grid->resize(3, 2);  // the storage shrinks under the pane

    pane.put(0, 0, U'x');
    pane.text(0, 1, "hello");
    pane.fill_rect(0, 0, 4, 2, U'#');
    pane.pixels().fill_rect(0, 0, 4, 4, Color::red);
    pane.clear();

    for (const clige::detail::Cell& cell : clige::detail::Access::area(buffer).grid->cells) {
        CHECK(cell == clige::detail::Cell{});
    }
}
