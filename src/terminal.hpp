// Internal: everything that talks to the real terminal. This is the only
// part that differs per operating system (terminal_posix.cpp today).

#pragma once

#include <string>
#include <string_view>

namespace clige::detail::terminal {

struct Size {
    int width = 0;
    int height = 0;
};

// Is standard output a terminal?
bool is_terminal() noexcept;

// Take over the terminal: separate full-screen page, hidden cursor, typed
// keys not echoed but handed to read_input() as they are pressed. Throws
// clige::Error when standard output is not a terminal or the terminal is
// already taken.
void enter();

// Give the terminal back exactly as it was. Safe to call more than once.
// It also happens by itself when the program exits or crashes.
void leave() noexcept;

Size size() noexcept;

void write(std::string_view bytes) noexcept;

// Add what was typed since the last call to `bytes`, exactly as the terminal
// sent it. Never waits. Adds nothing when standard input is not a terminal.
void read_input(std::string& bytes);

// Ask the terminal to send what the mouse does through read_input() too, or
// to stop doing so. leave() always stops it.
void report_mouse(bool on) noexcept;

// While the mouse is reported: send its position in the terminal's own pixels
// instead of in cells, or go back to cells. Only a terminal that says it can
// do this should be asked to.
void report_mouse_in_pixels(bool on) noexcept;

// Can read_input() read anything at all? False when standard input is not a
// terminal.
bool reads_input() noexcept;

// Wait until read_input() has something to read, but no longer than this.
void wait_for_input(int milliseconds) noexcept;

// The size of one cell in the terminal's own pixels, as far as the system
// knows it; {0, 0} when it does not.
Size cell_pixels() noexcept;

// True once the user asked the program to stop (Ctrl+C, kill, closed window).
bool quit_requested() noexcept;

}  // namespace clige::detail::terminal
