// The Menu widget: a few rows to pick one from. Most of what is tested here
// (the keys, the drawing, where a click lands) is the same in a List.

#include <string>
#include <vector>

#include "fake_events.hpp"
#include "test.hpp"

using clige::Buffer;
using clige::Button;
using clige::Color;
using clige::Event;
using clige::Key;
using clige::Menu;
using clige::Mouse;
using clige::Style;

using test::click;
using test::key;
using test::typed;
using test::wheel_down;
using test::wheel_up;

namespace {

Menu three() {
    return Menu{.items = {"one", "two", "three"}};
}

// A menu with the rows "0", "1", "2" and so on.
Menu numbered(int count) {
    Menu menu;
    for (int row = 0; row < count; ++row) menu.items.push_back(std::to_string(row));
    return menu;
}

// Which row of the canvas is drawn as the selected one, or -1 when none is.
int highlighted_row(const clige::Canvas& canvas) {
    for (int y = 0; y < canvas.height(); ++y) {
        if (test::style(canvas, 0, y).reverse) return y;
    }
    return -1;
}

}  // namespace

// ---- drawing ---------------------------------------------------------------------------------

TEST(a_menu_draws_one_row_for_each_item) {
    Buffer buffer(6, 4);
    three().draw(buffer);
    CHECK_ROWS(buffer, "one   ", "two   ", "three ", "      ");
}

TEST(the_first_row_is_selected_at_first) {
    Buffer buffer(6, 4);
    Menu menu = three();
    menu.draw(buffer);
    CHECK_EQ(menu.selected, 0);
    CHECK_EQ(highlighted_row(buffer), 0);
}

TEST(the_selected_row_is_a_bar_from_edge_to_edge) {
    Buffer buffer(6, 4);
    Menu menu = three();
    menu.selected = 1;
    menu.draw(buffer);
    for (int x = 0; x < 6; ++x) {
        CHECK(!test::style(buffer, x, 0).reverse);
        CHECK(test::style(buffer, x, 1).reverse);
        CHECK(!test::style(buffer, x, 2).reverse);
        CHECK(!test::style(buffer, x, 3).reverse);
    }
    CHECK_ROWS(buffer, "one   ", "two   ", "three ", "      ");
}

TEST(a_row_that_is_too_long_is_cut_and_ends_with_dots) {
    Buffer buffer(5, 2);
    Menu{.items = {"abcdefgh", "abcde"}}.draw(buffer);
    CHECK_ROWS(buffer, "abcd…", "abcde");
}

TEST(rows_handle_utf8_and_wide_characters) {
    Buffer buffer(5, 2);
    Menu{.items = {"héllo", "漢字漢字"}}.draw(buffer);
    CHECK_EQ(test::ch(buffer, 1, 0), U'é');
    CHECK_EQ(test::ch(buffer, 0, 1), U'漢');
    CHECK_EQ(test::ch(buffer, 2, 1), U'字');
    CHECK_EQ(test::ch(buffer, 4, 1), U'…');
}

TEST(the_rows_have_the_style_of_the_menu) {
    Buffer buffer(6, 3);
    Menu menu = three();
    menu.style = {.fg = Color::green, .italic = true};
    menu.draw(buffer);
    CHECK_EQ(test::style(buffer, 0, 1).fg, std::optional<Color>(Color::green));
    CHECK(test::style(buffer, 0, 1).italic);
    // The selected row has the highlight in its place.
    CHECK(!test::style(buffer, 0, 0).italic);
}

TEST(without_a_background_a_menu_only_touches_its_text_and_the_selected_row) {
    Buffer buffer(6, 4);
    buffer.fill_rect(0, 0, 6, 4, U'.');
    three().draw(buffer);
    CHECK_ROWS(buffer, "one   ", "two...", "three.", "......");
}

TEST(with_a_background_the_whole_canvas_is_filled_with_it) {
    Buffer buffer(6, 4);
    buffer.fill_rect(0, 0, 6, 4, U'.');
    Menu menu = three();
    menu.style = {.bg = Color::blue};
    menu.draw(buffer);
    CHECK_ROWS(buffer, "one   ", "two   ", "three ", "      ");
    for (int y = 1; y < 4; ++y) {
        for (int x = 0; x < 6; ++x) CHECK_EQ(test::style(buffer, x, y).bg, std::optional<Color>(Color::blue));
    }
}

