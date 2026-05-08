#pragma once

#include "platform/Window.hpp"
#include "vk/Device.hpp"
#include "vk/FrameContext.hpp"
#include "vk/Swapchain.hpp"
#include "vk/VulkanContext.hpp"

#include <array>
#include <vector>

namespace lg {

class Renderer {
  public:
    Renderer(Window& window, bool enable_validation);
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    Renderer(Renderer&&) = delete;
    Renderer& operator=(Renderer&&) = delete;

    void handle_window_resize();
    void wait_idle() const;

  private:
    static constexpr std::size_t frames_in_flight = 2;

    void create_frame_contexts();
    void create_swapchain_sync();
    void destroy_frame_contexts() noexcept;
    void destroy_swapchain_sync() noexcept;
    void recreate_swapchain();

    Window& window_;
    vk::VulkanContext context_;
    vk::Device device_;
    vk::Swapchain swapchain_;
    std::array<vk::FrameContext, frames_in_flight> frames_{};
    std::vector<VkSemaphore> image_render_finished_{};
};

} // namespace lg
