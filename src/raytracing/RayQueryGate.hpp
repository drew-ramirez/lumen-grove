#pragma once

#include "raytracing/RayTracingCapabilities.hpp"

#include <string>

namespace lg::rt {

struct RayQueryShaderGate {
    bool enabled{false};
    std::string skip_reason{};
    bool requires_acceleration_structure{true};
    bool requires_ray_query_feature{true};
};

[[nodiscard]] RayQueryShaderGate
plan_ray_query_shader_gate(const RayTracingCapabilities& capabilities,
                           bool shader_compiled);

} // namespace lg::rt
