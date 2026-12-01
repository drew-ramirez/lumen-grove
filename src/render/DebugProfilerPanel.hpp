#pragma once

#include "render/RendererStats.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace lg::render {

class DebugProfilerPanel {
  public:
    void draw(bool& hud_open, bool& profiler_open, const RendererStats& stats);

  private:
    struct Capture {
        double frame_time_ms{0.0};
        std::optional<double> gpu_time_ms;
        std::vector<tools::GpuPassTiming> passes;
    };

    static constexpr std::size_t hud_capacity = 120;
    static constexpr std::size_t capture_capacity = 240;

    void draw_hud(const RendererStats& stats);
    void draw_profiler(bool& open, const tools::GpuMemoryBudget& memory);
    [[nodiscard]] const Capture& capture_at(std::size_t index) const noexcept;

    std::array<double, hud_capacity> hud_samples_{};
    std::size_t hud_next_{0};
    std::size_t hud_size_{0};
    std::array<Capture, capture_capacity> captures_{};
    std::size_t capture_next_{0};
    std::size_t capture_size_{0};
    std::size_t selected_capture_{0};
    bool recording_{true};
};

} // namespace lg::render
