// The precise mouse: positions finer than a cell. Which bytes carry them,
// which pixel they land on, and asking a real terminal whether it can do it.

#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <thread>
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
using clige::PixelMode;
using clige::Point;
using clige::Screen;
using clige::detail::CellSize;
using clige::detail::EventReader;

using test::between;
using test::cell_size_question;
using test::contains;
using test::count;
using test::leave_sequence;
using test::mark;
using test::mouse_off_sequence;
using test::mouse_on_sequence;
using test::mouse_questions;
using test::pixel_mouse_off_sequence;
using test::pixel_mouse_on_sequence;
using test::Program;
using test::Result;
using test::run_in_terminal;
using test::set_size;
using test::type;
using test::Watcher;

// The Escape byte, kept apart so a digit after it is not read as part of the number.
#define ESC "\x1b"

// What a terminal answers to the questions of mouse_precise().
#define CAN ESC "[?1016;2$y"     // "reporting the mouse in pixels" is a setting I know; it is off
#define CANNOT ESC "[?1016;0$y"  // I do not know that setting
#define CELL_8_16 ESC "[6;16;8t"  // my cells are 8 pixels wide and 16 high
#define ITSELF ESC "[?62;4c"     // the kind of terminal I am
// My name and version. A terminal's name starts with "ESC P > |" and ends with "ESC \".
#define NAMED(name) ESC "P>|" name ESC "\\"
#define WEZTERM NAMED("WezTerm 20240203-110809-5046fc22")  // known to report the mouse in pixels
#define XTERM NAMED("XTerm(390)")                          // speaks for itself; its name is not needed

namespace {

const EventReader::time_point start{};

using Events = std::vector<Event>;

Event mouse(Mouse what, int x, int y, Button button = Button::none) {
    Event event;
    event.mouse = what;
    event.button = button;
    event.x = x;
    event.y = y;
    return event;
}

// The same event, with the pointer at this place inside the cell.
Event inside(Event event, float sub_x, float sub_y) {
    event.sub_x = sub_x;
    event.sub_y = sub_y;
    return event;
}

Event ch(char32_t character) {
    Event event;
    event.key = Key::character;
    event.ch = character;
    return event;
}

bool near(float a, float b) {
    return std::fabs(a - b) < 0.0001f;
}

Events all(EventReader& reader) {
    Events events;
    while (const auto event = reader.next(start)) events.push_back(*event);
    return events;
}

// A reader for a terminal that reports the mouse in pixels, with cells of 8 x 16.
EventReader pixel_reader() {
    EventReader reader;
    reader.cell_size({8, 16});
    reader.pixel_positions(true);
    return reader;
}

// The one event these bytes are, for such a terminal.
Event pixel_event(std::string_view bytes) {
    EventReader reader = pixel_reader();
    reader.feed(bytes, start);
    const Events events = all(reader);
    return events.size() == 1 ? events[0] : Event{};
}

// A terminal that answers the questions of mouse_precise() with `answers`,
// once, and types `afterwards` once the program has drawn its first frame.
Watcher terminal_answering(std::string answers, std::string afterwards = "",
                           std::function<void(int)> before_answering = {}) {
    const auto asked = std::make_shared<bool>(false);
    const auto done = std::make_shared<bool>(false);
    return [=](const std::string& output, int terminal) {
        if (!*asked && contains(output, mouse_questions)) {
            *asked = true;
            if (before_answering) before_answering(terminal);
            type(terminal, answers);
        }
        if (!*done && !afterwards.empty() && contains(output, "ready")) {
            *done = true;
            type(terminal, afterwards);
        }
    };
}

// A terminal reached through a go-between, the way a Linux program run from
// Windows reaches its terminal: the go-between says "no" and "that was all"
// at once, and what the terminal says for itself (`own_answers`) arrives
// `late`.
Watcher terminal_behind_a_go_between(std::string own_answers, std::string afterwards = "",
                                     std::chrono::milliseconds late = std::chrono::milliseconds(40)) {
    const auto asked = std::make_shared<bool>(false);
    const auto done = std::make_shared<bool>(false);
    return [=](const std::string& output, int terminal) {
        if (!*asked && contains(output, mouse_questions)) {
            *asked = true;
            type(terminal, CANNOT ITSELF);
            std::this_thread::sleep_for(late);
            type(terminal, own_answers);
        }
        if (!*done && !afterwards.empty() && contains(output, "ready")) {
            *done = true;
            type(terminal, afterwards);
        }
    };
}

// Ask for the precise mouse and say how it went, with everything the
// terminal was sent for it between "<A>" and the answer.
int ask_and_tell() {
    Screen screen;
    mark("<A>");
    const bool precise = screen.mouse_precise();
    mark(precise ? "<yes>" : "<no>");
    return 0;
}

// Ask for the precise mouse, then run a normal frame loop until `wanted`
// events were seen, and tell the test which ones.
Program ask_then_collect(std::size_t wanted, bool cells_first = false) {
    return [=] {
        Events seen;
        bool precise = false;
        {
            Screen screen;
            if (cells_first) screen.mouse(true);
            precise = screen.mouse_precise();
            while (screen.open() && seen.size() < wanted) {
                while (const auto event = screen.poll()) seen.push_back(*event);
                screen.text(0, 0, "ready");
                screen.present();
            }
        }
        mark(std::string(precise ? "<precise>" : "<not precise>") + "<events " + test::show(seen) + ">");
        return 0;
    };
}

}  // namespace

