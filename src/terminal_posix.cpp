// The terminal on Linux, macOS and other POSIX systems.

#include "terminal.hpp"

#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdlib>

#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <clige/core.hpp>

namespace clige::detail::terminal {

namespace {

// Separate page, hide cursor, no automatic line wrap, erase, cursor home.
constexpr char enter_sequence[] = "\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[2J\x1b[H";
// Plain style, line wrap back on, show cursor, back to the normal page.
constexpr char leave_sequence[] = "\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l";

// "Please stop": the first one ends the frame loop, a second one stops the
// program at once.
constexpr int quit_signals[] = {SIGINT, SIGTERM, SIGHUP};
// The program is dying: put the terminal back first.
constexpr int crash_signals[] = {SIGABRT, SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGQUIT};

constexpr std::size_t quit_count = sizeof(quit_signals) / sizeof(quit_signals[0]);
constexpr std::size_t crash_count = sizeof(crash_signals) / sizeof(crash_signals[0]);

volatile std::sig_atomic_t g_active = 0;
volatile std::sig_atomic_t g_quit = 0;
volatile std::sig_atomic_t g_have_termios = 0;
struct termios g_saved_termios;

bool g_handlers_installed = false;
struct sigaction g_old_quit[quit_count];
struct sigaction g_old_crash[crash_count];

void write_all(const char* data, std::size_t size) noexcept {
    while (size > 0) {
        const ssize_t written = ::write(STDOUT_FILENO, data, size);
        if (written < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN) {
                ::usleep(1000);
                continue;
            }
            return;
        }
        data += written;
        size -= static_cast<std::size_t>(written);
    }
}

// Uses only calls that are allowed inside a signal handler.
void restore(int termios_action) noexcept {
    if (!g_active) return;
    g_active = 0;
    const int saved_errno = errno;
    write_all(leave_sequence, sizeof(leave_sequence) - 1);
    if (g_have_termios) ::tcsetattr(STDIN_FILENO, termios_action, &g_saved_termios);
    errno = saved_errno;
}

void restore_at_exit() noexcept {
    restore(TCSANOW);
}

// Put the terminal back, then let the signal do what it normally does.
void restore_and_die(int signal_number) noexcept {
    restore(TCSANOW);
    ::signal(signal_number, SIG_DFL);
    ::raise(signal_number);
}

void on_quit_signal(int signal_number) {
    if (g_quit) restore_and_die(signal_number);
    g_quit = 1;
}

void on_crash_signal(int signal_number) {
    restore_and_die(signal_number);
}

void install_handlers() noexcept {
    struct sigaction action {};
    sigemptyset(&action.sa_mask);

    action.sa_handler = on_quit_signal;
    for (std::size_t i = 0; i < quit_count; ++i) ::sigaction(quit_signals[i], &action, &g_old_quit[i]);

    action.sa_handler = on_crash_signal;
    for (std::size_t i = 0; i < crash_count; ++i) ::sigaction(crash_signals[i], &action, &g_old_crash[i]);

    g_handlers_installed = true;
}

void remove_handlers() noexcept {
    if (!g_handlers_installed) return;
    for (std::size_t i = 0; i < quit_count; ++i) ::sigaction(quit_signals[i], &g_old_quit[i], nullptr);
    for (std::size_t i = 0; i < crash_count; ++i) ::sigaction(crash_signals[i], &g_old_crash[i], nullptr);
    g_handlers_installed = false;
}

}  // namespace

bool is_terminal() noexcept {
    return ::isatty(STDOUT_FILENO) == 1;
}

void enter() {
    if (g_active) throw Error("clige: only one Screen can exist at a time");
    if (!is_terminal()) throw Error("clige: a Screen needs a terminal, but standard output is not one");

    g_quit = 0;

    // Stop the terminal from printing typed keys over the picture.
    g_have_termios = 0;
    if (::isatty(STDIN_FILENO) == 1 && ::tcgetattr(STDIN_FILENO, &g_saved_termios) == 0) {
        struct termios quiet = g_saved_termios;
        quiet.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        ::tcsetattr(STDIN_FILENO, TCSANOW, &quiet);
        g_have_termios = 1;
    }

    install_handlers();

    static bool exit_hook_registered = false;
    if (!exit_hook_registered) {
        std::atexit(restore_at_exit);
        exit_hook_registered = true;
    }

    g_active = 1;
    write_all(enter_sequence, sizeof(enter_sequence) - 1);
}

void leave() noexcept {
    // TCSAFLUSH also throws away keys typed while the screen was up, so they
    // do not land in the shell afterwards.
    restore(TCSAFLUSH);
    remove_handlers();
}

Size size() noexcept {
    struct winsize window {};
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &window) == 0 && window.ws_col > 0 && window.ws_row > 0) {
        return {window.ws_col, window.ws_row};
    }
    return {80, 24};
}

void write(std::string_view bytes) noexcept {
    write_all(bytes.data(), bytes.size());
}

bool quit_requested() noexcept {
    return g_quit != 0;
}

}  // namespace clige::detail::terminal
