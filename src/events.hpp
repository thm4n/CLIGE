// Internal: turning the bytes a terminal sends into events - key presses and
// what the mouse did. It only looks at the bytes and the time points it is
// given, so it can be tested without a terminal and without waiting.

#pragma once

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include <clige/input.hpp>

namespace clige::detail {

struct ParsedEvent {
    // How many bytes the event took. 0 means the bytes are only the start of
    // one: more are needed before anything can be said.
    std::size_t length = 0;
    // Empty when the bytes are something we do not report (they are skipped).
    std::optional<Event> event{};
};

// Read one event from the start of `bytes`.
ParsedEvent parse_event(std::string_view bytes) noexcept;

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

private:
    std::string _pending;
    time_point _fed{};
};

}  // namespace clige::detail
