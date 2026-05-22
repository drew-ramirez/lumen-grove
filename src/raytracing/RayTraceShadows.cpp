#include "raytracing/RayTraceShadows.hpp"

#include <algorithm>

#include <glm/geometric.hpp>

namespace lg::rt {
namespace {

[[nodiscard]] bool is_valid_direction(glm::vec3 direction) noexcept
{
    return glm::length(direction) > 0.00001F;
}

} // namespace

ShadowRay make_shadow_ray(glm::vec3 hit_position,
                          glm::vec3 light_direction,
                          float max_distance) noexcept
{
    const glm::vec3 direction = is_valid_direction(light_direction)
                                    ? glm::normalize(light_direction)
                                    : glm::vec3{0.0F, -1.0F, 0.0F};
    return ShadowRay{
        .origin = hit_position + direction * 0.001F,
        .direction = direction,
        .t_min = 0.001F,
        .t_max = max_distance,
    };
}

ShadowRayPlan
plan_shadow_ray_trace(const PrimaryVisibilityDispatch& primary_dispatch,
                      const RayTracingPipelinePlan& pipeline_plan,
                      ShadowRay ray)
{
    if (!primary_dispatch.should_dispatch) {
        return ShadowRayPlan{
            .skip_reason =
                "shadow ray skipped: " + primary_dispatch.skip_reason,
            .ray = ray,
        };
    }
    if (pipeline_plan.max_recursion_depth < 2U) {
        return ShadowRayPlan{
            .skip_reason =
                "shadow ray requires max recursion depth of at least 2",
            .ray = ray,
        };
    }
    if (!is_valid_direction(ray.direction) || ray.t_max <= ray.t_min) {
        return ShadowRayPlan{
            .skip_reason = "shadow ray requires a valid direction and range",
            .ray = ray,
        };
    }
    ray.direction = glm::normalize(ray.direction);
    return ShadowRayPlan{
        .should_trace = true,
        .ray = ray,
    };
}

float hard_shadow_visibility(bool occluded) noexcept
{
    return occluded ? 0.0F : 1.0F;
}

std::array<float, 3> apply_hard_shadow(std::array<float, 3> base_color,
                                       float visibility,
                                       float ambient_floor) noexcept
{
    const float clamped_visibility = std::clamp(visibility, 0.0F, 1.0F);
    const float clamped_ambient = std::clamp(ambient_floor, 0.0F, 1.0F);
    const float factor =
        clamped_ambient + (1.0F - clamped_ambient) * clamped_visibility;
    return {
        base_color[0] * factor,
        base_color[1] * factor,
        base_color[2] * factor,
    };
}

} // namespace lg::rt
