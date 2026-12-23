// Input: what the user does at the keyboard.

#pragma once

namespace clige {

/// Which key was pressed.
enum class Key {
    none,       ///< not a key press
    character,  ///< a key that types something: look at `Event::ch`

    enter,
    escape,
    tab,
    backspace,

    insert,
    delete_,
    home,
    end,
    page_up,
    page_down,

    up,
    down,
    left,
    right,

    f1,
    f2,
    f3,
    f4,
    f5,
    f6,
    f7,
    f8,
    f9,
    f10,
    f11,
    f12,
};

/// One key press. Get them from `screen.poll()`:
///
///     while (auto event = screen.poll()) {
///         if (event->key == Key::left) --x;               // a named key
///         if (event->ch == U'q') screen.close();          // a typed character
///         if (event->ctrl && event->ch == U's') save();   // Ctrl+S
///     }
///
/// A key that is held down arrives again and again, as fast as the keyboard
/// repeats it. Terminals do not say when a key is let go.
struct Event {
    Key key = Key::none;

    /// The character the key types, when `key` is `Key::character`; 0 for
    /// every other key. Shift is already in it: Shift+A arrives as U'A'.
    /// With Ctrl it is the plain letter: Ctrl+S arrives as U's' with `ctrl`.
    char32_t ch = 0;

    bool ctrl = false;
    bool alt = false;
    /// Reported for named keys (Shift+Tab, Shift+Left). For characters, look
    /// at `ch` instead.
    bool shift = false;

    friend constexpr bool operator==(const Event&, const Event&) noexcept = default;
};

}  // namespace clige
