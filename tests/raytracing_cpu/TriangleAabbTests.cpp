#include "raytracing_cpu/Triangle.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE(
    "CPU ray AABB intersection handles hit miss inside and parallel slabs",
    "[raytracing-cpu][aabb]")
{
    const auto bounds =
        lg::raycpu::make_aabb({-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F});

    const auto hit = lg::raycpu::intersect_aabb(
        lg::raycpu::make_ray({0.0F, 0.0F, 3.0F}, {0.0F, 0.0F, -1.0F}), bounds);
    const auto inside = lg::raycpu::intersect_aabb(
        lg::raycpu::make_ray({0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}), bounds);
    const auto parallel_miss = lg::raycpu::intersect_aabb(
        lg::raycpu::make_ray({2.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F}), bounds);

    REQUIRE(hit.has_value());
    REQUIRE(hit->t_enter == Catch::Approx(2.0F));
    REQUIRE(hit->t_exit == Catch::Approx(4.0F));
    REQUIRE(inside.has_value());
    REQUIRE(inside->t_enter == Catch::Approx(lg::raycpu::default_ray_t_min));
    REQUIRE(inside->t_exit == Catch::Approx(1.0F));
    REQUIRE_FALSE(parallel_miss.has_value());
}

TEST_CASE(
    "CPU ray triangle intersection handles front back miss and degenerates",
    "[raytracing-cpu][triangle]")
{
    const lg::raycpu::Triangle triangle{
        .p0 = {-1.0F, -1.0F, 0.0F},
        .p1 = {1.0F, -1.0F, 0.0F},
        .p2 = {0.0F, 1.0F, 0.0F},
        .primitive_id = 12U,
        .material_id = 5U,
    };
    const lg::raycpu::Triangle degenerate{
        .p0 = {0.0F, 0.0F, 0.0F},
        .p1 = {1.0F, 0.0F, 0.0F},
        .p2 = {2.0F, 0.0F, 0.0F},
    };

    const auto front_hit = lg::raycpu::intersect_triangle(
        lg::raycpu::make_ray({0.0F, 0.0F, 2.0F}, {0.0F, 0.0F, -1.0F}),
        triangle);
    const auto back_hit = lg::raycpu::intersect_triangle(
        lg::raycpu::make_ray({0.0F, 0.0F, -2.0F}, {0.0F, 0.0F, 1.0F}),
        triangle);
    const auto miss = lg::raycpu::intersect_triangle(
        lg::raycpu::make_ray({2.0F, 2.0F, 2.0F}, {0.0F, 0.0F, -1.0F}),
        triangle);
    const auto degenerate_hit = lg::raycpu::intersect_triangle(
        lg::raycpu::make_ray({0.5F, 0.0F, 2.0F}, {0.0F, 0.0F, -1.0F}),
        degenerate);

    REQUIRE(front_hit.has_value());
    REQUIRE(front_hit->t == Catch::Approx(2.0F));
    REQUIRE(front_hit->normal.z == Catch::Approx(1.0F));
    REQUIRE(front_hit->primitive_id == 12U);
    REQUIRE(front_hit->material_id == 5U);
    REQUIRE(back_hit.has_value());
    REQUIRE(back_hit->normal.z == Catch::Approx(-1.0F));
    REQUIRE_FALSE(miss.has_value());
    REQUIRE_FALSE(degenerate_hit.has_value());
}
