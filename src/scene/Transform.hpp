#pragma once

#include <glm/ext/quaternion_float.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace lg::scene {

struct Transform {
    glm::vec3 translation{0.0F, 0.0F, 0.0F};
    glm::vec3 scale{1.0F, 1.0F, 1.0F};
    glm::vec3 rotation_axis{0.0F, 1.0F, 0.0F};
    float rotation_radians{0.0F};
    glm::quat orientation{1.0F, 0.0F, 0.0F, 0.0F};
};

[[nodiscard]] glm::mat4 local_matrix(const Transform& transform);

} // namespace lg::scene
