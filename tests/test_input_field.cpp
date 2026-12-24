// The Input widget: one line of text to type in, with a cursor.
// (test_input.cpp is about the keyboard itself; this is about the widget.)

#include <string>
#include <string_view>
#include <vector>

#include "fake_events.hpp"
#include "test.hpp"

using clige::Buffer;
using clige::Button;
using clige::Color;
using clige::Event;
using clige::Input;
using clige::Key;
using clige::Mouse;
using clige::Style;

using test::click;
using test::key;
using test::typed;

namespace {

void type(Input& input, std::u32string_view characters) {
    for (const char32_t ch : characters) input.handle(typed(ch));
}

void press(Input& input, Key which, int times = 1) {
    for (int time = 0; time < times; ++time) input.handle(key(which));
}

// The top row of the canvas as text.
std::string row(const clige::Canvas& canvas) {
    return test::rows(canvas).front();
}

// The first cell of the top row that is drawn as the cursor, or -1 when none is.
int cursor_cell(const clige::Canvas& canvas) {
    for (int x = 0; x < canvas.width(); ++x) {
        if (test::style(canvas, x, 0).reverse) return x;
    }
    return -1;
}

// Draw the input in a row of `width` cells; what comes back is that row.
std::string drawn(Input& input, int width) {
    Buffer buffer(width, 1);
    input.draw(buffer);
    return row(buffer);
}

// Draw the input in a row of `width` cells; what comes back is the cell the cursor is on.
int cursor_after_drawing(Input& input, int width) {
    Buffer buffer(width, 1);
    input.draw(buffer);
    return cursor_cell(buffer);
}

}  // namespace

// ---- drawing ---------------------------------------------------------------------------------

TEST(an_empty_input_is_an_underlined_row_with_the_cursor_at_its_start) {
    Buffer buffer(6, 1);
    Input input;
    input.draw(buffer);
    CHECK_ROWS(buffer, "      ");
    CHECK_EQ(cursor_cell(buffer), 0);
    for (int x = 0; x < 6; ++x) CHECK(test::style(buffer, x, 0).underline);
    for (int x = 1; x < 6; ++x) CHECK(!test::style(buffer, x, 0).reverse);
}

TEST(the_text_is_shown_with_the_cursor_after_it) {
    Buffer buffer(8, 1);
    Input input{.text = "hello"};
    input.draw(buffer);
    CHECK_ROWS(buffer, "hello   ");
    CHECK_EQ(cursor_cell(buffer), 5);
    CHECK_EQ(input.cursor, 5);
}

TEST(the_cursor_in_the_text_is_on_the_character_the_next_key_goes_in_front_of) {
    Buffer buffer(8, 1);
    Input input{.text = "hello", .cursor = 1};
    input.draw(buffer);
    CHECK_ROWS(buffer, "hello   ");
    CHECK(!test::style(buffer, 0, 0).reverse);
    CHECK(test::style(buffer, 1, 0).reverse);
    CHECK(!test::style(buffer, 2, 0).reverse);
}

TEST(an_input_that_is_not_focused_shows_no_cursor) {
    Buffer buffer(8, 1);
    Input input{.text = "hello", .focused = false};
    input.draw(buffer);
    CHECK_ROWS(buffer, "hello   ");
    CHECK_EQ(cursor_cell(buffer), -1);

    Input empty{.placeholder = "Name", .focused = false};
    empty.draw(buffer);
    CHECK_ROWS(buffer, "Name    ");
    CHECK_EQ(cursor_cell(buffer), -1);
}

TEST(an_input_is_one_row_high_and_leaves_the_rows_below_alone) {
    Buffer buffer(5, 3);
    buffer.fill_rect(0, 0, 5, 3, U'.');
    Input input{.text = "ab"};
    input.draw(buffer);
    CHECK_ROWS(buffer, "ab   ", ".....", ".....");
}

