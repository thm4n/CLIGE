// Frame pacing: the arithmetic behind fps() and dt(), with made-up times.

#include "frame_clock.hpp"
#include "test.hpp"

using clige::detail::FrameClock;
using namespace std::chrono_literals;

namespace {

const FrameClock::time_point start{};

}  // namespace

TEST(the_default_is_60_frames_per_second) {
    FrameClock clock;
    CHECK_EQ(clock.fps(), 60);
}

TEST(a_negative_frame_rate_means_no_limit) {
    FrameClock clock;
    clock.set_fps(-5);
    CHECK_EQ(clock.fps(), 0);
}

TEST(the_first_frame_does_not_wait) {
    FrameClock clock;
    CHECK(clock.deadline(start + 5ms) == start + 5ms);
}

TEST(a_frame_stays_up_for_one_period) {
    FrameClock clock;
    clock.set_fps(50);  // 20 ms per frame
    clock.tick(start);
    CHECK(clock.deadline(start + 3ms) == start + 20ms);

    clock.tick(start + 20ms);
    CHECK(clock.deadline(start + 25ms) == start + 40ms);
}

TEST(a_late_frame_is_shown_at_once) {
    FrameClock clock;
    clock.set_fps(50);
    clock.tick(start);
    CHECK(clock.deadline(start + 35ms) == start + 35ms);
}

TEST(no_limit_means_no_waiting) {
    FrameClock clock;
    clock.set_fps(0);
    clock.tick(start);
    CHECK(clock.deadline(start + 1ms) == start + 1ms);
}

TEST(dt_is_zero_until_there_are_two_frames) {
    FrameClock clock;
    CHECK_EQ(clock.dt(), 0.0f);
    clock.tick(start + 100ms);
    CHECK_EQ(clock.dt(), 0.0f);
}

TEST(dt_is_the_time_between_the_last_two_frames) {
    FrameClock clock;
    clock.tick(start);
    clock.tick(start + 250ms);
    CHECK(clock.dt() > 0.2499f && clock.dt() < 0.2501f);
    clock.tick(start + 260ms);
    CHECK(clock.dt() > 0.0099f && clock.dt() < 0.0101f);
}

TEST(changing_the_frame_rate_changes_the_period) {
    FrameClock clock;
    clock.tick(start);
    clock.set_fps(10);
    CHECK(clock.deadline(start) == start + 100ms);
    clock.set_fps(100);
    CHECK(clock.deadline(start) == start + 10ms);
}
