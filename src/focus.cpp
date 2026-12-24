// focus(): which of several widgets has the keyboard.

#include <clige/widgets.hpp>

#include <cstddef>

namespace clige::detail {

bool move_focus(const Event& event, std::span<const Focusable> widgets) noexcept {
    const std::size_t count = widgets.size();
    const std::size_t none = count;

    // The one that has the keyboard now: the first that says so.
    std::size_t current = none;
    for (std::size_t index = 0; index < count; ++index) {
        if (*widgets[index].focused) {
            current = index;
            break;
        }
    }

    std::size_t next = current;
    if (event.mouse == Mouse::press && event.button == Button::left) {
        // A click on a widget gives it the keyboard; a click next to all of them changes nothing.
        for (std::size_t index = 0; index < count; ++index) {
            if (widgets[index].drawn->where(event)) {
                next = index;
                break;
            }
        }
    } else if (event.key == Key::tab && !event.ctrl && !event.alt) {
        // Keys held with Ctrl or Alt are left for the program.
        if (current == none) {
            next = event.shift ? count - 1 : 0;
        } else {
            next = (current + (event.shift ? count - 1 : 1)) % count;
        }
    }

    // One at most: this also takes the keyboard from the others that said they had it.
    for (std::size_t index = 0; index < count; ++index) *widgets[index].focused = index == next;
    return next != current;
}

}  // namespace clige::detail
