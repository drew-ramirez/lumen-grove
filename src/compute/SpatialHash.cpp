#include "compute/SpatialHash.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include <glm/common.hpp>

namespace lg::compute {
namespace {

[[nodiscard]] std::uint32_t ceil_extent(float extent, float cell_size) noexcept
{
    return static_cast<std::uint32_t>(
        std::ceil(std::max(extent, cell_size) / cell_size));
}

[[nodiscard]] std::uint32_t saturating_mul(std::uint32_t left,
                                           std::uint32_t right) noexcept
{
    if (left == 0U || right == 0U) {
        return 0U;
    }
    const auto max_value = std::numeric_limits<std::uint32_t>::max();
    if (left > max_value / right) {
        return max_value;
    }
    return left * right;
}

[[nodiscard]] VkDeviceSize byte_size(std::uint32_t count,
                                     VkDeviceSize stride) noexcept
{
    return static_cast<VkDeviceSize>(count) * stride;
}

} // namespace

SpatialHashSettings
clamp_spatial_hash_settings(SpatialHashSettings settings) noexcept
{
    const auto original_min = settings.world_min;
    const auto original_max = settings.world_max;
    settings.cell_size = std::clamp(settings.cell_size, 0.05F, 16.0F);
    settings.world_min = glm::min(original_min, original_max);
    settings.world_max =
        glm::max(glm::max(original_min, original_max),
                 settings.world_min + glm::vec3{settings.cell_size});
    settings.max_items = std::clamp(settings.max_items, 1U, 1'048'576U);
    settings.max_items_per_cell =
        std::clamp(settings.max_items_per_cell, 1U, 1024U);
    return settings;
}

SpatialHashGridDesc
make_spatial_hash_grid_desc(SpatialHashSettings settings) noexcept
{
    const auto clamped = clamp_spatial_hash_settings(settings);
    const auto extent = glm::max(clamped.world_max - clamped.world_min,
                                 glm::vec3{clamped.cell_size});
    const glm::uvec3 dimensions{
        ceil_extent(extent.x, clamped.cell_size),
        ceil_extent(extent.y, clamped.cell_size),
        ceil_extent(extent.z, clamped.cell_size),
    };
    const auto xy = saturating_mul(dimensions.x, dimensions.y);
    const auto cell_count = std::max(saturating_mul(xy, dimensions.z), 1U);
    return SpatialHashGridDesc{
        .dimensions = dimensions,
        .cell_count = cell_count,
        .cell_size = clamped.cell_size,
        .max_items = clamped.max_items,
        .max_items_per_cell = clamped.max_items_per_cell,
        .cell_header_bytes =
            byte_size(cell_count, sizeof(SpatialHashCellHeader)),
        .item_index_bytes =
            byte_size(saturating_mul(cell_count, clamped.max_items_per_cell),
                      sizeof(std::uint32_t)),
    };
}

SpatialHashDebugStats
make_spatial_hash_debug_stats(SpatialHashSettings settings,
                              std::uint32_t estimated_items) noexcept
{
    const auto grid = make_spatial_hash_grid_desc(settings);
    const auto item_count = std::min(estimated_items, grid.max_items);
    const float cell_count = static_cast<float>(std::max(grid.cell_count, 1U));
    const float capacity = static_cast<float>(
        std::max(saturating_mul(grid.cell_count, grid.max_items_per_cell), 1U));
    return SpatialHashDebugStats{
        .grid = grid,
        .estimated_items = item_count,
        .average_items_per_cell = static_cast<float>(item_count) / cell_count,
        .capacity_use = static_cast<float>(item_count) / capacity,
    };
}

std::uint32_t
spatial_hash_cell_index(glm::vec3 position,
                        const SpatialHashSettings& settings) noexcept
{
    const auto clamped = clamp_spatial_hash_settings(settings);
    const auto desc = make_spatial_hash_grid_desc(clamped);
    const auto local = glm::clamp(position,
                                  clamped.world_min,
                                  clamped.world_max - glm::vec3{0.0001F}) -
                       clamped.world_min;
    const glm::uvec3 cell{
        std::min(static_cast<std::uint32_t>(local.x / desc.cell_size),
                 desc.dimensions.x - 1U),
        std::min(static_cast<std::uint32_t>(local.y / desc.cell_size),
                 desc.dimensions.y - 1U),
        std::min(static_cast<std::uint32_t>(local.z / desc.cell_size),
                 desc.dimensions.z - 1U),
    };
    return cell.x + cell.y * desc.dimensions.x +
           cell.z * desc.dimensions.x * desc.dimensions.y;
}

bool spatial_hash_cell_overflowed(const SpatialHashCellHeader& cell) noexcept
{
    return cell.overflow != 0U;
}

} // namespace lg::compute
