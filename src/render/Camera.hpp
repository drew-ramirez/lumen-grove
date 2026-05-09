#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg {

struct CameraBasis {
    glm::vec3 forward{0.0F, 0.0F, -1.0F};
    glm::vec3 right{1.0F, 0.0F, 0.0F};
    glm::vec3 up{0.0F, 1.0F, 0.0F};
};

struct Camera {
    glm::vec3 position{0.0F, 0.0F, 3.0F};
    float yaw_radians{0.0F};
    float pitch_radians{0.0F};
    float vertical_fov_radians{1.0471975512F};
    float near_plane{0.1F};
    float far_plane{1000.0F};
};

struct CameraControlState {
    bool move_forward{false};
    bool move_backward{false};
    bool move_left{false};
    bool move_right{false};
    bool move_up{false};
    bool move_down{false};
    bool look_enabled{false};
    float mouse_delta_x{0.0F};
    float mouse_delta_y{0.0F};
    float delta_seconds{0.0F};
};

struct CameraController {
    float move_speed{3.0F};
    float mouse_sensitivity{0.0025F};
    float pitch_limit_radians{1.55334306F};
};

struct CameraGpuData {
    glm::mat4 view{1.0F};
    glm::mat4 projection{1.0F};
    glm::mat4 view_projection{1.0F};
    glm::vec4 camera_position{0.0F, 0.0F, 0.0F, 1.0F};
};

static_assert(sizeof(CameraGpuData) % 16 == 0);

[[nodiscard]] CameraBasis camera_basis(const Camera& camera);
[[nodiscard]] glm::mat4 camera_view_matrix(const Camera& camera);
[[nodiscard]] glm::mat4 camera_projection_matrix(const Camera& camera,
                                                 float aspect_ratio);
[[nodiscard]] CameraGpuData camera_gpu_data(const Camera& camera,
                                            float aspect_ratio);
void update_fly_camera(Camera& camera,
                       const CameraControlState& input,
                       const CameraController& controller = {});

} // namespace lg