// ---- the terminal's answers -----------------------------------------------------------------

TEST(a_terminal_that_knows_pixel_reports_says_so) {
    for (const char* answer : {ESC "[?1016;1$y", ESC "[?1016;2$y", ESC "[?1016;3$y"}) {
        EventReader reader;
        reader.feed(answer, start);
        reader.digest(start);
        CHECK(reader.answers().pixel_mouse == std::optional<bool>(true));
    }
}

TEST(a_terminal_that_cannot_do_pixel_reports_says_so) {
    for (const char* answer : {ESC "[?1016;0$y", ESC "[?1016;4$y"}) {
        EventReader reader;
        reader.feed(answer, start);
        reader.digest(start);
        CHECK(reader.answers().pixel_mouse == std::optional<bool>(false));
    }
}

TEST(an_answer_about_another_setting_says_nothing_about_pixel_reports) {
    EventReader reader;
    reader.feed(ESC "[?2026;2$y" ESC "[?1006;1$y", start);
    reader.digest(start);
    CHECK(!reader.answers().pixel_mouse.has_value());
}

TEST(the_terminal_tells_the_size_of_a_cell) {
    EventReader reader;
    CHECK(!reader.cell_size().known());
    reader.feed(ESC "[6;16;8t", start);
    reader.digest(start);
    CHECK(reader.cell_size() == (CellSize{8, 16}));
}

TEST(a_cell_size_that_makes_no_sense_is_not_believed) {
    EventReader reader;
    reader.cell_size({8, 16});
    reader.feed(ESC "[6;0;0t" ESC "[6;16t" ESC "[4;600;800t", start);
    reader.digest(start);
    CHECK(reader.cell_size() == (CellSize{8, 16}));
}

TEST(the_terminal_saying_what_it_is_ends_the_answers) {
    EventReader reader;
    CHECK(!reader.answers().itself);
    reader.feed(ESC "[?62;4c", start);
    reader.digest(start);
    CHECK(reader.answers().itself);
    CHECK(!reader.answers().pixel_mouse.has_value());
}

TEST(answers_are_not_events_and_the_keys_around_them_are_kept) {
    EventReader reader;
    reader.feed("a" CAN "b" CELL_8_16 ITSELF "c", start);
    CHECK_EQ(all(reader), (Events{ch(U'a'), ch(U'b'), ch(U'c')}));
    CHECK(reader.answers().pixel_mouse == std::optional<bool>(true));
    CHECK(reader.answers().itself);
    CHECK(reader.cell_size() == (CellSize{8, 16}));
}

TEST(digest_reads_the_answers_and_keeps_the_keys_for_later) {
    EventReader reader;
    reader.feed("a" CAN "b", start);
    reader.digest(start);
    CHECK(reader.answers().pixel_mouse.has_value());

    reader.feed("c", start);
    CHECK_EQ(all(reader), (Events{ch(U'a'), ch(U'b'), ch(U'c')}));
}

TEST(an_answer_split_over_two_reads_is_put_together) {
    EventReader reader;
    reader.feed(ESC "[?1016;", start);
    reader.digest(start);
    CHECK(!reader.answers().pixel_mouse.has_value());
    reader.feed("2$y", start);
    reader.digest(start);
    CHECK(reader.answers().pixel_mouse == std::optional<bool>(true));
}

