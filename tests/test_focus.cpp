// focus(): Tab, Shift+Tab and clicks move the keyboard between widgets.

#include <string>
#include <vector>

#include "fake_events.hpp"
#include "test.hpp"

using clige::Buffer;
using clige::Button;
using clige::Event;
using clige::Input;
using clige::Key;
using clige::List;
using clige::Menu;
using clige::Mouse;
using clige::Table;

using test::click;
using test::key;
using test::typed;

namespace {

Event shift_tab() {
    Event event = key(Key::tab);
    event.shift = true;
    return event;
}

// Three widgets, drawn below each other on a screen 20 cells wide: an input on
// row 0, a menu on rows 2 and 3, a list on rows 5 to 7.
struct Form {
    Input name{.focused = false};
    Menu buttons{.items = {"Save", "Cancel"}, .focused = false};
    List files{.items = {"a", "b", "c"}, .focused = false};
    Buffer screen{20, 9};

    Form() {
        this->name.draw(this->screen.pane(0, 0, 20, 1));
        this->buttons.draw(this->screen.pane(0, 2, 20, 2));
        this->files.draw(this->screen.pane(0, 5, 20, 3));
    }

    bool focus(const Event& event) { return clige::focus(event, this->name, this->buttons, this->files); }

    // Which of the three has the keyboard, as text: "name", "buttons", "files", or several, or "none".
    std::string focused() const {
        std::string who;
        if (this->name.focused) who += "name ";
        if (this->buttons.focused) who += "buttons ";
        if (this->files.focused) who += "files ";
        if (who.empty()) return "none";
        who.pop_back();
        return who;
    }
};

}  // namespace

// ---- Tab -------------------------------------------------------------------------------------

TEST(tab_gives_the_keyboard_to_the_next_widget) {
    Form form;
    form.name.focused = true;
    CHECK(form.focus(key(Key::tab)));
    CHECK_EQ(form.focused(), std::string("buttons"));
    CHECK(form.focus(key(Key::tab)));
    CHECK_EQ(form.focused(), std::string("files"));
}

TEST(tab_on_the_last_widget_goes_back_to_the_first) {
    Form form;
    form.files.focused = true;
    CHECK(form.focus(key(Key::tab)));
    CHECK_EQ(form.focused(), std::string("name"));
}

TEST(shift_tab_gives_the_keyboard_to_the_widget_before) {
    Form form;
    form.files.focused = true;
    CHECK(form.focus(shift_tab()));
    CHECK_EQ(form.focused(), std::string("buttons"));
    CHECK(form.focus(shift_tab()));
    CHECK_EQ(form.focused(), std::string("name"));
}

TEST(shift_tab_on_the_first_widget_goes_to_the_last) {
    Form form;
    form.name.focused = true;
    CHECK(form.focus(shift_tab()));
    CHECK_EQ(form.focused(), std::string("files"));
}

TEST(when_no_widget_has_the_keyboard_tab_gives_it_to_the_first_and_shift_tab_to_the_last) {
    Form with_tab;
    CHECK_EQ(with_tab.focused(), std::string("none"));
    CHECK(with_tab.focus(key(Key::tab)));
    CHECK_EQ(with_tab.focused(), std::string("name"));

    Form with_shift_tab;
    CHECK(with_shift_tab.focus(shift_tab()));
    CHECK_EQ(with_shift_tab.focused(), std::string("files"));
}

TEST(tab_held_with_ctrl_or_alt_is_left_for_the_program) {
    Form form;
    form.name.focused = true;
    Event ctrl_tab = key(Key::tab);
    ctrl_tab.ctrl = true;
    Event alt_tab = key(Key::tab);
    alt_tab.alt = true;
    CHECK(!form.focus(ctrl_tab));
    CHECK(!form.focus(alt_tab));
    CHECK_EQ(form.focused(), std::string("name"));
}

TEST(other_keys_do_not_move_the_keyboard) {
    Form form;
    form.buttons.focused = true;
    for (const Event& event : {key(Key::enter), key(Key::down), key(Key::right), key(Key::escape), key(Key::backspace),
                               typed(U'a'), typed(U'\t'), Event{}}) {
        CHECK(!form.focus(event));
        CHECK_EQ(form.focused(), std::string("buttons"));
    }
}

