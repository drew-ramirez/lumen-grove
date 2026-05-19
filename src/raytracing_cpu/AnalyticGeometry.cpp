#include "raytracing_cpu/AnalyticGeometry.hpp"

#include <glm/geometric.hpp>

#include <cmath>
#include <optional>

namespace lg::raycpu {
namespace {

[[nodiscard]] bool contains_t(const Ray& ray, float t) noexcept
{
    return t >= ray.t_min && t <= ray.t_max;
}

[[nodiscard]] std::optional<Hit> make_hit(const Ray& ray,
                                          float t,
                                          glm::vec3 normal,
                                          std::uint32_t primitive_id,
                                          std::uint32_t material_id) noexcept
{
    if (!contains_t(ray, t)) {
        return std::nullopt;
    }

    return Hit{
        .t = t,
        .position = ray.origin + (ray.direction * t),
        .normal = glm::normalize(normal),
        .primitive_id = primitive_id,
        .material_id = material_id,
    };
}

} // namespace

std::optional<Hit> intersect_sphere(const Ray& ray,
                                    const Sphere& sphere) noexcept
{
    if (sphere.radius <= 0.0F) {
        return std::nullopt;
    }

    const glm::vec3 oc = ray.origin - sphere.center;
    const float a = glm::dot(ray.direction, ray.direction);
    const float half_b = glm::dot(oc, ray.direction);
    const float c = glm::dot(oc, oc) - (sphere.radius * sphere.radius);
    const float discriminant = (half_b * half_b) - (a * c);
    if (discriminant < 0.0F || a <= 0.0F) {
        return std::nullopt;
    }

    const float sqrt_discriminant = std::sqrt(discriminant);
    const float first_root = (-half_b - sqrt_discriminant) / a;
    const float second_root = (-half_b + sqrt_discriminant) / a;
    const float t = contains_t(ray, first_root) ? first_root : second_root;

    const glm::vec3 position = ray.origin + (ray.direction * t);
    return make_hit(ray,
                    t,
                    (position - sphere.center) / sphere.radius,
                    sphere.primitive_id,
                    sphere.material_id);
}

std::optional<Hit> intersect_plane(const Ray& ray, const Plane& plane) noexcept
{
    constexpr float parallel_epsilon{0.000001F};
    const float normal_length_squared = glm::dot(plane.normal, plane.normal);
    if (normal_length_squared <= parallel_epsilon) {
        return std::nullopt;
    }

    const glm::vec3 normal = glm::normalize(plane.normal);
    const float denominator = glm::dot(ray.direction, normal);
    if (std::abs(denominator) <= parallel_epsilon) {
        return std::nullopt;
    }

    const float t = glm::dot(plane.point - ray.origin, normal) / denominator;
    return make_hit(ray, t, normal, plane.primitive_id, plane.material_id);
}

} // namespace lg::raycpu
