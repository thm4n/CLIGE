#include <clige/screen.hpp>

#include <algorithm>
#include <chrono>
#include <string>
#include <thread>

#include "ansi.hpp"
#include "events.hpp"
#include "frame_clock.hpp"
#include "grid.hpp"
#include "terminal.hpp"

namespace clige {

namespace {

// What the terminal has been asked to report about the mouse.
enum class MouseReports {
    off,
    cells,   // positions in whole cells
    pixels,  // positions in the terminal's own pixels
};

// How long mouse_precise() waits for a terminal that does not answer.
constexpr std::chrono::milliseconds answer_patience{500};

// How much longer it waits once the terminal seems to have said no. A
// terminal reached through a go-between has its own answers arrive late,
// after the go-between's (some 40 ms later, where this was measured).
constexpr std::chrono::milliseconds late_answer_patience{150};

}  // namespace

struct Screen::Impl {
    detail::Grid back;         // what the program is drawing
    detail::Grid front;        // what the terminal is showing
    bool front_valid = false;  // false: the terminal must be redrawn from nothing
    bool open = true;
    MouseReports mouse = MouseReports::off;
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

    // Hand what was typed, and what the mouse did, to the event reader.
    void read_input(detail::EventReader::time_point now) {
        this->typed.clear();
        detail::terminal::read_input(this->typed);
        this->events.feed(this->typed, now);
    }

    // Take the size of a cell from the system, if it knows it.
    void use_system_cell_size() noexcept {
        const detail::terminal::Size cell = detail::terminal::cell_pixels();
        if (cell.width > 0 && cell.height > 0) this->events.cell_size({cell.width, cell.height});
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

        // A new size is also what a new font size looks like from here, and
        // then the cells are no longer as large as they were. Ask again; the
        // answer arrives with the keys.
        if (this->_impl->mouse == MouseReports::pixels) {
            this->_impl->use_system_cell_size();
            detail::terminal::write("\x1b[16t");
        }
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

    impl.read_input(now);
    return impl.events.next(now);
}

void Screen::mouse(bool on) noexcept {
    Impl& impl = *this->_impl;
    const MouseReports wanted = on ? MouseReports::cells : MouseReports::off;
    if (wanted == impl.mouse) return;

    if (on && impl.mouse == MouseReports::pixels) {
        detail::terminal::report_mouse_in_pixels(false);
    } else {
        detail::terminal::report_mouse(on);
    }
    impl.events.pixel_positions(false);
    impl.mouse = wanted;
}

bool Screen::mouse_precise() {
    Impl& impl = *this->_impl;
    if (impl.mouse == MouseReports::pixels) return true;
    if (!detail::terminal::reads_input()) return false;

    // Ask the terminal whether it can report the mouse in pixels, what its
    // name is and how large a cell is. The last question is one every
    // terminal answers, so its answer means the others are in - or are not
    // coming, or are still on their way from a terminal behind a go-between.
    impl.events.forget_answers();
    impl.events.cell_size({});
    detail::terminal::write("\x1b[?1016$p\x1b[>q\x1b[16t\x1b[c");

    using clock = detail::EventReader::clock;
    auto give_up = clock::now() + answer_patience;
    bool waiting_for_late_answers = false;
    for (;;) {
        const auto now = clock::now();
        impl.read_input(now);
        // Keys pressed in the meantime are kept for poll().
        impl.events.digest(now);

        const detail::Answers& answers = impl.events.answers();
        // Everything that is needed.
        if (answers.can_report_pixels() && impl.events.cell_size().known()) break;
        // A yes and the last answer from the same terminal: no more will come.
        if (answers.itself && answers.pixel_mouse.value_or(false)) break;
        // A no, or no word: that may be a go-between speaking. Give the
        // terminal behind it a moment to speak for itself.
        if (answers.itself && !waiting_for_late_answers) {
            waiting_for_late_answers = true;
            give_up = std::min(give_up, now + late_answer_patience);
        }
        if (now >= give_up) break;

        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(give_up - now);
        detail::terminal::wait_for_input(static_cast<int>(left.count()) + 1);
    }

    if (!impl.events.answers().can_report_pixels()) return false;
    if (!impl.events.cell_size().known()) impl.use_system_cell_size();
    // Pixels cannot be turned into cells without the size of a cell.
    if (!impl.events.cell_size().known()) return false;

    if (impl.mouse == MouseReports::off) detail::terminal::report_mouse(true);
    detail::terminal::report_mouse_in_pixels(true);
    impl.events.pixel_positions(true);
    impl.mouse = MouseReports::pixels;
    return true;
}

void Screen::fps(int limit) noexcept {
    this->_impl->clock.set_fps(limit);
}

float Screen::dt() const noexcept {
    return this->_impl->clock.dt();
}

}  // namespace clige
