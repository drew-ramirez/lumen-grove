#pragma once

#include <chrono>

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

  private:
    using clock = std::chrono::steady_clock;

    clock::time_point start_;
    clock::time_point previous_;
    unsigned long long frame_index_{0};
};

} // namespace lg
