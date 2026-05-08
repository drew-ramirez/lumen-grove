#include "render/Renderer.hpp"

#include "core/Logger.hpp"
#include "vk/Commands.hpp"
#include "vk/Sync.hpp"

#include <array>
#include <cstddef>

namespace lg {

Renderer::Renderer(Window& window, bool enable_validation)
    : window_{window}, context_{window, enable_validation}, device_{context_},
      swapchain_{device_, context_, window.framebuffer_extent()}
{
    create_frame_contexts();
    create_swapchain_sync();
    log().info("Renderer frame resources initialized");
}

Renderer::~Renderer()
{
    wait_idle();
    destroy_swapchain_sync();
    destroy_frame_contexts();
}

void Renderer::handle_window_resize()
{
    if (window_.consume_framebuffer_resized()) {
        recreate_swapchain();
    }
}

void Renderer::wait_idle() const
{
    device_.wait_idle();
}

void Renderer::create_frame_contexts()
{
    const auto device = device_.logical_device();
    for (auto& frame : frames_) {
        frame.command_pool =
            vk::create_command_pool(device, device_.queue_families().graphics);
        frame.command_buffer =
            vk::allocate_primary_command_buffer(device, frame.command_pool);
        frame.image_available = vk::create_binary_semaphore(device);
        frame.in_flight = vk::create_signaled_fence(device);
    }
}

void Renderer::create_swapchain_sync()
{
    const auto device = device_.logical_device();
    image_render_finished_.resize(swapchain_.image_count(), VK_NULL_HANDLE);

    for (auto& semaphore : image_render_finished_) {
        semaphore = vk::create_binary_semaphore(device);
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
}

} // namespace lg
