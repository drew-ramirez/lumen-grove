#pragma once

#include "raytracing_cpu/Triangle.hpp"

#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace lg::raycpu {

inline constexpr std::uint32_t invalid_bvh_node{
    std::numeric_limits<std::uint32_t>::max()};

struct BvhNode {
    Aabb bounds{};
    std::uint32_t left{invalid_bvh_node};
    std::uint32_t right{invalid_bvh_node};
    std::uint32_t first_primitive{0U};
    std::uint32_t primitive_count{0U};

    [[nodiscard]] bool is_leaf() const noexcept
    {
        return primitive_count > 0U;
    }
};

struct Bvh {
    std::vector<BvhNode> nodes{};
    std::vector<std::uint32_t> primitive_indices{};
};

[[nodiscard]] Aabb merge_aabb(const Aabb& lhs, const Aabb& rhs) noexcept;
[[nodiscard]] Bvh build_median_bvh(std::span<const Triangle> triangles,
                                   std::uint32_t max_leaf_size = 2U);
[[nodiscard]] std::optional<Hit>
intersect_bvh(const Bvh& bvh,
              std::span<const Triangle> triangles,
              const Ray& ray) noexcept;
[[nodiscard]] std::optional<Hit>
intersect_bruteforce(std::span<const Triangle> triangles,
                     const Ray& ray) noexcept;

} // namespace lg::raycpu
