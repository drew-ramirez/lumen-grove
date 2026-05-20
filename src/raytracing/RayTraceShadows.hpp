#pragma once

#include "raytracing/RayTracePrimary.hpp"

#include <array>
#include <string>

#include <glm/vec3.hpp>

namespace lg::rt {

struct ShadowRay {
    glm::vec3 origin{0.0F};
    glm::vec3 direction{0.0F, -1.0F, 0.0F};
    float t_min{0.001F};
    float t_max{1.0F};
};

struct ShadowRayPlan {
    bool should_trace{false};
    std::string skip_reason{};
    ShadowRay ray{};
};

[[nodiscard]] ShadowRay make_shadow_ray(glm::vec3 hit_position,
                                        glm::vec3 light_direction,
                                        float max_distance) noexcept;
[[nodiscard]] ShadowRayPlan
plan_shadow_ray_trace(const PrimaryVisibilityDispatch& primary_dispatch,
                      const RayTracingPipelinePlan& pipeline_plan,
                      ShadowRay ray);
[[nodiscard]] float hard_shadow_visibility(bool occluded) noexcept;
[[nodiscard]] std::array<float, 3>
apply_hard_shadow(std::array<float, 3> base_color,
                  float visibility,
                  float ambient_floor = 0.2F) noexcept;

} // namespace lg::rt
