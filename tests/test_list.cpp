// The List widget: many rows, one of them selected. The keys, the drawing of
// the rows and where a click lands are the same as in a Menu and are tested
// in test_menu.cpp; here is what a List does differently: a click selects
// before it picks, the wheel scrolls, and a scroll bar shows where you are.

#include <string>
#include <vector>

#include "fake_events.hpp"
#include "test.hpp"

using clige::Buffer;
using clige::Color;
using clige::Key;
using clige::List;
using clige::Style;

using test::click;
using test::key;
using test::wheel_down;
using test::wheel_up;

namespace {

// A list with the rows "0", "1", "2" and so on.
List numbered(int count) {
    List list;
    for (int row = 0; row < count; ++row) list.items.push_back(std::to_string(row));
    return list;
}

// The scroll bar as text, top to bottom: '#' for the thumb, '|' for the track
// and '?' for anything else.
std::string scroll_bar(const clige::Canvas& canvas) {
    std::string bar;
    for (int y = 0; y < canvas.height(); ++y) {
        const char32_t ch = test::ch(canvas, canvas.width() - 1, y);
        bar += ch == U'▐' ? '#' : ch == U'▕' ? '|' : '?';
    }
    return bar;
}

// Which row of the canvas is drawn as the selected one, or -1 when none is.
int highlighted_row(const clige::Canvas& canvas) {
    for (int y = 0; y < canvas.height(); ++y) {
        if (test::style(canvas, 0, y).reverse) return y;
    }
    return -1;
}

}  // namespace

// ---- the rows --------------------------------------------------------------------------------

TEST(a_list_draws_one_row_for_each_item) {
    Buffer buffer(6, 4);
    List list{.items = {"one", "two", "three"}};
    list.draw(buffer);
    CHECK_ROWS(buffer, "one   ", "two   ", "three ", "      ");
    CHECK_EQ(highlighted_row(buffer), 0);
}

TEST(a_list_takes_the_same_keys_as_a_menu) {
    Buffer buffer(4, 4);
    List list = numbered(20);
    list.draw(buffer);
    CHECK(!list.handle(key(Key::down)));
    CHECK_EQ(list.selected, 1);
    CHECK(!list.handle(key(Key::page_down)));
    CHECK_EQ(list.selected, 5);
    CHECK(!list.handle(key(Key::end)));
    CHECK_EQ(list.selected, 19);
    CHECK(!list.handle(key(Key::page_up)));
    CHECK_EQ(list.selected, 15);
    CHECK(!list.handle(key(Key::up)));
    CHECK_EQ(list.selected, 14);
    CHECK(!list.handle(key(Key::home)));
    CHECK_EQ(list.selected, 0);
    CHECK(list.handle(key(Key::enter)));
    CHECK_EQ(list.selected, 0);
}

TEST(a_list_that_is_not_focused_ignores_the_keyboard_and_shows_its_bar_in_gray) {
    Buffer buffer(4, 4);
    List list = numbered(3);
    list.focused = false;
    CHECK(!list.handle(key(Key::down)));
    CHECK(!list.handle(key(Key::enter)));
    CHECK_EQ(list.selected, 0);
    list.draw(buffer);
    CHECK(!test::style(buffer, 0, 0).reverse);
    CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(Color::rgb(88, 88, 88)));
    CHECK_EQ(test::style(buffer, 3, 0).bg, std::optional<Color>(Color::rgb(88, 88, 88)));
}

TEST(a_list_without_rows_draws_nothing_and_picks_nothing) {
    Buffer buffer(4, 2);
    List list;
    list.draw(buffer);
    CHECK_ROWS(buffer, "    ", "    ");
    CHECK_EQ(highlighted_row(buffer), -1);
    CHECK(!list.handle(key(Key::enter)));
    CHECK(!list.handle(click(0, 0)));
    CHECK(!list.handle(wheel_down(0, 0)));
    CHECK_EQ(list.selected, 0);
}

TEST(a_list_can_be_drawn_into_a_pane_made_on_the_spot) {
    Buffer buffer(8, 3);
    List list{.items = {"one", "two"}};
    list.draw(buffer.pane(2, 1, 4, 2));
    CHECK_ROWS(buffer, "        ", "  one   ", "  two   ");
    CHECK(!list.handle(click(3, 2)));
    CHECK_EQ(list.selected, 1);
}

// ---- clicks ----------------------------------------------------------------------------------

TEST(a_click_on_a_row_selects_it_without_picking_it) {
    Buffer buffer(6, 4);
    List list = numbered(4);
    list.draw(buffer);
    CHECK(!list.handle(click(2, 2)));
    CHECK_EQ(list.selected, 2);
    CHECK(!list.handle(click(0, 3)));
    CHECK_EQ(list.selected, 3);
}