TEST(the_style_covers_the_whole_row) {
    Buffer buffer(5, 2);
    Input input{.text = "ab", .focused = false, .style = {.fg = Color::yellow, .bg = Color::blue}};
    input.draw(buffer);
    for (int x = 0; x < 5; ++x) {
        CHECK_EQ(test::style(buffer, x, 0).bg, std::optional<Color>(Color::blue));
        CHECK(!test::style(buffer, x, 0).underline);  // a style of your own replaces the underline
        CHECK(!test::style(buffer, x, 1).bg.has_value());
    }
    CHECK_EQ(test::style(buffer, 0, 0).fg, std::optional<Color>(Color::yellow));
}

TEST(the_cursor_swaps_the_colors_of_its_cell_also_in_a_reversed_field) {
    Buffer buffer(5, 1);
    Input input{.text = "ab", .cursor = 0, .style = {.reverse = true}};
    input.draw(buffer);
    CHECK(!test::style(buffer, 0, 0).reverse);
    CHECK(test::style(buffer, 1, 0).reverse);
    CHECK(test::style(buffer, 4, 0).reverse);
}

TEST(drawing_again_clears_what_was_there) {
    Buffer buffer(8, 1);
    Input input{.text = "a long one"};
    input.draw(buffer);
    input.text = "ab";
    input.draw(buffer);
    CHECK_ROWS(buffer, "ab      ");
}

TEST(an_input_can_be_drawn_into_a_pane_made_on_the_spot) {
    Buffer buffer(10, 3);
    Input input{.text = "abc"};
    input.draw(buffer.pane(2, 1, 6, 1));
    CHECK_ROWS(buffer, "          ", "  abc     ", "          ");
    CHECK(test::style(buffer, 5, 1).reverse);
}

TEST(an_input_on_a_canvas_without_room_draws_nothing) {
    Buffer buffer(4, 2);
    Input input{.text = "abc"};
    input.draw(buffer.pane(1, 1, 0, 1));
    input.draw(buffer.pane(1, 1, 3, 0));
    input.draw(buffer.pane(9, 9, 3, 1));
    CHECK_ROWS(buffer, "    ", "    ");
    CHECK(!test::style(buffer, 1, 1).reverse);
    CHECK(!test::style(buffer, 1, 1).underline);
    CHECK(!input.handle(click(1, 1)));
    CHECK_EQ(input.cursor, 3);
}

// ---- the placeholder -------------------------------------------------------------------------

TEST(the_placeholder_is_shown_dimmed_while_the_field_is_empty) {
    Buffer buffer(8, 1);
    Input input{.placeholder = "Name"};
    input.draw(buffer);
    CHECK_ROWS(buffer, "Name    ");
    for (int x = 0; x < 4; ++x) {
        CHECK(test::style(buffer, x, 0).dim);
        CHECK(test::style(buffer, x, 0).underline);
    }
    CHECK(!test::style(buffer, 5, 0).dim);
    // The cursor is on its first character.
    CHECK_EQ(cursor_cell(buffer), 0);
    CHECK(!test::style(buffer, 1, 0).reverse);
}

TEST(the_placeholder_goes_away_with_the_first_character_and_comes_back_when_it_is_removed) {
    Buffer buffer(8, 1);
    Input input{.placeholder = "Name"};
    type(input, U"x");
    input.draw(buffer);
    CHECK_ROWS(buffer, "x       ");
    CHECK(!test::style(buffer, 0, 0).dim);
    CHECK_EQ(cursor_cell(buffer), 1);
    CHECK(!test::style(buffer, 1, 0).dim);

    press(input, Key::backspace);
    input.draw(buffer);
    CHECK_ROWS(buffer, "Name    ");
    CHECK_EQ(input.text, std::string());
}

TEST(a_placeholder_that_is_too_long_is_cut_and_ends_with_dots) {
    Input input{.placeholder = "Your name"};
    CHECK_EQ(drawn(input, 5), std::string("Your…"));
    CHECK_EQ(input.text, std::string());
}

