#pragma once

#include "raytracing/RayQueryGate.hpp"

#include <array>
#include <string>

namespace lg::rt {

enum class HybridRayQueryDebugMode {
    disabled,
    raster_fallback,
    ray_query_debug,
};

struct HybridRayQueryDebugSettings {
    bool enabled{true};
    bool compare_with_raster{true};
    float overlay_alpha{0.5F};
};

struct HybridRayQueryDebugPlan {
    HybridRayQueryDebugMode mode{HybridRayQueryDebugMode::disabled};
    std::string status{};
    float overlay_alpha{0.0F};
};

[[nodiscard]] HybridRayQueryDebugPlan
plan_hybrid_ray_query_debug_path(const RayQueryShaderGate& gate,
                                 HybridRayQueryDebugSettings settings,
                                 bool raster_fallback_available) noexcept;
[[nodiscard]] std::array<float, 3>
hybrid_ray_query_debug_color(bool ray_query_shadowed,
                             bool raster_shadowed,
                             const HybridRayQueryDebugPlan& plan) noexcept;

} // namespace lg::rt
