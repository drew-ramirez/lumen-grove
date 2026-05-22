#include "raytracing/RayTraceReflections.hpp"

#include <algorithm>

#include <glm/geometric.hpp>

namespace lg::rt {
namespace {

[[nodiscard]] bool is_valid_vector(glm::vec3 value) noexcept
{
    return glm::length(value) > 0.00001F;
}

} // namespace

ReflectionRay make_reflection_ray(glm::vec3 hit_position,
                                  glm::vec3 incoming_direction,
                                  glm::vec3 normal,
                                  float roughness,
                                  float max_distance) noexcept
{
    const glm::vec3 incident = is_valid_vector(incoming_direction)
                                   ? glm::normalize(incoming_direction)
                                   : glm::vec3{0.0F, 0.0F, 1.0F};
    const glm::vec3 surface_normal = is_valid_vector(normal)
                                         ? glm::normalize(normal)
                                         : glm::vec3{0.0F, 1.0F, 0.0F};
    const glm::vec3 reflected = glm::reflect(incident, surface_normal);
    return ReflectionRay{
        .origin = hit_position + surface_normal * 0.001F,
        .direction = glm::normalize(reflected),
        .t_min = 0.001F,
        .t_max = max_distance,
        .roughness = std::clamp(roughness, 0.0F, 1.0F),
    };
}

ReflectionRayPlan
plan_reflection_ray_trace(const PrimaryVisibilityDispatch& primary_dispatch,
                          const RayTracingPipelinePlan& pipeline_plan,
                          ReflectionRay ray)
{
    if (!primary_dispatch.should_dispatch) {
        return ReflectionRayPlan{
            .skip_reason =
                "reflection ray skipped: " + primary_dispatch.skip_reason,
            .ray = ray,
        };
    }
    if (pipeline_plan.max_recursion_depth < 2U) {
        return ReflectionRayPlan{
            .skip_reason =
                "reflection ray requires max recursion depth of at least 2",
            .ray = ray,
        };
    }
    if (!is_valid_vector(ray.direction) || ray.t_max <= ray.t_min) {
        return ReflectionRayPlan{
            .skip_reason =
                "reflection ray requires a valid direction and range",
            .ray = ray,
        };
    }
    ray.direction = glm::normalize(ray.direction);
    ray.roughness = std::clamp(ray.roughness, 0.0F, 1.0F);
    return ReflectionRayPlan{
        .should_trace = true,
        .ray = ray,
    };
}

std::array<float, 3> blend_reflection(std::array<float, 3> base_color,
                                      std::array<float, 3> reflected_color,
                                      float reflectance) noexcept
{
    const float amount = std::clamp(reflectance, 0.0F, 1.0F);
    return {
        base_color[0] * (1.0F - amount) + reflected_color[0] * amount,
        base_color[1] * (1.0F - amount) + reflected_color[1] * amount,
        base_color[2] * (1.0F - amount) + reflected_color[2] * amount,
    };
}

ReflectionCompositePlan
plan_reflection_composite(const ReflectionRayPlan& reflection_plan,
                          bool allow_environment_fallback,
                          float reflectance) noexcept
{
    const float amount = std::clamp(reflectance, 0.0F, 1.0F);
    if (reflection_plan.should_trace) {
        return ReflectionCompositePlan{
            .mode = ReflectionCompositeMode::hardware_rt,
            .reflectance = amount,
        };
    }
    if (allow_environment_fallback && amount > 0.0F) {
        return ReflectionCompositePlan{
            .mode = ReflectionCompositeMode::environment_fallback,
            .fallback_reason = reflection_plan.skip_reason,
            .reflectance = amount,
        };
    }
    return ReflectionCompositePlan{
        .mode = ReflectionCompositeMode::disabled,
        .fallback_reason = reflection_plan.skip_reason,
    };
}

std::array<float, 3> composite_reflection_or_fallback(
    std::array<float, 3> base_color,
    std::array<float, 3> hardware_reflection_color,
    std::array<float, 3> environment_reflection_color,
    const ReflectionCompositePlan& plan) noexcept
{
    switch (plan.mode) {
    case ReflectionCompositeMode::hardware_rt:
        return blend_reflection(
            base_color, hardware_reflection_color, plan.reflectance);
    case ReflectionCompositeMode::environment_fallback:
        return blend_reflection(
            base_color, environment_reflection_color, plan.reflectance);
    case ReflectionCompositeMode::disabled:
        return base_color;
    }
    return base_color;
}

} // namespace lg::rt
