#include "compute/SpatialHash.hpp"
#include "vk/ShaderInterface.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <type_traits>

TEST_CASE("Spatial hash GPU structs have std430-friendly layout",
          "[compute][spatial-hash]")
{
    STATIC_REQUIRE(
        std::is_standard_layout_v<lg::compute::SpatialHashCellHeader>);
    STATIC_REQUIRE(std::is_standard_layout_v<lg::compute::SpatialHashItem>);
    STATIC_REQUIRE(sizeof(lg::compute::SpatialHashCellHeader) == 16);
    STATIC_REQUIRE(sizeof(lg::compute::SpatialHashItem) == 32);
    STATIC_REQUIRE(offsetof(lg::compute::SpatialHashItem, position_radius) ==
                   0);
    STATIC_REQUIRE(offsetof(lg::compute::SpatialHashItem, id) == 16);
    STATIC_REQUIRE(offsetof(lg::compute::SpatialHashItem, cell_index) == 20);
}

TEST_CASE("Spatial hash grid clamps settings and sizes cell storage",
          "[compute][spatial-hash]")
{
    const auto desc = lg::compute::make_spatial_hash_grid_desc(
        lg::compute::SpatialHashSettings{
            .world_min = {-1.0F, -2.0F, -3.0F},
            .world_max = {1.0F, 2.0F, 3.0F},
            .cell_size = 0.5F,
            .max_items = 4096U,
            .max_items_per_cell = 8U,
        });

    REQUIRE(desc.dimensions.x == 4U);
    REQUIRE(desc.dimensions.y == 8U);
    REQUIRE(desc.dimensions.z == 12U);
    REQUIRE(desc.cell_count == 384U);
    REQUIRE(desc.cell_header_bytes ==
            sizeof(lg::compute::SpatialHashCellHeader) * 384U);
    REQUIRE(desc.item_index_bytes == sizeof(std::uint32_t) * 384U * 8U);
}

TEST_CASE("Spatial hash cell index clamps positions to valid cells",
          "[compute][spatial-hash]")
{
    const lg::compute::SpatialHashSettings settings{
        .world_min = {-1.0F, -1.0F, -1.0F},
        .world_max = {1.0F, 1.0F, 1.0F},
        .cell_size = 1.0F,
    };

    REQUIRE(lg::compute::spatial_hash_cell_index({-1.0F, -1.0F, -1.0F},
                                                 settings) == 0U);
    REQUIRE(lg::compute::spatial_hash_cell_index({0.25F, 0.25F, 0.25F},
                                                 settings) == 7U);
    REQUIRE(lg::compute::spatial_hash_cell_index({99.0F, 99.0F, 99.0F},
                                                 settings) == 7U);
}

TEST_CASE("Spatial hash overflow flag is explicit", "[compute][spatial-hash]")
{
    REQUIRE_FALSE(lg::compute::spatial_hash_cell_overflowed(
        lg::compute::SpatialHashCellHeader{}));
    REQUIRE(lg::compute::spatial_hash_cell_overflowed(
        lg::compute::SpatialHashCellHeader{.overflow = 1U}));
}

TEST_CASE("Spatial hash debug stats estimate occupancy pressure",
          "[compute][spatial-hash][spatial-hash-build]")
{
    const auto stats = lg::compute::make_spatial_hash_debug_stats(
        lg::compute::SpatialHashSettings{
            .world_min = {0.0F, 0.0F, 0.0F},
            .world_max = {2.0F, 2.0F, 2.0F},
            .cell_size = 1.0F,
            .max_items = 100U,
            .max_items_per_cell = 4U,
        },
        16U);

    REQUIRE(stats.grid.cell_count == 8U);
    REQUIRE(stats.estimated_items == 16U);
    REQUIRE(stats.average_items_per_cell == Catch::Approx(2.0F));
    REQUIRE(stats.capacity_use == Catch::Approx(0.5F));
}

TEST_CASE("Spatial hash shaders match storage buffer interfaces",
          "[compute][spatial-hash][spatial-hash-build][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array reset_sources{shader_root /
                                   "compute/spatial_hash_reset.comp"};
    const std::array build_sources{shader_root /
                                   "compute/spatial_hash_build.comp"};

    const auto reset_diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_spatial_hash_reset_shader_spec(),
        reset_sources,
        shader_root);
    const auto build_diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_spatial_hash_build_shader_spec(),
        build_sources,
        shader_root);

    REQUIRE(reset_diagnostics.empty());
    REQUIRE(build_diagnostics.empty());
}
