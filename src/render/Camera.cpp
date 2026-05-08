#include "render/Camera.hpp"

#include "core/Math.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

namespace lg {

CameraBasis camera_basis(const Camera& camera)
{
    const float cos_pitch = glm::cos(camera.pitch_radians);
    const glm::vec3 forward{
        glm::sin(camera.yaw_radians) * cos_pitch,
        glm::sin(camera.pitch_radians),
        -glm::cos(camera.yaw_radians) * cos_pitch,
    };

    const auto normalized_forward = glm::normalize(forward);
    const auto right =
        glm::normalize(glm::cross(normalized_forward, math::world_up));
    const auto up = glm::normalize(glm::cross(right, normalized_forward));

    return CameraBasis{
        .forward = normalized_forward,
        .right = right,
        .up = up,
    };
}

glm::mat4 camera_view_matrix(const Camera& camera)
{
    const auto basis = camera_basis(camera);
    return math::look_at_rh(
        camera.position, camera.position + basis.forward, basis.up);
}

glm::mat4 camera_projection_matrix(const Camera& camera, float aspect_ratio)
{
    return math::vulkan_perspective_rh(camera.vertical_fov_radians,
                                       aspect_ratio,
                                       camera.near_plane,
                                       camera.far_plane);
}

} // namespace lg
