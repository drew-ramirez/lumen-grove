#pragma once

#include "raytracing/RayTracingCapabilities.hpp"
#include "raytracing/ShaderBindingTable.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace lg::rt {

enum class RayTracingShaderGroupKind {
    raygen,
    miss,
    triangles_hit,
    procedural_hit,
    callable,
};

struct RayTracingShaderGroup {
    RayTracingShaderGroupKind kind{RayTracingShaderGroupKind::raygen};
    std::uint32_t stage_index{0U};
    std::uint32_t closest_hit_stage_index{0U};
};

struct RayTracingPipelineRequest {
    std::vector<RayTracingShaderGroup> groups{};
    SbtGroupCounts sbt_groups{};
    std::uint32_t max_recursion_depth{1U};
    VkDeviceAddress sbt_base_address{0U};
};

struct RayTracingPipelinePlan {
    bool should_create{false};
    std::string skip_reason{};
    std::uint32_t max_recursion_depth{0U};
    std::uint32_t shader_group_count{0U};
    ShaderBindingTableLayout sbt_layout{};
};

[[nodiscard]] RayTracingPipelineRequest
make_basic_ray_tracing_pipeline_request(std::uint32_t miss_group_count = 1U,
                                        std::uint32_t hit_group_count = 1U,
                                        std::uint32_t max_recursion_depth = 1U,
                                        VkDeviceAddress sbt_base_address = 0U);
[[nodiscard]] RayTracingPipelinePlan
plan_ray_tracing_pipeline(const RayTracingCapabilities& capabilities,
                          const RayTracingPipelineRequest& request);

} // namespace lg::rt
