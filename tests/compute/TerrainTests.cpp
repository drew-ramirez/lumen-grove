#include "compute/Terrain.hpp"
#include "vk/ShaderInterface.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>

TEST_CASE("Terrain settings clamp resource-safe ranges", "[compute][terrain]")
{
    const auto settings =
        lg::compute::clamp_terrain_settings(lg::compute::TerrainSettings{
            .width = 1U,
            .height = 8192U,
            .world_size = {0.0F, 2048.0F},
            .height_scale = 999.0F,
            .noise_scale = 0.0F,
            .seed = 0U,
        });

    REQUIRE(settings.width == 16U);
    REQUIRE(settings.height == 4096U);
    REQUIRE(settings.world_size.x == Catch::Approx(0.25F));
    REQUIRE(settings.world_size.y == Catch::Approx(1024.0F));
    REQUIRE(settings.height_scale == Catch::Approx(256.0F));
    REQUIRE(settings.noise_scale == Catch::Approx(0.001F));
    REQUIRE(settings.seed == 1U);
}

TEST_CASE("Terrain resource descriptor tracks height and normal images",
          "[compute][terrain][terrain-resources]")
{
    const auto desc = lg::compute::make_terrain_resource_desc(
        lg::compute::TerrainSettings{.width = 128U, .height = 64U});

    REQUIRE(desc.extent.width == 128U);
    REQUIRE(desc.extent.height == 64U);
    REQUIRE(desc.height_format == VK_FORMAT_R16_SFLOAT);
    REQUIRE(desc.normal_format == VK_FORMAT_R16G16B16A16_SFLOAT);
    REQUIRE(desc.height_texel_count == 8192U);
    REQUIRE(desc.normal_texel_count == 8192U);
}

TEST_CASE("Terrain resource state increments only on recreate",
          "[compute][terrain][terrain-resources]")
{
    const lg::compute::TerrainSettings settings{.width = 128U, .height = 64U};
    const auto first =
        lg::compute::make_next_terrain_resource_state({}, settings);
    const auto stable =
        lg::compute::make_next_terrain_resource_state(first, settings);
    const auto resized = lg::compute::make_next_terrain_resource_state(
        stable, lg::compute::TerrainSettings{.width = 256U, .height = 64U});

    REQUIRE(first.generation == 1U);
    REQUIRE_FALSE(
        lg::compute::terrain_resources_need_recreate(first, settings));
    REQUIRE(stable.generation == 1U);
    REQUIRE(resized.generation == 2U);
    REQUIRE(resized.desc.extent.width == 256U);
}

TEST_CASE("Terrain compute stats size heightmap dispatch",
          "[compute][terrain][heightmap-compute]")
{
    const auto stats =
        lg::compute::make_terrain_compute_stats(lg::compute::TerrainSettings{
            .width = 257U, .height = 129U, .seed = 42U});

    REQUIRE(stats.extent.width == 257U);
    REQUIRE(stats.extent.height == 129U);
    REQUIRE(stats.groups.x == 17U);
    REQUIRE(stats.groups.y == 9U);
    REQUIRE(stats.seed == 42U);
}

TEST_CASE("Terrain height and normal samples are bounded",
          "[compute][terrain][heightmap-compute]")
{
    const lg::compute::TerrainSettings settings{
        .width = 128U,
        .height = 128U,
        .height_scale = 2.0F,
        .seed = 7U,
    };
    const float height =
        lg::compute::sample_terrain_height({0.25F, 0.75F}, settings);
    const auto normal =
        lg::compute::sample_terrain_normal({0.25F, 0.75F}, settings);

    REQUIRE(height >= -2.0F);
    REQUIRE(height <= 2.0F);
    REQUIRE(normal.y > 0.0F);
}

TEST_CASE("Terrain heightmap shader matches storage image interfaces",
          "[compute][terrain][heightmap-compute][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array sources{shader_root / "compute/terrain_heightmap.comp"};
    const auto diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_terrain_heightmap_shader_spec(), sources, shader_root);

    REQUIRE(diagnostics.empty());
}

TEST_CASE("Terrain render stats describe grid workload",
          "[compute][terrain][terrain-render]")
{
    const auto stats = lg::compute::make_terrain_render_stats(
        lg::compute::TerrainRenderSettings{.grid_resolution = 33U});

    REQUIRE(stats.grid_resolution == 33U);
    REQUIRE(stats.vertex_count == 1089U);
    REQUIRE(stats.quad_count == 1024U);
    REQUIRE(stats.render_enabled);
}

TEST_CASE("Terrain grid shader matches sampled height and normal maps",
          "[compute][terrain][terrain-render][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array sources{shader_root / "raster/terrain_grid.vert",
                             shader_root / "raster/terrain_grid.frag"};
    const auto diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_terrain_grid_shader_spec(), sources, shader_root);

    REQUIRE(diagnostics.empty());
}
