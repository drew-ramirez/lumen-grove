#include "raytracing_cpu/Triangle.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include <glm/geometric.hpp>

namespace lg::raycpu {
namespace {

inline constexpr float intersection_epsilon{0.000001F};

[[nodiscard]] float component(glm::vec3 value, int axis) noexcept
{
    return value[axis];
}

} // namespace

Aabb make_aabb(glm::vec3 min, glm::vec3 max) noexcept
{
    return Aabb{
        .min = glm::min(min, max),
        .max = glm::max(min, max),
    };
}

Aabb triangle_bounds(const Triangle& triangle) noexcept
{
    const glm::vec3 min =
        glm::min(glm::min(triangle.p0, triangle.p1), triangle.p2);
    const glm::vec3 max =
        glm::max(glm::max(triangle.p0, triangle.p1), triangle.p2);
    return Aabb{.min = min, .max = max};
}

glm::vec3 triangle_centroid(const Triangle& triangle) noexcept
{
    return (triangle.p0 + triangle.p1 + triangle.p2) / 3.0F;
}

std::optional<AabbHit> intersect_aabb(const Ray& ray,
                                      const Aabb& bounds) noexcept
{
    float t_enter = ray.t_min;
    float t_exit = ray.t_max;

    for (int axis = 0; axis < 3; ++axis) {
        const float origin = component(ray.origin, axis);
        const float direction = component(ray.direction, axis);
        const float slab_min = component(bounds.min, axis);
        const float slab_max = component(bounds.max, axis);

        if (std::abs(direction) <= intersection_epsilon) {
            if (origin < slab_min || origin > slab_max) {
                return std::nullopt;
            }
            continue;
        }

        const float inverse_direction = 1.0F / direction;
        float t0 = (slab_min - origin) * inverse_direction;
        float t1 = (slab_max - origin) * inverse_direction;
        if (t0 > t1) {
            std::swap(t0, t1);
        }
        t_enter = std::max(t_enter, t0);
        t_exit = std::min(t_exit, t1);
        if (t_enter > t_exit) {
            return std::nullopt;
        }
    }

    return AabbHit{.t_enter = t_enter, .t_exit = t_exit};
}

std::optional<Hit> intersect_triangle(const Ray& ray,
                                      const Triangle& triangle) noexcept
{
    const glm::vec3 edge1 = triangle.p1 - triangle.p0;
    const glm::vec3 edge2 = triangle.p2 - triangle.p0;
    const glm::vec3 pvec = glm::cross(ray.direction, edge2);
    const float determinant = glm::dot(edge1, pvec);
    if (std::abs(determinant) <= intersection_epsilon) {
        return std::nullopt;
    }

    const float inverse_determinant = 1.0F / determinant;
    const glm::vec3 tvec = ray.origin - triangle.p0;
    const float u = glm::dot(tvec, pvec) * inverse_determinant;
    if (u < 0.0F || u > 1.0F) {
        return std::nullopt;
    }

    const glm::vec3 qvec = glm::cross(tvec, edge1);
    const float v = glm::dot(ray.direction, qvec) * inverse_determinant;
    if (v < 0.0F || (u + v) > 1.0F) {
        return std::nullopt;
    }

    const float t = glm::dot(edge2, qvec) * inverse_determinant;
    if (t < ray.t_min || t > ray.t_max) {
        return std::nullopt;
    }

    glm::vec3 normal = glm::normalize(glm::cross(edge1, edge2));
    if (glm::dot(normal, ray.direction) > 0.0F) {
        normal = -normal;
    }

    return Hit{
        .t = t,
        .position = ray.origin + ray.direction * t,
        .normal = normal,
        .primitive_id = triangle.primitive_id,
        .material_id = triangle.material_id,
    };
}

} // namespace lg::raycpu
