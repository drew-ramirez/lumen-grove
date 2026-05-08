#include "vk/Commands.hpp"

#include <stdexcept>

namespace lg::vk {

VkCommandPool create_command_pool(VkDevice device,
                                  std::uint32_t queue_family_index)
{
    const VkCommandPoolCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .pNext = nullptr,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = queue_family_index,
    };

    VkCommandPool command_pool = VK_NULL_HANDLE;
    if (vkCreateCommandPool(device, &create_info, nullptr, &command_pool) !=
        VK_SUCCESS) {
        throw std::runtime_error("Failed to create Vulkan command pool.");
    }
    return command_pool;
}

VkCommandBuffer allocate_primary_command_buffer(VkDevice device,
                                                VkCommandPool command_pool)
{
    const VkCommandBufferAllocateInfo allocate_info{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .pNext = nullptr,
        .commandPool = command_pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };

    VkCommandBuffer command_buffer = VK_NULL_HANDLE;
    if (vkAllocateCommandBuffers(device, &allocate_info, &command_buffer) !=
        VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate Vulkan command buffer.");
    }
    return command_buffer;
}

} // namespace lg::vk
