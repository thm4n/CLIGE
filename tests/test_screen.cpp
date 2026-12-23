// Screen, tested for real: each test runs a small program inside its own
// pseudo-terminal and looks at the bytes that "terminal" receives.

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <format>
#include <functional>

#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include "test.hpp"

using clige::Color;
using clige::Screen;

namespace {

const std::string enter_sequence = "\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[2J\x1b[H";
const std::string leave_sequence = "\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l";
const std::string frame_begin = "\x1b[?2026h";
const std::string frame_end = "\x1b[?2026l";

struct Result {
    std::string output;  // everything the terminal received
    int exit_code = -1;  // how the program ended, or -1 if a signal ended it
    int signal = 0;      // the signal that ended it, or 0
};

using Program = std::function<int()>;
// Called in the test each time new output arrives; may talk to the terminal.
using Watcher = std::function<void(const std::string& output, int terminal)>;

void set_size(int terminal, int columns, int rows) {
    struct winsize size {};
    size.ws_col = static_cast<unsigned short>(columns);
    size.ws_row = static_cast<unsigned short>(rows);
    ::ioctl(terminal, TIOCSWINSZ, &size);
}

void type(int terminal, std::string_view keys) {
    [[maybe_unused]] const ssize_t written = ::write(terminal, keys.data(), keys.size());
}

// Write straight to the terminal, bypassing CLIGE. Used as a bookmark in the output.
void mark(std::string_view text) {
    [[maybe_unused]] const ssize_t written = ::write(STDOUT_FILENO, text.data(), text.size());
}

// Run `program` as a separate process whose terminal is a fresh pseudo-terminal
// of the given size.
Result run_in_terminal(int columns, int rows, const Program& program, const Watcher& watcher = {},
                       const std::function<void()>& setup = {}) {
    Result result;

    const int terminal = ::posix_openpt(O_RDWR | O_NOCTTY);
    if (terminal < 0 || ::grantpt(terminal) != 0 || ::unlockpt(terminal) != 0) {
        result.output = "<could not open a pseudo-terminal>";
        return result;
    }
    set_size(terminal, columns, rows);
    const std::string device = ::ptsname(terminal);

    std::fflush(stdout);
    const pid_t child = ::fork();
    if (child == 0) {
        ::setsid();
        const int device_fd = ::open(device.c_str(), O_RDWR);
        ::ioctl(device_fd, TIOCSCTTY, 0);
        ::dup2(device_fd, STDIN_FILENO);
        ::dup2(device_fd, STDOUT_FILENO);
        ::dup2(device_fd, STDERR_FILENO);
        if (device_fd > STDERR_FILENO) ::close(device_fd);
        ::close(terminal);

        ::setenv("TERM", "xterm-256color", 1);
        ::setenv("COLORTERM", "truecolor", 1);
        ::unsetenv("NO_COLOR");
        ::unsetenv("WT_SESSION");
        if (setup) setup();

        ::alarm(10);  // never let a broken test hang forever
        ::_exit(program());
    }

    const auto give_up = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (std::chrono::steady_clock::now() < give_up) {
        struct pollfd waiting {terminal, POLLIN, 0};
        if (::poll(&waiting, 1, 100) <= 0) continue;

        char chunk[4096];
        const ssize_t count = ::read(terminal, chunk, sizeof(chunk));
        if (count <= 0) break;  // the program is gone and its output is read
        result.output.append(chunk, static_cast<std::size_t>(count));
        if (watcher) watcher(result.output, terminal);
    }

    int status = 0;
    ::waitpid(child, &status, 0);
    ::close(terminal);
    if (WIFEXITED(status)) result.exit_code = WEXITSTATUS(status);
    if (WIFSIGNALED(status)) result.signal = WTERMSIG(status);
    return result;
}

bool contains(const std::string& text, std::string_view part) {
    return text.find(part) != std::string::npos;
}

std::size_t count(const std::string& text, std::string_view part) {
    std::size_t found = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++found;
    return found;
}

// The output between two bookmarks.
std::string between(const std::string& text, std::string_view from, std::string_view to) {
    const std::size_t start = text.find(from);
    if (start == std::string::npos) return "<no " + std::string(from) + ">";
    const std::size_t stop = text.find(to, start + from.size());
    if (stop == std::string::npos) return "<no " + std::string(to) + ">";
    return text.substr(start + from.size(), stop - start - from.size());
}

}  // namespace

