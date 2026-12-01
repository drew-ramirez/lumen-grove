#include "render/IblBake.hpp"
#include "render/Lighting.hpp"
#include "scene/Scene.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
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

TEST_CASE("GGX BRDF integration preserves smooth reflections and loses energy "
          "with roughness",
          "[render][lighting]")
{
    constexpr std::uint32_t size = 16;
    const auto lut = lg::render::bake_ggx_brdf_lut(size);
    REQUIRE(lut.size() == size * size);
    REQUIRE(std::ranges::all_of(lut, [](glm::vec2 response) {
        return std::isfinite(response.x) && std::isfinite(response.y) &&
               response.x >= 0.0F && response.y >= 0.0F &&
               response.x + response.y <= 1.02F;
    }));
    REQUIRE(lut.at(size - 1).x == Catch::Approx(1.0F).margin(0.01F));
    REQUIRE(lut.back().x < 0.5F);
    REQUIRE(lut.front().y > lut.at(size - 1).y);
}

TEST_CASE("IBL preserves uniform sRGB radiance through both convolution paths",
          "[render][lighting]")
{
    lg::assets::CubemapImageData source{.size = 1};
    for (auto& face : source.faces) {
        face = lg::assets::ImageData{
            .width = 1,
            .height = 1,
            .channels = 4,
            .pixels = {std::byte{128},
                       std::byte{0},
                       std::byte{255},
                       std::byte{255}},
        };
    }
    const auto baked = lg::render::bake_ibl_cubemaps(source);
    const auto expected = [](glm::vec3 radiance) {
        return std::abs(radiance.r - 0.215861F) < 0.001F &&
               radiance.g == 0.0F && std::abs(radiance.b - 1.0F) < 0.001F;
    };
    REQUIRE(baked.irradiance.size == lg::render::ibl_irradiance_size);
    REQUIRE(std::ranges::all_of(baked.irradiance.texels, expected));
    REQUIRE(baked.prefiltered.front().size == lg::render::ibl_prefilter_size);
    REQUIRE(baked.prefiltered.back().size == 1);
    for (const auto& level : baked.prefiltered) {
        REQUIRE(level.texels.size() == 6U * level.size * level.size);
        REQUIRE(std::ranges::all_of(level.texels, expected));
    }

    for (auto& face : source.faces) {
        face.pixels[0] = std::byte{0};
        face.pixels[2] = std::byte{0};
    }
    source.faces.front().pixels[0] = std::byte{255};
    const auto directional = lg::render::bake_ibl_cubemaps(source);
    const auto& sharp = directional.prefiltered.front();
    const auto center = (sharp.size / 2U) * (sharp.size + 1U);
    const auto directional_rough =
        directional.prefiltered.back().texels.front().r;
    REQUIRE(sharp.texels.at(center).r > directional_rough);
    REQUIRE(directional_rough > 0.0F);
}
