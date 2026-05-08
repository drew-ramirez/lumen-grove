#include "vk/VulkanContext.hpp"

#include "core/Logger.hpp"
#include "platform/Window.hpp"

#include <GLFW/glfw3.h>

#include <cstdint>
#include <stdexcept>
#include <string>

namespace lg::vk {
namespace {

VKAPI_ATTR VkBool32 VKAPI_CALL
debug_callback(VkDebugUtilsMessageSeverityFlagBitsEXT message_severity,
               VkDebugUtilsMessageTypeFlagsEXT message_type,
               const VkDebugUtilsMessengerCallbackDataEXT* callback_data,
               void* user_data)
{
    (void)message_type;
    (void)user_data;

    const char* message =
        callback_data != nullptr && callback_data->pMessage != nullptr
            ? callback_data->pMessage
            : "<missing validation message>";

    if ((message_severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) !=
        0U) {
        log().error("Vulkan validation: {}", message);
    } else if ((message_severity &
                VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0U) {
        log().warn("Vulkan validation: {}", message);
    } else {
        log().debug("Vulkan validation: {}", message);
    }

    return VK_FALSE;
}

std::string api_version_string(std::uint32_t version)
{
    return std::to_string(VK_API_VERSION_MAJOR(version)) + "." +
           std::to_string(VK_API_VERSION_MINOR(version)) + "." +
           std::to_string(VK_API_VERSION_PATCH(version));
}

} // namespace

VulkanContext::VulkanContext(Window& window, bool enable_validation)
    : validation_enabled_{enable_validation}
{
    if (volkInitialize() != VK_SUCCESS) {
        throw std::runtime_error("Failed to initialize volk.");
    }

    const auto system_info = vkb::SystemInfo::get_system_info();
    if (!system_info) {
        throw std::runtime_error("Failed to query Vulkan system info: " +
                                 system_info.error().message());
    }

    log().info("Vulkan instance API available: {}",
               api_version_string(system_info->instance_api_version));
    log().debug("Vulkan instance extensions reported: {}",
                system_info->available_extensions.size());

    if (enable_validation && !system_info->validation_layers_available) {
        throw std::runtime_error(
            "VK_LAYER_KHRONOS_validation is not available.");
    }

    std::uint32_t glfw_extension_count = 0;
    const char** glfw_extensions =
        glfwGetRequiredInstanceExtensions(&glfw_extension_count);
    if (glfw_extensions == nullptr || glfw_extension_count == 0) {
        throw std::runtime_error(
            "GLFW did not report required Vulkan extensions.");
    }

    vkb::InstanceBuilder builder{};
    builder.set_app_name("Lumen Grove")
        .set_engine_name("Lumen Grove")
        .require_api_version(1, 3, 0)
        .enable_extensions(glfw_extension_count, glfw_extensions);

    if (enable_validation) {
        builder.enable_validation_layers(true)
            .use_default_debug_messenger()
            .set_debug_callback(debug_callback);
    }

    const auto instance_result = builder.build();
    if (!instance_result) {
        throw std::runtime_error("Failed to create Vulkan instance: " +
                                 instance_result.error().message());
    }

    vkb_instance_ = instance_result.value();
    instance_ = vkb_instance_.instance;
    debug_messenger_ = vkb_instance_.debug_messenger;

    volkLoadInstance(instance_);

    if (glfwCreateWindowSurface(
            instance_, window.native_handle(), nullptr, &surface_) !=
        VK_SUCCESS) {
        throw std::runtime_error("Failed to create Vulkan window surface.");
    }

    log().info("Vulkan instance created with validation {}",
               validation_enabled_ ? "enabled" : "disabled");
}

VulkanContext::~VulkanContext()
{
    if (instance_ == VK_NULL_HANDLE) {
        return;
    }

    if (surface_ != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance_, surface_, nullptr);
        surface_ = VK_NULL_HANDLE;
    }

    if (debug_messenger_ != VK_NULL_HANDLE) {
        vkb::destroy_debug_utils_messenger(
            instance_, debug_messenger_, nullptr);
        debug_messenger_ = VK_NULL_HANDLE;
    }

    vkDestroyInstance(instance_, nullptr);
    instance_ = VK_NULL_HANDLE;
    log().info("Vulkan instance destroyed");
}

} // namespace lg::vk
