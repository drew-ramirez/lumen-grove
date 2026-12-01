#include "render/Camera.hpp"

#include "core/Math.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>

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
    return math::vulkan_reversed_perspective_rh(camera.vertical_fov_radians,
                                                aspect_ratio,
                                                camera.near_plane,
                                                camera.far_plane);
}

CameraGpuData camera_gpu_data(const Camera& camera, float aspect_ratio)
{
    const auto view = camera_view_matrix(camera);
    const auto projection = camera_projection_matrix(camera, aspect_ratio);
    return CameraGpuData{
        .view = view,
        .projection = projection,
        .view_projection = projection * view,
        .camera_position =
            glm::vec4{
                camera.position.x, camera.position.y, camera.position.z, 1.0F},
    };
}

void update_fly_camera(Camera& camera,
                       const CameraControlState& input,
                       const CameraController& controller)
{
    if (input.look_enabled) {
        camera.yaw_radians +=
            input.mouse_delta_x * controller.mouse_sensitivity;
        camera.pitch_radians -=
            input.mouse_delta_y * controller.mouse_sensitivity;
        camera.pitch_radians = std::clamp(camera.pitch_radians,
                                          -controller.pitch_limit_radians,
                                          controller.pitch_limit_radians);
    }

    const auto basis = camera_basis(camera);
    glm::vec3 movement{0.0F};
    if (input.move_forward) {
        movement += basis.forward;
    }
    if (input.move_backward) {
        movement -= basis.forward;
    }
    if (input.move_right) {
        movement += basis.right;
    }
    if (input.move_left) {
        movement -= basis.right;
    }
    if (input.move_up) {
        movement += math::world_up;
    }
    if (input.move_down) {
        movement -= math::world_up;
    }

    if (glm::length(movement) > 0.0001F) {
        camera.position += glm::normalize(movement) * controller.move_speed *
                           input.delta_seconds;
    }
}

} // namespace lg
