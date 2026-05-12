#pragma once

#include "vk/Buffer.hpp"
#include "vk/DeletionQueue.hpp"

#include <volk.h>

namespace lg::vk {

struct FrameContext {
    VkCommandPool command_pool{VK_NULL_HANDLE};
    VkCommandBuffer command_buffer{VK_NULL_HANDLE};
    VkSemaphore image_available{VK_NULL_HANDLE};
    VkFence in_flight{VK_NULL_HANDLE};
    Buffer camera_buffer{};
    Buffer lighting_buffer{};
    Buffer shadow_buffer{};
    VkDescriptorSet global_descriptor_set{VK_NULL_HANDLE};
    VkDescriptorSet skybox_descriptor_set{VK_NULL_HANDLE};
    DeletionQueue deferred_deletions{};
};

} // namespace lg::vk
