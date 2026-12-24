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

    /// The next key that was pressed, or nothing when there is none left.
    /// It never waits. Read them all at the start of each frame:
    ///
    ///     while (auto event = screen.poll()) {
    ///         if (event->key == clige::Key::escape) screen.close();
    ///     }
    ///
    /// Ctrl+C is not a key: it makes `open()` return false.
    [[nodiscard]] std::optional<Event> poll();

    /// Frame rate cap. The default is 60; 0 means unlimited.
    void fps(int limit) noexcept;

    /// Seconds since the previous frame.
    [[nodiscard]] float dt() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> _impl;
};

}  // namespace clige