// ---- the mask --------------------------------------------------------------------------------

TEST(a_mask_is_shown_in_place_of_every_character) {
    Buffer buffer(8, 1);
    Input input{.mask = U'*'};
    type(input, U"secret");
    input.draw(buffer);
    CHECK_ROWS(buffer, "******  ");
    CHECK_EQ(input.text, std::string("secret"));
    CHECK_EQ(cursor_cell(buffer), 6);

    press(input, Key::home);
    input.draw(buffer);
    CHECK_ROWS(buffer, "******  ");
    CHECK_EQ(cursor_cell(buffer), 0);
}

TEST(the_mask_can_be_any_character) {
    Input input{.text = "abc", .mask = U'•'};
    CHECK_EQ(drawn(input, 5), std::string("•••  "));
}

TEST(a_masked_wide_character_takes_the_room_of_the_mask) {
    Buffer buffer(6, 1);
    Input input{.text = "漢字", .mask = U'*'};
    input.draw(buffer);
    CHECK_ROWS(buffer, "**    ");
    CHECK_EQ(cursor_cell(buffer), 2);
    CHECK(!input.handle(click(1, 0)));
    CHECK_EQ(input.cursor, 1);
}

TEST(a_character_that_takes_no_room_gets_no_mask) {
    Input input{.text = "e\u0301x", .mask = U'*'};
    CHECK_EQ(drawn(input, 5), std::string("**   "));
    CHECK_EQ(cursor_after_drawing(input, 5), 2);
}

TEST(the_placeholder_is_not_masked) {
    Input input{.placeholder = "Password", .mask = U'*'};
    CHECK_EQ(drawn(input, 10), std::string("Password  "));
}

// ---- typing ----------------------------------------------------------------------------------

TEST(typing_puts_characters_in_at_the_cursor) {
    Input input;
    type(input, U"hello");
    CHECK_EQ(input.text, std::string("hello"));
    CHECK_EQ(input.cursor, 5);

    press(input, Key::left, 3);
    type(input, U"XY");
    CHECK_EQ(input.text, std::string("heXYllo"));
    CHECK_EQ(input.cursor, 4);

    press(input, Key::home);
    type(input, U">");
    CHECK_EQ(input.text, std::string(">heXYllo"));
    CHECK_EQ(input.cursor, 1);
}

TEST(typing_does_not_make_handle_return_true) {
    Input input;
    CHECK(!input.handle(typed(U'a')));
    CHECK(!input.handle(key(Key::backspace)));
    CHECK(!input.handle(key(Key::left)));
}

TEST(the_cursor_starts_after_the_text_the_field_was_filled_in_with) {
    Input input{.text = "abc"};
    type(input, U"d");
    CHECK_EQ(input.text, std::string("abcd"));
    CHECK_EQ(input.cursor, 4);
}

TEST(characters_outside_ascii_are_kept_as_utf8_and_count_as_one_each) {
    Input input;
    type(input, U"é漢😀");
    CHECK_EQ(input.text, std::string("é漢😀"));
    CHECK_EQ(input.cursor, 3);

    press(input, Key::left);
    type(input, U"ß");
    CHECK_EQ(input.text, std::string("é漢ß😀"));
    press(input, Key::backspace, 2);
    CHECK_EQ(input.text, std::string("é😀"));
    CHECK_EQ(input.cursor, 1);
}

TEST(a_space_is_a_character_like_any_other) {
    Input input;
    type(input, U"a b");
    CHECK_EQ(input.text, std::string("a b"));
}

TEST(things_that_cannot_be_shown_are_not_typed) {
    Input input{.text = "ab"};
    for (const char32_t ch : {U'\0', U'\x01', U'\x1b', U'\x7f', U'\n', U'\t'}) {
        CHECK(!input.handle(typed(ch)));
    }
    CHECK(!input.handle(Event{}));
    CHECK_EQ(input.text, std::string("ab"));
    CHECK_EQ(input.cursor, 2);
}

