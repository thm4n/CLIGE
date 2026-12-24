// The mouse: which bytes mean which mouse event, finding the pane an event
// happened in, and turning mouse reports on and off in a real terminal.

#include <chrono>
#include <vector>

#include <fcntl.h>
#include <unistd.h>

#include "events.hpp"
#include "terminal.hpp"
#include "test.hpp"

using clige::Button;
using clige::Event;
using clige::Key;
using clige::Mouse;
using clige::Point;
using clige::Screen;
using clige::detail::EventReader;

using test::between;
using test::contains;
using test::count;
using test::leave_sequence;
using test::mark;
using test::mouse_off_sequence;
using test::mouse_on_sequence;
using test::Program;
using test::Result;
using test::run_in_terminal;
using test::type;

// The Escape byte, kept apart so a digit after it is not read as part of the number.
#define ESC "\x1b"

namespace {

const EventReader::time_point start{};
const EventReader::time_point after_waiting = start + EventReader::patience;

using Events = std::vector<Event>;

Event mouse(Mouse what, int x, int y, Button button = Button::none) {
    Event event;
    event.mouse = what;
    event.button = button;
    event.x = x;
    event.y = y;
    return event;
}

Event ch(char32_t character) {
    Event event;
    event.key = Key::character;
    event.ch = character;
    return event;
}

Event ctrl(Event event) {
    event.ctrl = true;
    return event;
}

Event alt(Event event) {
    event.alt = true;
    return event;
}

Event shift(Event event) {
    event.shift = true;
    return event;
}

Events all(EventReader& reader, EventReader::time_point now) {
    Events events;
    while (const auto event = reader.next(now)) events.push_back(*event);
    return events;
}

// The events that are there the moment the bytes arrive.
Events events(std::string_view bytes) {
    EventReader reader;
    reader.feed(bytes, start);
    return all(reader, start);
}

// A program with a normal frame loop and the mouse turned on. It runs until
// it has seen `wanted` events, then tells the test which ones.
Program collect_events(std::size_t wanted) {
    return [wanted] {
        Events seen;
        {
            Screen screen;
            screen.mouse(true);
            while (screen.open() && seen.size() < wanted) {
                while (const auto event = screen.poll()) seen.push_back(*event);
                screen.text(0, 0, "ready");
                screen.present();
            }
        }
        mark("<events " + test::show(seen) + ">");
        return 0;
    };
}

// Send `reports` to such a program the way a terminal would, once it is
// running, and return the events it saw, written the way test::show writes them.
std::string events_seen(std::string_view reports, std::size_t wanted) {
    bool done = false;
    const auto send_when_ready = [&](const std::string& output, int terminal) {
        if (!done && contains(output, "ready")) {
            done = true;
            type(terminal, reports);
        }
    };
    const Result result = run_in_terminal(40, 10, collect_events(wanted), send_when_ready);
    if (result.exit_code != 0) return "<the program did not end normally>";
    return between(result.output, "<events ", ">");
}

}  // namespace

// ---- which bytes mean which mouse event ---------------------------------------------------

TEST(a_click_is_a_press_and_a_release) {
    CHECK_EQ(events(ESC "[<0;10;5M" ESC "[<0;10;5m"),
             (Events{mouse(Mouse::press, 9, 4, Button::left), mouse(Mouse::release, 9, 4, Button::left)}));
}

TEST(the_three_buttons) {
    CHECK_EQ(events(ESC "[<0;3;2M"), (Events{mouse(Mouse::press, 2, 1, Button::left)}));
    CHECK_EQ(events(ESC "[<1;3;2M"), (Events{mouse(Mouse::press, 2, 1, Button::middle)}));
    CHECK_EQ(events(ESC "[<2;3;2M"), (Events{mouse(Mouse::press, 2, 1, Button::right)}));
    CHECK_EQ(events(ESC "[<2;3;2m"), (Events{mouse(Mouse::release, 2, 1, Button::right)}));
}