// ---- clicks ----------------------------------------------------------------------------------

TEST(a_click_on_a_widget_gives_it_the_keyboard) {
    Form form;
    form.name.focused = true;
    CHECK(form.focus(click(3, 6)));
    CHECK_EQ(form.focused(), std::string("files"));
    CHECK(form.focus(click(19, 3)));
    CHECK_EQ(form.focused(), std::string("buttons"));
    CHECK(form.focus(click(0, 0)));
    CHECK_EQ(form.focused(), std::string("name"));
}

TEST(a_click_on_the_widget_that_has_the_keyboard_changes_nothing) {
    Form form;
    form.buttons.focused = true;
    CHECK(!form.focus(click(1, 2)));
    CHECK_EQ(form.focused(), std::string("buttons"));
}

TEST(a_click_next_to_all_widgets_changes_nothing) {
    Form form;
    form.buttons.focused = true;
    for (const Event& event : {click(0, 1), click(5, 4), click(0, 8), click(25, 2), click(-1, 0)}) {
        CHECK(!form.focus(event));
        CHECK_EQ(form.focused(), std::string("buttons"));
    }
}

TEST(a_click_gives_the_keyboard_when_no_widget_had_it) {
    Form form;
    CHECK(form.focus(click(2, 5)));
    CHECK_EQ(form.focused(), std::string("files"));
}

TEST(only_the_left_button_going_down_moves_the_keyboard) {
    Form form;
    form.name.focused = true;
    for (const Event& event : {test::mouse(Mouse::press, 1, 6, Button::right),
                               test::mouse(Mouse::press, 1, 6, Button::middle),
                               test::mouse(Mouse::release, 1, 6, Button::left),
                               test::mouse(Mouse::move, 1, 6, Button::left), test::mouse(Mouse::move, 1, 6),
                               test::wheel_down(1, 6), test::wheel_up(1, 6)}) {
        CHECK(!form.focus(event));
        CHECK_EQ(form.focused(), std::string("name"));
    }
}

TEST(a_widget_that_was_never_drawn_cannot_be_clicked_but_tab_still_reaches_it) {
    Input first;
    Input second{.focused = false};
    CHECK(!clige::focus(click(0, 0), first, second));
    CHECK(first.focused);
    CHECK(clige::focus(key(Key::tab), first, second));
    CHECK(second.focused);
    CHECK(!first.focused);
}

TEST(where_two_widgets_were_drawn_over_each_other_a_click_goes_to_the_one_named_first) {
    Buffer screen(10, 4);
    Menu below{.items = {"a", "b"}, .focused = false};
    Menu above{.items = {"c", "d"}, .focused = false};
    below.draw(screen.pane(0, 0, 10, 3));
    above.draw(screen.pane(0, 2, 10, 2));
    CHECK(clige::focus(click(1, 2), below, above));  // row 2 belongs to both
    CHECK(below.focused);
    CHECK(!above.focused);
    CHECK(clige::focus(click(1, 3), below, above));
    CHECK(above.focused);
    CHECK(!below.focused);
}

// ---- one at most -----------------------------------------------------------------------------

TEST(when_several_widgets_say_they_have_the_keyboard_the_first_of_them_keeps_it) {
    // Every widget starts with `focused` set, so this is what happens when none of them was told otherwise.
    Input name;
    Menu buttons{.items = {"Save"}};
    List files{.items = {"a"}};
    CHECK(!clige::focus(typed(U'x'), name, buttons, files));  // any event will do
    CHECK(name.focused);
    CHECK(!buttons.focused);
    CHECK(!files.focused);

    Form form;
    form.buttons.focused = true;
    form.files.focused = true;
    CHECK(!form.focus(Event{}));
    CHECK_EQ(form.focused(), std::string("buttons"));
}

TEST(with_several_widgets_focused_tab_counts_from_the_first_of_them) {
    Form form;
    form.name.focused = true;
    form.files.focused = true;
    CHECK(form.focus(key(Key::tab)));
    CHECK_EQ(form.focused(), std::string("buttons"));
}

