#include "app/Application.hpp"
#include "core/Logger.hpp"
#include "passes/ClearPass.hpp"
#include "passes/TrianglePass.hpp"
#include "render/RenderGraph.hpp"
#include "vk/Buffer.hpp"
#include "vk/Commands.hpp"
#include "vk/Device.hpp"
#include "vk/Image.hpp"
#include "vk/Memory.hpp"
#include "vk/PipelineCache.hpp"
#include "vk/Validation.hpp"
#include "vk/VulkanContext.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

constexpr VkExtent2D extent{.width = 64, .height = 64};
constexpr VkFormat color_format = VK_FORMAT_R8G8B8A8_UNORM;
constexpr std::size_t pixel_bytes = 4;
constexpr std::size_t image_bytes = extent.width * extent.height * pixel_bytes;
constexpr std::string_view clear_pass_name = "Offscreen clear";
constexpr std::string_view triangle_pass_name = "Offscreen triangle";
constexpr std::string_view copy_pass_name = "Offscreen copy";
constexpr std::string_view host_pass_name = "Offscreen readback";

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

void record_offscreen_triangle(VkCommandBuffer command_buffer,
                               const lg::passes::TrianglePass& triangle,
                               const lg::vk::Image& color,
                               const lg::vk::Buffer& readback)
{
    using lg::render::AccessKind;

    lg::render::RenderGraph graph{};
    const auto image = graph.add_image("Validation color",
                                       color.handle(),
                                       VK_IMAGE_ASPECT_COLOR_BIT,
                                       VK_IMAGE_LAYOUT_UNDEFINED);
    const auto buffer = graph.add_buffer(
        "Validation readback", readback.handle(), readback.size());
    const auto clear_pass = graph.add_pass(clear_pass_name);
    graph.use_image(clear_pass, image, AccessKind::color_attachment_write);
    const auto triangle_pass = graph.add_pass(triangle_pass_name);
    graph.use_image(
        triangle_pass, image, AccessKind::color_attachment_read_write);
    const auto copy_pass = graph.add_pass(copy_pass_name);
    graph.use_image(copy_pass, image, AccessKind::transfer_image_read);
    graph.use_buffer(copy_pass, buffer, AccessKind::transfer_buffer_write);
    const auto host_pass = graph.add_pass(host_pass_name);
    graph.use_buffer(host_pass, buffer, AccessKind::host_buffer_read);
    const auto compiled = graph.compile();

    const lg::passes::ClearPass clear{};
    constexpr std::array black{0.0F, 0.0F, 0.0F, 1.0F};
    compiled.emit_barriers_for_pass(command_buffer, clear_pass_name);
    clear.begin(command_buffer, color.view(), VK_NULL_HANDLE, extent, black);
    clear.end(command_buffer);

    compiled.emit_barriers_for_pass(command_buffer, triangle_pass_name);
    clear.begin(command_buffer,
                color.view(),
                VK_NULL_HANDLE,
                extent,
                black,
                VK_ATTACHMENT_LOAD_OP_LOAD);
    triangle.record(command_buffer, extent);
    clear.end(command_buffer);

    compiled.emit_barriers_for_pass(command_buffer, copy_pass_name);
    const VkBufferImageCopy region{
        .bufferOffset = 0,
        .bufferRowLength = 0,
        .bufferImageHeight = 0,
        .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                             .mipLevel = 0,
                             .baseArrayLayer = 0,
                             .layerCount = 1},
        .imageOffset = {},
        .imageExtent = {.width = extent.width,
                        .height = extent.height,
                        .depth = 1},
    };
    vkCmdCopyImageToBuffer(command_buffer,
                           color.handle(),
                           VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           readback.handle(),
                           1,
                           &region);

    compiled.emit_barriers_for_pass(command_buffer, host_pass_name);
}

