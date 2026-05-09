#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>
#include <glm/vec3.hpp>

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

} // namespace lg
