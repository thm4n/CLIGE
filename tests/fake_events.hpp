// Events made by hand, to give to a widget's handle().

#pragma once

#include <clige.hpp>

namespace test {

inline clige::Event key(clige::Key which) {
    clige::Event event;
    event.key = which;
    return event;
}

inline clige::Event typed(char32_t ch) {
    clige::Event event;
    event.key = clige::Key::character;
    event.ch = ch;
    return event;
}

inline clige::Event mouse(clige::Mouse what, int x, int y, clige::Button button = clige::Button::none) {
    clige::Event event;
    event.mouse = what;
    event.button = button;
    event.x = x;
    event.y = y;
    return event;
}

// The left button going down on cell (x, y) of the screen.
inline clige::Event click(int x, int y) {
    return mouse(clige::Mouse::press, x, y, clige::Button::left);
}

inline clige::Event wheel_up(int x, int y) {
    return mouse(clige::Mouse::scroll_up, x, y);
}

inline clige::Event wheel_down(int x, int y) {
    return mouse(clige::Mouse::scroll_down, x, y);
}

}  // namespace test
