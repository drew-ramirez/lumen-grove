#pragma once

#include <volk.h>

#include <cstdint>

#include <glm/vec2.hpp>

namespace lg::compute {

struct TerrainSettings {
    std::uint32_t width{256U};
    std::uint32_t height{256U};
    glm::vec2 world_size{16.0F, 16.0F};
    float height_scale{3.0F};
    float noise_scale{2.5F};
    std::uint32_t seed{17U};
};

struct TerrainResourceDesc {
    VkExtent2D extent{1U, 1U};
    VkFormat height_format{VK_FORMAT_R16_SFLOAT};
    VkFormat normal_format{VK_FORMAT_R16G16B16A16_SFLOAT};
    VkDeviceSize height_texel_count{1U};
    VkDeviceSize normal_texel_count{1U};
};

struct TerrainResourceState {
    TerrainResourceDesc desc{};
    std::uint64_t generation{0U};
};

[[nodiscard]] TerrainSettings
clamp_terrain_settings(TerrainSettings settings) noexcept;
[[nodiscard]] TerrainResourceDesc
make_terrain_resource_desc(const TerrainSettings& settings) noexcept;
[[nodiscard]] bool
terrain_resources_need_recreate(const TerrainResourceState& current,
                                const TerrainSettings& requested) noexcept;
[[nodiscard]] TerrainResourceState
make_next_terrain_resource_state(const TerrainResourceState& current,
                                 const TerrainSettings& requested) noexcept;

} // namespace lg::compute
