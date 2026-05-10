#pragma once

#include <volk.h>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace lg::render {

struct ProjectedPoint {
    glm::vec2 screen{};
    float depth{0.0F};
    bool visible{false};
};

[[nodiscard]] ProjectedPoint
project_world_to_screen(glm::vec3 world_position,
                        const glm::mat4& view_projection,
                        VkExtent2D extent) noexcept;

[[nodiscard]] glm::vec3 directional_gizmo_anchor(glm::vec3 direction) noexcept;

} // namespace lg::render