TEST(characters_typed_with_ctrl_or_alt_are_left_for_the_program) {
    Input input{.text = "ab"};
    Event ctrl_s = typed(U's');
    ctrl_s.ctrl = true;
    Event alt_x = typed(U'x');
    alt_x.alt = true;
    Event ctrl_left = key(Key::left);
    ctrl_left.ctrl = true;
    Event alt_enter = key(Key::enter);
    alt_enter.alt = true;
    Event ctrl_backspace = key(Key::backspace);
    ctrl_backspace.ctrl = true;
    for (const Event& event : {ctrl_s, alt_x, ctrl_left, alt_enter, ctrl_backspace}) CHECK(!input.handle(event));
    CHECK_EQ(input.text, std::string("ab"));
    CHECK_EQ(input.cursor, 2);
}

TEST(an_input_that_is_not_focused_ignores_the_keyboard) {
    Input input{.text = "ab", .focused = false};
    CHECK(!input.handle(typed(U'c')));
    CHECK(!input.handle(key(Key::backspace)));
    CHECK(!input.handle(key(Key::home)));
    CHECK(!input.handle(key(Key::enter)));
    CHECK_EQ(input.text, std::string("ab"));
    CHECK_EQ(input.cursor, 2);
}

// ---- taking characters out -------------------------------------------------------------------

TEST(backspace_takes_out_the_character_before_the_cursor) {
    Input input{.text = "hello"};
    press(input, Key::backspace);
    CHECK_EQ(input.text, std::string("hell"));
    CHECK_EQ(input.cursor, 4);

    press(input, Key::left, 2);
    press(input, Key::backspace);
    CHECK_EQ(input.text, std::string("hll"));
    CHECK_EQ(input.cursor, 1);
}

TEST(backspace_at_the_start_does_nothing) {
    Input input{.text = "ab", .cursor = 0};
    press(input, Key::backspace, 3);
    CHECK_EQ(input.text, std::string("ab"));
    CHECK_EQ(input.cursor, 0);

    Input empty;
    press(empty, Key::backspace);
    CHECK_EQ(empty.text, std::string());
    CHECK_EQ(empty.cursor, 0);
}

TEST(delete_takes_out_the_character_the_cursor_is_on) {
    Input input{.text = "hello", .cursor = 1};
    press(input, Key::delete_);
    CHECK_EQ(input.text, std::string("hllo"));
    CHECK_EQ(input.cursor, 1);
    press(input, Key::delete_, 2);
    CHECK_EQ(input.text, std::string("ho"));
    CHECK_EQ(input.cursor, 1);
}

TEST(delete_at_the_end_does_nothing) {
    Input input{.text = "ab"};
    press(input, Key::delete_, 3);
    CHECK_EQ(input.text, std::string("ab"));
    CHECK_EQ(input.cursor, 2);

    Input empty;
    press(empty, Key::delete_);
    CHECK_EQ(empty.text, std::string());
}

// ---- moving the cursor -----------------------------------------------------------------------

TEST(left_and_right_move_the_cursor_and_stop_at_the_ends) {
    Input input{.text = "abc"};
    press(input, Key::left);
    CHECK_EQ(input.cursor, 2);
    press(input, Key::left, 5);
    CHECK_EQ(input.cursor, 0);
    press(input, Key::right, 2);
    CHECK_EQ(input.cursor, 2);
    press(input, Key::right, 5);
    CHECK_EQ(input.cursor, 3);
    CHECK_EQ(input.text, std::string("abc"));
}

TEST(home_and_end_go_to_the_start_and_the_end) {
    Input input{.text = "hello"};
    press(input, Key::home);
    CHECK_EQ(input.cursor, 0);
    press(input, Key::end);
    CHECK_EQ(input.cursor, 5);
}

