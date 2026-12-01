#pragma once

#include <volk.h>

#include <cstdint>

namespace lg::vk {

class VulkanContext;

struct QueueFamilyIndices {
    std::uint32_t graphics{0};
    std::uint32_t present{0};
};

class Device {
  public:
    explicit Device(const VulkanContext& context);
    ~Device();

    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;
    Device(Device&&) = delete;
    Device& operator=(Device&&) = delete;

    [[nodiscard]] VkPhysicalDevice physical_device() const noexcept
    {
        return physical_device_;
    }
    [[nodiscard]] VkDevice logical_device() const noexcept
    {
        return device_;
    }
    [[nodiscard]] VkQueue graphics_queue() const noexcept
    {
        return graphics_queue_;
    }
    [[nodiscard]] VkQueue present_queue() const noexcept
    {
        return present_queue_;
    }
    [[nodiscard]] const QueueFamilyIndices& queue_families() const noexcept
    {
        return queue_families_;
    }
    [[nodiscard]] bool has_memory_budget_extension() const noexcept
    {
        return memory_budget_extension_;
    }

    void wait_idle() const;

  private:
    VkPhysicalDevice physical_device_{VK_NULL_HANDLE};
    VkDevice device_{VK_NULL_HANDLE};
    VkQueue graphics_queue_{VK_NULL_HANDLE};
    VkQueue present_queue_{VK_NULL_HANDLE};
    QueueFamilyIndices queue_families_{};
    bool memory_budget_extension_{false};
};

} // namespace lg::vk
