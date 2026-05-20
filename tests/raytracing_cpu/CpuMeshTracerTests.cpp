#include "raytracing_cpu/Bvh.hpp"
#include "raytracing_cpu/CpuMeshTracer.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("CPU mesh tracer uses BVH hits that match brute force",
          "[raytracing-cpu][mesh][bvh]")
{
    const auto scene = lg::raycpu::make_default_mesh_scene();
    const auto bvh = lg::raycpu::build_median_bvh(scene.triangles, 1U);
    const auto ray = lg::raycpu::make_camera_ray(
        scene.camera,
        lg::raycpu::CameraRasterSample{
            .pixel_x = 8U, .pixel_y = 6U, .width = 16U, .height = 12U});

    const auto brute_force =
        lg::raycpu::intersect_bruteforce(scene.triangles, ray);
    const auto accelerated =
        lg::raycpu::intersect_bvh(bvh, scene.triangles, ray);

    REQUIRE(brute_force.has_value());
    REQUIRE(accelerated.has_value());
    REQUIRE(brute_force->primitive_id == accelerated->primitive_id);
}

TEST_CASE("CPU mesh tracer renders deterministic BVH image",
          "[raytracing-cpu][mesh][image]")
{
    const auto scene = lg::raycpu::make_default_mesh_scene();
    const auto first = lg::raycpu::render_mesh_scene_bvh(
        scene, lg::raycpu::CpuRenderSettings{.width = 16U, .height = 12U});
    const auto second = lg::raycpu::render_mesh_scene_bvh(
        scene, lg::raycpu::CpuRenderSettings{.width = 16U, .height = 12U});

    REQUIRE(first.width == 16U);
    REQUIRE(first.height == 12U);
    REQUIRE(first.pixels == second.pixels);
    REQUIRE(first.at(8U, 6U) != first.at(0U, 0U));
}