TEST(with_shift_the_cursor_keys_move_just_the_same) {
    Input input{.text = "abc"};
    Event shift_left = key(Key::left);
    shift_left.shift = true;
    input.handle(shift_left);
    CHECK_EQ(input.cursor, 2);
}

TEST(enter_makes_handle_return_true_and_changes_nothing) {
    Input input{.text = "hello", .cursor = 2};
    CHECK(input.handle(key(Key::enter)));
    CHECK_EQ(input.text, std::string("hello"));
    CHECK_EQ(input.cursor, 2);

    Input empty;
    CHECK(empty.handle(key(Key::enter)));
}

TEST(other_keys_do_nothing_in_an_input) {
    Input input{.text = "abc", .cursor = 1};
    for (const Key which : {Key::up, Key::down, Key::page_up, Key::page_down, Key::tab, Key::escape, Key::insert,
                            Key::f1, Key::f12}) {
        CHECK(!input.handle(key(which)));
    }
    CHECK_EQ(input.text, std::string("abc"));
    CHECK_EQ(input.cursor, 1);
}

TEST(a_cursor_outside_the_text_is_brought_back) {
    Input input{.text = "abc", .cursor = 99};
    type(input, U"d");
    CHECK_EQ(input.text, std::string("abcd"));

    input.cursor = -5;
    type(input, U">");
    CHECK_EQ(input.text, std::string(">abcd"));

    // The program made the text shorter.
    input.cursor = 5;
    input.text = "xy";
    CHECK_EQ(cursor_after_drawing(input, 6), 2);
    CHECK_EQ(input.cursor, 2);
}

// ---- characters that take no room ------------------------------------------------------------

TEST(the_cursor_moves_over_a_character_together_with_the_accent_that_goes_on_it) {
    // "e", an accent that goes on the e and takes no room of its own, "x".
    Input input{.text = "e\u0301x"};
    CHECK_EQ(input.handle(key(Key::left)), false);
    CHECK_EQ(input.cursor, 2);
    press(input, Key::left);
    CHECK_EQ(input.cursor, 0);
    press(input, Key::right);
    CHECK_EQ(input.cursor, 2);
    press(input, Key::right);
    CHECK_EQ(input.cursor, 3);
}

TEST(backspace_and_delete_take_a_character_out_together_with_its_accent) {
    Input with_backspace{.text = "e\u0301x", .cursor = 2};
    press(with_backspace, Key::backspace);
    CHECK_EQ(with_backspace.text, std::string("x"));
    CHECK_EQ(with_backspace.cursor, 0);

    Input with_delete{.text = "e\u0301x", .cursor = 0};
    press(with_delete, Key::delete_);
    CHECK_EQ(with_delete.text, std::string("x"));
    CHECK_EQ(with_delete.cursor, 0);
}

TEST(a_character_that_takes_no_room_does_not_move_what_comes_after_it) {
    Buffer buffer(5, 1);
    Input input{.text = "e\u0301x", .cursor = 1};
    input.draw(buffer);
    CHECK_ROWS(buffer, "ex   ");
    CHECK_EQ(cursor_cell(buffer), 1);  // on the x: the next character that can be seen
    CHECK(!input.handle(click(1, 0)));
    CHECK_EQ(input.cursor, 2);
}

TEST(text_that_is_not_utf8_is_shown_as_it_can_be_and_left_alone_until_it_is_edited) {
    Input input{.text = "a\xFF" "b"};
    Buffer buffer(5, 1);
    input.draw(buffer);
    CHECK_EQ(test::ch(buffer, 0, 0), U'a');
    CHECK_EQ(test::ch(buffer, 1, 0), U'\uFFFD');
    CHECK_EQ(test::ch(buffer, 2, 0), U'b');
    CHECK_EQ(input.cursor, 3);
    press(input, Key::left);
    CHECK_EQ(input.text, std::string("a\xFF" "b"));

    type(input, U"!");
    CHECK_EQ(input.text, std::string("a\uFFFD!b"));
}

