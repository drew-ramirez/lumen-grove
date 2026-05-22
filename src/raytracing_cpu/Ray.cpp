#include "raytracing_cpu/Ray.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>

namespace lg::raycpu {
namespace {

[[nodiscard]] glm::vec3 normalize_or_forward(glm::vec3 direction) noexcept
{
    constexpr float min_length_squared{0.00000001F};
    if (glm::dot(direction, direction) <= min_length_squared) {
        return {0.0F, 0.0F, -1.0F};
    }
    return glm::normalize(direction);
}

} // namespace

Ray make_ray(glm::vec3 origin,
             glm::vec3 direction,
             float t_min,
             float t_max) noexcept
{
    return Ray{
        .origin = origin,
        .t_min = t_min,
        .direction = normalize_or_forward(direction),
        .t_max = std::max(t_min, t_max),
    };
}

Ray make_camera_ray(const Camera& camera, CameraRasterSample sample) noexcept
{
    const auto basis = camera_basis(camera);
    const auto width = std::max(sample.width, 1U);
    const auto height = std::max(sample.height, 1U);
    const float aspect_ratio =
        static_cast<float>(width) / static_cast<float>(height);
    const float ndc_x = ((static_cast<float>(sample.pixel_x) + 0.5F) /
                         static_cast<float>(width)) *
                            2.0F -
                        1.0F;
    const float ndc_y = 1.0F - ((static_cast<float>(sample.pixel_y) + 0.5F) /
                                static_cast<float>(height)) *
                                   2.0F;
    const float half_height = glm::tan(camera.vertical_fov_radians * 0.5F);
    const float half_width = half_height * aspect_ratio;

    return make_ray(camera.position,
                    basis.forward + (basis.right * ndc_x * half_width) +
                        (basis.up * ndc_y * half_height));
}

} // namespace lg::raycpu
