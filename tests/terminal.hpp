// Running a small program inside its own pseudo-terminal, so the tests can
// see the bytes that "terminal" receives and type keys into it.
//
// Used by the tests of everything that needs a real terminal: Screen and input.

#pragma once

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <string_view>

#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

namespace test {

inline const std::string enter_sequence = "\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[2J\x1b[H";
inline const std::string mouse_on_sequence = "\x1b[?1000h\x1b[?1002h\x1b[?1003h\x1b[?1006h";
inline const std::string mouse_off_sequence = "\x1b[?1016l\x1b[?1006l\x1b[?1003l\x1b[?1002l\x1b[?1000l";
// What mouse_precise() asks: can you report the mouse in pixels, what is your
// name, how large is a cell, and what kind of terminal are you?
inline const std::string mouse_questions = "\x1b[?1016$p\x1b[>q\x1b[16t\x1b[c";
inline const std::string cell_size_question = "\x1b[16t";
inline const std::string pixel_mouse_on_sequence = "\x1b[?1016h";
inline const std::string pixel_mouse_off_sequence = "\x1b[?1016l\x1b[?1006h";
inline const std::string leave_sequence = mouse_off_sequence + "\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l";
inline const std::string frame_begin = "\x1b[?2026h";
inline const std::string frame_end = "\x1b[?2026l";

struct Result {
    std::string output;  // everything the terminal received
    int exit_code = -1;  // how the program ended, or -1 if a signal ended it
    int signal = 0;      // the signal that ended it, or 0
};

using Program = std::function<int()>;
// Called in the test each time new output arrives; may talk to the terminal.
using Watcher = std::function<void(const std::string& output, int terminal)>;

// The size in cells and, for a terminal that tells the system, in its own pixels.
inline void set_size(int terminal, int columns, int rows, int pixels_wide = 0, int pixels_high = 0) {
    struct winsize size {};
    size.ws_col = static_cast<unsigned short>(columns);
    size.ws_row = static_cast<unsigned short>(rows);
    size.ws_xpixel = static_cast<unsigned short>(pixels_wide);
    size.ws_ypixel = static_cast<unsigned short>(pixels_high);
    ::ioctl(terminal, TIOCSWINSZ, &size);
}

// Press keys: `keys` are the bytes a real terminal would send for them.
inline void type(int terminal, std::string_view keys) {
    [[maybe_unused]] const ssize_t written = ::write(terminal, keys.data(), keys.size());
}

// Write straight to the terminal, bypassing CLIGE. Used as a bookmark in the output.
inline void mark(std::string_view text) {
    [[maybe_unused]] const ssize_t written = ::write(STDOUT_FILENO, text.data(), text.size());
}

// Run `program` as a separate process whose terminal is a fresh pseudo-terminal
// of the given size.
inline Result run_in_terminal(int columns, int rows, const Program& program, const Watcher& watcher = {},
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

inline bool contains(const std::string& text, std::string_view part) {
    return text.find(part) != std::string::npos;
}

inline std::size_t count(const std::string& text, std::string_view part) {
    std::size_t found = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++found;
    return found;
}

// The output between two bookmarks.
inline std::string between(const std::string& text, std::string_view from, std::string_view to) {
    const std::size_t start = text.find(from);
    if (start == std::string::npos) return "<no " + std::string(from) + ">";
    const std::size_t stop = text.find(to, start + from.size());
    if (stop == std::string::npos) return "<no " + std::string(to) + ">";
    return text.substr(start + from.size(), stop - start - from.size());
}

}  // namespace test