TEST(old_answers_can_be_forgotten) {
    EventReader reader;
    reader.feed(CAN ITSELF, start);
    reader.digest(start);
    reader.forget_answers();
    CHECK(!reader.answers().pixel_mouse.has_value());
    CHECK(!reader.answers().itself);
}

// ---- the terminal's name --------------------------------------------------------------------

namespace {

// Whether a terminal that gives this name counts as one that reports pixels.
bool known_by_name(const std::string& name) {
    EventReader reader;
    reader.feed(ESC "P>|" + name + ESC "\\", start);
    reader.digest(start);
    return reader.answers().known_by_name;
}

}  // namespace

TEST(a_terminal_known_to_report_pixels_is_recognised_by_its_name) {
    EventReader reader;
    CHECK(!reader.answers().known_by_name);
    CHECK(!reader.answers().can_report_pixels());
    reader.feed(WEZTERM, start);
    reader.digest(start);
    CHECK(reader.answers().known_by_name);
    CHECK(reader.answers().can_report_pixels());
    // The name says nothing about the other question.
    CHECK(!reader.answers().pixel_mouse.has_value());
}

TEST(the_name_counts_even_when_the_other_answer_is_no) {
    EventReader reader;
    reader.feed(CANNOT WEZTERM, start);
    reader.digest(start);
    CHECK(reader.answers().pixel_mouse == std::optional<bool>(false));
    CHECK(reader.answers().can_report_pixels());
}

TEST(a_yes_needs_no_name) {
    EventReader reader;
    reader.feed(CAN XTERM, start);
    reader.digest(start);
    CHECK(!reader.answers().known_by_name);
    CHECK(reader.answers().can_report_pixels());
}

TEST(only_a_wezterm_new_enough_is_known_by_name) {
    CHECK(known_by_name("WezTerm 20240203-110809-5046fc22"));
    CHECK(known_by_name("WezTerm 20220319-142410-0fcdea07"));  // the first one that reports pixels
    CHECK(known_by_name("WezTerm 20991231"));
    CHECK(!known_by_name("WezTerm 20220318-000000-00000000"));
    CHECK(!known_by_name("WezTerm 20210203-095643-70a364eb"));
    CHECK(!known_by_name("WezTerm"));
    CHECK(!known_by_name("WezTerm "));
    CHECK(!known_by_name("WezTerm 2024"));
    CHECK(!known_by_name("WezTerm nightly"));
    CHECK(!known_by_name("WezTerm 2024x203-110809"));
    CHECK(!known_by_name("WezTermX 20240203-110809-5046fc22"));
    CHECK(!known_by_name("wezterm 20240203-110809-5046fc22"));
    CHECK(!known_by_name(" WezTerm 20240203-110809-5046fc22"));
}

TEST(other_terminals_are_not_known_by_name) {
    for (const char* name : {"XTerm(390)", "tmux 3.4", "kitty(0.35.2)", "foot(1.16.2)", "", "20240203"}) {
        CHECK(!known_by_name(name));
    }
}

TEST(a_name_is_not_an_event_and_the_keys_around_it_are_kept) {
    EventReader reader;
    reader.feed("a" WEZTERM "b" XTERM "c", start);
    CHECK_EQ(all(reader), (Events{ch(U'a'), ch(U'b'), ch(U'c')}));
}

TEST(a_name_split_over_several_reads_is_put_together) {
    const std::string name = WEZTERM;
    for (std::size_t cut = 3; cut < name.size(); ++cut) {
        EventReader reader;
        reader.feed(name.substr(0, cut), start);
        reader.digest(start);
        CHECK(!reader.answers().known_by_name);
        reader.feed(name.substr(cut) + "x", start);
        CHECK_EQ(all(reader), (Events{ch(U'x')}));
        CHECK(reader.answers().known_by_name);
    }
}

TEST(escape_and_then_a_capital_p_is_still_alt_p) {
    Event alt_p = ch(U'P');
    alt_p.alt = true;

    EventReader reader;
    reader.feed(ESC "P", start);
    CHECK_EQ(all(reader), (Events{alt_p}));

    reader.feed(ESC "Px", start);
    CHECK_EQ(all(reader), (Events{alt_p, ch(U'x')}));
}

