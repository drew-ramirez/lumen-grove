#include "raytracing/RayTracingStatus.hpp"

#include <sstream>

namespace lg::rt {

RayTracingRuntimeStatus
make_ray_tracing_runtime_status(const RayTracingCapabilities& capabilities)
{
    RayTracingRuntimeStatus status{
        .active_mode = classify_ray_tracing_mode(capabilities),
        .hardware_rt_available = supports_ray_tracing_pipeline(capabilities),
        .ray_query_available = supports_ray_query(capabilities),
        .forced_off = capabilities.force_disabled,
        .missing_pipeline_requirements =
            missing_ray_tracing_pipeline_requirements(capabilities),
    };

    status.ui_label = ray_tracing_mode_name(status.active_mode);

    std::ostringstream log{};
    log << "Ray tracing mode: " << status.ui_label;
    if (status.forced_off) {
        log << " (forced off)";
    }
    if (!status.missing_pipeline_requirements.empty()) {
        log << "; missing:";
        for (const auto& requirement : status.missing_pipeline_requirements) {
            log << ' ' << requirement;
        }
    }
    status.log_line = log.str();
    return status;
}

} // namespace lg::rt