TEST(the_selected_row_looks_the_way_highlight_says) {
    Buffer buffer(6, 3);
    Menu menu = three();
    menu.highlight = {.fg = Color::black, .bg = Color::yellow, .bold = true};
    menu.selected = 2;
    menu.draw(buffer);
    for (int x = 0; x < 6; ++x) {
        CHECK_EQ(test::style(buffer, x, 2).bg, std::optional<Color>(Color::yellow));
        CHECK(!test::style(buffer, x, 2).reverse);
    }
    CHECK_EQ(test::style(buffer, 0, 2).fg, std::optional<Color>(Color::black));
    CHECK(test::style(buffer, 0, 2).bold);
    CHECK(!test::style(buffer, 0, 0).bg.has_value());
}

TEST(a_menu_that_is_not_focused_shows_the_bar_of_its_selected_row_in_gray) {
    // Spelled-out colors and no reversing or dimming: those show in every terminal.
    const Color gray = Color::rgb(88, 88, 88);
    Buffer buffer(6, 3);
    Menu menu = three();
    menu.focused = false;
    menu.draw(buffer);
    CHECK_ROWS(buffer, "one   ", "two   ", "three ");
    for (int x = 0; x < 6; ++x) {
        CHECK_EQ(test::style(buffer, x, 0).bg, std::optional<Color>(gray));
        CHECK_EQ(test::style(buffer, x, 0).fg, std::optional<Color>(Color::white));
        CHECK(!test::style(buffer, x, 0).reverse);
        CHECK(!test::style(buffer, x, 0).dim);
        CHECK(!test::style(buffer, x, 1).bg.has_value());
    }

    // The same for a highlight with colors of its own; what else it asks for is kept.
    menu.highlight = {.fg = Color::black, .bg = Color::yellow, .bold = true};
    menu.draw(buffer);
    CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(gray));
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::white));
    CHECK(test::style(buffer, 0, 0).bold);

    // With the keyboard back, so is the highlight.
    menu.focused = true;
    menu.draw(buffer);
    CHECK_EQ(test::style(buffer, 0, 0).bg, std::optional<Color>(Color::yellow));
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::black));
}

TEST(a_highlight_without_a_bar_is_dimmed_while_the_menu_is_not_focused) {
    Buffer buffer(6, 3);
    Menu menu = three();
    menu.highlight = {.fg = Color::yellow, .bold = true};
    menu.draw(buffer);
    CHECK(!test::style(buffer, 0, 0).dim);

    menu.focused = false;
    menu.draw(buffer);
    CHECK(test::style(buffer, 0, 0).dim);
    CHECK(test::style(buffer, 0, 0).bold);
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::yellow));
    CHECK(!test::style(buffer, 0, 0).bg.has_value());
    CHECK(!test::style(buffer, 0, 1).dim);
}

TEST(a_menu_can_be_drawn_into_a_pane_made_on_the_spot) {
    Buffer buffer(8, 3);
    Menu menu = three();
    menu.draw(buffer.pane(2, 1, 4, 2));
    CHECK_ROWS(buffer, "        ", "  one   ", "  two   ");
    Menu{.items = {"x"}}.draw(buffer.pane(0, 0, 1, 1));
    CHECK_EQ(test::ch(buffer, 0, 0), U'x');
}

TEST(a_menu_without_rows_draws_nothing) {
    Buffer buffer(4, 2);
    Menu menu;
    menu.draw(buffer);
    CHECK_ROWS(buffer, "    ", "    ");
    CHECK_EQ(highlighted_row(buffer), -1);
    CHECK_EQ(menu.selected, 0);
}

TEST(a_menu_on_a_canvas_without_room_draws_nothing) {
    Buffer buffer(4, 2);
    Menu menu = three();
    menu.draw(buffer.pane(1, 1, 0, 1));
    menu.draw(buffer.pane(1, 1, 2, 0));
    menu.draw(buffer.pane(9, 9, 3, 3));
    CHECK_ROWS(buffer, "    ", "    ");
    CHECK_EQ(highlighted_row(buffer), -1);
    CHECK(!menu.handle(click(1, 1)));
}

// ---- the keyboard ----------------------------------------------------------------------------