// ---- taking and giving back the terminal ----------------------------------------------

TEST(a_screen_needs_a_terminal) {
    std::fflush(stdout);
    const pid_t child = ::fork();
    if (child == 0) {
        ::dup2(::open("/dev/null", O_WRONLY), STDOUT_FILENO);
        try {
            Screen screen;
        } catch (const clige::Error&) {
            ::_exit(0);
        }
        ::_exit(1);
    }
    int status = 0;
    ::waitpid(child, &status, 0);
    CHECK(WIFEXITED(status));
    CHECK_EQ(WEXITSTATUS(status), 0);
}

TEST(a_screen_takes_the_terminal_and_gives_it_back) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.present();
        return 0;
    });
    CHECK_EQ(result.exit_code, 0);
    CHECK(result.output.starts_with(enter_sequence));
    CHECK(result.output.ends_with(leave_sequence));
    CHECK_EQ(count(result.output, leave_sequence), std::size_t{1});
}

TEST(a_screen_has_the_size_of_the_terminal) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        return (screen.width() == 40 && screen.height() == 10) ? 0 : 1;
    });
    CHECK_EQ(result.exit_code, 0);
}

TEST(typed_keys_are_not_echoed_while_a_screen_is_up) {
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

        if ((before.c_lflag & ECHO) == 0) return 1;      // a fresh terminal echoes
        if ((during.c_lflag & ECHO) != 0) return 2;      // the screen turns that off
        if (after.c_lflag != before.c_lflag) return 3;   // and everything comes back
        return 0;
    });
    CHECK_EQ(result.exit_code, 0);
}

TEST(only_one_screen_at_a_time) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        try {
            Screen second;
        } catch (const clige::Error&) {
            return 0;
        }
        return 1;
    });
    CHECK_EQ(result.exit_code, 0);
    CHECK(result.output.ends_with(leave_sequence));
}

TEST(a_new_screen_can_be_made_after_the_old_one_is_gone) {
    const Result result = run_in_terminal(40, 10, [] {
        { Screen first; }
        { Screen second; }
        return 0;
    });
    CHECK_EQ(result.exit_code, 0);
    CHECK_EQ(count(result.output, enter_sequence), std::size_t{2});
    CHECK_EQ(count(result.output, leave_sequence), std::size_t{2});
}

// ---- drawing frames ---------------------------------------------------------------------

TEST(nothing_is_shown_before_present) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.text(0, 0, "Hello");
        mark("<A>");
        screen.present();
        mark("<B>");
        return 0;
    });
    CHECK(!contains(between(result.output, enter_sequence, "<A>"), "Hello"));
    CHECK(contains(between(result.output, "<A>", "<B>"), "Hello"));
}

TEST(the_first_frame_is_drawn_whole) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.text(2, 1, "Hello");
        mark("<A>");
        screen.present();
        mark("<B>");
        return 0;
    });
    CHECK_EQ(between(result.output, "<A>", "<B>"), frame_begin + "\x1b[0m\x1b[2J" + "\x1b[2;3H" + "Hello" + frame_end);
}

TEST(a_frame_that_did_not_change_sends_nothing) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.text(2, 1, "Hello");
        screen.present();
        mark("<A>");
        screen.present();
        screen.clear();
        screen.text(2, 1, "Hello");
        screen.present();
        mark("<B>");
        return 0;
    });
    CHECK_EQ(between(result.output, "<A>", "<B>"), std::string());
}

