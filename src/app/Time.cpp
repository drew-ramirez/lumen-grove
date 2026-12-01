#include "app/Time.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace lg {

FrameTimer::FrameTimer() : start_{clock::now()}, previous_{start_} {}

FrameTime FrameTimer::tick()
{
    const auto now = clock::now();
    const std::chrono::duration<double> delta = now - previous_;
    const std::chrono::duration<double> elapsed = now - start_;
    previous_ = now;

    const auto current_frame = frame_index_;
    ++frame_index_;

    return FrameTime{
        .delta_seconds = delta.count(),
        .elapsed_seconds = elapsed.count(),
        .frame_index = current_frame,
    };
}

void FrameTimer::reset_delta() noexcept
{
    previous_ = clock::now();
}

FixedStepFrame FixedStepClock::advance(double frame_delta_seconds) noexcept
{
    if (std::isfinite(frame_delta_seconds) && frame_delta_seconds > 0.0) {
        accumulated_ticks_ +=
            std::min(frame_delta_seconds, max_frame_seconds) / timestep_seconds;
    }

    // Treat rounding noise at whole-tick boundaries as an exact boundary.
    constexpr double tick_epsilon = 1.0e-9;
    const auto whole_ticks =
        static_cast<std::uint32_t>(accumulated_ticks_ + tick_epsilon);
    const auto steps = std::min(whole_ticks, max_steps_per_frame);
    accumulated_ticks_ = std::max(accumulated_ticks_ - whole_ticks, 0.0);
    completed_ticks_ += steps;

    // Render the interval between the previous and current fixed states.
    const double elapsed =
        completed_ticks_ == 0
            ? 0.0
            : (static_cast<double>(completed_ticks_ - 1) + accumulated_ticks_) *
                  timestep_seconds;
    return FixedStepFrame{
        .steps = steps,
        .interpolation_alpha = accumulated_ticks_,
        .elapsed_seconds = elapsed,
    };
}

} // namespace lg
