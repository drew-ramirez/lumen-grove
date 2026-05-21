#pragma once

#include "raytracing/RayTracingCapabilities.hpp"
#include "raytracing/RaygenDebugImage.hpp"

#include <cstdint>
#include <string>

#include <glm/mat4x4.hpp>
#include <volk.h>

namespace lg::rt {

struct PathTraceUniforms {
    glm::mat4 view_inverse{1.0F};
    glm::mat4 projection_inverse{1.0F};
    std::uint32_t frame_index{0U};
    std::uint32_t accumulated_samples{0U};
    std::uint32_t max_bounces{1U};
    std::uint32_t rng_seed{1U};
};

struct PathTraceTargetsUsage {
    VkImageUsageFlags raw_radiance{VK_IMAGE_USAGE_STORAGE_BIT |
                                   VK_IMAGE_USAGE_SAMPLED_BIT};
    VkImageUsageFlags accumulation{VK_IMAGE_USAGE_STORAGE_BIT |
                                   VK_IMAGE_USAGE_SAMPLED_BIT};
    VkImageUsageFlags guides{VK_IMAGE_USAGE_STORAGE_BIT |
                             VK_IMAGE_USAGE_SAMPLED_BIT};
};

struct PathTraceSettings {
    RaygenDebugExtent extent{};
    std::uint32_t samples_per_frame{1U};
    std::uint32_t max_bounces{2U};
    std::uint32_t rng_seed{1U};
};

struct PathTraceDispatchPlan {
    bool should_dispatch{false};
    std::string skip_reason{};
    PathTraceSettings settings{};
    PathTraceTargetsUsage targets{};
};

[[nodiscard]] PathTraceDispatchPlan
plan_compute_path_trace_dispatch(const RayTracingCapabilities& capabilities,
                                 PathTraceSettings settings) noexcept;
[[nodiscard]] PathTraceUniforms
make_path_trace_uniforms(const PathTraceDispatchPlan& plan,
                         std::uint32_t frame_index,
                         std::uint32_t accumulated_samples) noexcept;

} // namespace lg::rt
