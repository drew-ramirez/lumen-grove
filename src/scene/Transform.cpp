#include "scene/Transform.hpp"

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

namespace lg::scene {

glm::mat4 local_matrix(const Transform& transform)
{
    const auto translation =
        glm::translate(glm::mat4{1.0F}, transform.translation);
    const auto axis = glm::length(transform.rotation_axis) > 0.0001F
                          ? glm::normalize(transform.rotation_axis)
                          : glm::vec3{0.0F, 1.0F, 0.0F};
    const auto rotation =
        glm::rotate(glm::mat4{1.0F}, transform.rotation_radians, axis);
    const auto scale = glm::scale(glm::mat4{1.0F}, transform.scale);
    return translation * glm::mat4_cast(transform.orientation) * rotation *
           scale;
}

} // namespace lg::scene
