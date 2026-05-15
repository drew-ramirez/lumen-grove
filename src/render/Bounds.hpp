#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::render {

struct SphereBounds {
    glm::vec3 center{0.0F, 0.0F, 0.0F};
    float radius{1.0F};
};

[[nodiscard]] SphereBounds sphere_from_vec4(glm::vec4 packed) noexcept;
[[nodiscard]] SphereBounds transform_bounds(SphereBounds local_bounds,
                                            const glm::mat4& transform);

} // namespace lg::render