TEST(down_and_up_move_the_selection) {
    Menu menu = three();
    CHECK(!menu.handle(key(Key::down)));
    CHECK_EQ(menu.selected, 1);
    CHECK(!menu.handle(key(Key::down)));
    CHECK_EQ(menu.selected, 2);
    CHECK(!menu.handle(key(Key::up)));
    CHECK_EQ(menu.selected, 1);
}

TEST(the_selection_stops_at_the_first_and_the_last_row) {
    Menu menu = three();
    menu.handle(key(Key::up));
    CHECK_EQ(menu.selected, 0);
    for (int press = 0; press < 5; ++press) menu.handle(key(Key::down));
    CHECK_EQ(menu.selected, 2);
}

TEST(home_and_end_go_to_the_first_and_the_last_row) {
    Menu menu = numbered(10);
    CHECK(!menu.handle(key(Key::end)));
    CHECK_EQ(menu.selected, 9);
    CHECK(!menu.handle(key(Key::home)));
    CHECK_EQ(menu.selected, 0);
}

TEST(page_down_and_page_up_move_by_as_many_rows_as_are_shown) {
    Buffer buffer(4, 4);
    Menu menu = numbered(10);
    menu.draw(buffer);
    menu.handle(key(Key::page_down));
    CHECK_EQ(menu.selected, 4);
    menu.handle(key(Key::page_down));
    CHECK_EQ(menu.selected, 8);
    menu.handle(key(Key::page_down));
    CHECK_EQ(menu.selected, 9);
    menu.handle(key(Key::page_up));
    CHECK_EQ(menu.selected, 5);
    menu.handle(key(Key::page_up));
    CHECK_EQ(menu.selected, 1);
    menu.handle(key(Key::page_up));
    CHECK_EQ(menu.selected, 0);
}

TEST(before_it_was_ever_drawn_a_page_is_one_row) {
    Menu menu = numbered(10);
    menu.handle(key(Key::page_down));
    CHECK_EQ(menu.selected, 1);
}

TEST(enter_picks_the_selected_row) {
    Menu menu = three();
    menu.handle(key(Key::down));
    CHECK(menu.handle(key(Key::enter)));
    CHECK_EQ(menu.selected, 1);
}

TEST(other_keys_do_nothing) {
    Menu menu = three();
    menu.selected = 1;
    for (const Event& event : {key(Key::escape), key(Key::tab), key(Key::left), key(Key::right), key(Key::backspace),
                               key(Key::f1), typed(U'a'), typed(U' '), Event{}}) {
        CHECK(!menu.handle(event));
        CHECK_EQ(menu.selected, 1);
    }
}

TEST(keys_held_with_ctrl_or_alt_are_left_for_the_program) {
    Menu menu = three();
    Event ctrl_down = key(Key::down);
    ctrl_down.ctrl = true;
    Event alt_enter = key(Key::enter);
    alt_enter.alt = true;
    CHECK(!menu.handle(ctrl_down));
    CHECK(!menu.handle(alt_enter));
    CHECK_EQ(menu.selected, 0);
}

TEST(a_menu_that_is_not_focused_ignores_the_keyboard) {
    Menu menu = three();
    menu.focused = false;
    CHECK(!menu.handle(key(Key::down)));
    CHECK(!menu.handle(key(Key::end)));
    CHECK(!menu.handle(key(Key::enter)));
    CHECK_EQ(menu.selected, 0);
}

TEST(enter_picks_nothing_in_a_menu_without_rows) {
    Menu menu;
    CHECK(!menu.handle(key(Key::enter)));
    CHECK(!menu.handle(key(Key::down)));
    CHECK(!menu.handle(key(Key::end)));
    CHECK(!menu.handle(key(Key::page_down)));
    CHECK_EQ(menu.selected, 0);
}

// ---- the selected row stays inside the rows --------------------------------------------------

TEST(a_selection_past_the_end_is_brought_back_when_drawing) {
    Buffer buffer(6, 3);
    Menu menu = three();
    menu.selected = 99;
    menu.draw(buffer);
    CHECK_EQ(menu.selected, 2);
    CHECK_EQ(highlighted_row(buffer), 2);

    menu.selected = -5;
    menu.draw(buffer);
    CHECK_EQ(menu.selected, 0);
    CHECK_EQ(highlighted_row(buffer), 0);
}

