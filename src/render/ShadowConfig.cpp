#include "render/ShadowConfig.hpp"

#include "core/Math.hpp"

#include <algorithm>
#include <cmath>

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_access.hpp>
#include <glm/vec2.hpp>

namespace lg::render {
namespace {

struct LightBounds {
    glm::vec3 min;
    glm::vec3 max;
};

[[nodiscard]] glm::mat4 directional_light_view(glm::vec3 direction)
{
    const auto length = glm::length(direction);
    if (!std::isfinite(length) || length < 0.0001F) {
        direction = {-0.4F, -1.0F, -0.3F};
    }
    direction = glm::normalize(direction);
    const glm::vec3 target{0.0F, 0.0F, 0.0F};
    const glm::vec3 up = std::abs(glm::dot(direction, math::world_up)) > 0.95F
                             ? math::world_right
                             : math::world_up;

    return math::look_at_rh(target, direction, up);
}

[[nodiscard]] bool finite(glm::vec3 position) noexcept
{
    return std::isfinite(position.x) && std::isfinite(position.y) &&
           std::isfinite(position.z);
}

[[nodiscard]] LightBounds scene_light_bounds(const glm::mat4& light_view,
                                             std::span<const DrawPacket> draws)
{
    LightBounds bounds{};
    bool found_bounds = false;
    for (const auto& draw : draws) {
        if (!draw.mesh_handle && draw.mesh == nullptr) {
            continue;
        }
        const auto to_light = light_view * draw.model;
        const auto sphere = draw.local_bounds_sphere;
        const auto center =
            glm::vec3{to_light * glm::vec4{glm::vec3{sphere}, 1.0F}};
        const glm::vec3 extents =
            std::max(sphere.w, 0.0F) *
            glm::vec3{glm::length(glm::vec3{glm::row(to_light, 0)}),
                      glm::length(glm::vec3{glm::row(to_light, 1)}),
                      glm::length(glm::vec3{glm::row(to_light, 2)})};
        if (!finite(center) || !finite(extents)) {
            continue;
        }
        const auto min = center - extents;
        const auto max = center + extents;
        bounds.min = found_bounds ? glm::min(bounds.min, min) : min;
        bounds.max = found_bounds ? glm::max(bounds.max, max) : max;
        found_bounds = true;
    }
    if (found_bounds) {
        const float padding =
            std::max(0.1F, (bounds.max.z - bounds.min.z) * 0.05F);
        bounds.min.z -= padding;
        bounds.max.z += padding;
        return bounds;
    }
    return {{-8.0F, -8.0F, -14.0F}, {8.0F, 8.0F, 9.9F}};
}

} // namespace

std::uint32_t clamp_shadow_resolution(std::uint32_t resolution) noexcept
{
    return std::clamp(resolution, min_shadow_resolution, max_shadow_resolution);
}

ShadowGpuData
shadow_gpu_data(std::span<const DirectionalLight> directional_lights,
                const ShadowSettings& settings,
                std::span<const DrawPacket> draws,
                std::uint32_t resolution)
{
    const glm::vec3 direction = directional_lights.empty()
                                    ? glm::vec3{-0.4F, -1.0F, -0.3F}
                                    : directional_lights.front().direction;
    const auto light_view = directional_light_view(direction);
    const auto bounds = scene_light_bounds(light_view, draws);
    const float texel_count =
        static_cast<float>(clamp_shadow_resolution(resolution));
    // Leave room for the filter footprint and the snapped center.
    const auto span =
        glm::max(glm::vec2{bounds.max - bounds.min}, glm::vec2{0.2F});
    const auto texel = span / (texel_count - 4.0F);
    const auto center = glm::vec2{(bounds.min + bounds.max) * 0.5F};
    const auto snapped = glm::round(center / texel) * texel;
    const auto half_extent = texel * (0.5F * texel_count);
    const auto projection = glm::orthoRH_ZO(snapped.x - half_extent.x,
                                            snapped.x + half_extent.x,
                                            snapped.y - half_extent.y,
                                            snapped.y + half_extent.y,
                                            -bounds.min.z,
                                            -bounds.max.z);
    return ShadowGpuData{
        .light_view_projection = projection * light_view,
        .parameters =
            glm::vec4{
                settings.enabled ? 1.0F : 0.0F,
                std::max(settings.depth_bias, 0.0F),
                std::max(settings.normal_bias_texels, 0.0F) *
                    std::max(texel.x, texel.y),
                std::max(settings.slope_bias, 0.0F),
            },
    };
}

} // namespace lg::render
