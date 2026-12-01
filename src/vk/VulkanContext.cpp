#include "vk/VulkanContext.hpp"

#include "core/Logger.hpp"
#include "platform/Window.hpp"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace lg::vk {
namespace {

constexpr auto validation_layer_name = "VK_LAYER_KHRONOS_validation";

VKAPI_ATTR VkBool32 VKAPI_CALL
debug_callback(VkDebugUtilsMessageSeverityFlagBitsEXT message_severity,
               VkDebugUtilsMessageTypeFlagsEXT message_type,
               const VkDebugUtilsMessengerCallbackDataEXT* callback_data,
               void* user_data) noexcept
{
    (void)message_type;

    const char* message =
        callback_data != nullptr && callback_data->pMessage != nullptr
            ? callback_data->pMessage
            : "<missing validation message>";

    const bool is_error = (message_severity &
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0U;
    if (auto* report = static_cast<ValidationReport*>(user_data);
        is_error && report != nullptr) {
        report->errors.fetch_add(1U, std::memory_order_relaxed);
    }

    try {
        if (is_error) {
            log().error("Vulkan validation: {}", message);
        } else if ((message_severity &
                    VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0U) {
            log().warn("Vulkan validation: {}", message);
        } else {
            log().debug("Vulkan validation: {}", message);
        }
    } catch (...) {
        // Vulkan owns the callback boundary. The report still counts errors.
    }

    return VK_FALSE;
}

std::string api_version_string(std::uint32_t version)
{
    return std::to_string(VK_API_VERSION_MAJOR(version)) + "." +
           std::to_string(VK_API_VERSION_MINOR(version)) + "." +
           std::to_string(VK_API_VERSION_PATCH(version));
}

bool validation_layer_supports_settings()
{
    std::uint32_t count{0};
    if (vkEnumerateInstanceExtensionProperties(
            validation_layer_name, &count, nullptr) != VK_SUCCESS ||
        count == 0U) {
        return false;
    }
    std::vector<VkExtensionProperties> extensions(count);
    if (vkEnumerateInstanceExtensionProperties(
            validation_layer_name, &count, extensions.data()) != VK_SUCCESS) {
        return false;
    }
    extensions.resize(count);
    return std::ranges::any_of(extensions, [](const auto& extension) {
        return std::string_view{extension.extensionName} ==
               VK_EXT_LAYER_SETTINGS_EXTENSION_NAME;
    });
}

} // namespace

VulkanContext::VulkanContext(Window& window,
                             bool enable_validation,
                             ValidationOptions options,
                             ValidationReport* report)
    : VulkanContext{&window, enable_validation, options, report}
{
}

VulkanContext::VulkanContext(bool enable_validation,
                             ValidationOptions options,
                             ValidationReport* report)
    : VulkanContext{nullptr, enable_validation, options, report}
{
}

VulkanContext::VulkanContext(Window* window,
                             bool enable_validation,
                             ValidationOptions options,
                             ValidationReport* report)
    : validation_enabled_{enable_validation},
      check_memory_leaks_{options.check_memory_leaks}, report_{report}
{
    const bool advanced_validation =
        options.synchronization || options.gpu_assisted;
    if (advanced_validation && !enable_validation) {
        throw std::invalid_argument(
            "Synchronization and GPU-assisted validation require Vulkan "
            "validation to be enabled.");
    }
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
    if (enable_validation && !system_info->debug_utils_available) {
        throw std::runtime_error(
            "Vulkan validation requires VK_EXT_debug_utils.");
    }
    if (advanced_validation && !validation_layer_supports_settings()) {
        throw std::runtime_error(
            "Synchronization and GPU-assisted validation require "
            "VK_EXT_layer_settings support from VK_LAYER_KHRONOS_validation.");
    }

    vkb::InstanceBuilder builder{};
    builder.set_app_name("Lumen Grove")
        .set_engine_name("Lumen Grove")
        .require_api_version(1, 3, 0)
        .set_headless(window == nullptr);
    if (window != nullptr) {
        std::uint32_t glfw_extension_count = 0;
        const char** glfw_extensions =
            glfwGetRequiredInstanceExtensions(&glfw_extension_count);
        if (glfw_extensions == nullptr || glfw_extension_count == 0) {
            throw std::runtime_error(
                "GLFW did not report required Vulkan extensions.");
        }
        builder.enable_extensions(glfw_extension_count, glfw_extensions);
    }

    if (enable_validation) {
        builder.enable_validation_layers(true)
            .use_default_debug_messenger()
            .set_debug_callback(debug_callback)
            .set_debug_callback_user_data_pointer(report_);
    }
    const VkBool32 enabled = VK_TRUE;
    if (options.synchronization) {
        builder.add_layer_setting(VkLayerSettingEXT{
            .pLayerName = validation_layer_name,
            .pSettingName = "validate_sync",
            .type = VK_LAYER_SETTING_TYPE_BOOL32_EXT,
            .valueCount = 1,
            .pValues = &enabled,
        });
    }
    if (options.gpu_assisted) {
        builder.add_layer_setting(VkLayerSettingEXT{
            .pLayerName = validation_layer_name,
            .pSettingName = "gpuav_enable",
            .type = VK_LAYER_SETTING_TYPE_BOOL32_EXT,
            .valueCount = 1,
            .pValues = &enabled,
        });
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

    if (window != nullptr && glfwCreateWindowSurface(instance_,
                                                     window->native_handle(),
                                                     nullptr,
                                                     &surface_) != VK_SUCCESS) {
        destroy();
        throw std::runtime_error("Failed to create Vulkan window surface.");
    }

    try {
        log().info("Vulkan instance created with validation {}",
                   validation_enabled_ ? "enabled" : "disabled");
        if (options.synchronization) {
            log().info("Requested Vulkan synchronization validation");
        }
        if (options.gpu_assisted) {
            log().info("Requested Vulkan GPU-assisted validation");
        }
    } catch (...) {
        destroy();
        throw;
    }
}

VulkanContext::~VulkanContext()
{
    destroy();
}

void VulkanContext::destroy() noexcept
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
    try {
        log().info("Vulkan instance destroyed");
    } catch (...) {
        // Teardown must not fail if logging is unavailable.
    }
}

} // namespace lg::vk