TEST(a_selection_past_the_end_is_brought_back_before_a_key_moves_it) {
    Menu menu = three();
    menu.selected = 99;
    menu.handle(key(Key::up));
    CHECK_EQ(menu.selected, 1);

    menu.selected = -99;
    menu.handle(key(Key::down));
    CHECK_EQ(menu.selected, 1);

    menu.selected = 2147483647;
    menu.handle(key(Key::page_down));
    CHECK_EQ(menu.selected, 2);
}

TEST(the_selection_follows_when_rows_are_taken_away) {
    Menu menu = numbered(10);
    menu.selected = 8;
    menu.items.resize(4);
    CHECK(menu.handle(key(Key::enter)));
    CHECK_EQ(menu.selected, 3);

    menu.items.clear();
    CHECK(!menu.handle(key(Key::enter)));
    CHECK_EQ(menu.selected, 0);
}

// ---- the mouse -------------------------------------------------------------------------------

TEST(a_click_on_a_row_selects_and_picks_it) {
    Buffer buffer(8, 4);
    Menu menu = three();
    menu.draw(buffer);
    CHECK(menu.handle(click(3, 2)));
    CHECK_EQ(menu.selected, 2);
    CHECK(menu.handle(click(7, 0)));  // anywhere on the row, also past its text
    CHECK_EQ(menu.selected, 0);
    CHECK(menu.handle(click(0, 0)));  // the row that is already selected
    CHECK_EQ(menu.selected, 0);
}

TEST(a_click_below_the_last_row_does_nothing) {
    Buffer buffer(8, 5);
    Menu menu = three();
    menu.selected = 1;
    menu.draw(buffer);
    CHECK(!menu.handle(click(2, 3)));
    CHECK(!menu.handle(click(2, 4)));
    CHECK_EQ(menu.selected, 1);
}

TEST(a_click_next_to_the_menu_does_nothing) {
    Buffer buffer(20, 10);
    Menu menu = three();
    menu.selected = 1;
    menu.draw(buffer.pane(5, 3, 8, 4));
    for (const Event& event : {click(4, 3), click(13, 3), click(5, 2), click(5, 7), click(0, 0), click(-1, 3)}) {
        CHECK(!menu.handle(event));
        CHECK_EQ(menu.selected, 1);
    }
}

TEST(a_click_is_counted_from_where_the_menu_was_drawn) {
    Buffer buffer(20, 10);
    Menu menu = three();
    menu.draw(buffer.pane(5, 3, 8, 4));
    CHECK(menu.handle(click(5, 3)));
    CHECK_EQ(menu.selected, 0);
    CHECK(menu.handle(click(12, 5)));
    CHECK_EQ(menu.selected, 2);
}

TEST(a_menu_drawn_somewhere_else_takes_its_clicks_there) {
    Buffer buffer(20, 10);
    Menu menu = three();
    menu.draw(buffer.pane(0, 0, 8, 4));
    menu.draw(buffer.pane(10, 5, 8, 4));
    CHECK(!menu.handle(click(1, 1)));
    CHECK(menu.handle(click(11, 6)));
    CHECK_EQ(menu.selected, 1);
}

TEST(a_menu_that_was_never_drawn_takes_no_clicks) {
    Menu menu = three();
    CHECK(!menu.handle(click(0, 1)));
    CHECK(!menu.handle(wheel_down(0, 0)));
    CHECK_EQ(menu.selected, 0);
}

TEST(only_the_left_button_going_down_picks) {
    Buffer buffer(8, 4);
    Menu menu = three();
    menu.draw(buffer);
    for (const Event& event : {test::mouse(Mouse::press, 2, 1, Button::right),
                               test::mouse(Mouse::press, 2, 1, Button::middle),
                               test::mouse(Mouse::release, 2, 1, Button::left),
                               test::mouse(Mouse::move, 2, 1, Button::left), test::mouse(Mouse::move, 2, 1)}) {
        CHECK(!menu.handle(event));
        CHECK_EQ(menu.selected, 0);
    }
}

TEST(a_menu_that_is_not_focused_still_takes_clicks) {
    Buffer buffer(8, 4);
    Menu menu = three();
    menu.focused = false;
    menu.draw(buffer);
    CHECK(menu.handle(click(1, 2)));
    CHECK_EQ(menu.selected, 2);
}