TEST(a_name_that_never_ends_is_dropped) {
    EventReader reader;
    reader.feed(ESC "P>|" + std::string(200, 'n'), start);
    CHECK_EQ(all(reader), Events{});
    CHECK(!reader.answers().known_by_name);

    reader.feed("x", start);
    CHECK_EQ(all(reader), (Events{ch(U'x')}));
}

TEST(forgetting_the_answers_forgets_the_name) {
    EventReader reader;
    reader.feed(WEZTERM, start);
    reader.digest(start);
    reader.forget_answers();
    CHECK(!reader.answers().known_by_name);
    CHECK(!reader.answers().can_report_pixels());
}

// ---- positions in pixels ----------------------------------------------------------------------

TEST(a_position_in_pixels_becomes_a_cell_and_a_place_inside_it) {
    // Pixel 19 across is the third pixel of cell 2; pixel 29 down the thirteenth of cell 1.
    const Event event = pixel_event(ESC "[<0;19;29M");
    CHECK(event.mouse == Mouse::press);
    CHECK(event.button == Button::left);
    CHECK_EQ(event.x, 2);
    CHECK_EQ(event.y, 1);
    CHECK(near(event.sub_x, 2.5f / 8.0f));
    CHECK(near(event.sub_y, 12.5f / 16.0f));
}

TEST(the_first_and_the_last_pixel_of_a_cell) {
    const Event first = pixel_event(ESC "[<0;1;1M");
    CHECK_EQ(first.x, 0);
    CHECK_EQ(first.y, 0);
    CHECK(near(first.sub_x, 0.5f / 8.0f));
    CHECK(near(first.sub_y, 0.5f / 16.0f));

    const Event last = pixel_event(ESC "[<0;8;16M");
    CHECK_EQ(last.x, 0);
    CHECK_EQ(last.y, 0);
    CHECK(near(last.sub_x, 7.5f / 8.0f));
    CHECK(near(last.sub_y, 15.5f / 16.0f));

    const Event next = pixel_event(ESC "[<0;9;17M");
    CHECK_EQ(next.x, 1);
    CHECK_EQ(next.y, 1);
}

TEST(the_place_inside_a_cell_is_never_on_its_edge) {
    for (int pixel = 1; pixel <= 64; ++pixel) {
        const Event event = pixel_event(ESC "[<0;" + std::to_string(pixel) + ";" + std::to_string(pixel) + "M");
        CHECK(event.sub_x > 0.0f && event.sub_x < 1.0f);
        CHECK(event.sub_y > 0.0f && event.sub_y < 1.0f);
    }
}

TEST(a_terminal_that_counts_pixels_from_zero_is_understood_too) {
    const Event event = pixel_event(ESC "[<0;0;0M");
    CHECK(event.mouse == Mouse::press);
    CHECK_EQ(event.x, 0);
    CHECK_EQ(event.y, 0);
}

TEST(moving_the_wheel_and_held_keys_work_the_same_in_pixels) {
    CHECK(pixel_event(ESC "[<35;19;29M") == inside(mouse(Mouse::move, 2, 1), 2.5f / 8.0f, 12.5f / 16.0f));
    CHECK(pixel_event(ESC "[<65;19;29M") == inside(mouse(Mouse::scroll_down, 2, 1), 2.5f / 8.0f, 12.5f / 16.0f));
    CHECK(pixel_event(ESC "[<0;19;29m") ==
          inside(mouse(Mouse::release, 2, 1, Button::left), 2.5f / 8.0f, 12.5f / 16.0f));
    CHECK(pixel_event(ESC "[<16;19;29M").ctrl);
}

TEST(without_pixel_reports_the_same_bytes_are_cells_and_the_place_is_the_middle) {
    EventReader reader;
    reader.cell_size({8, 16});  // known, but the terminal was not asked for pixels
    reader.feed(ESC "[<0;19;29M", start);
    CHECK_EQ(all(reader), (Events{mouse(Mouse::press, 18, 28, Button::left)}));
    CHECK_EQ(mouse(Mouse::press, 18, 28).sub_x, 0.5f);
    CHECK_EQ(mouse(Mouse::press, 18, 28).sub_y, 0.5f);
}

TEST(pixel_reports_are_read_as_cells_while_the_size_of_a_cell_is_unknown) {
    EventReader reader;
    reader.pixel_positions(true);
    reader.feed(ESC "[<0;19;29M", start);
    CHECK_EQ(all(reader), (Events{mouse(Mouse::press, 18, 28, Button::left)}));
}

