#include "raytracing/RayQueryGate.hpp"

namespace lg::rt {

RayQueryShaderGate
plan_ray_query_shader_gate(const RayTracingCapabilities& capabilities,
                           bool shader_compiled)
{
    if (!shader_compiled) {
        return RayQueryShaderGate{
            .skip_reason = "ray query shader was not compiled",
        };
    }
    if (!supports_ray_query(capabilities)) {
        return RayQueryShaderGate{
            .skip_reason = "ray query unsupported",
        };
    }
    return RayQueryShaderGate{
        .enabled = true,
    };
}

} // namespace lg::rt
