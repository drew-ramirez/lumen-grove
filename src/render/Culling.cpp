#include "render/Culling.hpp"

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

namespace lg::render {
namespace {

[[nodiscard]] glm::vec4 row(const glm::mat4& matrix, int index)
{
    return glm::vec4{
        matrix[0][index], matrix[1][index], matrix[2][index], matrix[3][index]};
}

[[nodiscard]] FrustumPlane normalize_plane(glm::vec4 plane)
{
    const auto normal = glm::vec3{plane};
    const float length = glm::length(normal);
    if (length == 0.0F) {
        return FrustumPlane{.normal = glm::vec3{0.0F}};
    }
    return FrustumPlane{
        .normal = normal / length,
        .distance = plane.w / length,
    };
}

} // namespace

Frustum frustum_from_view_projection(const glm::mat4& matrix)
{
    const auto x = row(matrix, 0);
    const auto y = row(matrix, 1);
    const auto z = row(matrix, 2);
    const auto w = row(matrix, 3);
    return Frustum{
        .planes =
            {
                normalize_plane(w + x),
                normalize_plane(w - x),
                normalize_plane(w + y),
                normalize_plane(w - y),
                // Vulkan clip depth is bounded by zero and w.
                normalize_plane(z),
                normalize_plane(w - z),
            },
    };
}

bool intersects(const Frustum& frustum, SphereBounds bounds)
{
    for (const auto& plane : frustum.planes) {
        const float distance =
            glm::dot(plane.normal, bounds.center) + plane.distance;
        if (distance < -bounds.radius) {
            return false;
        }
    }
    return true;
}

std::vector<DrawPacket> cull_draw_packets(std::span<const DrawPacket> draws,
                                          const Frustum& frustum)
{
    std::vector<DrawPacket> visible{};
    visible.reserve(draws.size());
    for (const auto& draw : draws) {
        const auto bounds = transform_bounds(
            sphere_from_vec4(draw.local_bounds_sphere), draw.model);
        if (intersects(frustum, bounds)) {
            visible.push_back(draw);
        }
    }
    return visible;
}

} // namespace lg::render
