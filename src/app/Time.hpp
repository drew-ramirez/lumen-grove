#pragma once

#include <chrono>
#include <cstdint>

namespace lg {

struct FrameTime {
    double delta_seconds{0.0};
    double elapsed_seconds{0.0};
    unsigned long long frame_index{0};
};

class FrameTimer {
  public:
    FrameTimer();

    [[nodiscard]] FrameTime tick();
    void reset_delta() noexcept;

  private:
    using clock = std::chrono::steady_clock;

    clock::time_point start_;
    clock::time_point previous_;
    unsigned long long frame_index_{0};
};

struct FixedStepFrame {
    std::uint32_t steps{0};
    double interpolation_alpha{0.0};
    double elapsed_seconds{0.0};
};

class FixedStepClock {
  public:
    static constexpr double timestep_seconds = 1.0 / 60.0;
    static constexpr double max_frame_seconds = 0.25;
    static constexpr std::uint32_t max_steps_per_frame = 8;

    [[nodiscard]] FixedStepFrame advance(double frame_delta_seconds) noexcept;

  private:
    double accumulated_ticks_{0.0};
    std::uint64_t completed_ticks_{0};
};

} // namespace lg
