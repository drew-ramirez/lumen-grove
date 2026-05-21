#include "raytracing/HybridRayQueryDebug.hpp"

#include <algorithm>

namespace lg::rt {

HybridRayQueryDebugPlan
plan_hybrid_ray_query_debug_path(const RayQueryShaderGate& gate,
                                 HybridRayQueryDebugSettings settings,
                                 bool raster_fallback_available) noexcept
{
    if (!settings.enabled) {
        return HybridRayQueryDebugPlan{
            .status = "hybrid ray query debug disabled",
        };
    }
    if (gate.enabled) {
        return HybridRayQueryDebugPlan{
            .mode = HybridRayQueryDebugMode::ray_query_debug,
            .status = settings.compare_with_raster
                          ? "ray query debug with raster comparison"
                          : "ray query debug",
            .overlay_alpha = std::clamp(settings.overlay_alpha, 0.0F, 1.0F),
        };
    }
    if (raster_fallback_available) {
        return HybridRayQueryDebugPlan{
            .mode = HybridRayQueryDebugMode::raster_fallback,
            .status = "raster fallback: " + gate.skip_reason,
            .overlay_alpha = std::clamp(settings.overlay_alpha, 0.0F, 1.0F),
        };
    }
    return HybridRayQueryDebugPlan{
        .status = "hybrid ray query debug unavailable: " + gate.skip_reason,
    };
}

std::array<float, 3>
hybrid_ray_query_debug_color(bool ray_query_shadowed,
                             bool raster_shadowed,
                             const HybridRayQueryDebugPlan& plan) noexcept
{
    if (plan.mode == HybridRayQueryDebugMode::disabled) {
        return {0.0F, 0.0F, 0.0F};
    }
    if (plan.mode == HybridRayQueryDebugMode::raster_fallback) {
        return raster_shadowed ? std::array<float, 3>{0.08F, 0.08F, 0.08F}
                               : std::array<float, 3>{0.75F, 0.75F, 0.75F};
    }
    if (ray_query_shadowed != raster_shadowed) {
        return {1.0F, 0.1F, 0.05F};
    }
    return ray_query_shadowed ? std::array<float, 3>{0.05F, 0.12F, 0.35F}
                              : std::array<float, 3>{0.1F, 0.6F, 0.9F};
}

} // namespace lg::rt
