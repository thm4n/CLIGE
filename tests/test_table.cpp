// The Table widget: rows and columns, with a title row that stays in place.
// Its rows behave like those of a List; test_menu.cpp and test_list.cpp have
// the fine points of that. Here: the columns, the title row, and that the
// rows still work below it.

#include <string>
#include <vector>

#include "fake_events.hpp"
#include "test.hpp"

using clige::Align;
using clige::Buffer;
using clige::Color;
using clige::Column;
using clige::Key;
using clige::Style;
using clige::Table;

using test::click;
using test::key;
using test::wheel_down;
using test::wheel_up;

namespace {

// Two columns: one that shares the room, one that is six cells wide with its texts to the right.
Table files() {
    return Table{
        .columns = {{"Name"}, {"Size", 6, Align::right}},
        .rows = {{"a.txt", "1 kB"}, {"b", "20 kB"}, {"notes", "300 B"}},
    };
}

// One column titled "N", with the rows "0", "1", "2" and so on.
Table numbered(int count) {
    Table table{.columns = {{"N"}}};
    for (int row = 0; row < count; ++row) table.rows.push_back({std::to_string(row)});
    return table;
}

// Which row of the canvas is drawn as the selected one, or -1 when none is.
int highlighted_row(const clige::Canvas& canvas) {
    for (int y = 0; y < canvas.height(); ++y) {
        if (test::style(canvas, 0, y).reverse) return y;
    }
    return -1;
}

}  // namespace

// ---- the columns -----------------------------------------------------------------------------

TEST(a_table_draws_its_titles_and_below_them_one_row_for_each_row) {
    Buffer buffer(20, 5);
    files().draw(buffer);
    CHECK_ROWS(buffer,
               "Name            Size",
               "a.txt           1 kB",
               "b              20 kB",
               "notes          300 B",
               "                    ");
}

TEST(columns_without_a_width_share_the_room_equally) {
    Buffer buffer(11, 2);
    Table table{.columns = {{"A"}, {"B"}, {"C"}}, .rows = {{"1", "2", "3"}}};
    table.draw(buffer);  // two cells go to the gaps, three to each column
    CHECK_ROWS(buffer, "A   B   C  ", "1   2   3  ");
}

TEST(the_cells_that_cannot_be_shared_out_evenly_go_to_the_first_columns) {
    Buffer buffer(12, 2);
    Table table{.columns = {{"A"}, {"B"}, {"C"}}, .rows = {{"1", "2", "3"}}};
    table.draw(buffer);
    CHECK_ROWS(buffer, "A    B   C  ", "1    2   3  ");
}

TEST(a_column_with_a_width_keeps_it_and_the_others_share_the_rest) {
    Buffer buffer(16, 2);
    Table table{.columns = {{"A", 2}, {"B"}, {"C", 3}, {"D"}}, .rows = {{"1", "2", "3", "4"}}};
    table.draw(buffer);  // 16 - 3 gaps - 2 - 3 = 8: four cells each for B and D
    CHECK_ROWS(buffer, "A  B    C   D   ", "1  2    3   4   ");
}

TEST(a_column_puts_its_title_and_its_texts_where_align_says) {
    Buffer buffer(23, 3);
    Table table{
        .columns = {{"Left", 7}, {"Mid", 7, Align::center}, {"Right", 7, Align::right}},
        .rows = {{"ab", "ab", "ab"}, {"abc", "abc", "abc"}},
    };
    table.draw(buffer);
    CHECK_ROWS(buffer,
               "Left      Mid     Right",
               "ab        ab         ab",
               "abc       abc       abc");
}

TEST(a_text_that_is_too_long_for_its_column_is_cut_and_ends_with_dots) {
    Buffer buffer(11, 2);
    Table table{.columns = {{"Changed", 4}, {"Name", 6}}, .rows = {{"yesterday", "a_long_name"}}};
    table.draw(buffer);
    CHECK_ROWS(buffer, "Cha… Name  ", "yes… a_lon…");
}

TEST(a_cell_with_wide_characters_is_cut_between_characters) {
    Buffer buffer(6, 2);
    Table table{.columns = {{"N", 6}}, .rows = {{"漢字漢字"}}};
    table.draw(buffer);
    CHECK_EQ(test::ch(buffer, 0, 1), U'漢');
    CHECK_EQ(test::ch(buffer, 2, 1), U'字');
    CHECK_EQ(test::ch(buffer, 4, 1), U'…');
    CHECK_EQ(test::ch(buffer, 5, 1), U' ');
}

