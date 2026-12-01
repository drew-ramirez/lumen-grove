#include "vk/Device.hpp"

#include "core/Logger.hpp"
#include "vk/VulkanContext.hpp"

#include <VkBootstrap.h>

#include <cstdint>
#include <stdexcept>
#include <string>

namespace lg::vk {
namespace {

std::string api_version_string(std::uint32_t version)
{
    return std::to_string(VK_API_VERSION_MAJOR(version)) + "." +
           std::to_string(VK_API_VERSION_MINOR(version)) + "." +
           std::to_string(VK_API_VERSION_PATCH(version));
}

} // namespace

Device::Device(const VulkanContext& context)
{
    VkPhysicalDeviceVulkan13Features required_13{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pNext = nullptr,
        .robustImageAccess = VK_FALSE,
        .inlineUniformBlock = VK_FALSE,
        .descriptorBindingInlineUniformBlockUpdateAfterBind = VK_FALSE,
        .pipelineCreationCacheControl = VK_FALSE,
        .privateData = VK_FALSE,
        // Alpha-masked glTF materials compile fragment discard to the SPIR-V
        // demote capability; validation requires enabling the Vulkan 1.3
        // feature before creating shader modules that declare it.
        .shaderDemoteToHelperInvocation = VK_TRUE,
        .shaderTerminateInvocation = VK_FALSE,
        .subgroupSizeControl = VK_FALSE,
        .computeFullSubgroups = VK_FALSE,
        .synchronization2 = VK_TRUE,
        .textureCompressionASTC_HDR = VK_FALSE,
        .shaderZeroInitializeWorkgroupMemory = VK_FALSE,
        .dynamicRendering = VK_TRUE,
        .shaderIntegerDotProduct = VK_FALSE,
        .maintenance4 = VK_FALSE,
    };

    const bool windowed = context.surface() != VK_NULL_HANDLE;
    vkb::PhysicalDeviceSelector selector{context.vkb_instance(),
                                         context.surface()};
    selector.set_minimum_version(1, 3)
        .set_required_features_13(required_13)
        .require_present(windowed)
        .prefer_gpu_device_type(vkb::PreferredDeviceType::discrete)
        .allow_any_gpu_device_type(true);
    if (windowed) {
        selector.add_required_extension(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    }
    auto physical_result = selector.select();
    if (!physical_result) {
        throw std::runtime_error("Failed to select a Vulkan physical device: " +
                                 physical_result.error().message());
    }

    auto& physical_device = physical_result.value();
    memory_budget_extension_ = physical_device.enable_extension_if_present(
        VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    auto device_result = vkb::DeviceBuilder{physical_device}.build();
    if (!device_result) {
        throw std::runtime_error("Failed to create Vulkan logical device: " +
                                 device_result.error().message());
    }

    const auto vkb_device = device_result.value();
    const auto graphics_index =
        vkb_device.get_queue_index(vkb::QueueType::graphics);
    const auto graphics_queue = vkb_device.get_queue(vkb::QueueType::graphics);
    if (!graphics_index || !graphics_queue) {
        vkb::destroy_device(vkb_device);
        throw std::runtime_error("Failed to retrieve Vulkan graphics queue.");
    }

    queue_families_ = QueueFamilyIndices{
        .graphics = graphics_index.value(),
        .present = VK_QUEUE_FAMILY_IGNORED,
    };
    graphics_queue_ = graphics_queue.value();
    if (windowed) {
        const auto present_index =
            vkb_device.get_queue_index(vkb::QueueType::present);
        const auto present_queue =
            vkb_device.get_queue(vkb::QueueType::present);
        if (!present_index || !present_queue) {
            vkb::destroy_device(vkb_device);
            throw std::runtime_error(
                "Failed to retrieve Vulkan present queue.");
        }
        queue_families_.present = present_index.value();
        present_queue_ = present_queue.value();
    }

    physical_device_ = vkb_device.physical_device.physical_device;
    device_ = vkb_device.device;
    volkLoadDevice(device_);

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physical_device_, &properties);

    log().info("Selected GPU: {}", properties.deviceName);
    log().info("GPU API version: {}",
               api_version_string(properties.apiVersion));
    log().info("GPU driver version: {}", properties.driverVersion);
    if (windowed) {
        log().info("Queue families: graphics={}, present={}",
                   queue_families_.graphics,
                   queue_families_.present);
    } else {
        log().info("Offscreen graphics queue family {}",
                   queue_families_.graphics);
    }
}

Device::~Device()
{
    if (device_ != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(device_);
        vkDestroyDevice(device_, nullptr);
        device_ = VK_NULL_HANDLE;
        log().info("Vulkan device destroyed");
    }
}

void Device::wait_idle() const
{
    if (device_ != VK_NULL_HANDLE) {
        (void)vkDeviceWaitIdle(device_);
    }
}

} // namespace lg::vk