TEST(positions_count_from_zero_like_drawing_does) {
    CHECK_EQ(events(ESC "[<0;1;1M"), (Events{mouse(Mouse::press, 0, 0, Button::left)}));
}

TEST(positions_far_to_the_right_and_far_down) {
    CHECK_EQ(events(ESC "[<0;300;120M"), (Events{mouse(Mouse::press, 299, 119, Button::left)}));
}

TEST(moving_the_pointer) {
    CHECK_EQ(events(ESC "[<35;4;2M"), (Events{mouse(Mouse::move, 3, 1)}));
}

TEST(moving_with_a_button_held_says_which_button) {
    CHECK_EQ(events(ESC "[<32;4;2M"), (Events{mouse(Mouse::move, 3, 1, Button::left)}));
    CHECK_EQ(events(ESC "[<33;4;2M"), (Events{mouse(Mouse::move, 3, 1, Button::middle)}));
    CHECK_EQ(events(ESC "[<34;4;2M"), (Events{mouse(Mouse::move, 3, 1, Button::right)}));
}

TEST(the_wheel) {
    CHECK_EQ(events(ESC "[<64;4;2M"), (Events{mouse(Mouse::scroll_up, 3, 1)}));
    CHECK_EQ(events(ESC "[<65;4;2M"), (Events{mouse(Mouse::scroll_down, 3, 1)}));
}

TEST(shift_alt_and_ctrl_with_the_mouse) {
    CHECK_EQ(events(ESC "[<4;4;2M"), (Events{shift(mouse(Mouse::press, 3, 1, Button::left))}));
    CHECK_EQ(events(ESC "[<8;4;2M"), (Events{alt(mouse(Mouse::press, 3, 1, Button::left))}));
    CHECK_EQ(events(ESC "[<16;4;2M"), (Events{ctrl(mouse(Mouse::press, 3, 1, Button::left))}));
    CHECK_EQ(events(ESC "[<22;4;2M"), (Events{ctrl(shift(mouse(Mouse::press, 3, 1, Button::right)))}));
    CHECK_EQ(events(ESC "[<51;4;2M"), (Events{ctrl(mouse(Mouse::move, 3, 1))}));
    CHECK_EQ(events(ESC "[<80;4;2M"), (Events{ctrl(mouse(Mouse::scroll_up, 3, 1))}));
}

TEST(a_mouse_event_is_not_a_key_and_a_key_is_not_a_mouse_event) {
    const Events click = events(ESC "[<0;10;5M");
    CHECK_EQ(click.size(), std::size_t{1});
    CHECK(click[0].key == Key::none);
    CHECK_EQ(click[0].ch, char32_t{0});

    const Events letter = events("a");
    CHECK_EQ(letter.size(), std::size_t{1});
    CHECK(letter[0].mouse == Mouse::none);
    CHECK(letter[0].button == Button::none);
}

TEST(keys_and_mouse_events_come_out_in_the_order_they_happened) {
    Event up;
    up.key = Key::up;
    const Event click = mouse(Mouse::press, 0, 0, Button::left);
    const Event wheel = mouse(Mouse::scroll_down, 1, 1);
    CHECK_EQ(events("a" ESC "[<0;1;1M" "b" ESC "[A" ESC "[<65;2;2M"), (Events{ch(U'a'), click, ch(U'b'), up, wheel}));
}

TEST(a_mouse_report_split_over_two_reads_is_put_together) {
    EventReader reader;
    reader.feed(ESC "[<0;1", start);
    CHECK_EQ(all(reader, start), Events{});
    reader.feed("0;5M", start);
    CHECK_EQ(all(reader, start), (Events{mouse(Mouse::press, 9, 4, Button::left)}));
}

