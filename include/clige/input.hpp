// Input: what the user does with the keyboard and the mouse.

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

/// What the mouse did.
enum class Mouse {
    none,         ///< not a mouse event
    press,        ///< a button went down: look at `Event::button`
    release,      ///< a button came up
    move,         ///< the pointer moved to another cell; `button` is the one held down, if any
    scroll_up,    ///< the wheel turned away from the user
    scroll_down,  ///< the wheel turned towards the user
};

/// A mouse button.
enum class Button {
    none,
    left,
    middle,
    right,
};

/// One thing the user did: a key press or something with the mouse. Get them
/// from `screen.poll()`:
///
///     while (auto event = screen.poll()) {
///         if (event->key == Key::left) --x;               // a named key
///         if (event->ch == U'q') screen.close();          // a typed character
///         if (event->ctrl && event->ch == U's') save();   // Ctrl+S
///
///         if (event->mouse == Mouse::press) click(event->x, event->y);
///     }
///
/// An event is either a key press (`key` is set, `mouse` is `Mouse::none`) or
/// a mouse event (`mouse` is set, `key` is `Key::none`), never both.
///
/// A key that is held down arrives again and again, as fast as the keyboard
/// repeats it. Terminals do not say when a key is let go.
///
/// Mouse events only arrive after `screen.mouse(true)` or
/// `screen.mouse_precise()`.
struct Event {
    Key key = Key::none;

    /// The character the key types, when `key` is `Key::character`; 0 for
    /// every other key. Shift is already in it: Shift+A arrives as U'A'.
    /// With Ctrl it is the plain letter: Ctrl+S arrives as U's' with `ctrl`.
    char32_t ch = 0;

    Mouse mouse = Mouse::none;

    /// The button of a `press` or `release`, or the one held during a `move`.
    Button button = Button::none;

    /// The cell under the pointer, for mouse events: column and row on the
    /// screen. `pane.where(event)` turns it into a position inside a pane.
    int x = 0;
    int y = 0;

    /// Where inside that cell the pointer is: 0 is the cell's left (or top)
    /// edge, just under 1 its right (or bottom) edge. Terminals normally do
    /// not say, and then this is the middle of the cell, 0.5. It is the real
    /// place only after `screen.mouse_precise()` succeeded.
    /// `pixels.where(event)` turns it into a pixel.
    float sub_x = 0.5f;
    float sub_y = 0.5f;

    bool ctrl = false;
    bool alt = false;
    /// For keys, reported for named keys only (Shift+Tab, Shift+Left); for
    /// characters, look at `ch` instead.
    bool shift = false;

    friend constexpr bool operator==(const Event&, const Event&) noexcept = default;
};

}  // namespace clige
