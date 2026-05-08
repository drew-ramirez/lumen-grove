#pragma once

#include "platform/Window.hpp"

#include <volk.h>

#include <cstdint>
#include <vector>

namespace lg::vk {

class Device;
class VulkanContext;

class Swapchain {
  public:
    Swapchain(const Device& device,
              const VulkanContext& context,
              WindowExtent extent);
    ~Swapchain();

    Swapchain(const Swapchain&) = delete;
    Swapchain& operator=(const Swapchain&) = delete;
    Swapchain(Swapchain&&) = delete;
    Swapchain& operator=(Swapchain&&) = delete;

    void recreate(WindowExtent extent);

    [[nodiscard]] VkSwapchainKHR handle() const noexcept
    {
        return swapchain_;
    }
    [[nodiscard]] VkFormat format() const noexcept
    {
        return format_;
    }
    [[nodiscard]] VkExtent2D extent() const noexcept
    {
        return extent_;
    }
    [[nodiscard]] VkImage image(std::uint32_t index) const
    {
        return images_.at(index);
    }
    [[nodiscard]] VkImageView image_view(std::uint32_t index) const
    {
        return image_views_.at(index);
    }
    [[nodiscard]] std::size_t image_count() const noexcept
    {
        return images_.size();
    }

  private:
    void build(WindowExtent extent, VkSwapchainKHR old_swapchain);
    void destroy_swapchain_resources();
    void name_resources();

    const Device& device_;
    const VulkanContext& context_;
    VkSwapchainKHR swapchain_{VK_NULL_HANDLE};
    VkFormat format_{VK_FORMAT_UNDEFINED};
    VkExtent2D extent_{};
    std::vector<VkImage> images_{};
    std::vector<VkImageView> image_views_{};
};

} // namespace lg::vk
