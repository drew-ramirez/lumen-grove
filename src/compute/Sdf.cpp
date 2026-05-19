#include "compute/Sdf.hpp"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace lg::compute {

SdfRaymarchSettings
clamp_sdf_raymarch_settings(SdfRaymarchSettings settings) noexcept
{
    settings.max_steps = std::clamp(settings.max_steps, 1U, 512U);
    settings.epsilon = std::clamp(settings.epsilon, 0.00001F, 0.1F);
    settings.max_distance = std::clamp(settings.max_distance, 0.1F, 1024.0F);
    settings.normal_epsilon =
        std::clamp(settings.normal_epsilon, settings.epsilon, 0.25F);
    return settings;
}

SdfPreviewStats
make_sdf_preview_stats(VkExtent2D extent,
                       const SdfRaymarchSettings& settings) noexcept
{
    const auto clamped = clamp_sdf_raymarch_settings(settings);
    const DispatchExtent dispatch_extent{
        std::max(extent.width, 1U), std::max(extent.height, 1U), 1U};
    return SdfPreviewStats{
        .extent = VkExtent2D{dispatch_extent.x, dispatch_extent.y},
        .local_size = sdf_preview_local_size,
        .groups = make_dispatch_groups(dispatch_extent, sdf_preview_local_size),
        .max_steps = clamped.max_steps,
        .epsilon = clamped.epsilon,
    };
}

float sdf_sphere(glm::vec3 point, glm::vec3 center, float radius) noexcept
{
    return glm::length(point - center) - std::max(radius, 0.0F);
}

float sdf_box(glm::vec3 point, glm::vec3 center, glm::vec3 half_extent) noexcept
{
    const auto q =
        glm::abs(point - center) - glm::max(half_extent, glm::vec3{});
    return glm::length(glm::max(q, glm::vec3{})) +
           std::min(std::max(q.x, std::max(q.y, q.z)), 0.0F);
}

float sdf_smooth_union(float distance_a, float distance_b, float blend) noexcept
{
    const float k = std::max(blend, 0.00001F);
    const float h =
        std::clamp(0.5F + 0.5F * (distance_b - distance_a) / k, 0.0F, 1.0F);
    return std::lerp(distance_b, distance_a, h) - k * h * (1.0F - h);
}

SdfHit raymarch_sphere_reference(const SdfRay& ray,
                                 glm::vec3 center,
                                 float radius,
                                 const SdfRaymarchSettings& settings) noexcept
{
    const auto clamped = clamp_sdf_raymarch_settings(settings);
    const auto direction = glm::length(ray.direction) > 0.000001F
                               ? glm::normalize(ray.direction)
                               : glm::vec3{0.0F, 0.0F, -1.0F};
    float traveled = 0.0F;
    for (std::uint32_t step = 0; step < clamped.max_steps; ++step) {
        const auto position = ray.origin + direction * traveled;
        const float distance = sdf_sphere(position, center, radius);
        if (distance <= clamped.epsilon) {
            return SdfHit{
                .hit = true,
                .steps = step + 1U,
                .distance = traveled,
                .position = position,
            };
        }
        traveled += distance;
        if (traveled > clamped.max_distance) {
            break;
        }
    }
    return SdfHit{
        .hit = false, .steps = clamped.max_steps, .distance = traveled};
}

} // namespace lg::compute
