// Keyboard input, tested for real: each test runs a small program inside its
// own pseudo-terminal, types into that terminal, and asks the program which
// keys it saw. (Which bytes mean which key is tested in test_keys.cpp.)

#include <chrono>
#include <cstring>
#include <vector>

#include <fcntl.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "terminal.hpp"
#include "test.hpp"

using clige::Event;
using clige::Screen;

using test::between;
using test::contains;
using test::count;
using test::leave_sequence;
using test::mark;
using test::Program;
using test::Result;
using test::run_in_terminal;
using test::type;

namespace {

// A program with a normal frame loop. It runs until it has seen `wanted`
// keys (or is asked to quit), then tells the test which keys those were.
Program collect_keys(std::size_t wanted) {
    return [wanted] {
        std::vector<Event> events;
        {
            Screen screen;
            while (screen.open() && events.size() < wanted) {
                while (const auto event = screen.poll()) events.push_back(*event);
                screen.text(0, 0, "ready");
                screen.present();
            }
        }
        mark("<keys " + test::show(events) + ">");
        return 0;
    };
}

// Type `typed` into the terminal of such a program once it is running, and
// return the keys it saw, written the way test::show writes them.
// `setup` runs in the program before anything else, to prepare its terminal.
std::string keys_seen(std::string_view typed, std::size_t wanted, const std::function<void()>& setup = {}) {
    bool done = false;
    const auto type_when_ready = [&](const std::string& output, int terminal) {
        if (!done && contains(output, "ready")) {
            done = true;
            type(terminal, typed);
        }
    };
    const Result result = run_in_terminal(40, 10, collect_keys(wanted), type_when_ready, setup);
    if (result.exit_code != 0) return "<the program did not end normally>";
    return between(result.output, "<keys ", ">");
}

int waiting_bytes() {
    int waiting = 0;
    ::ioctl(STDIN_FILENO, FIONREAD, &waiting);
    return waiting;
}

}  // namespace

// ---- keys reach the program -----------------------------------------------------------------

TEST(a_typed_letter_arrives_without_pressing_enter) {
    CHECK_EQ(keys_seen("a", 1), "['a']");
}

TEST(keys_arrive_in_the_order_they_were_typed) {
    CHECK_EQ(keys_seen("hi!", 3), "['h' 'i' '!']");
}

TEST(arrow_keys_arrive) {
    CHECK_EQ(keys_seen("\x1b[A\x1b[B\x1b[C\x1b[D", 4), "[up down right left]");
}

TEST(enter_tab_and_backspace_arrive) {
    CHECK_EQ(keys_seen("\r\t\x7f", 3), "[enter tab backspace]");
}

TEST(the_escape_key_arrives) {
    CHECK_EQ(keys_seen("\x1b", 1), "[escape]");
}

TEST(characters_outside_ascii_arrive) {
    CHECK_EQ(keys_seen("é", 1), "[U+00E9]");
}

TEST(many_keys_typed_at_once_all_arrive) {
    const std::string seen = keys_seen(std::string(700, 'x'), 700);
    CHECK_EQ(count(seen, "'x'"), std::size_t{700});
}

// ---- keys the terminal would otherwise keep for itself --------------------------------------

TEST(ctrl_s_and_ctrl_q_are_keys_and_do_not_pause_the_output) {
    CHECK_EQ(keys_seen("\x13\x11", 2), "[ctrl+'s' ctrl+'q']");
}

TEST(ctrl_z_is_a_key_and_does_not_stop_the_program) {
    CHECK_EQ(keys_seen("\x1a", 1), "[ctrl+'z']");
}

TEST(ctrl_v_is_a_key_and_does_not_change_the_next_one) {
    CHECK_EQ(keys_seen("\x16" "a", 2), "[ctrl+'v' 'a']");
}

TEST(keyboard_settings_left_by_another_program_do_not_lose_keys) {
    // A terminal told to drop Enter and to cut characters down to 7 bits.
    const auto odd_settings = [] {
        struct termios settings {};
        ::tcgetattr(STDIN_FILENO, &settings);
        settings.c_iflag |= static_cast<tcflag_t>(IGNCR | ISTRIP);
        ::tcsetattr(STDIN_FILENO, TCSANOW, &settings);
    };
    CHECK_EQ(keys_seen("é\r", 2, odd_settings), "[U+00E9 enter]");
}

TEST(ctrl_c_is_not_a_key_it_ends_the_loop) {
    // The program wants one key, but Ctrl+C makes open() false first.
    CHECK_EQ(keys_seen("\x03", 1), "[]");
}

// ---- poll itself ----------------------------------------------------------------------------

TEST(poll_gives_nothing_and_does_not_wait_when_no_key_was_pressed) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        const auto begin = std::chrono::steady_clock::now();
        for (int i = 0; i < 1000; ++i) {
            if (screen.poll().has_value()) return 1;
        }
        const auto took = std::chrono::steady_clock::now() - begin;
        return took < std::chrono::milliseconds(500) ? 0 : 2;
    });
    CHECK_EQ(result.exit_code, 0);
}

TEST(poll_gives_nothing_when_the_keyboard_is_not_a_terminal) {
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            for (int i = 0; i < 10; ++i) {
                if (screen.poll().has_value()) return 1;
                screen.present();
            }
            return 0;
        },
        {}, [] { ::dup2(::open("/dev/null", O_RDONLY), STDIN_FILENO); });
    CHECK_EQ(result.exit_code, 0);
    CHECK(result.output.ends_with(leave_sequence));
}

// ---- giving the keyboard back ---------------------------------------------------------------

TEST(the_keyboard_settings_come_back_when_the_screen_is_gone) {
    const Result result = run_in_terminal(40, 10, [] {
        struct termios before {};
        struct termios during {};
        struct termios after {};
        ::tcgetattr(STDIN_FILENO, &before);
        {
            Screen screen;
            ::tcgetattr(STDIN_FILENO, &during);
        }
        ::tcgetattr(STDIN_FILENO, &after);

        if ((before.c_lflag & ICANON) == 0) return 1;  // a fresh terminal hands over whole lines
        if ((during.c_lflag & ICANON) != 0) return 2;  // the screen wants every key at once
        if ((during.c_lflag & ISIG) == 0) return 3;    // Ctrl+C must keep working
        if (after.c_lflag != before.c_lflag) return 4;
        if (after.c_iflag != before.c_iflag) return 5;
        if (std::memcmp(after.c_cc, before.c_cc, sizeof(before.c_cc)) != 0) return 6;
        return 0;
    });
    CHECK_EQ(result.exit_code, 0);
}

TEST(keys_nobody_read_do_not_end_up_in_the_shell) {
    bool typed = false;
    const Result result = run_in_terminal(
        40, 10,
        [] {
            {
                Screen screen;
                mark("<up>");
                // Wait for the keys to be typed, and leave them unread.
                for (int i = 0; i < 500 && waiting_bytes() < 2; ++i) ::usleep(10 * 1000);
                if (waiting_bytes() < 2) return 1;
            }
            return waiting_bytes() == 0 ? 0 : 2;
        },
        [&](const std::string& output, int terminal) {
            if (!typed && contains(output, "<up>")) {
                typed = true;
                type(terminal, "zz");
            }
        });
    CHECK(typed);
    CHECK_EQ(result.exit_code, 0);
}
