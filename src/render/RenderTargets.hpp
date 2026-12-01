#pragma once

#include <volk.h>

#include <algorithm>
#include <cstdint>

namespace lg::render {

inline constexpr VkImageLayout depth_attachment_layout =
    VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;

inline constexpr VkFormat hdr_scene_color_format =
    VK_FORMAT_R16G16B16A16_SFLOAT;

inline constexpr VkImageUsageFlags hdr_scene_color_usage =
    VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
    VK_IMAGE_USAGE_STORAGE_BIT;

struct HdrRenderTargetDesc {
    VkExtent2D extent{};
    VkFormat format{hdr_scene_color_format};
    VkImageUsageFlags usage{hdr_scene_color_usage};
};

enum class ToneMapDebugMode : int {
    final_color = 0,
    hdr_scene = 1,
    bloom = 2,
};

enum class BloomDebugMode : int {
    none = 0,
    bloom = 1,
};

struct ToneMapSettings {
    float exposure{1.0F};
    int debug_mode{static_cast<int>(ToneMapDebugMode::final_color)};
};

struct BloomSettings {
    bool enabled{true};
    float threshold{1.05F};
    float intensity{0.25F};
    float radius{1.0F};
    int debug_mode{static_cast<int>(BloomDebugMode::none)};
};

struct EnvironmentSettings {
    bool skybox_enabled{true};
    bool ibl_enabled{true};
    float ibl_intensity{0.35F};
};

[[nodiscard]] constexpr bool is_hdr_scene_color_format(VkFormat format) noexcept
{
    return format == hdr_scene_color_format;
}

[[nodiscard]] constexpr VkExtent2D
clamp_render_extent(VkExtent2D extent) noexcept
{
    return VkExtent2D{
        .width = std::max(extent.width, 1U),
        .height = std::max(extent.height, 1U),
    };
}

[[nodiscard]] constexpr HdrRenderTargetDesc
make_hdr_render_target_desc(VkExtent2D extent) noexcept
{
    return HdrRenderTargetDesc{
        .extent = clamp_render_extent(extent),
        .format = hdr_scene_color_format,
        .usage = hdr_scene_color_usage,
    };
}

[[nodiscard]] constexpr ToneMapSettings
clamp_tone_map_settings(ToneMapSettings settings) noexcept
{
    settings.exposure = std::clamp(settings.exposure, 0.05F, 8.0F);
    settings.debug_mode =
        std::clamp(settings.debug_mode,
                   static_cast<int>(ToneMapDebugMode::final_color),
                   static_cast<int>(ToneMapDebugMode::bloom));
    return settings;
}

[[nodiscard]] constexpr VkExtent2D
bloom_downsample_extent(VkExtent2D source_extent) noexcept
{
    const auto clamped = clamp_render_extent(source_extent);
    return VkExtent2D{
        .width = std::max(clamped.width / 2U, 1U),
        .height = std::max(clamped.height / 2U, 1U),
    };
}

[[nodiscard]] constexpr BloomSettings
clamp_bloom_settings(BloomSettings settings) noexcept
{
    settings.threshold = std::clamp(settings.threshold, 0.0F, 16.0F);
    settings.intensity = std::clamp(settings.intensity, 0.0F, 4.0F);
    settings.radius = std::clamp(settings.radius, 0.5F, 8.0F);
    settings.debug_mode = std::clamp(settings.debug_mode,
                                     static_cast<int>(BloomDebugMode::none),
                                     static_cast<int>(BloomDebugMode::bloom));
    return settings;
}

} // namespace lg::render
