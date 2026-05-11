#pragma once

#include <volk.h>

#include <algorithm>

namespace lg::render {

inline constexpr VkImageLayout depth_attachment_layout =
    VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;

inline constexpr VkFormat hdr_scene_color_format =
    VK_FORMAT_R16G16B16A16_SFLOAT;

inline constexpr VkImageUsageFlags hdr_scene_color_usage =
    VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;

struct HdrRenderTargetDesc {
    VkExtent2D extent{};
    VkFormat format{hdr_scene_color_format};
    VkImageUsageFlags usage{hdr_scene_color_usage};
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

} // namespace lg::render
