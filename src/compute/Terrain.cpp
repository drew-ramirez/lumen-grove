#include "compute/Terrain.hpp"

#include <algorithm>

#include <glm/common.hpp>

namespace lg::compute {

TerrainSettings clamp_terrain_settings(TerrainSettings settings) noexcept
{
    settings.width = std::clamp(settings.width, 16U, 4096U);
    settings.height = std::clamp(settings.height, 16U, 4096U);
    settings.world_size =
        glm::clamp(settings.world_size, glm::vec2{0.25F}, glm::vec2{1024.0F});
    settings.height_scale = std::clamp(settings.height_scale, 0.0F, 256.0F);
    settings.noise_scale = std::clamp(settings.noise_scale, 0.001F, 512.0F);
    settings.seed = std::max(settings.seed, 1U);
    return settings;
}

TerrainResourceDesc
make_terrain_resource_desc(const TerrainSettings& settings) noexcept
{
    const auto clamped = clamp_terrain_settings(settings);
    const auto texel_count = static_cast<VkDeviceSize>(clamped.width) *
                             static_cast<VkDeviceSize>(clamped.height);
    return TerrainResourceDesc{
        .extent = VkExtent2D{clamped.width, clamped.height},
        .height_format = VK_FORMAT_R16_SFLOAT,
        .normal_format = VK_FORMAT_R16G16B16A16_SFLOAT,
        .height_texel_count = texel_count,
        .normal_texel_count = texel_count,
    };
}

bool terrain_resources_need_recreate(const TerrainResourceState& current,
                                     const TerrainSettings& requested) noexcept
{
    const auto next = make_terrain_resource_desc(requested);
    return current.generation == 0U ||
           current.desc.extent.width != next.extent.width ||
           current.desc.extent.height != next.extent.height ||
           current.desc.height_format != next.height_format ||
           current.desc.normal_format != next.normal_format;
}

TerrainResourceState
make_next_terrain_resource_state(const TerrainResourceState& current,
                                 const TerrainSettings& requested) noexcept
{
    if (!terrain_resources_need_recreate(current, requested)) {
        return current;
    }
    return TerrainResourceState{
        .desc = make_terrain_resource_desc(requested),
        .generation = current.generation + 1U,
    };
}

} // namespace lg::compute
