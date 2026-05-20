#include "raytracing_cpu/Bvh.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <vector>

namespace {

[[nodiscard]] std::vector<lg::raycpu::Triangle> make_test_triangles()
{
    return {
        lg::raycpu::Triangle{
            .p0 = {-1.0F, -1.0F, 0.0F},
            .p1 = {0.0F, -1.0F, 0.0F},
            .p2 = {-0.5F, 0.0F, 0.0F},
            .primitive_id = 1U,
        },
        lg::raycpu::Triangle{
            .p0 = {0.25F, -1.0F, -1.0F},
            .p1 = {1.25F, -1.0F, -1.0F},
            .p2 = {0.75F, 0.0F, -1.0F},
            .primitive_id = 2U,
        },
        lg::raycpu::Triangle{
            .p0 = {-0.25F, -0.5F, -2.0F},
            .p1 = {0.75F, -0.5F, -2.0F},
            .p2 = {0.25F, 0.5F, -2.0F},
            .primitive_id = 3U,
        },
    };
}

} // namespace

TEST_CASE("CPU median BVH stores leaves and primitive ranges",
          "[raytracing-cpu][bvh]")
{
    const auto triangles = make_test_triangles();
    const auto bvh = lg::raycpu::build_median_bvh(triangles, 1U);

    REQUIRE(bvh.nodes.size() == 5U);
    REQUIRE(bvh.primitive_indices.size() == triangles.size());
    REQUIRE_FALSE(bvh.nodes.front().is_leaf());
    REQUIRE(bvh.nodes.front().bounds.min.z == Catch::Approx(-2.0F));
    REQUIRE(bvh.nodes.front().bounds.max.x == Catch::Approx(1.25F));
}

TEST_CASE("CPU median BVH traversal matches brute force",
          "[raytracing-cpu][bvh]")
{
    const auto triangles = make_test_triangles();
    const auto bvh = lg::raycpu::build_median_bvh(triangles, 1U);
    const std::array rays{
        lg::raycpu::make_ray({-0.5F, -0.5F, 2.0F}, {0.0F, 0.0F, -1.0F}),
        lg::raycpu::make_ray({0.75F, -0.5F, 2.0F}, {0.0F, 0.0F, -1.0F}),
        lg::raycpu::make_ray({3.0F, 3.0F, 2.0F}, {0.0F, 0.0F, -1.0F}),
    };

    for (const auto& ray : rays) {
        const auto brute_force =
            lg::raycpu::intersect_bruteforce(triangles, ray);
        const auto accelerated = lg::raycpu::intersect_bvh(bvh, triangles, ray);
        REQUIRE(brute_force.has_value() == accelerated.has_value());
        if (brute_force) {
            REQUIRE(brute_force->primitive_id == accelerated->primitive_id);
            REQUIRE(brute_force->t == Catch::Approx(accelerated->t));
        }
    }
}