TEST(a_new_cell_size_changes_the_positions_after_it) {
    EventReader reader = pixel_reader();
    reader.feed(ESC "[<0;19;29M" ESC "[6;32;16t" ESC "[<0;19;29M", start);
    const Events events = all(reader);
    CHECK_EQ(events.size(), std::size_t{2});
    CHECK_EQ(events[0].x, 2);
    CHECK_EQ(events[0].y, 1);
    CHECK_EQ(events[1].x, 1);  // the cells are twice as large now
    CHECK_EQ(events[1].y, 0);
    CHECK(near(events[1].sub_x, 2.5f / 16.0f));
    CHECK(near(events[1].sub_y, 28.5f / 32.0f));
}

// ---- which pixel of a pixel grid --------------------------------------------------------------

TEST(without_a_precise_place_the_pixel_is_the_one_in_the_middle_of_the_cell) {
    clige::Buffer screen(40, 10);  // stands in for a screen: the arithmetic is the same
    const Event click = mouse(Mouse::press, 3, 2, Button::left);
    CHECK_EQ(screen.pixels(PixelMode::half).where(click), std::optional<Point>(Point{3, 5}));
    CHECK_EQ(screen.pixels(PixelMode::braille).where(click), std::optional<Point>(Point{7, 10}));
}

TEST(half_pixels_the_upper_and_the_lower_one) {
    clige::Buffer screen(40, 10);
    const auto px = screen.pixels(PixelMode::half);
    const Event click = mouse(Mouse::press, 3, 2, Button::left);
    CHECK_EQ(px.where(inside(click, 0.1f, 0.1f)), std::optional<Point>(Point{3, 4}));
    CHECK_EQ(px.where(inside(click, 0.9f, 0.49f)), std::optional<Point>(Point{3, 4}));
    CHECK_EQ(px.where(inside(click, 0.1f, 0.51f)), std::optional<Point>(Point{3, 5}));
    CHECK_EQ(px.where(inside(click, 0.9f, 0.99f)), std::optional<Point>(Point{3, 5}));
}

TEST(braille_pixels_all_eight_of_a_cell) {
    clige::Buffer screen(40, 10);
    const auto px = screen.pixels(PixelMode::braille);
    const Event click = mouse(Mouse::press, 3, 2, Button::left);
    for (int column = 0; column < 2; ++column) {
        for (int row = 0; row < 4; ++row) {
            // The middle of that dot.
            const Event at = inside(click, (static_cast<float>(column) + 0.5f) / 2.0f,
                                    (static_cast<float>(row) + 0.5f) / 4.0f);
            CHECK_EQ(px.where(at), std::optional<Point>(Point{6 + column, 8 + row}));
        }
    }
}

TEST(a_pixel_on_a_pane_is_counted_from_the_corner_of_the_pane) {
    clige::Buffer screen(40, 10);
    auto pane = screen.pane(10, 2, 20, 5);
    const auto px = pane.pixels(PixelMode::half);
    CHECK_EQ(px.where(inside(mouse(Mouse::press, 10, 2), 0.5f, 0.1f)), std::optional<Point>(Point{0, 0}));
    CHECK_EQ(px.where(inside(mouse(Mouse::press, 29, 6), 0.5f, 0.9f)), std::optional<Point>(Point{19, 9}));
    CHECK(!px.where(mouse(Mouse::press, 9, 3)).has_value());
    CHECK(!px.where(mouse(Mouse::press, 30, 3)).has_value());
    CHECK(!px.where(mouse(Mouse::press, 12, 1)).has_value());
    CHECK(!px.where(mouse(Mouse::press, 12, 7)).has_value());
}

TEST(the_pixel_found_is_always_one_of_the_grid) {
    clige::Buffer screen(4, 3);
    for (const PixelMode mode : {PixelMode::half, PixelMode::braille}) {
        const auto px = screen.pixels(mode);
        for (const float place : {-5.0f, 0.0f, 0.999f, 1.0f, 7.0f, std::nanf("")}) {
            const auto at = px.where(inside(mouse(Mouse::press, 3, 2), place, place));
            CHECK(at.has_value());
            if (!at) continue;
            CHECK(at->x >= 0 && at->x < px.width());
            CHECK(at->y >= 0 && at->y < px.height());
        }
    }
}

