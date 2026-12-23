// Screen: the terminal.

#pragma once

#include <memory>
#include <optional>

#include <clige/canvas.hpp>
#include <clige/input.hpp>

namespace clige {

/// The terminal, as a canvas.
///
/// Creating a `Screen` takes over the terminal; destroying it puts everything
/// back. Each frame is `clear()`, draw, `present()`:
///
///     clige::Screen screen;
///     while (screen.open()) {
///         screen.clear();
///         screen.text(2, 1, "Hello");
///         screen.present();
///     }
///
/// Use one `Screen` at a time, from one thread. Creating one while the output
/// is not a terminal throws `clige::Error`.
class Screen final : public Canvas {
public:
    Screen();
    ~Screen();

    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;

    /// True until the program is asked to quit (Ctrl+C or `close()`).
    [[nodiscard]] bool open();

    /// Make `open()` return false.
    void close() noexcept;

    /// Show the frame, then wait as needed to hold the frame rate.
    void present();

    /// The next thing the user did - a key press or a mouse event - or
    /// nothing when there is none left. It never waits. Read them all at the
    /// start of each frame:
    ///
    ///     while (auto event = screen.poll()) {
    ///         if (event->key == clige::Key::escape) screen.close();
    ///     }
    ///
    /// Ctrl+C is not a key: it makes `open()` return false.
    [[nodiscard]] std::optional<Event> poll();

    /// Turn mouse events on or off. They are off at first, because while
    /// they are on the terminal no longer selects text with the mouse (in
    /// most terminals holding Shift still does).
    ///
    /// Positions are whole cells. `mouse(true)` also goes back to that after
    /// `mouse_precise()`.
    void mouse(bool on) noexcept;

    /// Turn mouse events on with positions finer than a cell, so that
    /// `pixels.where(event)` is the very pixel under the pointer. Only some
    /// terminals can do this, so look at the answer:
    ///
    ///     if (!screen.mouse_precise()) screen.mouse(true);   // whole cells will do
    ///
    /// True: mouse events are on and precise. False: this terminal cannot
    /// do it, and nothing was changed - mouse events are as they were.
    ///
    /// It asks the terminal and waits for the answer, which takes a moment
    /// (up to half a second in a terminal that does not answer at all). Call
    /// it once at the start, not every frame.
    [[nodiscard]] bool mouse_precise();

    /// Frame rate cap. The default is 60; 0 means unlimited.
    void fps(int limit) noexcept;

    /// Seconds since the previous frame.
    [[nodiscard]] float dt() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> _impl;
};

}  // namespace clige