TEST(a_row_with_fewer_texts_than_columns_leaves_the_rest_empty) {
    Buffer buffer(9, 3);
    Table table{.columns = {{"A", 4}, {"B", 4}}, .rows = {{"only"}, {}}};
    table.draw(buffer);
    CHECK_ROWS(buffer, "A    B   ", "only     ", "         ");
}

TEST(texts_past_the_last_column_are_not_shown) {
    Buffer buffer(9, 2);
    Table table{.columns = {{"A", 4}, {"B", 4}}, .rows = {{"a", "b", "c", "d"}}};
    table.draw(buffer);
    CHECK_ROWS(buffer, "A    B   ", "a    b   ");
}

TEST(columns_that_do_not_fit_are_cut_off_on_the_right) {
    Buffer buffer(9, 2);
    Table table{.columns = {{"A", 5}, {"B", 5}, {"C", 5}}, .rows = {{"aaaaa", "bbbbb", "ccccc"}}};
    table.draw(buffer);
    CHECK_ROWS(buffer, "A     B  ", "aaaaa bb…");
}

TEST(a_sharing_column_with_no_room_left_is_not_shown) {
    Buffer buffer(7, 2);
    Table table{.columns = {{"A", 3}, {"B"}, {"C", 3}}, .rows = {{"a", "b", "c"}}};
    table.draw(buffer);  // 3 + gap + (nothing) + gap + 3 would be 8
    CHECK_ROWS(buffer, "A    C ", "a    c ");
}

TEST(a_width_below_zero_shares_like_zero) {
    Buffer buffer(7, 2);
    Table table{.columns = {{"A", -4}, {"B", 0}}, .rows = {{"a", "b"}}};
    table.draw(buffer);
    CHECK_ROWS(buffer, "A   B  ", "a   b  ");
}

// ---- the title row ---------------------------------------------------------------------------

TEST(the_title_row_is_bold_and_underlined_from_edge_to_edge) {
    Buffer buffer(20, 3);
    files().draw(buffer);
    for (int x = 0; x < 20; ++x) {
        CHECK(test::style(buffer, x, 0).bold);
        CHECK(test::style(buffer, x, 0).underline);
        CHECK(!test::style(buffer, x, 1).bold);
        CHECK(!test::style(buffer, x, 1).underline);
    }
}

TEST(the_title_row_looks_the_way_header_says) {
    Buffer buffer(20, 3);
    Table table = files();
    table.header = {.fg = Color::black, .bg = Color::cyan};
    table.draw(buffer);
    for (int x = 0; x < 20; ++x) {
        CHECK_EQ(test::style(buffer, x, 0).bg, std::optional<Color>(Color::cyan));
        CHECK(!test::style(buffer, x, 0).underline);
        CHECK(!test::style(buffer, x, 1).bg.has_value());
    }
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::black));
}

TEST(the_title_row_stays_in_place_while_the_rows_scroll) {
    Buffer buffer(4, 4);
    Table table = numbered(10);
    table.selected = 7;
    table.draw(buffer);
    CHECK_EQ(table.top, 5);
    CHECK_EQ(test::ch(buffer, 0, 0), U'N');
    CHECK_EQ(test::ch(buffer, 0, 1), U'5');
    CHECK_EQ(test::ch(buffer, 0, 2), U'6');
    CHECK_EQ(test::ch(buffer, 0, 3), U'7');
    CHECK_EQ(highlighted_row(buffer), 3);
}

TEST(a_table_whose_columns_have_no_titles_has_no_title_row) {
    Buffer buffer(9, 3);
    Table table{.columns = {{"", 4}, {"", 4, Align::right}}, .rows = {{"a", "b"}, {"c", "d"}}};
    table.draw(buffer);
    CHECK_ROWS(buffer, "a       b", "c       d", "         ");
    CHECK_EQ(highlighted_row(buffer), 0);
    CHECK(!table.handle(click(0, 1)));
    CHECK_EQ(table.selected, 1);
}

TEST(one_title_is_enough_for_a_title_row) {
    Buffer buffer(9, 2);
    Table table{.columns = {{"", 4}, {"B", 4}}, .rows = {{"a", "b"}}};
    table.draw(buffer);
    CHECK_ROWS(buffer, "     B   ", "a    b   ");
}

