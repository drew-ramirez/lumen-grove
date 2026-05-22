#pragma once

#include "raytracing/RayTracingPipeline.hpp"

#include <array>
#include <cstdint>
#include <string>

#include <volk.h>

namespace lg::rt {

struct RaygenDebugExtent {
    std::uint32_t width{0U};
    std::uint32_t height{0U};
};

struct RaygenDebugDispatch {
    bool should_dispatch{false};
    std::string skip_reason{};
    RaygenDebugExtent extent{};
    VkImageUsageFlags required_output_usage{VK_IMAGE_USAGE_STORAGE_BIT |
                                            VK_IMAGE_USAGE_SAMPLED_BIT |
                                            VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
};

[[nodiscard]] RaygenDebugDispatch
plan_raygen_debug_dispatch(const RayTracingPipelinePlan& pipeline_plan,
                           RaygenDebugExtent extent);
[[nodiscard]] std::array<float, 4> raygen_debug_gradient_color(
    std::uint32_t x, std::uint32_t y, RaygenDebugExtent extent) noexcept;

} // namespace lg::rt
