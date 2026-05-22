#pragma once

#include "raytracing_cpu/Ray.hpp"

#include <cstdint>
#include <optional>

#include <glm/vec3.hpp>

namespace lg::raycpu {

struct Sphere {
    glm::vec3 center{0.0F};
    float radius{1.0F};
    std::uint32_t primitive_id{0U};
    std::uint32_t material_id{0U};
};

struct Plane {
    glm::vec3 point{0.0F};
    glm::vec3 normal{0.0F, 1.0F, 0.0F};
    std::uint32_t primitive_id{0U};
    std::uint32_t material_id{0U};
};

[[nodiscard]] std::optional<Hit>
intersect_sphere(const Ray& ray, const Sphere& sphere) noexcept;
[[nodiscard]] std::optional<Hit> intersect_plane(const Ray& ray,
                                                 const Plane& plane) noexcept;

} // namespace lg::raycpu
