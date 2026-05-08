#include "vk/Sync.hpp"

#include <stdexcept>

namespace lg::vk {

VkSemaphore create_binary_semaphore(VkDevice device)
{
    const VkSemaphoreCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
    };

    VkSemaphore semaphore = VK_NULL_HANDLE;
    if (vkCreateSemaphore(device, &create_info, nullptr, &semaphore) !=
        VK_SUCCESS) {
        throw std::runtime_error("Failed to create Vulkan semaphore.");
    }
    return semaphore;
}

VkFence create_signaled_fence(VkDevice device)
{
    const VkFenceCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .pNext = nullptr,
        .flags = VK_FENCE_CREATE_SIGNALED_BIT,
    };

    VkFence fence = VK_NULL_HANDLE;
    if (vkCreateFence(device, &create_info, nullptr, &fence) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create Vulkan fence.");
    }
    return fence;
}

} // namespace lg::vk