// ---- the mouse -------------------------------------------------------------------------------

TEST(a_click_puts_the_cursor_on_the_character_that_was_clicked) {
    Buffer buffer(10, 1);
    Input input{.text = "hello"};
    input.draw(buffer);
    CHECK(!input.handle(click(2, 0)));
    CHECK_EQ(input.cursor, 2);
    CHECK(!input.handle(click(0, 0)));
    CHECK_EQ(input.cursor, 0);
    CHECK(!input.handle(click(4, 0)));
    CHECK_EQ(input.cursor, 4);
    CHECK_EQ(input.text, std::string("hello"));
}

TEST(a_click_after_the_text_puts_the_cursor_at_its_end) {
    Buffer buffer(10, 1);
    Input input{.text = "hello", .cursor = 0};
    input.draw(buffer);
    input.handle(click(5, 0));
    CHECK_EQ(input.cursor, 5);
    input.cursor = 0;
    input.handle(click(9, 0));
    CHECK_EQ(input.cursor, 5);

    Input empty{.placeholder = "Name"};
    empty.draw(buffer);
    empty.handle(click(3, 0));
    CHECK_EQ(empty.cursor, 0);
}

TEST(a_click_on_either_cell_of_a_wide_character_is_on_that_character) {
    Buffer buffer(10, 1);
    Input input{.text = "漢字x"};
    input.draw(buffer);
    const int expected[] = {0, 0, 1, 1, 2, 3, 3};
    for (int x = 0; x < 7; ++x) {
        input.handle(click(x, 0));
        CHECK_EQ(input.cursor, expected[x]);
    }
}

TEST(a_click_is_counted_from_where_the_input_was_drawn) {
    Buffer buffer(20, 5);
    Input input{.text = "hello"};
    input.draw(buffer.pane(4, 2, 10, 1));
    input.handle(click(6, 2));
    CHECK_EQ(input.cursor, 2);
    input.handle(click(4, 2));
    CHECK_EQ(input.cursor, 0);
}

TEST(a_click_next_to_the_input_does_nothing) {
    Buffer buffer(20, 5);
    Input input{.text = "hello"};
    input.draw(buffer.pane(4, 2, 10, 3));  // three rows offered: only the top one is the field
    for (const Event& event : {click(3, 2), click(14, 2), click(6, 1), click(6, 3), click(6, 4), click(-1, 2)}) {
        CHECK(!input.handle(event));
        CHECK_EQ(input.cursor, 5);
    }
}

TEST(an_input_that_was_never_drawn_takes_no_clicks) {
    Input input{.text = "hello"};
    CHECK(!input.handle(click(1, 0)));
    CHECK_EQ(input.cursor, 5);
}

TEST(only_the_left_button_going_down_moves_the_cursor) {
    Buffer buffer(10, 1);
    Input input{.text = "hello"};
    input.draw(buffer);
    for (const Event& event : {test::mouse(Mouse::press, 1, 0, Button::right),
                               test::mouse(Mouse::press, 1, 0, Button::middle),
                               test::mouse(Mouse::release, 1, 0, Button::left),
                               test::mouse(Mouse::move, 1, 0, Button::left), test::mouse(Mouse::move, 1, 0),
                               test::wheel_up(1, 0), test::wheel_down(1, 0)}) {
        CHECK(!input.handle(event));
        CHECK_EQ(input.cursor, 5);
    }
}

TEST(an_input_that_is_not_focused_still_takes_clicks) {
    Buffer buffer(10, 1);
    Input input{.text = "hello", .focused = false};
    input.draw(buffer);
    input.handle(click(1, 0));
    CHECK_EQ(input.cursor, 1);
}

// ---- text that is longer than the field ------------------------------------------------------