TEST(a_click_on_the_selected_row_picks_it) {
    Buffer buffer(6, 4);
    List list = numbered(4);
    list.draw(buffer);
    CHECK(list.handle(click(1, 0)));  // row 0 is selected from the start
    CHECK_EQ(list.selected, 0);

    CHECK(!list.handle(click(1, 2)));
    CHECK(list.handle(click(4, 2)));
    CHECK_EQ(list.selected, 2);
}

TEST(a_click_below_the_last_row_of_a_list_does_nothing) {
    Buffer buffer(6, 5);
    List list = numbered(2);
    list.selected = 1;
    list.draw(buffer);
    CHECK(!list.handle(click(0, 2)));
    CHECK(!list.handle(click(0, 4)));
    CHECK_EQ(list.selected, 1);
}

TEST(a_click_in_a_scrolled_list_is_on_the_row_that_is_shown_there) {
    Buffer buffer(4, 3);
    List list = numbered(10);
    list.selected = 6;
    list.draw(buffer);  // shows 4, 5, 6
    CHECK(!list.handle(click(0, 1)));
    CHECK_EQ(list.selected, 5);
    CHECK(list.handle(click(0, 1)));
}

// ---- the wheel -------------------------------------------------------------------------------

TEST(the_wheel_scrolls_a_list_one_row_at_a_time) {
    Buffer buffer(4, 3);
    List list = numbered(10);
    list.selected = 2;
    list.draw(buffer);
    CHECK(!list.handle(wheel_down(1, 1)));
    CHECK_EQ(list.top, 1);
    list.draw(buffer);
    CHECK_EQ(test::ch(buffer, 0, 0), U'1');
    CHECK_EQ(test::ch(buffer, 0, 2), U'3');
    CHECK_EQ(list.selected, 2);  // still in view: it stays

    CHECK(!list.handle(wheel_up(1, 1)));
    CHECK_EQ(list.top, 0);
}

TEST(the_selected_row_comes_along_when_the_wheel_would_scroll_it_out_of_view) {
    Buffer buffer(4, 3);
    List list = numbered(10);
    list.draw(buffer);
    list.handle(wheel_down(0, 0));
    CHECK_EQ(list.top, 1);
    CHECK_EQ(list.selected, 1);
    list.handle(wheel_down(0, 0));
    list.handle(wheel_down(0, 0));
    CHECK_EQ(list.top, 3);
    CHECK_EQ(list.selected, 3);

    // And the other way, at the bottom of the view.
    list.selected = 5;
    list.handle(wheel_up(0, 0));
    CHECK_EQ(list.top, 2);
    CHECK_EQ(list.selected, 4);

    // Drawing does not scroll back.
    list.draw(buffer);
    CHECK_EQ(list.top, 2);
    CHECK_EQ(test::ch(buffer, 0, 0), U'2');
}

TEST(the_wheel_stops_at_the_first_and_the_last_row) {
    Buffer buffer(4, 3);
    List list = numbered(5);
    list.draw(buffer);
    list.handle(wheel_up(0, 0));
    CHECK_EQ(list.top, 0);
    CHECK_EQ(list.selected, 0);
    for (int turn = 0; turn < 9; ++turn) list.handle(wheel_down(0, 0));
    CHECK_EQ(list.top, 2);
    CHECK_EQ(list.selected, 2);
    list.draw(buffer);
    CHECK_EQ(test::ch(buffer, 0, 2), U'4');
}

TEST(the_wheel_only_works_over_the_list) {
    Buffer buffer(20, 10);
    List list = numbered(10);
    list.draw(buffer.pane(5, 2, 6, 3));
    CHECK(!list.handle(wheel_down(4, 3)));
    CHECK(!list.handle(wheel_down(11, 3)));
    CHECK(!list.handle(wheel_down(6, 1)));
    CHECK(!list.handle(wheel_down(6, 5)));
    CHECK_EQ(list.top, 0);
    CHECK(!list.handle(wheel_down(6, 3)));
    CHECK_EQ(list.top, 1);
}

TEST(the_wheel_does_nothing_in_a_list_whose_rows_all_fit) {
    Buffer buffer(4, 5);
    List list = numbered(3);
    list.selected = 2;
    list.draw(buffer);
    list.handle(wheel_down(0, 0));
    list.handle(wheel_up(0, 0));
    CHECK_EQ(list.top, 0);
    CHECK_EQ(list.selected, 2);
}

// ---- the scroll bar --------------------------------------------------------------------------

TEST(a_list_whose_rows_all_fit_has_no_scroll_bar) {
    Buffer buffer(4, 3);
    List list{.items = {"aaaa", "bbbb", "cccc"}};
    list.draw(buffer);
    CHECK_ROWS(buffer, "aaaa", "bbbb", "cccc");
}

TEST(a_list_with_more_rows_than_fit_has_a_scroll_bar_on_its_right_edge) {
    Buffer buffer(4, 3);
    List list = numbered(9);
    list.draw(buffer);
    CHECK_ROWS(buffer, "0  ▐", "1  ▕", "2  ▕");
}

