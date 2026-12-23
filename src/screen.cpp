#include <clige/screen.hpp>

#include <string>
#include <thread>

#include "ansi.hpp"
#include "events.hpp"
#include "frame_clock.hpp"
#include "grid.hpp"
#include "terminal.hpp"

namespace clige {

struct Screen::Impl {
    detail::Grid back;         // what the program is drawing
    detail::Grid front;        // what the terminal is showing
    bool front_valid = false;  // false: the terminal must be redrawn from nothing
    bool open = true;
    bool mouse = false;  // is the terminal reporting the mouse?
    detail::ColorMode mode = detail::ColorMode::mono;
    detail::FrameClock clock;
    std::string out;
    detail::EventReader events;
    std::string typed;  // bytes just read from the keyboard and the mouse

    // Follow the terminal size. True when it changed.
    bool sync_size() {
        const detail::terminal::Size size = detail::terminal::size();
        if (size.width == this->back.width && size.height == this->back.height) return false;
        this->back.resize(size.width, size.height);
        this->front_valid = false;
        return true;
    }
};

Screen::Screen() : _impl(std::make_unique<Impl>()) {
    detail::terminal::enter();

    // From here on the terminal is ours: if anything fails, give it back.
    try {
        this->_impl->mode = detail::detect_color_mode(true, detail::read_environment());
        // A screen cannot work without escape codes at all.
        if (this->_impl->mode == detail::ColorMode::plain) this->_impl->mode = detail::ColorMode::mono;

        this->_impl->sync_size();
        this->_area = detail::Area{&this->_impl->back, 0, 0, this->_impl->back.width, this->_impl->back.height};
    } catch (...) {
        detail::terminal::leave();
        throw;
    }
}

Screen::~Screen() {
    detail::terminal::leave();
}

bool Screen::open() {
    if (detail::terminal::quit_requested()) this->_impl->open = false;
    if (!this->_impl->open) return false;

    if (this->_impl->sync_size()) {
        this->_area.width = this->_impl->back.width;
        this->_area.height = this->_impl->back.height;
    }
    return true;
}

void Screen::close() noexcept {
    this->_impl->open = false;
}

void Screen::present() {
    Impl& impl = *this->_impl;

    impl.out.clear();
    detail::render_frame(impl.front_valid ? &impl.front : nullptr, impl.back, impl.mode, impl.out);
    if (!impl.out.empty()) {
        // Ask the terminal to show the whole frame in one go (terminals that
        // do not know this request ignore it).
        impl.out.insert(0, "\x1b[?2026h");
        impl.out += "\x1b[?2026l";
        detail::terminal::write(impl.out);
    }
    impl.front = impl.back;
    impl.front_valid = true;

    using clock = detail::FrameClock::clock;
    const auto deadline = impl.clock.deadline(clock::now());
    std::this_thread::sleep_until(deadline);
    impl.clock.tick(clock::now());
}

std::optional<Event> Screen::poll() {
    Impl& impl = *this->_impl;
    const auto now = detail::EventReader::clock::now();

    impl.typed.clear();
    detail::terminal::read_input(impl.typed);
    impl.events.feed(impl.typed, now);
    return impl.events.next(now);
}

void Screen::mouse(bool on) noexcept {
    if (on == this->_impl->mouse) return;
    this->_impl->mouse = on;
    detail::terminal::report_mouse(on);
}

void Screen::fps(int limit) noexcept {
    this->_impl->clock.set_fps(limit);
}

float Screen::dt() const noexcept {
    return this->_impl->clock.dt();
}

}  // namespace clige
