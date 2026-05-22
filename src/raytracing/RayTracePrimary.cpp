#include "raytracing/RayTracePrimary.hpp"

#include <algorithm>

namespace lg::rt {

PrimaryVisibilityDispatch
plan_primary_visibility_dispatch(const RayTracingPipelinePlan& pipeline_plan,
                                 const TlasBuildPlan& tlas_plan,
                                 RaygenDebugExtent extent)
{
    if (!pipeline_plan.should_create) {
        return PrimaryVisibilityDispatch{
            .skip_reason =
                "primary visibility skipped: " + pipeline_plan.skip_reason,
            .extent = extent,
        };
    }
    if (!tlas_plan.should_build) {
        return PrimaryVisibilityDispatch{
            .skip_reason =
                "primary visibility skipped: " + tlas_plan.skip_reason,
            .extent = extent,
        };
    }
    if (extent.width == 0U || extent.height == 0U) {
        return PrimaryVisibilityDispatch{
            .skip_reason = "primary visibility requires a non-zero extent",
            .extent = extent,
        };
    }
    return PrimaryVisibilityDispatch{
        .should_dispatch = true,
        .extent = extent,
    };
}

std::array<float, 3> primary_visibility_color(bool hit,
                                              float vertical_uv) noexcept
{
    if (hit) {
        return {0.9F, 0.35F, 0.18F};
    }
    const float clamped_uv = std::clamp(vertical_uv, 0.0F, 1.0F);
    return {
        0.03F + 0.12F * clamped_uv,
        0.05F + 0.18F * clamped_uv,
        0.09F + 0.28F * clamped_uv,
    };
}

} // namespace lg::rt