TEST(only_the_cells_that_changed_are_sent) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.text(0, 0, "Score: 10");
        screen.text(0, 5, "unchanged");
        screen.present();
        mark("<A>");
        screen.clear();
        screen.text(0, 0, "Score: 11");
        screen.text(0, 5, "unchanged");
        screen.present();
        mark("<B>");
        return 0;
    });
    CHECK_EQ(between(result.output, "<A>", "<B>"), frame_begin + "\x1b[1;9H" + "1" + frame_end);
}

TEST(a_screen_draws_everything_a_canvas_can) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.box(0, 0, 10, 3);
        screen.pixels().point(20, 0, Color::red);
        auto [left, right] = screen.split_x(30);
        right.text(0, 9, "side");
        clige::Buffer stamp(2, 1);
        stamp.text(0, 0, "st");
        screen.draw(12, 5, stamp);
        screen.present();
        return 0;
    });
    CHECK(contains(result.output, "┌────────┐"));
    CHECK(contains(result.output, "▀"));
    CHECK(contains(result.output, "\x1b[10;31Hside"));
    CHECK(contains(result.output, "\x1b[6;13Hst"));
}

// ---- colors -----------------------------------------------------------------------------

TEST(colors_are_sent_in_24_bits_when_the_terminal_can) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.text(0, 0, "x", {.fg = Color::rgb(1, 2, 3), .bg = Color::rgb(4, 5, 6)});
        screen.present();
        return 0;
    });
    CHECK(contains(result.output, "\x1b[0;38;2;1;2;3;48;2;4;5;6mx"));
}

TEST(colors_fall_back_to_256) {
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            screen.text(0, 0, "x", Color::rgb(255, 0, 0));
            screen.present();
            return 0;
        },
        {}, [] { ::unsetenv("COLORTERM"); });
    CHECK(contains(result.output, "\x1b[0;38;5;196mx"));
}

TEST(colors_fall_back_to_16) {
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            screen.text(0, 0, "x", Color::rgb(255, 0, 0));
            screen.present();
            return 0;
        },
        {},
        [] {
            ::unsetenv("COLORTERM");
            ::setenv("TERM", "xterm", 1);
        });
    CHECK(contains(result.output, "\x1b[0;91mx"));
}

TEST(no_color_is_respected) {
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            screen.text(0, 0, "x", {.fg = Color::rgb(255, 0, 0), .bold = true});
            screen.present();
            return 0;
        },
        {}, [] { ::setenv("NO_COLOR", "1", 1); });
    CHECK(contains(result.output, "\x1b[0;1mx"));
    CHECK(!contains(result.output, "38;"));
}

// ---- the frame loop ---------------------------------------------------------------------

TEST(open_is_true_until_close) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        int frames = 0;
        while (screen.open()) {
            screen.present();
            if (++frames == 3) screen.close();
        }
        return (frames == 3 && !screen.open()) ? 0 : 1;
    });
    CHECK_EQ(result.exit_code, 0);
    CHECK(result.output.ends_with(leave_sequence));
}

TEST(ctrl_c_ends_the_loop_and_the_terminal_is_given_back) {
    bool pressed = false;
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            while (screen.open()) {
                screen.text(0, 0, "running");
                screen.present();
            }
            return 0;  // reached only if the loop ended normally
        },
        [&](const std::string& output, int terminal) {
            if (!pressed && contains(output, "running")) {
                pressed = true;
                type(terminal, "\x03");
            }
        });
    CHECK(pressed);
    CHECK_EQ(result.exit_code, 0);
    CHECK_EQ(result.signal, 0);
    CHECK(result.output.ends_with(leave_sequence));
}

TEST(a_second_ctrl_c_stops_a_program_that_ignores_the_first) {
    bool pressed = false;
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            mark("<ready>");
            for (;;) ::pause();  // never looks at screen.open()
            return 0;
        },
        [&](const std::string& output, int terminal) {
            if (!pressed && contains(output, "<ready>")) {
                pressed = true;
                type(terminal, "\x03");
                ::usleep(200 * 1000);
                type(terminal, "\x03");
            }
        });
    CHECK(pressed);
    CHECK_EQ(result.signal, SIGINT);
    CHECK(result.output.ends_with(leave_sequence));
}