TEST(reports_we_cannot_use_are_skipped) {
    CHECK_EQ(events(ESC "[<0;10M" "a"), (Events{ch(U'a')}));      // no row
    CHECK_EQ(events(ESC "[<0;0;5M" "a"), (Events{ch(U'a')}));     // column 0 does not exist
    CHECK_EQ(events(ESC "[<M" "a"), (Events{ch(U'a')}));          // nothing at all
    CHECK_EQ(events(ESC "[<0;10;5X" "a"), (Events{ch(U'a')}));    // not a mouse report
    CHECK_EQ(events(ESC "[<3;10;5M" "a"), (Events{ch(U'a')}));    // a press of no button
    CHECK_EQ(events(ESC "[<128;10;5M" "a"), (Events{ch(U'a')}));  // a fourth button
    CHECK_EQ(events(ESC "[<66;10;5M" "a"), (Events{ch(U'a')}));   // the wheel, sideways
}

// ---- where on a canvas an event happened ------------------------------------------------------

TEST(where_on_the_whole_screen_is_the_position_itself) {
    clige::Buffer screen(40, 10);  // stands in for a screen: the arithmetic is the same
    CHECK_EQ(screen.where(mouse(Mouse::press, 12, 3, Button::left)), std::optional<Point>(Point{12, 3}));
    CHECK_EQ(screen.where(mouse(Mouse::move, 0, 0)), std::optional<Point>(Point{0, 0}));
    CHECK_EQ(screen.where(mouse(Mouse::move, 39, 9)), std::optional<Point>(Point{39, 9}));
}

TEST(where_on_a_pane_is_measured_from_the_corner_of_the_pane) {
    clige::Buffer screen(40, 10);
    const auto pane = screen.pane(10, 2, 20, 5);
    CHECK_EQ(pane.where(mouse(Mouse::press, 10, 2, Button::left)), std::optional<Point>(Point{0, 0}));
    CHECK_EQ(pane.where(mouse(Mouse::press, 12, 3, Button::left)), std::optional<Point>(Point{2, 1}));
    CHECK_EQ(pane.where(mouse(Mouse::press, 29, 6, Button::left)), std::optional<Point>(Point{19, 4}));
}

TEST(where_is_nothing_outside_the_pane) {
    clige::Buffer screen(40, 10);
    const auto pane = screen.pane(10, 2, 20, 5);
    CHECK(!pane.where(mouse(Mouse::press, 9, 3, Button::left)).has_value());   // left of it
    CHECK(!pane.where(mouse(Mouse::press, 30, 3, Button::left)).has_value());  // right of it
    CHECK(!pane.where(mouse(Mouse::press, 12, 1, Button::left)).has_value());  // above it
    CHECK(!pane.where(mouse(Mouse::press, 12, 7, Button::left)).has_value());  // below it
    CHECK(!pane.where(mouse(Mouse::press, -1, -1, Button::left)).has_value());
}

TEST(where_works_for_a_pane_inside_a_pane) {
    clige::Buffer screen(40, 10);
    auto outer = screen.pane(10, 2, 20, 5);
    const auto inner = outer.pane(5, 1, 4, 2);
    CHECK_EQ(inner.where(mouse(Mouse::press, 15, 3, Button::left)), std::optional<Point>(Point{0, 0}));
    CHECK_EQ(inner.where(mouse(Mouse::press, 18, 4, Button::left)), std::optional<Point>(Point{3, 1}));
    CHECK(!inner.where(mouse(Mouse::press, 19, 4, Button::left)).has_value());
}

TEST(a_click_is_in_exactly_one_half_of_a_split) {
    clige::Buffer screen(40, 10);
    const auto [left, right] = screen.split_x(24);
    for (int x = 0; x < 40; ++x) {
        const Event click = mouse(Mouse::press, x, 5, Button::left);
        CHECK(left.where(click).has_value() != right.where(click).has_value());
    }
    CHECK_EQ(left.where(mouse(Mouse::press, 23, 5, Button::left)), std::optional<Point>(Point{23, 5}));
    CHECK_EQ(right.where(mouse(Mouse::press, 24, 5, Button::left)), std::optional<Point>(Point{0, 5}));
}

TEST(where_is_nothing_for_a_key_press) {
    clige::Buffer screen(40, 10);
    CHECK(!screen.where(ch(U'a')).has_value());
    CHECK(!screen.where(Event{}).has_value());
}

