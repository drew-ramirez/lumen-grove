#pragma once

#include <volk.h>

namespace lg::render {

inline constexpr VkImageLayout depth_attachment_layout =
    VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;

} // namespace lg::render
