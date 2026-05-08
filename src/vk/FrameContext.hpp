#pragma once

#include <volk.h>

namespace lg::vk {

struct FrameContext {
    VkCommandPool command_pool{VK_NULL_HANDLE};
    VkCommandBuffer command_buffer{VK_NULL_HANDLE};
    VkSemaphore image_available{VK_NULL_HANDLE};
    VkFence in_flight{VK_NULL_HANDLE};
};

} // namespace lg::vk
