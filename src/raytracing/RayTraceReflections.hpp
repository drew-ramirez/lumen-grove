#pragma once

#include "raytracing/RayTracePrimary.hpp"

#include <array>
#include <string>

#include <glm/vec3.hpp>

namespace lg::rt {

struct ReflectionRay {
    glm::vec3 origin{0.0F};
    glm::vec3 direction{0.0F, 0.0F, 1.0F};
    float t_min{0.001F};
    float t_max{100.0F};
    float roughness{0.0F};
};

struct ReflectionRayPlan {
    bool should_trace{false};
    std::string skip_reason{};
    ReflectionRay ray{};
};

enum class ReflectionCompositeMode {
    disabled,
    hardware_rt,
    environment_fallback,
};

struct ReflectionCompositePlan {
    ReflectionCompositeMode mode{ReflectionCompositeMode::disabled};
    std::string fallback_reason{};
    float reflectance{0.0F};
};

[[nodiscard]] ReflectionRay make_reflection_ray(glm::vec3 hit_position,
                                                glm::vec3 incoming_direction,
                                                glm::vec3 normal,
                                                float roughness,
                                                float max_distance) noexcept;
[[nodiscard]] ReflectionRayPlan
plan_reflection_ray_trace(const PrimaryVisibilityDispatch& primary_dispatch,
                          const RayTracingPipelinePlan& pipeline_plan,
                          ReflectionRay ray);
[[nodiscard]] std::array<float, 3>
blend_reflection(std::array<float, 3> base_color,
                 std::array<float, 3> reflected_color,
                 float reflectance) noexcept;
[[nodiscard]] ReflectionCompositePlan
plan_reflection_composite(const ReflectionRayPlan& reflection_plan,
                          bool allow_environment_fallback,
                          float reflectance) noexcept;
[[nodiscard]] std::array<float, 3> composite_reflection_or_fallback(
    std::array<float, 3> base_color,
    std::array<float, 3> hardware_reflection_color,
    std::array<float, 3> environment_reflection_color,
    const ReflectionCompositePlan& plan) noexcept;

} // namespace lg::rt
