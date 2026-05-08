#include "app/Time.hpp"

#include <chrono>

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

} // namespace lg
