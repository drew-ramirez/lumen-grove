#include "vk/Swapchain.hpp"

#include "core/Logger.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"
#include "vk/VulkanContext.hpp"

#include <VkBootstrap.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace lg::vk {

Swapchain::Swapchain(const Device& device,
                     const VulkanContext& context,
                     WindowExtent extent)
    : device_{device}, context_{context}
{
    build(extent, VK_NULL_HANDLE);
}

Swapchain::~Swapchain()
{
    destroy_swapchain_resources();
}

void Swapchain::recreate(WindowExtent extent)
{
    const VkSwapchainKHR old_swapchain = swapchain_;
    auto old_image_views = std::move(image_views_);

    swapchain_ = VK_NULL_HANDLE;
    images_.clear();
    build(extent, old_swapchain);

    for (const auto image_view : old_image_views) {
        vkDestroyImageView(device_.logical_device(), image_view, nullptr);
    }
    if (old_swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(device_.logical_device(), old_swapchain, nullptr);
    }
}

void Swapchain::build(WindowExtent extent, VkSwapchainKHR old_swapchain)
{
    vkb::SwapchainBuilder builder{device_.physical_device(),
                                  device_.logical_device(),
                                  context_.surface(),
                                  device_.queue_families().graphics,
                                  device_.queue_families().present};

    builder.set_desired_extent(extent.width, extent.height)
        .set_desired_format(VkSurfaceFormatKHR{
            .format = VK_FORMAT_B8G8R8A8_SRGB,
            .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,
        })
        .add_fallback_format(VkSurfaceFormatKHR{
            .format = VK_FORMAT_R8G8B8A8_SRGB,
            .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,
        })
        .set_desired_present_mode(VK_PRESENT_MODE_MAILBOX_KHR)
        .add_fallback_present_mode(VK_PRESENT_MODE_FIFO_KHR)
        .set_desired_min_image_count(vkb::SwapchainBuilder::TRIPLE_BUFFERING)
        .set_image_usage_flags(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);

    if (old_swapchain != VK_NULL_HANDLE) {
        builder.set_old_swapchain(old_swapchain);
    }

    auto swapchain_result = builder.build();
    if (!swapchain_result) {
        throw std::runtime_error("Failed to create Vulkan swapchain: " +
                                 swapchain_result.error().message());
    }

    auto vkb_swapchain = swapchain_result.value();
    swapchain_ = vkb_swapchain.swapchain;
    format_ = vkb_swapchain.image_format;
    extent_ = vkb_swapchain.extent;

    auto images_result = vkb_swapchain.get_images();
    auto image_views_result = vkb_swapchain.get_image_views();
    if (!images_result || !image_views_result) {
        throw std::runtime_error(
            "Failed to retrieve Vulkan swapchain images/views.");
    }

    images_ = images_result.value();
    image_views_ = image_views_result.value();
    name_resources();

    log().info("Swapchain created: {} image(s), format={}, extent={}x{}",
               images_.size(),
               static_cast<int>(format_),
               extent_.width,
               extent_.height);
}

void Swapchain::destroy_swapchain_resources()
{
    for (const auto image_view : image_views_) {
        vkDestroyImageView(device_.logical_device(), image_view, nullptr);
    }
    image_views_.clear();
    images_.clear();

    if (swapchain_ != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(device_.logical_device(), swapchain_, nullptr);
        swapchain_ = VK_NULL_HANDLE;
        log().info("Swapchain destroyed");
    }
}

void Swapchain::name_resources()
{
    for (std::size_t index = 0; index < images_.size(); ++index) {
        const auto suffix = std::to_string(index);
        set_object_name(device_.logical_device(),
                        VK_OBJECT_TYPE_IMAGE,
                        object_handle(images_[index]),
                        "Swapchain Image " + suffix);
        set_object_name(device_.logical_device(),
                        VK_OBJECT_TYPE_IMAGE_VIEW,
                        object_handle(image_views_[index]),
                        "Swapchain Image View " + suffix);
    }
}

} // namespace lg::vk