TEST(text_longer_than_the_field_shows_its_end_with_the_cursor_after_it) {
    Buffer buffer(5, 1);
    Input input{.text = "abcdefghij"};
    input.draw(buffer);
    CHECK_ROWS(buffer, "ghij ");
    CHECK_EQ(cursor_cell(buffer), 4);
    CHECK_EQ(input.left, 6);
}

TEST(home_shows_the_start_of_a_long_text) {
    Buffer buffer(5, 1);
    Input input{.text = "abcdefghij"};
    input.draw(buffer);
    press(input, Key::home);
    input.draw(buffer);
    CHECK_ROWS(buffer, "abcde");
    CHECK_EQ(cursor_cell(buffer), 0);
    CHECK_EQ(input.left, 0);

    press(input, Key::end);
    input.draw(buffer);
    CHECK_ROWS(buffer, "ghij ");
}

TEST(the_text_only_scrolls_when_the_cursor_would_leave_the_field) {
    Input input{.text = "abcdefghij"};
    CHECK_EQ(drawn(input, 5), std::string("ghij "));

    // Left, back through what is shown: nothing scrolls.
    for (int cell = 3; cell >= 0; --cell) {
        press(input, Key::left);
        CHECK_EQ(cursor_after_drawing(input, 5), cell);
        CHECK_EQ(drawn(input, 5), std::string("ghij "));
    }
    // One more: the text moves by one character, and the cursor stays at the edge.
    press(input, Key::left);
    CHECK_EQ(drawn(input, 5), std::string("fghij"));
    CHECK_EQ(cursor_after_drawing(input, 5), 0);

    // And to the right the same.
    press(input, Key::right, 4);
    CHECK_EQ(drawn(input, 5), std::string("fghij"));
    CHECK_EQ(cursor_after_drawing(input, 5), 4);
    press(input, Key::home);
    CHECK_EQ(drawn(input, 5), std::string("abcde"));
    press(input, Key::right, 4);
    CHECK_EQ(drawn(input, 5), std::string("abcde"));
    press(input, Key::right);
    CHECK_EQ(drawn(input, 5), std::string("bcdef"));
    CHECK_EQ(cursor_after_drawing(input, 5), 4);
}

TEST(typing_at_the_end_of_a_full_field_scrolls_it) {
    Input input;
    type(input, U"abcd");
    CHECK_EQ(drawn(input, 5), std::string("abcd "));
    type(input, U"e");
    CHECK_EQ(drawn(input, 5), std::string("bcde "));
    CHECK_EQ(cursor_after_drawing(input, 5), 4);
}

TEST(no_room_is_left_unused_while_text_is_hidden_on_the_left) {
    Input input{.text = "abcdefghij"};
    CHECK_EQ(drawn(input, 5), std::string("ghij "));
    press(input, Key::backspace, 3);
    CHECK_EQ(drawn(input, 5), std::string("defg "));
    press(input, Key::backspace, 4);
    CHECK_EQ(drawn(input, 5), std::string("abc  "));
    CHECK_EQ(input.left, 0);

    // The field became wider.
    Input wider{.text = "abcdefghij"};
    CHECK_EQ(drawn(wider, 5), std::string("ghij "));
    CHECK_EQ(drawn(wider, 8), std::string("defghij "));
    CHECK_EQ(drawn(wider, 20), std::string("abcdefghij          "));
}

TEST(a_first_character_outside_the_text_is_brought_back) {
    Input input{.text = "abc", .cursor = 1};
    input.left = 99;
    CHECK_EQ(drawn(input, 6), std::string("abc   "));
    CHECK_EQ(input.left, 0);
    input.left = -7;
    CHECK_EQ(drawn(input, 6), std::string("abc   "));
    CHECK_EQ(input.left, 0);
}

