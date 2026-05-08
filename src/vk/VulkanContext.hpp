#pragma once

#include <volk.h>

#include <VkBootstrap.h>

#include <cstdint>

namespace lg {
class Window;
}

namespace lg::vk {

class VulkanContext {
  public:
    VulkanContext(Window& window, bool enable_validation);
    ~VulkanContext();

    VulkanContext(const VulkanContext&) = delete;
    VulkanContext& operator=(const VulkanContext&) = delete;
    VulkanContext(VulkanContext&&) = delete;
    VulkanContext& operator=(VulkanContext&&) = delete;

    [[nodiscard]] VkInstance instance() const noexcept
    {
        return instance_;
    }
    [[nodiscard]] VkSurfaceKHR surface() const noexcept
    {
        return surface_;
    }
    [[nodiscard]] bool validation_enabled() const noexcept
    {
        return validation_enabled_;
    }
    [[nodiscard]] const vkb::Instance& vkb_instance() const noexcept
    {
        return vkb_instance_;
    }

  private:
    vkb::Instance vkb_instance_{};
    VkInstance instance_{VK_NULL_HANDLE};
    VkDebugUtilsMessengerEXT debug_messenger_{VK_NULL_HANDLE};
    VkSurfaceKHR surface_{VK_NULL_HANDLE};
    bool validation_enabled_{false};
};

} // namespace lg::vk
