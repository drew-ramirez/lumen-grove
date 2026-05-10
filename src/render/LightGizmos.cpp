#include "render/LightGizmos.hpp"

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

namespace lg::render {

ProjectedPoint project_world_to_screen(glm::vec3 world_position,
                                       const glm::mat4& view_projection,
                                       VkExtent2D extent) noexcept
{
    if (extent.width == 0 || extent.height == 0) {
        return {};
    }

    const glm::vec4 clip = view_projection * glm::vec4{world_position, 1.0F};
    if (clip.w <= 0.0001F) {
        return {};
    }

    const glm::vec3 ndc = glm::vec3{clip} / clip.w;
    const bool visible = ndc.x >= -1.0F && ndc.x <= 1.0F && ndc.y >= -1.0F &&
                         ndc.y <= 1.0F && ndc.z >= 0.0F && ndc.z <= 1.0F;
    return ProjectedPoint{
        .screen =
            {
                (ndc.x * 0.5F + 0.5F) * static_cast<float>(extent.width),
                (1.0F - (ndc.y * 0.5F + 0.5F)) *
                    static_cast<float>(extent.height),
            },
        .depth = ndc.z,
        .visible = visible,
    };
}

glm::vec3 directional_gizmo_anchor(glm::vec3 direction) noexcept
{
    const glm::vec3 fallback{0.0F, -1.0F, 0.0F};
    const glm::vec3 normalized =
        glm::length(direction) > 0.0001F ? glm::normalize(direction) : fallback;
    return -normalized * 2.0F;
}

} // namespace lg::render
