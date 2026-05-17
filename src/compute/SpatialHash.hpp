#pragma once

#include <volk.h>

#include <cstdint>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::compute {

struct SpatialHashSettings {
    glm::vec3 world_min{-8.0F};
    glm::vec3 world_max{8.0F};
    float cell_size{0.5F};
    std::uint32_t max_items{65536U};
    std::uint32_t max_items_per_cell{64U};
};

struct SpatialHashGridDesc {
    glm::uvec3 dimensions{1U};
    std::uint32_t cell_count{1U};
    float cell_size{0.5F};
    std::uint32_t max_items{65536U};
    std::uint32_t max_items_per_cell{64U};
    VkDeviceSize cell_header_bytes{0};
    VkDeviceSize item_index_bytes{0};
};

struct SpatialHashCellHeader {
    std::uint32_t offset{0U};
    std::uint32_t count{0U};
    std::uint32_t overflow{0U};
    std::uint32_t pad0{0U};
};

struct SpatialHashItem {
    glm::vec4 position_radius{};
    std::uint32_t id{0U};
    std::uint32_t cell_index{0U};
    std::uint32_t next{0U};
    std::uint32_t pad0{0U};
};

struct SpatialHashDebugStats {
    SpatialHashGridDesc grid{};
    std::uint32_t estimated_items{0U};
    float average_items_per_cell{0.0F};
    float capacity_use{0.0F};
};

[[nodiscard]] SpatialHashSettings
clamp_spatial_hash_settings(SpatialHashSettings settings) noexcept;
[[nodiscard]] SpatialHashGridDesc
make_spatial_hash_grid_desc(SpatialHashSettings settings) noexcept;
[[nodiscard]] SpatialHashDebugStats
make_spatial_hash_debug_stats(SpatialHashSettings settings,
                              std::uint32_t estimated_items) noexcept;
[[nodiscard]] std::uint32_t
spatial_hash_cell_index(glm::vec3 position,
                        const SpatialHashSettings& settings) noexcept;
[[nodiscard]] bool
spatial_hash_cell_overflowed(const SpatialHashCellHeader& cell) noexcept;

} // namespace lg::compute
