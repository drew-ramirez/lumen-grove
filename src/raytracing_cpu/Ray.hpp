#pragma once

#include "render/Camera.hpp"

#include <cstdint>
#include <limits>

#include <glm/vec3.hpp>

namespace lg::raycpu {

inline constexpr float default_ray_t_min{0.001F};
inline constexpr std::uint32_t invalid_primitive_id{
    std::numeric_limits<std::uint32_t>::max()};

struct Ray {
    glm::vec3 origin{0.0F};
    float t_min{default_ray_t_min};
    glm::vec3 direction{0.0F, 0.0F, -1.0F};
    float t_max{std::numeric_limits<float>::infinity()};
};

struct Hit {
    float t{std::numeric_limits<float>::infinity()};
    glm::vec3 position{0.0F};
    glm::vec3 normal{0.0F, 1.0F, 0.0F};
    std::uint32_t primitive_id{invalid_primitive_id};
    std::uint32_t material_id{0U};
};

struct CameraRasterSample {
    std::uint32_t pixel_x{0U};
    std::uint32_t pixel_y{0U};
    std::uint32_t width{1U};
    std::uint32_t height{1U};
};

[[nodiscard]] Ray
make_ray(glm::vec3 origin,
         glm::vec3 direction,
         float t_min = default_ray_t_min,
         float t_max = std::numeric_limits<float>::infinity()) noexcept;
[[nodiscard]] Ray make_camera_ray(const Camera& camera,
                                  CameraRasterSample sample) noexcept;

} // namespace lg::raycpu