TEST(a_key_press_is_on_no_pixel) {
    clige::Buffer screen(40, 10);
    CHECK(!screen.pixels().where(ch(U'a')).has_value());
    CHECK(!screen.pixels().where(Event{}).has_value());
}

// ---- a real terminal ----------------------------------------------------------------------------

TEST(mouse_precise_succeeds_in_a_terminal_that_can_do_it) {
    const Result result = run_in_terminal(40, 10, ask_and_tell, terminal_answering(CAN CELL_8_16 ITSELF));
    CHECK_EQ(result.exit_code, 0);
    CHECK(contains(result.output, "<yes>"));
    // It asked, then turned the mouse on, then asked for pixels.
    CHECK_EQ(between(result.output, "<A>", "<yes>"), mouse_questions + mouse_on_sequence + pixel_mouse_on_sequence);
}

TEST(mouse_precise_fails_in_a_terminal_that_does_not_know_pixel_reports) {
    const Result result = run_in_terminal(40, 10, ask_and_tell, terminal_answering(CANNOT CELL_8_16 ITSELF));
    CHECK_EQ(result.exit_code, 0);
    // It only asked: nothing was turned on.
    CHECK_EQ(between(result.output, "<A>", "<no>"), mouse_questions);
}

TEST(mouse_precise_fails_in_a_terminal_that_only_says_what_it_is) {
    const Result result = run_in_terminal(40, 10, ask_and_tell, terminal_answering(ITSELF));
    CHECK_EQ(between(result.output, "<A>", "<no>"), mouse_questions);
}

TEST(mouse_precise_fails_in_a_terminal_that_answers_nothing) {
    const Result result = run_in_terminal(40, 10, ask_and_tell);
    CHECK_EQ(result.exit_code, 0);
    CHECK_EQ(between(result.output, "<A>", "<no>"), mouse_questions);
}

TEST(mouse_precise_fails_when_nobody_knows_the_size_of_a_cell) {
    const Result result = run_in_terminal(40, 10, ask_and_tell, terminal_answering(CAN ITSELF));
    CHECK_EQ(between(result.output, "<A>", "<no>"), mouse_questions);
}

TEST(mouse_precise_succeeds_when_the_name_is_that_of_a_terminal_that_can) {
    const Result result = run_in_terminal(40, 10, ask_and_tell, terminal_answering(CANNOT WEZTERM CELL_8_16 ITSELF));
    CHECK_EQ(result.exit_code, 0);
    CHECK_EQ(between(result.output, "<A>", "<yes>"), mouse_questions + mouse_on_sequence + pixel_mouse_on_sequence);
}

TEST(mouse_precise_succeeds_when_the_terminal_speaks_after_its_go_between) {
    const Result result = run_in_terminal(40, 10, ask_then_collect(1),
                                          terminal_behind_a_go_between(WEZTERM CELL_8_16, ESC "[<0;19;29M"));
    CHECK_EQ(result.exit_code, 0);
    CHECK(contains(result.output, pixel_mouse_on_sequence));
    CHECK(contains(result.output, "<precise>"));
    CHECK_EQ(between(result.output, "<events ", ">"), "[press-left@2,1+0.31,0.78]");
}

TEST(mouse_precise_fails_behind_a_go_between_when_the_name_is_not_a_known_one) {
    const Result result = run_in_terminal(40, 10, ask_and_tell, terminal_behind_a_go_between(XTERM CELL_8_16));
    CHECK_EQ(result.exit_code, 0);
    CHECK_EQ(between(result.output, "<A>", "<no>"), mouse_questions);
}

TEST(mouse_precise_fails_when_the_name_is_known_but_not_the_size_of_a_cell) {
    const Result result = run_in_terminal(40, 10, ask_and_tell, terminal_behind_a_go_between(WEZTERM));
    CHECK_EQ(result.exit_code, 0);
    CHECK_EQ(between(result.output, "<A>", "<no>"), mouse_questions);
}

TEST(a_known_name_takes_the_size_of_a_cell_from_the_system_when_the_terminal_does_not_tell) {
    const Result result = run_in_terminal(
        40, 10, ask_then_collect(1),
        terminal_answering(CANNOT WEZTERM ITSELF, ESC "[<0;19;29M",
                           [](int terminal) { set_size(terminal, 40, 10, 320, 160); }));
    CHECK(contains(result.output, "<precise>"));
    CHECK_EQ(between(result.output, "<events ", ">"), "[press-left@2,1+0.31,0.78]");
}

