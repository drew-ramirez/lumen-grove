#include "compute/SpatialHash.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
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
