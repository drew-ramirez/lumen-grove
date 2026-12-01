#pragma once

#include "app/Input.hpp"

#include <cstdint>
#include <string>

struct GLFWwindow;

namespace lg {

struct WindowExtent {
    std::uint32_t width{0};
    std::uint32_t height{0};
};

struct WindowConfig {
    std::uint32_t width{1280};
    std::uint32_t height{720};
    std::string title{"Lumen Grove"};
};

class Window {
  public:
    explicit Window(const WindowConfig& config);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    Window(Window&&) = delete;
    Window& operator=(Window&&) = delete;

    void poll_events();
    void wait_events();
    void request_close();

    [[nodiscard]] bool should_close() const;
    [[nodiscard]] bool is_minimized() const noexcept
    {
        return minimized_;
    }
    [[nodiscard]] bool consume_framebuffer_resized() noexcept;
    [[nodiscard]] WindowExtent framebuffer_extent() const noexcept
    {
        return framebuffer_extent_;
    }

    [[nodiscard]] GLFWwindow* native_handle() const noexcept
    {
        return window_;
    }
    [[nodiscard]] Input& input() noexcept
    {
        return input_;
    }
    [[nodiscard]] const Input& input() const noexcept
    {
        return input_;
    }

  private:
    static void key_callback(
        GLFWwindow* window, int key, int scancode, int action, int mods);
    static void
    mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
    static void
    cursor_position_callback(GLFWwindow* window, double x, double y);
    static void scroll_callback(GLFWwindow* window, double x, double y);
    static void
    framebuffer_size_callback(GLFWwindow* window, int width, int height);

    GLFWwindow* window_{nullptr};
    Input input_{};
    WindowExtent framebuffer_extent_{};
    bool framebuffer_resized_{false};
    bool minimized_{false};
};

} // namespace lg
