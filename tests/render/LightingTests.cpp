#include "render/Lighting.hpp"
#include "scene/Scene.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>

#include <glm/geometric.hpp>

TEST_CASE("Light component defaults are renderer friendly",
          "[render][lighting]")
{
    const lg::render::DirectionalLight directional{};
    const lg::render::PointLight point{};

    REQUIRE(glm::length(directional.direction) > 0.0F);
    REQUIRE(directional.intensity == 1.0F);
    REQUIRE(directional.color.r == 1.0F);
    REQUIRE(point.radius == 3.0F);
    REQUIRE(point.intensity == 1.0F);
}

TEST_CASE("Demo scene owns default lights", "[scene][lighting]")
{
    const auto scene =
        lg::scene::create_demo_scene(lg::scene::SceneMeshHandles{});
    const auto gpu_data = scene.lighting_gpu_data();

    REQUIRE(scene.directional_light_count() == 1);
    REQUIRE(scene.point_light_count() == 2);
    REQUIRE(gpu_data.counts.x == 1);
    REQUIRE(gpu_data.counts.y == 2);
}

TEST_CASE("Lighting export clamps counts and invalid scalar values",
          "[render][lighting]")
{
    std::array<lg::render::DirectionalLight,
               lg::render::max_directional_lights + 1U>
        directional_lights{};
    std::array<lg::render::PointLight, lg::render::max_point_lights + 2U>
        point_lights{};

    directional_lights.front().direction = {};
    directional_lights.front().intensity = -4.0F;
    directional_lights.front().color = {-1.0F, 99.0F, 0.5F};
    point_lights.front().radius = -2.0F;
    point_lights.front().intensity = -3.0F;

    const auto gpu_data =
        lg::render::build_lighting_gpu_data(directional_lights, point_lights);

    REQUIRE(gpu_data.counts.x == lg::render::max_directional_lights);
    REQUIRE(gpu_data.counts.y == lg::render::max_point_lights);
    REQUIRE(gpu_data.directional_lights.front().direction_intensity.y == -1.0F);
    REQUIRE(gpu_data.directional_lights.front().direction_intensity.w == 0.0F);
    REQUIRE(gpu_data.directional_lights.front().color.r == 0.0F);
    REQUIRE(gpu_data.directional_lights.front().color.g == 64.0F);
    REQUIRE(gpu_data.point_lights.front().position_radius.w == 0.0F);
    REQUIRE(gpu_data.point_lights.front().color_intensity.w == 0.0F);
}

TEST_CASE("Generated BRDF LUT is reproducible RGBA8", "[render][lighting]")
{
    const auto lut = lg::render::create_brdf_lut_image(8);

    REQUIRE(lut.width == 8);
    REQUIRE(lut.height == 8);
    REQUIRE(lut.channels == 4);
    REQUIRE(lut.pixels.size() == 8U * 8U * 4U);
    REQUIRE(std::to_integer<int>(lut.pixels.at(3)) == 255);
}
