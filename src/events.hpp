// Internal: turning the bytes a terminal sends into events - key presses and
// what the mouse did. It only looks at the bytes and the time points it is
// given, so it can be tested without a terminal and without waiting.

#pragma once

#include <chrono>
#include <cstddef>
#include <deque>
#include <optional>
#include <string>
#include <string_view>

#include <clige/input.hpp>

namespace clige::detail {

// How large one character cell is, in the terminal's own pixels.
struct CellSize {
    int width = 0;
    int height = 0;

    bool known() const noexcept { return this->width > 0 && this->height > 0; }

    friend constexpr bool operator==(const CellSize&, const CellSize&) noexcept = default;
};

// Something the terminal said about itself, in reply to a question. These
// arrive between the keys, the same way.
struct Answer {
    enum class About {
        pixel_mouse,  // can it report the mouse in pixels? See `yes`.
        cell_size,    // the size of a cell. See `cell`.
        name,         // its name and version. `yes` when that is a terminal known to report in pixels.
        itself,       // what kind of terminal it is. Every terminal answers this one.
    };
    About about = About::itself;
    bool yes = false;
    CellSize cell{};
};

struct ParsedEvent {
    // How many bytes the event took. 0 means the bytes are only the start of
    // one: more are needed before anything can be said.
    std::size_t length = 0;
    // Empty when the bytes are something we do not report (they are skipped).
    std::optional<Event> event{};
    // Set when the bytes were an answer of the terminal and not an event.
    std::optional<Answer> answer{};
};

// Read one event from the start of `bytes`. Give `pixels` when the terminal
// reports the mouse in pixels: the size of a cell, so that a position can be
// turned back into a cell and a place inside it.
ParsedEvent parse_event(std::string_view bytes, CellSize pixels = {}) noexcept;

// What the terminal has answered so far.
struct Answers {
    // Whether it can report the mouse in pixels. Empty: it has not said.
    std::optional<bool> pixel_mouse{};
    // Its name is that of a terminal known to report the mouse in pixels.
    // Some terminals are reached through a go-between that answers the
    // question above for them, and says no (a Linux program run from Windows
    // is reached this way). The name is answered by the terminal itself.
    bool known_by_name = false;
    // It said what kind of terminal it is. When that question is asked last,
    // this means the answers that come in order have all arrived.
    bool itself = false;

    // One way or the other, it can report the mouse in pixels.
    bool can_report_pixels() const noexcept { return this->pixel_mouse.value_or(false) || this->known_by_name; }
};

// Collects the bytes as they arrive and hands out the events one by one.
class EventReader {
public:
    using clock = std::chrono::steady_clock;
    using time_point = clock::time_point;

    // How long the start of an event waits for its rest. Named keys and mouse
    // reports arrive as an Escape byte followed by more bytes, so an Escape
    // byte is the Escape key only when nothing follows it within this time.
    static constexpr std::chrono::milliseconds patience{50};

    // Bytes that just arrived from the terminal.
    void feed(std::string_view bytes, time_point now);

    // The next event, if a whole one has arrived.
    std::optional<Event> next(time_point now);

    // Read everything that has arrived, so that answers() is up to date. The
    // events found on the way are kept for next().
    void digest(time_point now);

    const Answers& answers() const noexcept { return this->_answers; }
    void forget_answers() noexcept { this->_answers = {}; }

    // The terminal reports the mouse in pixels from now on (or no longer).
    // Until the size of a cell is known, positions are still read as cells.
    void pixel_positions(bool on) noexcept { this->_pixels = on; }

    // The size of a cell. The terminal's own answer replaces it when one arrives.
    void cell_size(CellSize size) noexcept { this->_cell = size; }
    CellSize cell_size() const noexcept { return this->_cell; }

private:
    std::optional<Event> read(time_point now);
    void note(const Answer& answer) noexcept;

    std::string _pending;
    time_point _fed{};
    std::deque<Event> _ready;  // found by digest(), not handed out yet
    Answers _answers;
    CellSize _cell;
    bool _pixels = false;
};

}  // namespace clige::detail
