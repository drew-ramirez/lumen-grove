#pragma once

#include <cstdint>

#include <glm/vec3.hpp>

namespace lg::compute {

struct SdfRaymarchSettings {
    std::uint32_t max_steps{96U};
    float epsilon{0.001F};
    float max_distance{64.0F};
    float normal_epsilon{0.002F};
};

struct SdfRay {
    glm::vec3 origin{0.0F, 0.0F, 4.0F};
    glm::vec3 direction{0.0F, 0.0F, -1.0F};
};

struct SdfHit {
    bool hit{false};
    std::uint32_t steps{0U};
    float distance{0.0F};
    glm::vec3 position{};
};

[[nodiscard]] SdfRaymarchSettings
clamp_sdf_raymarch_settings(SdfRaymarchSettings settings) noexcept;
[[nodiscard]] float
sdf_sphere(glm::vec3 point, glm::vec3 center, float radius) noexcept;
[[nodiscard]] float
sdf_box(glm::vec3 point, glm::vec3 center, glm::vec3 half_extent) noexcept;
[[nodiscard]] float
sdf_smooth_union(float distance_a, float distance_b, float blend) noexcept;
[[nodiscard]] SdfHit
raymarch_sphere_reference(const SdfRay& ray,
                          glm::vec3 center,
                          float radius,
                          const SdfRaymarchSettings& settings) noexcept;

} // namespace lg::compute
