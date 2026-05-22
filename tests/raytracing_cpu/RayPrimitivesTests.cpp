#include "raytracing_cpu/AnalyticGeometry.hpp"
#include "raytracing_cpu/Ray.hpp"
#include "render/Camera.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

TEST_CASE("Ray CPU rays normalize direction and keep epsilon interval",
          "[raytracing-cpu][ray]")
{
    const auto ray =
        lg::raycpu::make_ray({0.0F, 1.0F, 2.0F}, {0.0F, 0.0F, -4.0F});

    REQUIRE(ray.origin.x == Catch::Approx(0.0F));
    REQUIRE(ray.origin.y == Catch::Approx(1.0F));
    REQUIRE(ray.origin.z == Catch::Approx(2.0F));
    REQUIRE(glm::length(ray.direction) == Catch::Approx(1.0F));
    REQUIRE(ray.direction.z == Catch::Approx(-1.0F));
    REQUIRE(ray.t_min == Catch::Approx(lg::raycpu::default_ray_t_min));
    REQUIRE(ray.t_max > 1.0e30F);
}

TEST_CASE("Ray CPU camera rays match renderer camera basis",
          "[raytracing-cpu][ray][camera]")
{
    const lg::Camera default_camera{};
    const auto center_ray = lg::raycpu::make_camera_ray(
        default_camera, lg::raycpu::CameraRasterSample{0U, 0U, 1U, 1U});

    REQUIRE(center_ray.origin.z == Catch::Approx(default_camera.position.z));
    REQUIRE(center_ray.direction.x == Catch::Approx(0.0F).margin(0.0001F));
    REQUIRE(center_ray.direction.y == Catch::Approx(0.0F).margin(0.0001F));
    REQUIRE(center_ray.direction.z == Catch::Approx(-1.0F).margin(0.0001F));

    lg::Camera yawed_camera{};
    yawed_camera.yaw_radians = glm::half_pi<float>();

    const auto yawed_ray = lg::raycpu::make_camera_ray(
        yawed_camera, lg::raycpu::CameraRasterSample{1U, 1U, 3U, 3U});

    REQUIRE(yawed_ray.direction.x == Catch::Approx(1.0F).margin(0.0001F));
    REQUIRE(yawed_ray.direction.z == Catch::Approx(0.0F).margin(0.0001F));
}

TEST_CASE("Ray CPU sphere intersections report nearest valid hit",
          "[raytracing-cpu][sphere]")
{
    const lg::raycpu::Sphere sphere{
        .center = {0.0F, 0.0F, 0.0F},
        .radius = 1.0F,
        .primitive_id = 7U,
        .material_id = 3U,
    };

    const auto hit = lg::raycpu::intersect_sphere(
        lg::raycpu::make_ray({0.0F, 0.0F, 3.0F}, {0.0F, 0.0F, -2.0F}), sphere);
    const auto miss = lg::raycpu::intersect_sphere(
        lg::raycpu::make_ray({0.0F, 2.0F, 3.0F}, {0.0F, 0.0F, -1.0F}), sphere);
    const auto inside_hit = lg::raycpu::intersect_sphere(
        lg::raycpu::make_ray({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}), sphere);

    REQUIRE(hit.has_value());
    REQUIRE(hit->t == Catch::Approx(2.0F));
    REQUIRE(hit->position.z == Catch::Approx(1.0F));
    REQUIRE(hit->normal.z == Catch::Approx(1.0F));
    REQUIRE(hit->primitive_id == 7U);
    REQUIRE(hit->material_id == 3U);
    REQUIRE_FALSE(miss.has_value());
    REQUIRE(inside_hit.has_value());
    REQUIRE(inside_hit->t == Catch::Approx(1.0F));
}

TEST_CASE("Ray CPU plane intersections respect ray epsilon and parallel rays",
          "[raytracing-cpu][plane]")
{
    const lg::raycpu::Plane plane{
        .point = {0.0F, 0.0F, 0.0F},
        .normal = {0.0F, 1.0F, 0.0F},
        .primitive_id = 9U,
        .material_id = 4U,
    };

    const auto hit = lg::raycpu::intersect_plane(
        lg::raycpu::make_ray({0.0F, 2.0F, 0.0F}, {0.0F, -1.0F, 0.0F}), plane);
    const auto self_hit = lg::raycpu::intersect_plane(
        lg::raycpu::make_ray({0.0F, 0.0001F, 0.0F}, {0.0F, -1.0F, 0.0F}),
        plane);
    const auto parallel = lg::raycpu::intersect_plane(
        lg::raycpu::make_ray({0.0F, 2.0F, 0.0F}, {1.0F, 0.0F, 0.0F}), plane);

    REQUIRE(hit.has_value());
    REQUIRE(hit->t == Catch::Approx(2.0F));
    REQUIRE(hit->normal.y == Catch::Approx(1.0F));
    REQUIRE(hit->primitive_id == 9U);
    REQUIRE(hit->material_id == 4U);
    REQUIRE_FALSE(self_hit.has_value());
    REQUIRE_FALSE(parallel.has_value());
}
