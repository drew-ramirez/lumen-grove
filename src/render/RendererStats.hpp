#pragma once

#include "tools/GpuProfiler.hpp"

#include <volk.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace lg::render {

struct RendererStats {
    double frame_time_ms{0.0};
    double gpu_frame_time_ms{0.0};
    std::span<const tools::GpuPassTiming> gpu_pass_timings{};
    tools::GpuMemoryBudget gpu_memory{};
    bool gpu_timestamps_supported{false};
};

} // namespace lg::render
