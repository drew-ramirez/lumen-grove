#pragma once

#ifndef GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#endif

#ifndef GLM_FORCE_RADIANS
#define GLM_FORCE_RADIANS
#endif

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace lg::math {

inline constexpr glm::vec3 world_up{0.0F, 1.0F, 0.0F};
inline constexpr glm::vec3 world_forward{0.0F, 0.0F, -1.0F};
inline constexpr glm::vec3 world_right{1.0F, 0.0F, 0.0F};

[[nodiscard]] inline glm::mat4
look_at_rh(const glm::vec3& eye, const glm::vec3& target, const glm::vec3& up)
{
    return glm::lookAtRH(eye, target, up);
}

[[nodiscard]] inline glm::mat4 vulkan_perspective_rh(float vertical_fov_radians,
                                                     float aspect,
                                                     float near_plane,
                                                     float far_plane)
{
    auto projection = glm::perspectiveRH_ZO(
        vertical_fov_radians, aspect, near_plane, far_plane);
    projection[1][1] *= -1.0F;
    return projection;
}

} // namespace lg::math
