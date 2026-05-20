#pragma once

#include "raytracing/RayTracingCapabilities.hpp"

#include <string>
#include <vector>

namespace lg::rt {

struct RayTracingRuntimeStatus {
    RayTracingMode active_mode{RayTracingMode::compute_path_tracing_only};
    bool hardware_rt_available{false};
    bool ray_query_available{false};
    bool forced_off{false};
    std::vector<std::string> missing_pipeline_requirements{};
    std::string ui_label{};
    std::string log_line{};
};

[[nodiscard]] RayTracingRuntimeStatus
make_ray_tracing_runtime_status(const RayTracingCapabilities& capabilities);

} // namespace lg::rt
