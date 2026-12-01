#pragma once

#include "vk/Validation.hpp"

#include <volk.h>

#include <VkBootstrap.h>

#include <cstdint>

namespace lg {
class Window;
}

namespace lg::vk {

class VulkanContext {
  public:
    VulkanContext(Window& window,
                  bool enable_validation,
                  ValidationOptions options = {},
                  ValidationReport* report = nullptr);
    explicit VulkanContext(bool enable_validation,
                           ValidationOptions options = {},
                           ValidationReport* report = nullptr);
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
    [[nodiscard]] bool checks_memory_leaks() const noexcept
    {
        return check_memory_leaks_;
    }
    [[nodiscard]] ValidationReport* validation_report() const noexcept
    {
        return report_;
    }
    [[nodiscard]] const vkb::Instance& vkb_instance() const noexcept
    {
        return vkb_instance_;
    }

  private:
    VulkanContext(Window* window,
                  bool enable_validation,
                  ValidationOptions options,
                  ValidationReport* report);
    void destroy() noexcept;

    vkb::Instance vkb_instance_{};
    VkInstance instance_{VK_NULL_HANDLE};
    VkDebugUtilsMessengerEXT debug_messenger_{VK_NULL_HANDLE};
    VkSurfaceKHR surface_{VK_NULL_HANDLE};
    bool validation_enabled_{false};
    bool check_memory_leaks_{false};
    ValidationReport* report_{nullptr};
};

} // namespace lg::vk