TEST(answers_that_come_too_late_are_not_keys) {
    // The terminal speaks for itself only after mouse_precise() stopped listening.
    const Result result = run_in_terminal(
        40, 10, ask_then_collect(1),
        terminal_behind_a_go_between(WEZTERM CELL_8_16, "x", std::chrono::milliseconds(400)));
    CHECK_EQ(result.exit_code, 0);
    CHECK(contains(result.output, "<not precise>"));
    CHECK(!contains(result.output, pixel_mouse_on_sequence));
    CHECK_EQ(between(result.output, "<events ", ">"), "['x']");
}

TEST(mouse_precise_fails_when_the_keyboard_is_not_a_terminal) {
    const Result result = run_in_terminal(40, 10, ask_and_tell, terminal_answering(CAN CELL_8_16 ITSELF),
                                          [] { ::dup2(::open("/dev/null", O_RDONLY), STDIN_FILENO); });
    CHECK_EQ(result.exit_code, 0);
    CHECK_EQ(between(result.output, "<A>", "<no>"), "");  // it did not even ask
}

TEST(precise_events_say_where_inside_the_cell) {
    const Result result = run_in_terminal(40, 10, ask_then_collect(1),
                                          terminal_answering(CAN CELL_8_16 ITSELF, ESC "[<0;19;29M"));
    CHECK(contains(result.output, "<precise>"));
    CHECK_EQ(between(result.output, "<events ", ">"), "[press-left@2,1+0.31,0.78]");
}

TEST(the_size_of_a_cell_is_taken_from_the_system_when_the_terminal_does_not_tell) {
    const Result result = run_in_terminal(
        40, 10, ask_then_collect(1),
        terminal_answering(CAN ITSELF, ESC "[<0;19;29M", [](int terminal) { set_size(terminal, 40, 10, 320, 160); }));
    CHECK(contains(result.output, "<precise>"));
    CHECK_EQ(between(result.output, "<events ", ">"), "[press-left@2,1+0.31,0.78]");
}

TEST(a_click_lands_on_the_pixel_under_the_pointer) {
    const Result result = run_in_terminal(
        40, 10,
        [] {
            std::string hit;
            {
                Screen screen;
                if (!screen.mouse_precise()) return 1;
                while (screen.open() && hit.empty()) {
                    while (const auto event = screen.poll()) {
                        const auto half = screen.pixels(PixelMode::half).where(*event);
                        const auto braille = screen.pixels(PixelMode::braille).where(*event);
                        if (half && braille) hit = "half " + test::show(*half) + " braille " + test::show(*braille);
                    }
                    screen.text(0, 0, "ready");
                    screen.present();
                }
            }
            mark("<hit " + hit + ">");
            return 0;
        },
        // The upper half of cell (2, 1), in its left part: pixel 19 across, 20 down.
        terminal_answering(CAN CELL_8_16 ITSELF, ESC "[<0;19;20M"));
    CHECK_EQ(result.exit_code, 0);
    CHECK_EQ(between(result.output, "<hit ", ">"), "half (2, 2) braille (4, 4)");
}

TEST(keys_pressed_while_the_terminal_is_being_asked_are_not_lost) {
    const Result result = run_in_terminal(40, 10, ask_then_collect(2),
                                          terminal_answering("a" CAN CELL_8_16 "b" ITSELF));
    CHECK(contains(result.output, "<precise>"));
    CHECK_EQ(between(result.output, "<events ", ">"), "['a' 'b']");
}

TEST(mouse_precise_from_whole_cells_only_adds_the_pixels) {
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            screen.mouse(true);
            mark("<A>");
            const bool precise = screen.mouse_precise();
            mark(precise ? "<yes>" : "<no>");
            return 0;
        },
        terminal_answering(CAN CELL_8_16 ITSELF));
    CHECK_EQ(between(result.output, "<A>", "<yes>"), mouse_questions + pixel_mouse_on_sequence);
}

TEST(a_failed_mouse_precise_leaves_whole_cell_events_working) {
    const Result result = run_in_terminal(40, 10, ask_then_collect(1, true),
                                          terminal_answering(CANNOT ITSELF, ESC "[<0;10;5M"));
    CHECK(contains(result.output, "<not precise>"));
    CHECK_EQ(between(result.output, "<events ", ">"), "[press-left@9,4]");
    CHECK(!contains(result.output, pixel_mouse_on_sequence));
}

