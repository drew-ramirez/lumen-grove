#include "render/Renderer.hpp"

#include "core/Logger.hpp"
#include "vk/Commands.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Image.hpp"
#include "vk/Sync.hpp"

#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

namespace lg {
namespace {

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

} // namespace

Renderer::Renderer(Window& window, bool enable_validation)
    : window_{window}, context_{window, enable_validation}, device_{context_},
      swapchain_{device_, context_, window.framebuffer_extent()},
      triangle_pass_{device_, swapchain_.format(), VK_FORMAT_UNDEFINED}
{
    create_frame_contexts();
    create_swapchain_sync();
    log().info("Renderer initialized");
}

Renderer::~Renderer()
{
    wait_idle();
    destroy_frame_contexts();
    destroy_swapchain_sync();
}

bool Renderer::draw_frame(double elapsed_seconds)
{
    if (window_.consume_framebuffer_resized()) {
        recreate_swapchain();
        return false;
    }

    auto& frame = frames_.at(current_frame_);
    const auto device = device_.logical_device();

    check_vk(vkWaitForFences(device,
                             1,
                             &frame.in_flight,
                             VK_TRUE,
                             std::numeric_limits<std::uint64_t>::max()),
             "Failed while waiting for a frame fence.");

    std::uint32_t image_index = 0;
    const VkResult acquire_result =
        vkAcquireNextImageKHR(device,
                              swapchain_.handle(),
                              std::numeric_limits<std::uint64_t>::max(),
                              frame.image_available,
                              VK_NULL_HANDLE,
                              &image_index);

    if (acquire_result == VK_ERROR_OUT_OF_DATE_KHR) {
        recreate_swapchain();
        return false;
    }
    if (acquire_result != VK_SUCCESS && acquire_result != VK_SUBOPTIMAL_KHR) {
        throw std::runtime_error("Failed to acquire a swapchain image.");
    }

    check_vk(vkResetFences(device, 1, &frame.in_flight),
             "Failed to reset fence.");
    check_vk(vkResetCommandPool(device, frame.command_pool, 0),
             "Failed to reset command pool.");

    record_command_buffer(frame.command_buffer, image_index, elapsed_seconds);

    const VkSemaphoreSubmitInfo wait_semaphore{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .pNext = nullptr,
        .semaphore = frame.image_available,
        .value = 0,
        .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .deviceIndex = 0,
    };
    const VkCommandBufferSubmitInfo command_buffer_info{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .pNext = nullptr,
        .commandBuffer = frame.command_buffer,
        .deviceMask = 0,
    };
    const VkSemaphoreSubmitInfo signal_semaphore{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .pNext = nullptr,
        .semaphore = image_render_finished_.at(image_index),
        .value = 0,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,
        .deviceIndex = 0,
    };
    const VkSubmitInfo2 submit_info{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .pNext = nullptr,
        .flags = 0,
        .waitSemaphoreInfoCount = 1,
        .pWaitSemaphoreInfos = &wait_semaphore,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &command_buffer_info,
        .signalSemaphoreInfoCount = 1,
        .pSignalSemaphoreInfos = &signal_semaphore,
    };
    check_vk(vkQueueSubmit2(
                 device_.graphics_queue(), 1, &submit_info, frame.in_flight),
             "Failed to submit graphics work.");

    const VkSwapchainKHR swapchain_handle = swapchain_.handle();
    const VkPresentInfoKHR present_info{
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .pNext = nullptr,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &image_render_finished_.at(image_index),
        .swapchainCount = 1,
        .pSwapchains = &swapchain_handle,
        .pImageIndices = &image_index,
        .pResults = nullptr,
    };
    const VkResult present_result =
        vkQueuePresentKHR(device_.present_queue(), &present_info);

    const bool resized = window_.consume_framebuffer_resized();
    if (present_result == VK_ERROR_OUT_OF_DATE_KHR ||
        present_result == VK_SUBOPTIMAL_KHR || resized) {
        recreate_swapchain();
    } else if (present_result != VK_SUCCESS) {
        throw std::runtime_error("Failed to present a swapchain image.");
    }

    current_frame_ = (current_frame_ + 1) % frames_in_flight;
    return true;
}

void Renderer::wait_idle() const
{
    device_.wait_idle();
}

void Renderer::create_frame_contexts()
{
    const auto device = device_.logical_device();
    for (std::size_t index = 0; index < frames_.size(); ++index) {
        auto& frame = frames_[index];
        frame.command_pool =
            vk::create_command_pool(device, device_.queue_families().graphics);
        frame.command_buffer =
            vk::allocate_primary_command_buffer(device, frame.command_pool);
        frame.image_available = vk::create_binary_semaphore(device);
        frame.in_flight = vk::create_signaled_fence(device);

        const auto suffix = std::to_string(index);
        vk::set_object_name(device,
                            VK_OBJECT_TYPE_COMMAND_POOL,
                            vk::object_handle(frame.command_pool),
                            "Frame Command Pool " + suffix);
        vk::set_object_name(device,
                            VK_OBJECT_TYPE_COMMAND_BUFFER,
                            vk::object_handle(frame.command_buffer),
                            "Frame Command Buffer " + suffix);
        vk::set_object_name(device,
                            VK_OBJECT_TYPE_SEMAPHORE,
                            vk::object_handle(frame.image_available),
                            "Image Available Semaphore " + suffix);
        vk::set_object_name(device,
                            VK_OBJECT_TYPE_FENCE,
                            vk::object_handle(frame.in_flight),
                            "Frame Fence " + suffix);
    }
}

void Renderer::create_swapchain_sync()
{
    const auto device = device_.logical_device();
    image_render_finished_.resize(swapchain_.image_count(), VK_NULL_HANDLE);

    for (std::size_t index = 0; index < image_render_finished_.size();
         ++index) {
        image_render_finished_[index] = vk::create_binary_semaphore(device);
        vk::set_object_name(device,
                            VK_OBJECT_TYPE_SEMAPHORE,
                            vk::object_handle(image_render_finished_[index]),
                            "Swapchain Image Render Finished Semaphore " +
                                std::to_string(index));
    }
}

void Renderer::destroy_frame_contexts() noexcept
{
    const auto device = device_.logical_device();
    for (auto& frame : frames_) {
        if (frame.in_flight != VK_NULL_HANDLE) {
            vkDestroyFence(device, frame.in_flight, nullptr);
            frame.in_flight = VK_NULL_HANDLE;
        }
        if (frame.image_available != VK_NULL_HANDLE) {
            vkDestroySemaphore(device, frame.image_available, nullptr);
            frame.image_available = VK_NULL_HANDLE;
        }
        if (frame.command_pool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(device, frame.command_pool, nullptr);
            frame.command_pool = VK_NULL_HANDLE;
            frame.command_buffer = VK_NULL_HANDLE;
        }
    }
}

void Renderer::destroy_swapchain_sync() noexcept
{
    const auto device = device_.logical_device();
    for (auto& semaphore : image_render_finished_) {
        if (semaphore != VK_NULL_HANDLE) {
            vkDestroySemaphore(device, semaphore, nullptr);
            semaphore = VK_NULL_HANDLE;
        }
    }
    image_render_finished_.clear();
}

void Renderer::recreate_swapchain()
{
    const auto extent = window_.framebuffer_extent();
    if (extent.width == 0 || extent.height == 0) {
        return;
    }

    wait_idle();
    destroy_swapchain_sync();
    swapchain_.recreate(extent);
    create_swapchain_sync();
    triangle_pass_.recreate(swapchain_.format(), VK_FORMAT_UNDEFINED);
}

void Renderer::record_command_buffer(VkCommandBuffer command_buffer,
                                     std::uint32_t image_index,
                                     double elapsed_seconds)
{
    const VkCommandBufferBeginInfo begin_info{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .pNext = nullptr,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
        .pInheritanceInfo = nullptr,
    };
    check_vk(vkBeginCommandBuffer(command_buffer, &begin_info),
             "Failed to begin command buffer.");

    const auto image = swapchain_.image(image_index);
    const auto image_view = swapchain_.image_view(image_index);
    const auto extent = swapchain_.extent();

    {
        const vk::ScopedCommandLabel frame_label{
            command_buffer, "Frame", 0.1F, 0.4F, 0.9F};

        vk::transition_color_image(
            command_buffer,
            image,
            VK_IMAGE_LAYOUT_UNDEFINED,
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_ACCESS_2_NONE,
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);

        {
            const vk::ScopedCommandLabel clear_label{
                command_buffer, "Clear + Triangle Pass", 0.2F, 0.8F, 0.3F};
            clear_pass_.begin(
                command_buffer, image_view, extent, elapsed_seconds);
            triangle_pass_.record(command_buffer, extent);
            clear_pass_.end(command_buffer);
        }

        vk::transition_color_image(
            command_buffer,
            image,
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
            VK_PIPELINE_STAGE_2_NONE,
            VK_ACCESS_2_NONE);
    }

    check_vk(vkEndCommandBuffer(command_buffer),
             "Failed to end command buffer.");
}

} // namespace lg