TEST(focus_says_whether_the_keyboard_went_to_another_widget) {
    Form form;
    form.name.focused = true;
    CHECK(form.focus(key(Key::tab)));
    CHECK(!form.focus(typed(U'a')));
    CHECK(form.focus(click(0, 0)));
    CHECK(!form.focus(click(0, 0)));
}

// ---- which widgets ---------------------------------------------------------------------------

TEST(with_one_widget_tab_leaves_the_keyboard_where_it_is) {
    Input only;
    CHECK(!clige::focus(key(Key::tab), only));
    CHECK(only.focused);
    CHECK(!clige::focus(shift_tab(), only));
    CHECK(only.focused);

    only.focused = false;
    CHECK(clige::focus(key(Key::tab), only));
    CHECK(only.focused);
}

TEST(focus_takes_every_kind_of_widget_that_takes_the_keyboard) {
    Input input;
    Menu menu{.focused = false};
    List list{.focused = false};
    Table table{.focused = false};
    CHECK(clige::focus(key(Key::tab), input, menu, list, table));
    CHECK(menu.focused);
    CHECK(clige::focus(key(Key::tab), input, menu, list, table));
    CHECK(list.focused);
    CHECK(clige::focus(key(Key::tab), input, menu, list, table));
    CHECK(table.focused);
    CHECK(clige::focus(key(Key::tab), input, menu, list, table));
    CHECK(input.focused);
    CHECK(!table.focused);
}

TEST(focus_works_with_a_widget_of_your_own) {
    // All it needs is a `focused` and the place it was drawn.
    struct Checkbox {
        bool checked = false;
        bool focused = true;
        clige::Pane drawn{};
    };
    Buffer screen(10, 2);
    Checkbox box;
    box.drawn = screen.pane(0, 0, 3, 1);
    Input name{.focused = false};
    name.draw(screen.pane(0, 1, 10, 1));

    CHECK(clige::focus(key(Key::tab), box, name));
    CHECK(name.focused);
    CHECK(!box.focused);
    CHECK(clige::focus(click(1, 0), box, name));
    CHECK(box.focused);
}

TEST(the_order_of_the_widgets_is_the_order_tab_visits_them) {
    Form form;
    form.name.focused = true;
    CHECK(clige::focus(key(Key::tab), form.files, form.name, form.buttons));  // after name comes buttons
    CHECK_EQ(form.focused(), std::string("buttons"));
    CHECK(clige::focus(key(Key::tab), form.files, form.name, form.buttons));  // and round to files
    CHECK_EQ(form.focused(), std::string("files"));
}

// ---- together with the widgets ---------------------------------------------------------------

TEST(what_is_typed_goes_to_the_widget_that_has_the_keyboard) {
    Input name;
    Input email{.focused = false};
    const auto give = [&](const Event& event) {
        clige::focus(event, name, email);
        name.handle(event);
        email.handle(event);
    };

    give(typed(U'a'));
    give(key(Key::tab));
    give(typed(U'b'));
    give(typed(U'c'));
    give(key(Key::tab));
    give(typed(U'd'));
    CHECK_EQ(name.text, std::string("ad"));
    CHECK_EQ(email.text, std::string("bc"));
}

TEST(a_click_on_a_menu_gives_it_the_keyboard_and_picks_the_row) {
    Form form;
    form.name.focused = true;
    const Event event = click(2, 3);  // the second row of the menu
    CHECK(form.focus(event));
    CHECK(form.buttons.handle(event));
    CHECK_EQ(form.buttons.selected, 1);
    CHECK(!form.name.handle(key(Key::enter)));  // the input no longer takes keys
}

TEST(the_widget_that_lost_the_keyboard_shows_it) {
    Form form;
    form.name.focused = true;
    form.focus(key(Key::tab));
    form.name.draw(form.screen.pane(0, 0, 20, 1));
    form.buttons.draw(form.screen.pane(0, 2, 20, 2));
    CHECK(!test::style(form.screen, 0, 0).reverse);  // no cursor in the input
    CHECK(test::style(form.screen, 0, 2).reverse);   // the menu's bar in full
}
