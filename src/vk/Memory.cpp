#define VMA_IMPLEMENTATION
#include "vk/Memory.hpp"

#include "core/Logger.hpp"
#include "vk/Device.hpp"
#include "vk/VulkanContext.hpp"

#include <stdexcept>

namespace lg::vk {

Allocator::Allocator(const VulkanContext& context, const Device& device)
    : device_{device.logical_device()}
{
    VmaVulkanFunctions vulkan_functions{};
    vulkan_functions.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
    vulkan_functions.vkGetDeviceProcAddr = vkGetDeviceProcAddr;

    // VMA is initialized after volk has loaded the instance and device The
    // allocator receives vkGet*ProcAddr through VMA's dynamic-function path so
    // it does not rely on statically linked Vulkan entry points
    VmaAllocatorCreateInfo create_info{};
    create_info.physicalDevice = device.physical_device();
    create_info.device = device.logical_device();
    create_info.instance = context.instance();
    create_info.vulkanApiVersion = VK_API_VERSION_1_3;
    create_info.pVulkanFunctions = &vulkan_functions;

    if (vmaCreateAllocator(&create_info, &allocator_) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create Vulkan memory allocator.");
    }

    log().info("Vulkan memory allocator created");
}

Allocator::~Allocator()
{
    if (allocator_ != VK_NULL_HANDLE) {
        vmaDestroyAllocator(allocator_);
        allocator_ = VK_NULL_HANDLE;
        log().info("Vulkan memory allocator destroyed");
    }
}

} // namespace lg::vk
