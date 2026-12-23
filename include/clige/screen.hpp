// Screen: the terminal.

#pragma once

#include <memory>

#include <clige/canvas.hpp>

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

    /// Frame rate cap. The default is 60; 0 means unlimited.
    void fps(int limit) noexcept;

    /// Seconds since the previous frame.
    [[nodiscard]] float dt() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> _impl;
};

}  // namespace clige
