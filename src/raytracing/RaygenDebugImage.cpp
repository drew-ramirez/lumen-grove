#include "raytracing/RaygenDebugImage.hpp"

#include <algorithm>

namespace lg::rt {

RaygenDebugDispatch
plan_raygen_debug_dispatch(const RayTracingPipelinePlan& pipeline_plan,
                           RaygenDebugExtent extent)
{
    if (!pipeline_plan.should_create) {
        return RaygenDebugDispatch{
            .skip_reason =
                "raygen debug image skipped: " + pipeline_plan.skip_reason,
            .extent = extent,
        };
    }
    if (extent.width == 0U || extent.height == 0U) {
        return RaygenDebugDispatch{
            .skip_reason =
                "raygen debug image requires a non-zero launch extent",
            .extent = extent,
        };
    }
    return RaygenDebugDispatch{
        .should_dispatch = true,
        .extent = extent,
    };
}

std::array<float, 4> raygen_debug_gradient_color(
    std::uint32_t x, std::uint32_t y, RaygenDebugExtent extent) noexcept
{
    const auto width = std::max(extent.width, 1U);
    const auto height = std::max(extent.height, 1U);
    return {
        (static_cast<float>(x) + 0.5F) / static_cast<float>(width),
        (static_cast<float>(y) + 0.5F) / static_cast<float>(height),
        0.25F,
        1.0F,
    };
}

} // namespace lg::rt