TEST(a_table_without_rows_shows_its_titles) {
    Buffer buffer(20, 3);
    Table table = files();
    table.rows.clear();
    table.draw(buffer);
    CHECK_ROWS(buffer, "Name            Size", "                    ", "                    ");
    CHECK_EQ(highlighted_row(buffer), -1);
    CHECK(!table.handle(key(Key::enter)));
    CHECK(!table.handle(key(Key::down)));
    CHECK(!table.handle(click(0, 1)));
    CHECK_EQ(table.selected, 0);
}

TEST(a_table_without_columns_still_has_rows_to_select) {
    Buffer buffer(4, 3);
    Table table{.rows = {{"a"}, {"b"}}};
    table.draw(buffer);
    CHECK_ROWS(buffer, "    ", "    ", "    ");
    CHECK_EQ(highlighted_row(buffer), 0);
    table.handle(key(Key::down));
    buffer.clear();
    table.draw(buffer);
    CHECK_EQ(highlighted_row(buffer), 1);
}

// ---- how the rows look -----------------------------------------------------------------------

TEST(the_selected_row_is_a_bar_from_edge_to_edge_under_all_columns) {
    Buffer buffer(20, 4);
    Table table = files();
    table.selected = 1;
    table.draw(buffer);
    for (int x = 0; x < 20; ++x) {
        CHECK(!test::style(buffer, x, 0).reverse);
        CHECK(!test::style(buffer, x, 1).reverse);
        CHECK(test::style(buffer, x, 2).reverse);
        CHECK(!test::style(buffer, x, 3).reverse);
    }
    CHECK_ROWS(buffer,
               "Name            Size",
               "a.txt           1 kB",
               "b              20 kB",
               "notes          300 B");
}

TEST(the_rows_of_a_table_have_its_style_and_the_selected_one_its_highlight) {
    Buffer buffer(20, 4);
    Table table = files();
    table.style = {.fg = Color::green};
    table.highlight = {.fg = Color::black, .bg = Color::yellow};
    table.draw(buffer);
    CHECK_EQ(test::style(buffer, 0, 1).bg, std::optional<Color>(Color::yellow));
    CHECK_EQ(test::style(buffer, 19, 1).fg, std::optional<Color>(Color::black));
    CHECK_EQ(test::style(buffer, 0, 2).fg, std::optional<Color>(Color::green));
    CHECK_EQ(test::style(buffer, 19, 2).fg, std::optional<Color>(Color::green));
    CHECK(!test::style(buffer, 0, 0).fg.has_value());  // the titles have their own look
}

TEST(with_a_background_the_room_below_the_titles_is_filled_with_it) {
    Buffer buffer(8, 4);
    buffer.fill_rect(0, 0, 8, 4, U'.');
    Table table{.columns = {{"N"}}, .rows = {{"a"}, {"b"}}, .style = {.bg = Color::blue}};
    table.draw(buffer);
    CHECK_ROWS(buffer, "N       ", "a       ", "b       ", "        ");
    for (int x = 0; x < 8; ++x) {
        CHECK(!test::style(buffer, x, 0).bg.has_value());
        CHECK_EQ(test::style(buffer, x, 2).bg, std::optional<Color>(Color::blue));
        CHECK_EQ(test::style(buffer, x, 3).bg, std::optional<Color>(Color::blue));
    }
}

TEST(without_a_background_a_table_leaves_alone_what_it_does_not_draw_on) {
    Buffer buffer(8, 4);
    buffer.fill_rect(0, 0, 8, 4, U'.');
    Table table{.columns = {{"N"}}, .rows = {{"a"}, {"b"}}};
    table.draw(buffer);
    CHECK_ROWS(buffer, "N       ", "a       ", "b.......", "........");
}

TEST(a_table_that_is_not_focused_shows_its_bar_in_gray_and_ignores_the_keyboard) {
    Buffer buffer(20, 4);
    Table table = files();
    table.focused = false;
    table.draw(buffer);
    CHECK_EQ(highlighted_row(buffer), -1);
    for (int x = 0; x < 20; ++x) CHECK_EQ(test::style(buffer, x, 1).bg, std::optional<Color>(Color::rgb(88, 88, 88)));

    CHECK(!table.handle(key(Key::down)));
    CHECK(!table.handle(key(Key::enter)));
    CHECK_EQ(table.selected, 0);
    CHECK(!table.handle(click(3, 3)));  // the mouse works either way
    CHECK_EQ(table.selected, 2);
}