// ---- a real terminal ----------------------------------------------------------------------------

TEST(the_mouse_is_not_reported_until_it_is_asked_for) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.present();
        mark("<done>");
        return 0;
    });
    CHECK_EQ(result.exit_code, 0);
    CHECK(!contains(between(result.output, test::enter_sequence, "<done>"), "\x1b[?1000h"));
    CHECK(!contains(result.output, mouse_on_sequence));
}

TEST(mouse_on_and_off_tell_the_terminal_so) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        mark("<A>");
        screen.mouse(true);
        mark("<B>");
        screen.mouse(false);
        mark("<C>");
        return 0;
    });
    CHECK_EQ(between(result.output, "<A>", "<B>"), mouse_on_sequence);
    CHECK_EQ(between(result.output, "<B>", "<C>"), mouse_off_sequence);
}

TEST(asking_twice_for_the_same_thing_tells_the_terminal_once) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.mouse(false);
        mark("<A>");
        screen.mouse(true);
        screen.mouse(true);
        mark("<B>");
        return 0;
    });
    CHECK_EQ(between(result.output, test::enter_sequence, "<A>"), "");
    CHECK_EQ(between(result.output, "<A>", "<B>"), mouse_on_sequence);
}

TEST(mouse_reports_stop_when_the_screen_is_gone) {
    const Result result = run_in_terminal(40, 10, [] {
        {
            Screen screen;
            screen.mouse(true);  // and never turned off by the program
            mark("<A>");
        }
        mark("<B>");
        return 0;
    });
    CHECK(between(result.output, "<A>", "<B>").starts_with(mouse_off_sequence));
    CHECK_EQ(between(result.output, "<A>", "<B>"), leave_sequence);
}

TEST(mouse_reports_stop_when_the_program_crashes) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.mouse(true);
        mark("<A>");
        std::abort();
        return 0;
    });
    CHECK(contains(between(result.output + "<end>", "<A>", "<end>"), mouse_off_sequence));
}

TEST(mouse_events_arrive_through_poll) {
    CHECK_EQ(events_seen(ESC "[<0;10;5M" ESC "[<0;10;5m", 2), "[press-left@9,4 release-left@9,4]");
}

TEST(keys_and_mouse_events_arrive_through_poll_in_order) {
    CHECK_EQ(events_seen("a" ESC "[<64;3;3M" "b", 3), "['a' scroll_up@2,2 'b']");
}

TEST(a_click_lands_in_the_pane_it_was_made_in) {
    bool clicked = false;
    const Result result = run_in_terminal(
        40, 10,
        [] {
            std::string hit = "nothing";
            {
                Screen screen;
                screen.mouse(true);
                while (screen.open() && hit == "nothing") {
                    auto [sidebar, content] = screen.split_x(10);
                    while (const auto event = screen.poll()) {
                        if (const auto at = sidebar.where(*event)) hit = "sidebar " + test::show(*at);
                        if (const auto at = content.where(*event)) hit = "content " + test::show(*at);
                    }
                    screen.text(0, 0, "ready");
                    screen.present();
                }
            }
            mark("<hit " + hit + ">");
            return 0;
        },
        [&](const std::string& output, int terminal) {
            if (!clicked && contains(output, "ready")) {
                clicked = true;
                type(terminal, ESC "[<0;16;3M");  // column 16, row 3: the cell (15, 2)
            }
        });
    CHECK(clicked);
    CHECK_EQ(between(result.output, "<hit ", ">"), "content (5, 2)");
}

TEST(the_mouse_is_not_asked_for_when_the_keyboard_is_not_a_terminal) {
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            screen.mouse(true);
            screen.present();
            return screen.poll().has_value() ? 1 : 0;
        },
        {}, [] { ::dup2(::open("/dev/null", O_RDONLY), STDIN_FILENO); });
    CHECK_EQ(result.exit_code, 0);
    CHECK(!contains(result.output, mouse_on_sequence));
}