void draw_and_read_back(const lg::vk::Device& device,
                        const lg::vk::Allocator& allocator)
{
    const lg::vk::Image color{
        allocator,
        lg::vk::ImageCreateInfo{
            .extent = extent,
            .format = color_format,
            .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                     VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .debug_name = "Validation color",
        },
    };
    const lg::vk::Buffer readback{
        allocator,
        lg::vk::BufferCreateInfo{
            .size = image_bytes,
            .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST,
            .allocation_flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT |
                                VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .debug_name = "Validation readback",
        },
    };
    lg::vk::PipelineCache pipeline_cache{};
    const lg::passes::TrianglePass triangle{
        device, pipeline_cache, color_format, VK_FORMAT_UNDEFINED};

    const auto vk_device = device.logical_device();
    const auto pool = lg::vk::create_command_pool(
        vk_device, device.queue_families().graphics);
    try {
        const auto command_buffer =
            lg::vk::allocate_primary_command_buffer(vk_device, pool);
        const VkCommandBufferBeginInfo begin{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .pNext = nullptr,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
            .pInheritanceInfo = nullptr,
        };
        check_vk(vkBeginCommandBuffer(command_buffer, &begin),
                 "Failed to begin validation command buffer.");
        record_offscreen_triangle(command_buffer, triangle, color, readback);
        check_vk(vkEndCommandBuffer(command_buffer),
                 "Failed to end validation command buffer.");

        const VkCommandBufferSubmitInfo commands{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .pNext = nullptr,
            .commandBuffer = command_buffer,
            .deviceMask = 0,
        };
        const VkSubmitInfo2 submit{
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
            .pNext = nullptr,
            .flags = 0,
            .waitSemaphoreInfoCount = 0,
            .pWaitSemaphoreInfos = nullptr,
            .commandBufferInfoCount = 1,
            .pCommandBufferInfos = &commands,
            .signalSemaphoreInfoCount = 0,
            .pSignalSemaphoreInfos = nullptr,
        };
        check_vk(
            vkQueueSubmit2(device.graphics_queue(), 1, &submit, VK_NULL_HANDLE),
            "Failed to submit the offscreen validation pass.");
        check_vk(vkQueueWaitIdle(device.graphics_queue()),
                 "Failed to wait for validation readback.");
    } catch (...) {
        vkDestroyCommandPool(vk_device, pool, nullptr);
        throw;
    }
    vkDestroyCommandPool(vk_device, pool, nullptr);

    std::array<std::uint8_t, image_bytes> pixels{};
    readback.read(std::as_writable_bytes(std::span{pixels}));
    constexpr auto center =
        ((extent.height / 2) * extent.width + extent.width / 2) * pixel_bytes;
    if (pixels.at(0) != 0 || pixels.at(1) != 0 || pixels.at(2) != 0 ||
        pixels.at(3) != 255 || pixels.at(center) <= 32 ||
        pixels.at(center + 1) <= 32 || pixels.at(center + 2) <= 32 ||
        pixels.at(center + 3) != 255) {
        throw std::runtime_error("Offscreen triangle readback did not match.");
    }
    lg::log().info("Offscreen triangle readback passed");
}

int run(int argc, char** argv)
{
    const std::string_view mode = argc > 1 ? argv[1] : "";
    if (mode == "--help") {
        std::cout << "lumen_validation [--offscreen | --windowed] "
                     "[--sync-validation] [--gpu-assisted-validation]\n"
                  << "Windowed options: --frames N, --gltf PATH, "
                     "--shadow-resolution N\n";
        return EXIT_SUCCESS;
    }
    const bool windowed = mode == "--windowed";
    const int first_option = windowed || mode == "--offscreen" ? 2 : 1;
    std::vector<const char*> arguments{argv[0], "--validation"};
    arguments.insert(arguments.end(), argv + first_option, argv + argc);
    auto config = lg::parse_arguments(arguments);
    if (config.smoke || !config.validation_enabled) {
        throw std::invalid_argument(
            "lumen_validation requires Vulkan validation.");
    }

    if (!config.validation_options.gpu_assisted) {
        config.validation_options.synchronization = true;
    }
    config.validation_options.check_memory_leaks = true;
    lg::vk::ValidationReport report{};

    if (windowed) {
        const auto frames = config.max_frames.value_or(6);
        if (frames == 0) {
            throw std::invalid_argument(
                "Windowed validation requires at least one frame.");
        }
        config.max_frames = frames;
        const auto status = lg::Application{config}.run(&report);
        if (status != EXIT_SUCCESS) {
            return status;
        }
        if (report.rendered_frames != frames) {
            throw std::runtime_error(
                "Windowed validation ended before all frames rendered.");
        }
    } else {
        if (config.max_frames || config.gltf_scene_path) {
            throw std::invalid_argument(
                "--frames and --gltf require --windowed.");
        }
        lg::initialize_logger();
        const lg::vk::VulkanContext context{
            true, config.validation_options, &report};
        const lg::vk::Device device{context};
        const lg::vk::Allocator allocator{context, device};
        draw_and_read_back(device, allocator);
    }

    const auto errors = report.errors.load();
    const auto allocations = report.live_allocations.load();
    std::cout << "Vulkan validation errors: " << errors
              << ", live VMA allocations: " << allocations << '\n';
    return errors == 0 && allocations == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

} // namespace

int main(int argc, char** argv)
{
    try {
        return run(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << "Validation failed: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