TEST(the_screen_follows_the_terminal_size) {
    bool resized = false;
    bool stopped = false;
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            while (screen.open()) {
                screen.clear();
                screen.text(0, 0, std::format("size={}x{}", screen.width(), screen.height()));
                // Proves the new bottom-right corner can be drawn on.
                screen.put(screen.width() - 1, screen.height() - 1, U'@');
                screen.present();
            }
            return 0;
        },
        [&](const std::string& output, int terminal) {
            if (!resized && contains(output, "size=40x10")) {
                resized = true;
                set_size(terminal, 60, 20);
            }
            if (!stopped && contains(output, "size=60x20") && contains(output, "\x1b[20;60H@")) {
                stopped = true;
                type(terminal, "\x03");
            }
        });
    CHECK(resized);
    CHECK(stopped);
    CHECK_EQ(result.exit_code, 0);
    CHECK(contains(result.output, "\x1b[10;40H@"));
    // After the resize the whole screen is drawn again from nothing.
    CHECK(count(result.output, "\x1b[0m\x1b[2J") >= std::size_t{2});
}

// ---- timing -----------------------------------------------------------------------------

TEST(present_holds_the_frame_rate) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.fps(50);  // 20 ms per frame
        if (screen.dt() != 0.0f) return 1;

        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 6; ++i) screen.present();  // the first does not wait: 5 waits
        const auto took = std::chrono::steady_clock::now() - start;

        if (took < std::chrono::milliseconds(95)) return 2;       // too fast: no pacing
        if (took > std::chrono::milliseconds(2000)) return 3;     // absurdly slow
        if (screen.dt() < 0.015f || screen.dt() > 0.5f) return 4; // dt is about one frame
        return 0;
    });
    CHECK_EQ(result.exit_code, 0);
}

TEST(no_frame_rate_limit_means_no_waiting) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.fps(0);
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 200; ++i) screen.present();
        const auto took = std::chrono::steady_clock::now() - start;
        return took < std::chrono::milliseconds(1000) ? 0 : 1;  // 200 frames at 60 fps would take 3.3 s
    });
    CHECK_EQ(result.exit_code, 0);
}

// ---- the terminal comes back even when things go wrong -------------------------------------

TEST(the_terminal_is_given_back_when_an_exception_escapes_the_loop) {
    const Result result = run_in_terminal(40, 10, [] {
        try {
            Screen screen;
            screen.present();
            throw std::runtime_error("boom");
        } catch (const std::runtime_error&) {
            mark("<caught>");
        }
        return 0;
    });
    CHECK_EQ(result.exit_code, 0);
    // Given back before the handler ran.
    CHECK(contains(result.output, leave_sequence + "<caught>"));
}

TEST(the_terminal_is_given_back_when_the_program_calls_exit) {
    const Result result = run_in_terminal(40, 10, [] {
        static Screen* leaked = new Screen;  // never destroyed
        leaked->present();
        std::exit(0);
        return 1;
    });
    CHECK_EQ(result.exit_code, 0);
    CHECK(result.output.ends_with(leave_sequence));
}

TEST(the_terminal_is_given_back_when_the_program_crashes) {
    const Result result = run_in_terminal(40, 10, [] {
        Screen screen;
        screen.present();
        std::abort();
        return 0;
    });
    CHECK_EQ(result.signal, SIGABRT);
    CHECK(result.output.ends_with(leave_sequence));
}

TEST(the_terminal_is_given_back_when_the_program_is_killed) {
    bool killed = false;
    const Result result = run_in_terminal(
        40, 10,
        [] {
            Screen screen;
            ::raise(SIGTERM);  // the first one asks politely: the loop would end
            if (screen.open()) return 1;
            ::raise(SIGTERM);  // the second one is final
            return 2;
        });
    (void)killed;
    CHECK_EQ(result.signal, SIGTERM);
    CHECK(result.output.ends_with(leave_sequence));
}
