#include "raytracing_cpu/Bvh.hpp"

#include <algorithm>
#include <cstddef>
#include <numeric>

#include <glm/common.hpp>

namespace lg::raycpu {
namespace {

[[nodiscard]] Aabb empty_bounds() noexcept
{
    return Aabb{
        .min = glm::vec3{std::numeric_limits<float>::infinity()},
        .max = glm::vec3{-std::numeric_limits<float>::infinity()},
    };
}

[[nodiscard]] Aabb primitive_bounds(std::span<const Triangle> triangles,
                                    std::span<const std::uint32_t> indices)
{
    auto bounds = empty_bounds();
    for (const auto index : indices) {
        bounds = merge_aabb(bounds, triangle_bounds(triangles[index]));
    }
    return bounds;
}

[[nodiscard]] Aabb centroid_bounds(std::span<const Triangle> triangles,
                                   std::span<const std::uint32_t> indices)
{
    auto bounds = empty_bounds();
    for (const auto index : indices) {
        const glm::vec3 centroid = triangle_centroid(triangles[index]);
        bounds.min = glm::min(bounds.min, centroid);
        bounds.max = glm::max(bounds.max, centroid);
    }
    return bounds;
}

[[nodiscard]] int largest_axis(glm::vec3 extent) noexcept
{
    if (extent.x >= extent.y && extent.x >= extent.z) {
        return 0;
    }
    if (extent.y >= extent.z) {
        return 1;
    }
    return 2;
}

std::uint32_t build_node(Bvh& bvh,
                         std::span<const Triangle> triangles,
                         std::uint32_t first,
                         std::uint32_t count,
                         std::uint32_t max_leaf_size)
{
    const std::uint32_t node_index =
        static_cast<std::uint32_t>(bvh.nodes.size());
    auto current_indices =
        std::span{bvh.primitive_indices}.subspan(first, count);
    BvhNode node{
        .bounds = primitive_bounds(triangles, current_indices),
    };
    bvh.nodes.push_back(node);

    if (count <= max_leaf_size) {
        bvh.nodes[node_index].first_primitive = first;
        bvh.nodes[node_index].primitive_count = count;
        return node_index;
    }

    const Aabb centroids = centroid_bounds(triangles, current_indices);
    const int axis = largest_axis(centroids.max - centroids.min);
    const auto middle =
        current_indices.begin() + static_cast<std::ptrdiff_t>(count / 2U);
    std::nth_element(current_indices.begin(),
                     middle,
                     current_indices.end(),
                     [triangles, axis](std::uint32_t lhs, std::uint32_t rhs) {
                         return triangle_centroid(triangles[lhs])[axis] <
                                triangle_centroid(triangles[rhs])[axis];
                     });

    const std::uint32_t left_count = count / 2U;
    const std::uint32_t right_count = count - left_count;
    bvh.nodes[node_index].left =
        build_node(bvh, triangles, first, left_count, max_leaf_size);
    bvh.nodes[node_index].right = build_node(
        bvh, triangles, first + left_count, right_count, max_leaf_size);
    return node_index;
}

} // namespace

Aabb merge_aabb(const Aabb& lhs, const Aabb& rhs) noexcept
{
    return Aabb{
        .min = glm::min(lhs.min, rhs.min),
        .max = glm::max(lhs.max, rhs.max),
    };
}

Bvh build_median_bvh(std::span<const Triangle> triangles,
                     std::uint32_t max_leaf_size)
{
    Bvh bvh{};
    if (triangles.empty()) {
        return bvh;
    }

    max_leaf_size = std::max(max_leaf_size, 1U);
    bvh.primitive_indices.resize(triangles.size());
    std::iota(bvh.primitive_indices.begin(), bvh.primitive_indices.end(), 0U);
    (void)build_node(bvh,
                     triangles,
                     0U,
                     static_cast<std::uint32_t>(triangles.size()),
                     max_leaf_size);
    return bvh;
}

std::optional<Hit> intersect_bruteforce(std::span<const Triangle> triangles,
                                        const Ray& ray) noexcept
{
    std::optional<Hit> best_hit{};
    float best_t = ray.t_max;
    for (const auto& triangle : triangles) {
        auto hit = intersect_triangle(ray, triangle);
        if (hit && hit->t < best_t) {
            best_t = hit->t;
            best_hit = hit;
        }
    }
    return best_hit;
}

std::optional<Hit> intersect_bvh(const Bvh& bvh,
                                 std::span<const Triangle> triangles,
                                 const Ray& ray) noexcept
{
    if (bvh.nodes.empty()) {
        return std::nullopt;
    }

    std::optional<Hit> best_hit{};
    float best_t = ray.t_max;
    std::vector<std::uint32_t> stack{0U};
    while (!stack.empty()) {
        const std::uint32_t node_index = stack.back();
        stack.pop_back();
        const auto& node = bvh.nodes[node_index];
        Ray bounds_ray = ray;
        bounds_ray.t_max = best_t;
        if (!intersect_aabb(bounds_ray, node.bounds)) {
            continue;
        }

        if (node.is_leaf()) {
            for (std::uint32_t i = 0; i < node.primitive_count; ++i) {
                const auto primitive_index =
                    bvh.primitive_indices[node.first_primitive + i];
                auto hit = intersect_triangle(ray, triangles[primitive_index]);
                if (hit && hit->t < best_t) {
                    best_t = hit->t;
                    best_hit = hit;
                }
            }
        } else {
            stack.push_back(node.left);
            stack.push_back(node.right);
        }
    }

    return best_hit;
}

} // namespace lg::raycpu
