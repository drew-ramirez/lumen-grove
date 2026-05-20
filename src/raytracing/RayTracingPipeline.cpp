#include "raytracing/RayTracingPipeline.hpp"

#include <sstream>

namespace lg::rt {
namespace {

[[nodiscard]] std::string
join_requirements(const std::vector<std::string>& requirements)
{
    std::ostringstream stream{};
    for (std::size_t index = 0; index < requirements.size(); ++index) {
        if (index > 0U) {
            stream << ", ";
        }
        stream << requirements[index];
    }
    return stream.str();
}

[[nodiscard]] bool has_required_groups(const RayTracingPipelineRequest& request)
{
    return request.sbt_groups.raygen == 1U && request.sbt_groups.miss > 0U &&
           request.sbt_groups.hit > 0U;
}

} // namespace

RayTracingPipelineRequest
make_basic_ray_tracing_pipeline_request(std::uint32_t miss_group_count,
                                        std::uint32_t hit_group_count,
                                        std::uint32_t max_recursion_depth,
                                        VkDeviceAddress sbt_base_address)
{
    RayTracingPipelineRequest request{
        .sbt_groups =
            SbtGroupCounts{
                .raygen = 1U,
                .miss = miss_group_count,
                .hit = hit_group_count,
            },
        .max_recursion_depth = max_recursion_depth,
        .sbt_base_address = sbt_base_address,
    };
    request.groups.reserve(1U + miss_group_count + hit_group_count);
    request.groups.push_back(RayTracingShaderGroup{
        .kind = RayTracingShaderGroupKind::raygen,
        .stage_index = 0U,
    });
    for (std::uint32_t miss = 0U; miss < miss_group_count; ++miss) {
        request.groups.push_back(RayTracingShaderGroup{
            .kind = RayTracingShaderGroupKind::miss,
            .stage_index = 1U + miss,
        });
    }
    for (std::uint32_t hit = 0U; hit < hit_group_count; ++hit) {
        request.groups.push_back(RayTracingShaderGroup{
            .kind = RayTracingShaderGroupKind::triangles_hit,
            .stage_index = 1U + miss_group_count + hit,
            .closest_hit_stage_index = 1U + miss_group_count + hit,
        });
    }
    return request;
}

RayTracingPipelinePlan
plan_ray_tracing_pipeline(const RayTracingCapabilities& capabilities,
                          const RayTracingPipelineRequest& request)
{
    if (!supports_ray_tracing_pipeline(capabilities)) {
        return RayTracingPipelinePlan{
            .skip_reason =
                "RT pipeline unsupported: " +
                join_requirements(
                    missing_ray_tracing_pipeline_requirements(capabilities)),
        };
    }
    if (!has_required_groups(request)) {
        return RayTracingPipelinePlan{
            .skip_reason = "RT pipeline requires one raygen group and "
                           "non-empty miss/hit groups",
        };
    }
    if (request.groups.size() !=
        request.sbt_groups.raygen + request.sbt_groups.miss +
            request.sbt_groups.hit + request.sbt_groups.callable) {
        return RayTracingPipelinePlan{
            .skip_reason = "RT shader group count does not match SBT groups",
        };
    }
    if (request.max_recursion_depth == 0U ||
        request.max_recursion_depth >
            capabilities.limits.max_ray_recursion_depth) {
        return RayTracingPipelinePlan{
            .skip_reason =
                "RT recursion depth exceeds device maxRayRecursionDepth",
        };
    }

    return RayTracingPipelinePlan{
        .should_create = true,
        .max_recursion_depth = request.max_recursion_depth,
        .shader_group_count = static_cast<std::uint32_t>(request.groups.size()),
        .sbt_layout = make_shader_binding_table_layout(
            capabilities.limits, request.sbt_groups, request.sbt_base_address),
    };
}

} // namespace lg::rt