TEST(the_text_and_the_selected_row_stop_before_the_scroll_bar) {
    Buffer buffer(5, 2);
    List list{.items = {"abcdefg", "abcd", "x"}};
    list.draw(buffer);
    CHECK_ROWS(buffer, "abc…▐", "abcd▕");
    CHECK(test::style(buffer, 3, 0).reverse);
    CHECK(!test::style(buffer, 4, 0).reverse);
}

TEST(the_thumb_is_as_large_a_part_of_the_bar_as_the_rows_in_view_are_of_all_rows) {
    Buffer buffer(3, 6);
    List half = numbered(12);
    half.draw(buffer);
    CHECK_EQ(scroll_bar(buffer), std::string("###|||"));

    List third = numbered(18);
    third.draw(buffer);
    CHECK_EQ(scroll_bar(buffer), std::string("##||||"));

    List almost_all = numbered(7);
    almost_all.draw(buffer);
    CHECK_EQ(scroll_bar(buffer), std::string("#####|"));
}

TEST(the_thumb_is_never_smaller_than_one_cell) {
    Buffer buffer(3, 4);
    List list = numbered(1000);
    list.draw(buffer);
    CHECK_EQ(scroll_bar(buffer), std::string("#|||"));
}

TEST(the_thumb_moves_down_as_the_list_scrolls) {
    Buffer buffer(3, 4);
    List list = numbered(8);  // the thumb is 2 cells, with 2 cells to move in over 4 rows of scrolling

    list.draw(buffer);
    CHECK_EQ(scroll_bar(buffer), std::string("##||"));

    list.selected = 5;  // top is 2: half way
    list.draw(buffer);
    CHECK_EQ(list.top, 2);
    CHECK_EQ(scroll_bar(buffer), std::string("|##|"));

    list.selected = 7;  // top is 4: the end
    list.draw(buffer);
    CHECK_EQ(list.top, 4);
    CHECK_EQ(scroll_bar(buffer), std::string("||##"));
}

TEST(each_place_of_the_thumb_stands_for_its_share_of_the_rows) {
    Buffer buffer(3, 4);
    List list = numbered(1000);
    int at_the_top = 0;
    int at_the_bottom = 0;
    for (int top = 0; top <= 996; ++top) {
        list.top = top;
        list.selected = top;
        list.draw(buffer);
        CHECK_EQ(list.top, top);
        const std::string bar = scroll_bar(buffer);
        if (bar == "#|||") ++at_the_top;
        if (bar == "|||#") ++at_the_bottom;
        if (top == 0) CHECK_EQ(bar, std::string("#|||"));
        if (top == 996) CHECK_EQ(bar, std::string("|||#"));
    }
    // Four places for 997 ways to be scrolled. The two at the ends get half as
    // many as the two in the middle, so the thumb leaves an end early.
    CHECK(at_the_top > 100 && at_the_top < 250);
    CHECK(at_the_bottom > 100 && at_the_bottom < 250);
}

TEST(the_track_of_the_scroll_bar_is_dimmed_and_the_thumb_is_not) {
    Buffer buffer(3, 3);
    List list = numbered(9);
    list.style = {.fg = Color::cyan, .bg = Color::blue};
    list.draw(buffer);
    CHECK_EQ(scroll_bar(buffer), std::string("#||"));
    CHECK(!test::style(buffer, 2, 0).dim);
    CHECK(test::style(buffer, 2, 1).dim);
    for (int y = 0; y < 3; ++y) {
        CHECK_EQ(test::style(buffer, 2, y).fg, std::optional<Color>(Color::cyan));
        CHECK_EQ(test::style(buffer, 2, y).bg, std::optional<Color>(Color::blue));
    }
}

TEST(a_list_one_cell_wide_shows_its_rows_and_no_scroll_bar) {
    Buffer buffer(1, 2);
    List list = numbered(5);
    list.draw(buffer);
    CHECK_ROWS(buffer, "0", "1");
}

TEST(a_click_on_the_scroll_bar_counts_for_the_row_next_to_it) {
    Buffer buffer(4, 3);
    List list = numbered(9);
    list.draw(buffer);
    CHECK(!list.handle(click(3, 2)));
    CHECK_EQ(list.selected, 2);
}

TEST(the_scroll_bar_goes_away_when_rows_are_taken_away) {
    Buffer buffer(4, 3);
    List list = numbered(9);
    list.selected = 8;
    list.draw(buffer);
    CHECK_EQ(scroll_bar(buffer), std::string("||#"));

    list.items.resize(3);
    buffer.clear();
    list.draw(buffer);
    CHECK_ROWS(buffer, "0   ", "1   ", "2   ");
    CHECK_EQ(list.selected, 2);
    CHECK_EQ(list.top, 0);
}