// ---- more rows than fit ----------------------------------------------------------------------

TEST(a_menu_with_more_rows_than_fit_shows_the_first_ones) {
    Buffer buffer(3, 3);
    Menu menu = numbered(10);
    menu.draw(buffer);
    CHECK_ROWS(buffer, "0  ", "1  ", "2  ");
    CHECK_EQ(menu.top, 0);
}

TEST(the_rows_scroll_just_far_enough_to_show_the_selected_one) {
    Buffer buffer(3, 3);
    Menu menu = numbered(10);

    menu.selected = 5;
    menu.draw(buffer);
    CHECK_ROWS(buffer, "3  ", "4  ", "5  ");
    CHECK_EQ(highlighted_row(buffer), 2);

    menu.selected = 4;  // still in view: nothing moves
    menu.draw(buffer);
    CHECK_ROWS(buffer, "3  ", "4  ", "5  ");
    CHECK_EQ(highlighted_row(buffer), 1);

    menu.selected = 1;
    menu.draw(buffer);
    CHECK_ROWS(buffer, "1  ", "2  ", "3  ");
    CHECK_EQ(highlighted_row(buffer), 0);
}

TEST(going_down_past_the_last_row_in_view_scrolls) {
    Buffer buffer(3, 3);
    Menu menu = numbered(10);
    for (int press = 0; press < 4; ++press) {
        menu.draw(buffer);
        menu.handle(key(Key::down));
    }
    menu.draw(buffer);
    CHECK_EQ(menu.selected, 4);
    CHECK_ROWS(buffer, "2  ", "3  ", "4  ");

    menu.handle(key(Key::end));
    menu.draw(buffer);
    CHECK_ROWS(buffer, "7  ", "8  ", "9  ");
    menu.handle(key(Key::home));
    menu.draw(buffer);
    CHECK_ROWS(buffer, "0  ", "1  ", "2  ");
}

TEST(no_room_is_left_unused_below_the_last_row) {
    Buffer buffer(3, 3);
    Menu menu = numbered(10);
    menu.top = 99;
    menu.selected = 9;
    menu.draw(buffer);
    CHECK_EQ(menu.top, 7);
    CHECK_ROWS(buffer, "7  ", "8  ", "9  ");

    menu.top = -4;
    menu.selected = 0;
    menu.draw(buffer);
    CHECK_EQ(menu.top, 0);

    // Rows were taken away while it was scrolled down.
    menu.selected = 9;
    menu.draw(buffer);
    menu.items.resize(4);
    menu.draw(buffer);
    CHECK_ROWS(buffer, "1  ", "2  ", "3  ");
}

TEST(a_click_in_a_scrolled_menu_is_on_the_row_that_is_shown_there) {
    Buffer buffer(3, 3);
    Menu menu = numbered(10);
    menu.selected = 6;
    menu.draw(buffer);  // shows 4, 5, 6
    CHECK(menu.handle(click(0, 0)));
    CHECK_EQ(menu.selected, 4);
}

TEST(the_wheel_scrolls_a_menu_whose_rows_do_not_fit) {
    Buffer buffer(3, 3);
    Menu menu = numbered(10);
    menu.draw(buffer);
    CHECK(!menu.handle(wheel_down(1, 1)));
    menu.draw(buffer);
    CHECK_ROWS(buffer, "1  ", "2  ", "3  ");
    CHECK(!menu.handle(wheel_up(1, 1)));
    menu.draw(buffer);
    CHECK_ROWS(buffer, "0  ", "1  ", "2  ");
}

TEST(the_wheel_does_nothing_when_all_rows_fit) {
    Buffer buffer(6, 4);
    Menu menu = three();
    menu.draw(buffer);
    menu.handle(wheel_down(1, 1));
    menu.handle(wheel_down(1, 1));
    menu.draw(buffer);
    CHECK_ROWS(buffer, "one   ", "two   ", "three ", "      ");
    CHECK_EQ(menu.selected, 0);
    CHECK_EQ(menu.top, 0);
}

TEST(a_menu_shows_no_scroll_bar) {
    Buffer buffer(3, 3);
    Menu menu{.items = {"aaa", "bbb", "ccc", "ddd", "eee"}};
    menu.draw(buffer);
    CHECK_ROWS(buffer, "aaa", "bbb", "ccc");
}
