// The terminal on Linux, macOS and other POSIX systems.

#include "terminal.hpp"

#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdlib>

#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <clige/core.hpp>

namespace clige::detail::terminal {

namespace {

// Separate page, hide cursor, no automatic line wrap, erase, cursor home.
constexpr char enter_sequence[] = "\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[2J\x1b[H";
// Report the mouse: buttons, movement with a button held, all movement, and
// positions as plain numbers (so they work beyond column 223).
constexpr char mouse_on_sequence[] = "\x1b[?1000h\x1b[?1002h\x1b[?1003h\x1b[?1006h";
constexpr char mouse_off_sequence[] = "\x1b[?1016l\x1b[?1006l\x1b[?1003l\x1b[?1002l\x1b[?1000l";
// Positions in pixels instead of cells, and back. In some terminals turning
// one way of writing positions off turns them all off, so going back asks
// for plain numbers again.
constexpr char pixel_mouse_on_sequence[] = "\x1b[?1016h";
constexpr char pixel_mouse_off_sequence[] = "\x1b[?1016l\x1b[?1006h";
// Mouse reports off (whether or not they were on), plain style, line wrap
// back on, show cursor, back to the normal page.
constexpr char leave_sequence[] =
    "\x1b[?1016l\x1b[?1006l\x1b[?1003l\x1b[?1002l\x1b[?1000l\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l";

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

    g_have_termios = 0;
    if (::isatty(STDIN_FILENO) == 1 && ::tcgetattr(STDIN_FILENO, &g_saved_termios) == 0) {
        struct termios keys = g_saved_termios;
        // Typed keys are not printed over the picture, and they arrive one by
        // one as they are pressed instead of a line at a time after Enter.
        keys.c_lflag &= ~static_cast<tcflag_t>(ECHO | ICANON | IEXTEN);
        // Every key arrives: Ctrl+S and Ctrl+Q do not pause the output, and
        // Enter and characters outside ASCII are not dropped or cut down,
        // even if an earlier program left the terminal set up that way.
        keys.c_iflag &= ~static_cast<tcflag_t>(IXON | IGNCR | ISTRIP);
        // Ctrl+Z is a key too. Stopping the program here would leave the
        // shell with a terminal that is still taken over.
        keys.c_cc[VSUSP] = _POSIX_VDISABLE;
#ifdef VDSUSP
        keys.c_cc[VDSUSP] = _POSIX_VDISABLE;
#endif
        // Reading never waits: it returns what was typed, or nothing.
        keys.c_cc[VMIN] = 0;
        keys.c_cc[VTIME] = 0;
        // Ctrl+C and Ctrl+\ stay signals (ISIG), so a stuck program can
        // always be stopped.
        ::tcsetattr(STDIN_FILENO, TCSANOW, &keys);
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

void read_input(std::string& bytes) {
    if (!g_active || !g_have_termios) return;

    char chunk[256];
    for (;;) {
        const ssize_t count = ::read(STDIN_FILENO, chunk, sizeof(chunk));
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return;  // nothing more was typed

        bytes.append(chunk, static_cast<std::size_t>(count));
        if (static_cast<std::size_t>(count) < sizeof(chunk)) return;
    }
}

void report_mouse(bool on) noexcept {
    // Without a keyboard to read from, the reports could not be read either.
    if (!g_active || !g_have_termios) return;
    if (on) {
        write_all(mouse_on_sequence, sizeof(mouse_on_sequence) - 1);
    } else {
        write_all(mouse_off_sequence, sizeof(mouse_off_sequence) - 1);
    }
}

void report_mouse_in_pixels(bool on) noexcept {
    if (!g_active || !g_have_termios) return;
    if (on) {
        write_all(pixel_mouse_on_sequence, sizeof(pixel_mouse_on_sequence) - 1);
    } else {
        write_all(pixel_mouse_off_sequence, sizeof(pixel_mouse_off_sequence) - 1);
    }
}

bool reads_input() noexcept {
    return g_active && g_have_termios;
}

void wait_for_input(int milliseconds) noexcept {
    if (!g_active || !g_have_termios || milliseconds <= 0) return;
    struct pollfd keyboard {STDIN_FILENO, POLLIN, 0};
    ::poll(&keyboard, 1, milliseconds);
}

Size cell_pixels() noexcept {
    struct winsize window {};
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &window) != 0 || window.ws_col == 0 || window.ws_row == 0) return {0, 0};
    return {window.ws_xpixel / window.ws_col, window.ws_ypixel / window.ws_row};
}

bool quit_requested() noexcept {
    return g_quit != 0;
}

}  // namespace clige::detail::terminal
