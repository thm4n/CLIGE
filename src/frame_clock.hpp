// Internal: frame pacing. It only does arithmetic on time points it is given,
// so it can be tested without waiting.

#pragma once

#include <chrono>

namespace clige::detail {

class FrameClock {
public:
    using clock = std::chrono::steady_clock;
    using time_point = clock::time_point;

    // Frames per second to hold; 0 means do not wait at all.
    void set_fps(int fps) noexcept { this->_fps = fps < 0 ? 0 : fps; }
    int fps() const noexcept { return this->_fps; }

    // Until when the frame that just finished drawing should stay up.
    // Never earlier than `now`: a late frame is shown at once.
    time_point deadline(time_point now) const noexcept {
        if (this->_fps == 0 || !this->_started) return now;
        const std::chrono::duration<double> seconds_per_frame(1.0 / this->_fps);
        const auto period = std::chrono::duration_cast<clock::duration>(seconds_per_frame);
        const time_point due = this->_last + period;
        return due > now ? due : now;
    }

    // Call when a frame is done (after any waiting). Starts the next frame.
    void tick(time_point now) noexcept {
        this->_dt = this->_started ? std::chrono::duration<float>(now - this->_last).count() : 0.0f;
        this->_last = now;
        this->_started = true;
    }

    // Seconds between the last two frames; 0 before there were two.
    float dt() const noexcept { return this->_dt; }

private:
    int _fps = 60;
    bool _started = false;
    time_point _last{};
    float _dt = 0.0f;
};

}  // namespace clige::detail