TEST(a_table_can_be_drawn_into_a_pane_made_on_the_spot) {
    Buffer buffer(12, 4);
    Table table{.columns = {{"N", 3}, {"M", 3}}, .rows = {{"a", "b"}}};
    table.draw(buffer.pane(2, 1, 7, 2));
    CHECK_ROWS(buffer, "            ", "  N   M     ", "  a   b     ", "            ");
    CHECK(table.handle(click(3, 2)));
}

TEST(a_table_on_a_canvas_without_room_draws_nothing) {
    Buffer buffer(6, 3);
    Table table = numbered(3);
    table.draw(buffer.pane(1, 1, 0, 2));
    table.draw(buffer.pane(1, 1, 3, 0));
    table.draw(buffer.pane(9, 9, 3, 3));
    CHECK_ROWS(buffer, "      ", "      ", "      ");
    CHECK(!test::style(buffer, 1, 1).underline);
    CHECK(!table.handle(click(1, 1)));
}

// ---- the keyboard ----------------------------------------------------------------------------

TEST(a_table_takes_the_same_keys_as_a_list) {
    Buffer buffer(4, 5);  // the titles and four rows
    Table table = numbered(20);
    table.draw(buffer);
    CHECK(!table.handle(key(Key::down)));
    CHECK_EQ(table.selected, 1);
    CHECK(!table.handle(key(Key::page_down)));
    CHECK_EQ(table.selected, 5);  // a page is the rows in view: the title row does not count
    CHECK(!table.handle(key(Key::end)));
    CHECK_EQ(table.selected, 19);
    CHECK(!table.handle(key(Key::page_up)));
    CHECK_EQ(table.selected, 15);
    CHECK(!table.handle(key(Key::up)));
    CHECK_EQ(table.selected, 14);
    CHECK(!table.handle(key(Key::home)));
    CHECK_EQ(table.selected, 0);
    CHECK(table.handle(key(Key::enter)));
    CHECK_EQ(table.selected, 0);
}

TEST(a_selection_outside_the_rows_of_a_table_is_brought_back) {
    Buffer buffer(4, 5);
    Table table = numbered(3);
    table.selected = 99;
    table.draw(buffer);
    CHECK_EQ(table.selected, 2);
    CHECK_EQ(highlighted_row(buffer), 3);

    table.rows.resize(1);
    CHECK(table.handle(key(Key::enter)));
    CHECK_EQ(table.selected, 0);
}

TEST(a_table_with_room_for_its_titles_only_still_takes_keys) {
    Buffer buffer(6, 1);
    Table table = numbered(5);
    table.draw(buffer);
    CHECK_ROWS(buffer, "N     ");
    table.handle(key(Key::down));
    CHECK_EQ(table.selected, 1);
    table.handle(key(Key::page_down));  // with no rows in view, a page is one row
    CHECK_EQ(table.selected, 2);
    CHECK(!table.handle(wheel_down(0, 0)));
    CHECK(!table.handle(click(0, 0)));
    CHECK_EQ(table.selected, 2);
    CHECK_EQ(table.top, 0);
}

// ---- the mouse -------------------------------------------------------------------------------

TEST(a_click_on_a_row_of_a_table_selects_it_and_a_click_on_the_selected_row_picks_it) {
    Buffer buffer(20, 5);
    Table table = files();
    table.draw(buffer);
    CHECK(!table.handle(click(2, 2)));  // the second row: the titles are on row 0
    CHECK_EQ(table.selected, 1);
    CHECK(table.handle(click(18, 2)));  // anywhere on the row
    CHECK_EQ(table.selected, 1);
    CHECK(!table.handle(click(0, 3)));
    CHECK_EQ(table.selected, 2);
}

TEST(a_click_on_the_titles_does_nothing) {
    Buffer buffer(20, 5);
    Table table = files();
    table.selected = 1;
    table.draw(buffer);
    CHECK(!table.handle(click(0, 0)));
    CHECK(!table.handle(click(17, 0)));
    CHECK_EQ(table.selected, 1);
}

TEST(a_click_below_the_last_row_of_a_table_does_nothing) {
    Buffer buffer(20, 6);
    Table table = files();
    table.draw(buffer);
    CHECK(!table.handle(click(0, 4)));
    CHECK(!table.handle(click(0, 5)));
    CHECK_EQ(table.selected, 0);
}