TEST(a_click_in_a_scrolled_field_is_on_the_character_that_is_shown_there) {
    Buffer buffer(5, 1);
    Input input{.text = "abcdefghij"};
    input.draw(buffer);  // shows ghij
    input.handle(click(1, 0));
    CHECK_EQ(input.cursor, 7);
    type(input, U"!");
    CHECK_EQ(input.text, std::string("abcdefg!hij"));
}

TEST(a_click_after_the_program_made_the_text_shorter_stays_inside_the_text) {
    Buffer buffer(5, 1);
    Input input{.text = "abcdefghij"};
    input.draw(buffer);  // scrolled: the first character shown is the seventh
    input.text = "ab";
    input.handle(click(0, 0));  // before it was drawn again
    CHECK_EQ(input.cursor, 2);
    input.handle(click(3, 0));
    CHECK_EQ(input.cursor, 2);
}

TEST(a_wide_character_is_never_drawn_in_half) {
    Buffer buffer(5, 1);
    Input input{.text = "漢字漢字", .cursor = 0};
    input.draw(buffer);
    CHECK_EQ(test::ch(buffer, 0, 0), U'漢');
    CHECK_EQ(test::ch(buffer, 2, 0), U'字');
    CHECK_EQ(test::ch(buffer, 4, 0), U' ');
    CHECK(test::style(buffer, 0, 0).reverse);
    CHECK(test::style(buffer, 1, 0).reverse);  // the cursor covers both cells of its character
    CHECK(!test::style(buffer, 2, 0).reverse);
}

TEST(a_long_text_of_wide_characters_scrolls_by_whole_characters) {
    Buffer buffer(5, 1);
    Input input{.text = "一二三四"};
    input.draw(buffer);
    CHECK_EQ(input.left, 2);
    CHECK_EQ(test::ch(buffer, 0, 0), U'三');
    CHECK_EQ(test::ch(buffer, 2, 0), U'四');
    CHECK_EQ(cursor_cell(buffer), 4);

    press(input, Key::left, 3);  // on 二, which is hidden
    input.draw(buffer);
    CHECK_EQ(input.left, 1);
    CHECK_EQ(test::ch(buffer, 0, 0), U'二');
    CHECK_EQ(cursor_cell(buffer), 0);
}

TEST(the_text_scrolls_far_enough_for_both_cells_of_a_wide_character_under_the_cursor) {
    Buffer buffer(5, 1);
    Input input{.text = "一二三四", .cursor = 0};
    input.draw(buffer);  // shows 一二 and one empty cell: 三 does not fit
    press(input, Key::right, 2);
    input.draw(buffer);
    CHECK_EQ(input.left, 1);
    CHECK_EQ(test::ch(buffer, 0, 0), U'二');
    CHECK_EQ(test::ch(buffer, 2, 0), U'三');
    CHECK_EQ(cursor_cell(buffer), 2);
    CHECK(test::style(buffer, 3, 0).reverse);
}

TEST(a_field_one_cell_wide_shows_the_character_the_cursor_is_on) {
    Buffer buffer(1, 1);
    Input input{.text = "abc"};
    input.draw(buffer);
    CHECK_ROWS(buffer, " ");
    CHECK_EQ(cursor_cell(buffer), 0);

    press(input, Key::left, 2);
    input.draw(buffer);
    CHECK_ROWS(buffer, "b");
    CHECK_EQ(cursor_cell(buffer), 0);
}

TEST(a_very_long_text_is_no_trouble) {
    Input input{.text = std::string(20000, 'x')};
    Buffer buffer(10, 1);
    input.draw(buffer);
    CHECK_ROWS(buffer, "xxxxxxxxx ");
    CHECK_EQ(input.left, 19991);
    press(input, Key::home);
    input.draw(buffer);
    CHECK_EQ(input.left, 0);
    press(input, Key::end);
    type(input, U"y");
    input.draw(buffer);
    CHECK_ROWS(buffer, "xxxxxxxxy ");
}
