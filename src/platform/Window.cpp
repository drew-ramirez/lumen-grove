#include "platform/Window.hpp"

#include "core/Logger.hpp"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <stdexcept>

namespace lg {
namespace {

std::uint32_t clamp_extent_component(int value)
{
    return static_cast<std::uint32_t>(std::max(value, 0));
}

void glfw_error_callback(int error, const char* description)
{
    log().error("GLFW error {}: {}", error, description);
}

std::optional<Key> map_key(int key)
{
    switch (key) {
    case GLFW_KEY_ESCAPE:
        return Key::escape;
    case GLFW_KEY_W:
        return Key::w;
    case GLFW_KEY_A:
        return Key::a;
    case GLFW_KEY_S:
        return Key::s;
    case GLFW_KEY_D:
        return Key::d;
    case GLFW_KEY_Q:
        return Key::q;
    case GLFW_KEY_E:
        return Key::e;
    default:
        return std::nullopt;
    }
}

std::optional<MouseButton> map_mouse_button(int button)
{
    switch (button) {
    case GLFW_MOUSE_BUTTON_LEFT:
        return MouseButton::left;
    case GLFW_MOUSE_BUTTON_RIGHT:
        return MouseButton::right;
    default:
        return std::nullopt;
    }
}

} // namespace

Window::Window(const WindowConfig& config)
{
    glfwSetErrorCallback(glfw_error_callback);
    if (glfwInit() != GLFW_TRUE) {
        throw std::runtime_error("Failed to initialize GLFW.");
    }

    if (glfwVulkanSupported() != GLFW_TRUE) {
        glfwTerminate();
        throw std::runtime_error(
            "GLFW could not find Vulkan loader/ICD support.");
    }

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    window_ = glfwCreateWindow(static_cast<int>(config.width),
                               static_cast<int>(config.height),
                               config.title.c_str(),
                               nullptr,
                               nullptr);
    if (window_ == nullptr) {
        glfwTerminate();
        throw std::runtime_error("Failed to create GLFW window.");
    }

    glfwSetWindowUserPointer(window_, this);
    glfwSetKeyCallback(window_, key_callback);
    glfwSetMouseButtonCallback(window_, mouse_button_callback);
    glfwSetCursorPosCallback(window_, cursor_position_callback);
    glfwSetScrollCallback(window_, scroll_callback);
    glfwSetFramebufferSizeCallback(window_, framebuffer_size_callback);

    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window_, &width, &height);
    framebuffer_size_callback(window_, width, height);
    framebuffer_resized_ = false;

    log().info("Window created: {}x{} '{}'",
               config.width,
               config.height,
               config.title);
}

Window::~Window()
{
    if (window_ != nullptr) {
        glfwDestroyWindow(window_);
        window_ = nullptr;
    }
    glfwTerminate();
    log().info("Window destroyed");
}

void Window::poll_events()
{
    glfwPollEvents();
}

void Window::wait_events()
{
    glfwWaitEvents();
}

void Window::request_close()
{
    glfwSetWindowShouldClose(window_, GLFW_TRUE);
}

bool Window::should_close() const
{
    return glfwWindowShouldClose(window_) == GLFW_TRUE;
}

bool Window::consume_framebuffer_resized() noexcept
{
    const bool was_resized = framebuffer_resized_;
    framebuffer_resized_ = false;
    return was_resized;
}

void Window::key_callback(
    GLFWwindow* window, int key, int scancode, int action, int mods)
{
    (void)scancode;
    (void)mods;
    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
    const auto mapped_key = map_key(key);
    if (self == nullptr || !mapped_key) {
        return;
    }

    if (action == GLFW_PRESS) {
        self->input_.set_key_down(*mapped_key, true);
    } else if (action == GLFW_RELEASE) {
        self->input_.set_key_down(*mapped_key, false);
    }
}

void Window::mouse_button_callback(GLFWwindow* window,
                                   int button,
                                   int action,
                                   int mods)
{
    (void)mods;
    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
    const auto mapped_button = map_mouse_button(button);
    if (self == nullptr || !mapped_button) {
        return;
    }

    if (action == GLFW_PRESS) {
        self->input_.set_mouse_button_down(*mapped_button, true);
        if (*mapped_button == MouseButton::right) {
            self->input_.set_cursor_captured(true);
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }
    } else if (action == GLFW_RELEASE) {
        self->input_.set_mouse_button_down(*mapped_button, false);
        if (*mapped_button == MouseButton::right) {
            self->input_.set_cursor_captured(false);
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
    }
}

void Window::cursor_position_callback(GLFWwindow* window, double x, double y)
{
    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
    if (self != nullptr) {
        self->input_.set_cursor_position(x, y);
    }
}

void Window::scroll_callback(GLFWwindow* window, double x, double y)
{
    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
    if (self != nullptr) {
        self->input_.add_scroll_delta(x, y);
    }
}

void Window::framebuffer_size_callback(GLFWwindow* window,
                                       int width,
                                       int height)
{
    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
    if (self == nullptr) {
        return;
    }

    self->framebuffer_extent_ = WindowExtent{
        .width = clamp_extent_component(width),
        .height = clamp_extent_component(height),
    };
    self->minimized_ = width == 0 || height == 0;
    self->framebuffer_resized_ = true;
    log().info("Framebuffer resized: {}x{}", width, height);
}

} // namespace lg