TEST(a_click_in_a_scrolled_table_is_on_the_row_that_is_shown_there) {
    Buffer buffer(4, 4);
    Table table = numbered(10);
    table.selected = 7;
    table.draw(buffer);  // shows 5, 6, 7 below the titles
    CHECK(!table.handle(click(0, 1)));
    CHECK_EQ(table.selected, 5);
    CHECK(table.handle(click(0, 1)));
}

TEST(the_place_a_table_was_drawn_includes_its_titles) {
    Buffer buffer(20, 10);
    Table table = files();
    table.draw(buffer.pane(3, 2, 12, 5));
    CHECK(table.drawn.where(click(3, 2)).has_value());
    CHECK(table.drawn.where(click(14, 6)).has_value());
    CHECK(!table.drawn.where(click(2, 2)).has_value());
    CHECK(!table.drawn.where(click(3, 7)).has_value());
    CHECK_EQ(table.drawn.height(), 5);
}

TEST(the_wheel_scrolls_a_table_also_over_its_titles) {
    Buffer buffer(4, 4);
    Table table = numbered(10);
    table.draw(buffer);
    CHECK(!table.handle(wheel_down(1, 2)));
    CHECK_EQ(table.top, 1);
    CHECK_EQ(table.selected, 1);  // it would have left the view
    CHECK(!table.handle(wheel_down(1, 0)));
    CHECK_EQ(table.top, 2);
    CHECK(!table.handle(wheel_up(1, 3)));
    CHECK_EQ(table.top, 1);
    for (int turn = 0; turn < 20; ++turn) table.handle(wheel_down(1, 1));
    CHECK_EQ(table.top, 7);  // three rows in view: the last ones are 7, 8, 9
    table.draw(buffer);
    CHECK_EQ(test::ch(buffer, 0, 3), U'9');
}

// ---- the scroll bar --------------------------------------------------------------------------

TEST(a_table_with_more_rows_than_fit_has_a_scroll_bar_beside_its_rows) {
    Buffer buffer(6, 4);
    Table table = numbered(9);
    table.draw(buffer);
    CHECK_ROWS(buffer, "N     ", "0    ▐", "1    ▕", "2    ▕");
}

TEST(a_table_whose_rows_all_fit_has_no_scroll_bar) {
    Buffer buffer(6, 4);
    Table table = numbered(3);
    table.draw(buffer);
    CHECK_ROWS(buffer, "N     ", "0     ", "1     ", "2     ");
}

TEST(the_columns_make_room_for_the_scroll_bar_in_the_titles_too) {
    Table table{.columns = {{"N"}, {"R", 2, Align::right}}};
    for (int row = 0; row < 3; ++row) table.rows.push_back({std::to_string(row), "x"});

    Buffer buffer(6, 4);
    table.draw(buffer);  // all rows fit: six cells for the columns
    CHECK_ROWS(buffer, "N    R", "0    x", "1    x", "2    x");

    for (int row = 3; row < 9; ++row) table.rows.push_back({std::to_string(row), "x"});
    table.draw(buffer);  // a scroll bar: five cells, and the titles stay above their columns
    CHECK_ROWS(buffer, "N   R ", "0   x▐", "1   x▕", "2   x▕");
}

TEST(the_title_row_is_not_room_for_a_row_when_the_columns_are_laid_out) {
    // Four rows on a canvas four rows high: with the titles only three fit, so there is a scroll bar.
    Table table{.columns = {{"N"}, {"R", 2, Align::right}}};
    for (int row = 0; row < 4; ++row) table.rows.push_back({std::to_string(row), "x"});
    Buffer buffer(6, 4);
    table.draw(buffer);
    CHECK_ROWS(buffer, "N   R ", "0   x▐", "1   x▐", "2   x▕");
}

TEST(the_thumb_of_a_table_moves_as_its_rows_scroll) {
    Buffer buffer(4, 5);
    Table table = numbered(8);  // four rows in view of eight: the thumb is two cells
    table.selected = 7;
    table.draw(buffer);
    CHECK_EQ(table.top, 4);
    CHECK_EQ(test::ch(buffer, 3, 0), U' ');
    CHECK_EQ(test::ch(buffer, 3, 1), U'▕');
    CHECK_EQ(test::ch(buffer, 3, 2), U'▕');
    CHECK_EQ(test::ch(buffer, 3, 3), U'▐');
    CHECK_EQ(test::ch(buffer, 3, 4), U'▐');
}