TEST(asking_again_when_already_precise_does_not_ask_the_terminal_again) {
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            const bool first = screen.mouse_precise();
            mark("<A>");
            const bool second = screen.mouse_precise();
            mark("<B>");
            return first && second ? 0 : 1;
        },
        terminal_answering(CAN CELL_8_16 ITSELF));
    CHECK_EQ(result.exit_code, 0);
    CHECK_EQ(between(result.output, "<A>", "<B>"), "");
    CHECK_EQ(count(result.output, mouse_questions), std::size_t{1});
}

TEST(asking_again_after_a_no_waits_for_a_new_answer) {
    std::size_t answered = 0;
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            const bool first = screen.mouse_precise();
            mark(first ? "<first yes>" : "<first no>");
            const bool second = screen.mouse_precise();
            mark(second ? "<second yes>" : "<second no>");
            return 0;
        },
        [&](const std::string& output, int terminal) {
            const std::size_t asked = count(output, mouse_questions);
            if (asked == 1 && answered == 0) type(terminal, CANNOT ITSELF);
            // As when the program was moved to a terminal that can do more.
            if (asked == 2 && answered == 1) type(terminal, CAN CELL_8_16 ITSELF);
            answered = asked;
        });
    CHECK(contains(result.output, "<first no>"));
    CHECK(contains(result.output, "<second yes>"));
}

TEST(mouse_true_goes_back_to_whole_cells_and_mouse_false_turns_it_all_off) {
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            if (!screen.mouse_precise()) return 1;
            mark("<A>");
            screen.mouse(true);
            mark("<B>");
            screen.mouse(false);
            mark("<C>");
            return 0;
        },
        terminal_answering(CAN CELL_8_16 ITSELF));
    CHECK_EQ(result.exit_code, 0);
    CHECK_EQ(between(result.output, "<A>", "<B>"), pixel_mouse_off_sequence);
    CHECK_EQ(between(result.output, "<B>", "<C>"), mouse_off_sequence);
}

TEST(after_going_back_to_whole_cells_positions_are_cells_again) {
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Events seen;
            {
                Screen screen;
                if (!screen.mouse_precise()) return 1;
                screen.mouse(true);
                while (screen.open() && seen.empty()) {
                    while (const auto event = screen.poll()) seen.push_back(*event);
                    screen.text(0, 0, "ready");
                    screen.present();
                }
            }
            mark("<events " + test::show(seen) + ">");
            return 0;
        },
        terminal_answering(CAN CELL_8_16 ITSELF, ESC "[<0;19;9M"));
    CHECK_EQ(result.exit_code, 0);
    CHECK_EQ(between(result.output, "<events ", ">"), "[press-left@18,8]");
}

TEST(pixel_reports_stop_when_the_screen_is_gone) {
    const Result result = run_in_terminal(
        40, 10,
        [] {
            {
                Screen screen;
                if (!screen.mouse_precise()) return 1;
                mark("<A>");
            }
            mark("<B>");
            return 0;
        },
        terminal_answering(CAN CELL_8_16 ITSELF));
    CHECK_EQ(result.exit_code, 0);
    CHECK(contains(between(result.output, "<A>", "<B>"), "\x1b[?1016l"));
    CHECK_EQ(between(result.output, "<A>", "<B>"), leave_sequence);
}

TEST(the_size_of_a_cell_is_asked_again_when_the_terminal_changes_size) {
    bool resized = false;
    bool answered = false;
    const Watcher answers = terminal_answering(CAN CELL_8_16 ITSELF);
    const Result result = run_in_terminal(40, 10, ask_then_collect(1), [&](const std::string& output, int terminal) {
        answers(output, terminal);
        if (!resized && contains(output, "ready")) {
            resized = true;
            set_size(terminal, 50, 12);  // as when the user picks a larger font
        }
        // The first question about the cell size was part of mouse_precise().
        if (!answered && count(output, cell_size_question) == 2) {
            answered = true;
            type(terminal, ESC "[6;32;16t" ESC "[<0;19;29M");
        }
    });
    CHECK(resized);
    CHECK(answered);
    // With cells of 16 x 32 the same pixel is in another cell.
    CHECK_EQ(between(result.output, "<events ", ">"), "[press-left@1,0+0.16,0.89]");
}
