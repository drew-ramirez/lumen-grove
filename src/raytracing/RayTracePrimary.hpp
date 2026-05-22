#pragma once

#include "raytracing/RayTracingPipeline.hpp"
#include "raytracing/RaygenDebugImage.hpp"
#include "raytracing/TlasBuilder.hpp"

#include <array>
#include <string>

namespace lg::rt {

struct PrimaryVisibilityDispatch {
    bool should_dispatch{false};
    std::string skip_reason{};
    RaygenDebugExtent extent{};
    bool requires_tlas{true};
};

[[nodiscard]] PrimaryVisibilityDispatch
plan_primary_visibility_dispatch(const RayTracingPipelinePlan& pipeline_plan,
                                 const TlasBuildPlan& tlas_plan,
                                 RaygenDebugExtent extent);
[[nodiscard]] std::array<float, 3>
primary_visibility_color(bool hit, float vertical_uv) noexcept;

} // namespace lg::rt
