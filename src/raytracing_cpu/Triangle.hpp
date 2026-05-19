#pragma once

#include "raytracing_cpu/Ray.hpp"

#include <cstdint>
#include <optional>

#include <glm/vec3.hpp>

namespace lg::raycpu {

struct Aabb {
    glm::vec3 min{0.0F};
    glm::vec3 max{0.0F};
};

struct AabbHit {
    float t_enter{0.0F};
    float t_exit{0.0F};
};

struct Triangle {
    glm::vec3 p0{0.0F};
    glm::vec3 p1{1.0F, 0.0F, 0.0F};
    glm::vec3 p2{0.0F, 1.0F, 0.0F};
    std::uint32_t primitive_id{0U};
    std::uint32_t material_id{0U};
};

[[nodiscard]] Aabb make_aabb(glm::vec3 min, glm::vec3 max) noexcept;
[[nodiscard]] Aabb triangle_bounds(const Triangle& triangle) noexcept;
[[nodiscard]] glm::vec3 triangle_centroid(const Triangle& triangle) noexcept;
[[nodiscard]] std::optional<AabbHit>
intersect_aabb(const Ray& ray, const Aabb& bounds) noexcept;
[[nodiscard]] std::optional<Hit>
intersect_triangle(const Ray& ray, const Triangle& triangle) noexcept;

} // namespace lg::raycpu
