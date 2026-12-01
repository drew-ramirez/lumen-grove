#include "render/ShadowConfig.hpp"

#include "core/Math.hpp"

#include <algorithm>
#include <cmath>

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/geometric.hpp>

namespace lg::render {
namespace {

[[nodiscard]] glm::mat4 shadow_projection()
{
    constexpr float bounds = 8.0F;
    constexpr float near_plane = 0.1F;
    constexpr float far_plane = 24.0F;
    return glm::orthoRH_ZO(
        -bounds, bounds, -bounds, bounds, far_plane, near_plane);
}

[[nodiscard]] glm::mat4 directional_light_view_projection(glm::vec3 direction)
{
    if (glm::length(direction) < 0.0001F) {
        direction = {-0.4F, -1.0F, -0.3F};
    }
    direction = glm::normalize(direction);
    const glm::vec3 target{0.0F, 0.0F, 0.0F};
    const glm::vec3 eye = target - direction * 10.0F;
    const glm::vec3 up = std::abs(glm::dot(direction, math::world_up)) > 0.95F
                             ? math::world_right
                             : math::world_up;

    return shadow_projection() * math::look_at_rh(eye, target, up);
}

} // namespace

std::uint32_t clamp_shadow_resolution(std::uint32_t resolution) noexcept
{
    return std::clamp(resolution, min_shadow_resolution, max_shadow_resolution);
}

ShadowGpuData
shadow_gpu_data(std::span<const DirectionalLight> directional_lights,
                const ShadowSettings& settings)
{
    const glm::vec3 direction = directional_lights.empty()
                                    ? glm::vec3{-0.4F, -1.0F, -0.3F}
                                    : directional_lights.front().direction;
    return ShadowGpuData{
        .light_view_projection = directional_light_view_projection(direction),
        .parameters =
            glm::vec4{
                settings.enabled ? 1.0F : 0.0F,
                std::max(settings.depth_bias, 0.0F),
                0.0F,
                0.0F,
            },
    };
}

} // namespace lg::render
