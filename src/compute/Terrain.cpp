#include "compute/Terrain.hpp"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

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

TerrainRenderSettings
clamp_terrain_render_settings(TerrainRenderSettings settings) noexcept
{
    settings.grid_resolution = std::clamp(settings.grid_resolution, 2U, 512U);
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

TerrainRenderStats
make_terrain_render_stats(const TerrainRenderSettings& settings) noexcept
{
    const auto clamped = clamp_terrain_render_settings(settings);
    const auto quads_per_axis = clamped.grid_resolution - 1U;
    return TerrainRenderStats{
        .grid_resolution = clamped.grid_resolution,
        .vertex_count = clamped.grid_resolution * clamped.grid_resolution,
        .quad_count = quads_per_axis * quads_per_axis,
        .render_enabled = clamped.enabled,
    };
}

TerrainComputeStats
make_terrain_compute_stats(const TerrainSettings& settings) noexcept
{
    const auto clamped = clamp_terrain_settings(settings);
    const DispatchExtent extent{clamped.width, clamped.height, 1U};
    return TerrainComputeStats{
        .extent = VkExtent2D{clamped.width, clamped.height},
        .local_size = terrain_heightmap_local_size,
        .groups = make_dispatch_groups(extent, terrain_heightmap_local_size),
        .seed = clamped.seed,
    };
}

float sample_terrain_height(glm::vec2 uv,
                            const TerrainSettings& settings) noexcept
{
    const auto clamped = clamp_terrain_settings(settings);
    const float seed_phase = static_cast<float>(clamped.seed % 1024U) * 0.013F;
    const auto p =
        glm::clamp(uv, glm::vec2{}, glm::vec2{1.0F}) * clamped.noise_scale;
    const float coarse = std::sin(p.x * 6.2831853F + seed_phase) *
                         std::cos(p.y * 6.2831853F - seed_phase);
    const float ridge =
        1.0F - std::abs(std::sin((p.x + p.y) * 3.1415926F + seed_phase));
    return (coarse * 0.65F + ridge * 0.35F) * clamped.height_scale;
}

glm::vec3 sample_terrain_normal(glm::vec2 uv,
                                const TerrainSettings& settings) noexcept
{
    const auto clamped = clamp_terrain_settings(settings);
    const glm::vec2 texel{1.0F / static_cast<float>(clamped.width),
                          1.0F / static_cast<float>(clamped.height)};
    const float hx0 =
        sample_terrain_height(uv - glm::vec2{texel.x, 0.0F}, clamped);
    const float hx1 =
        sample_terrain_height(uv + glm::vec2{texel.x, 0.0F}, clamped);
    const float hy0 =
        sample_terrain_height(uv - glm::vec2{0.0F, texel.y}, clamped);
    const float hy1 =
        sample_terrain_height(uv + glm::vec2{0.0F, texel.y}, clamped);
    return glm::normalize(glm::vec3{hx0 - hx1, 2.0F, hy0 - hy1});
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
