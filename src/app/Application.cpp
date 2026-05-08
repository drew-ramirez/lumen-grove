#include "app/Application.hpp"

#include "app/Time.hpp"
#include "core/Logger.hpp"
#include "platform/Window.hpp"
#include "vk/Device.hpp"
#include "vk/Swapchain.hpp"
#include "vk/VulkanContext.hpp"

#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace lg {
namespace {

std::uint32_t parse_frame_count(std::string_view value)
{
    std::uint32_t parsed = 0;
    const auto* first = value.data();
    const auto* last = first + value.size();
    const auto result = std::from_chars(first, last, parsed);
    if (result.ec != std::errc{} || result.ptr != last) {
        throw std::invalid_argument("--frames expects an unsigned integer.");
    }
    return parsed;
}

} // namespace

ApplicationConfig parse_arguments(std::span<const char* const> args)
{
    ApplicationConfig config{};

    for (std::size_t index = 1; index < args.size(); ++index) {
        const std::string_view arg{args[index]};
        if (arg == "--smoke") {
            config.smoke = true;
        } else if (arg == "--validation") {
            config.validation_enabled = true;
        } else if (arg == "--no-validation") {
            config.validation_enabled = false;
        } else if (arg == "--frames") {
            if (index + 1 >= args.size()) {
                throw std::invalid_argument("--frames requires a value.");
            }
            ++index;
            config.max_frames = parse_frame_count(args[index]);
        } else {
            throw std::invalid_argument("Unknown command-line option: " +
                                        std::string{arg});
        }
    }

    return config;
}

Application::Application(ApplicationConfig config) : config_{config} {}

int Application::run()
{
    initialize_logger();
    log().info("Lumen Grove starting ({})",
#if defined(NDEBUG)
               "Release"
#else
               "Debug"
#endif
    );

    if (config_.smoke) {
        log().info(
            "Smoke startup validation completed without creating a window.");
        log().info("Lumen Grove shutdown");
        return 0;
    }

    Window window{WindowConfig{
        .width = config_.width,
        .height = config_.height,
        .title = std::string{config_.title},
    }};
    vk::VulkanContext context{window, config_.validation_enabled};
    vk::Device device{context};
    while (window.is_minimized() && !window.should_close()) {
        window.wait_events();
    }
    if (window.should_close()) {
        device.wait_idle();
        log().info("Lumen Grove shutdown after 0 processed frame(s)");
        return 0;
    }

    vk::Swapchain swapchain{device, context, window.framebuffer_extent()};
    FrameTimer timer{};

    std::uint32_t processed_frames = 0;
    while (!window.should_close()) {
        if (config_.max_frames && processed_frames >= *config_.max_frames) {
            break;
        }

        window.poll_events();
        if (window.input().is_key_down(Key::escape)) {
            window.request_close();
        }

        timer.tick();
        if (window.is_minimized()) {
            device.wait_idle();
            window.wait_events();
            continue;
        }
        if (window.consume_framebuffer_resized()) {
            device.wait_idle();
            swapchain.recreate(window.framebuffer_extent());
        }

        ++processed_frames;
    }

    device.wait_idle();
    log().info("Lumen Grove shutdown after {} processed frame(s)",
               processed_frames);
    return 0;
}

} // namespace lg
