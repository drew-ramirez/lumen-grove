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

    auto physical_result =
        vkb::PhysicalDeviceSelector{context.vkb_instance(), context.surface()}
            .set_minimum_version(1, 3)
            .set_required_features_13(required_13)
            .add_required_extension(VK_KHR_SWAPCHAIN_EXTENSION_NAME)
            .prefer_gpu_device_type(vkb::PreferredDeviceType::discrete)
            .allow_any_gpu_device_type(true)
            .select();
    if (!physical_result) {
        throw std::runtime_error("Failed to select a Vulkan physical device: " +
                                 physical_result.error().message());
    }

    auto device_result = vkb::DeviceBuilder{physical_result.value()}.build();
    if (!device_result) {
        throw std::runtime_error("Failed to create Vulkan logical device: " +
                                 device_result.error().message());
    }

    const auto vkb_device = device_result.value();
    physical_device_ = vkb_device.physical_device.physical_device;
    device_ = vkb_device.device;
    volkLoadDevice(device_);

    const auto graphics_index =
        vkb_device.get_queue_index(vkb::QueueType::graphics);
    const auto present_index =
        vkb_device.get_queue_index(vkb::QueueType::present);
    const auto graphics_queue = vkb_device.get_queue(vkb::QueueType::graphics);
    const auto present_queue = vkb_device.get_queue(vkb::QueueType::present);

    if (!graphics_index || !present_index || !graphics_queue ||
        !present_queue) {
        throw std::runtime_error(
            "Failed to retrieve Vulkan graphics/present queues.");
    }

    queue_families_ = QueueFamilyIndices{
        .graphics = graphics_index.value(),
        .present = present_index.value(),
    };
    graphics_queue_ = graphics_queue.value();
    present_queue_ = present_queue.value();

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physical_device_, &properties);

    log().info("Selected GPU: {}", properties.deviceName);
    log().info("GPU API version: {}",
               api_version_string(properties.apiVersion));
    log().info("GPU driver version: {}", properties.driverVersion);
    log().info("Queue families: graphics={}, present={}",
               queue_families_.graphics,
               queue_families_.present);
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
