#include "app/Application.hpp"
#include "core/Logger.hpp"
#include "passes/ClearPass.hpp"
#include "render/Camera.hpp"
#include "render/RenderGraph.hpp"
#include "render/RenderState.hpp"
#include "vk/Buffer.hpp"
#include "vk/Commands.hpp"
#include "vk/Device.hpp"
#include "vk/Image.hpp"
#include "vk/Memory.hpp"
#include "vk/Pipeline.hpp"
#include "vk/ShaderModule.hpp"
#include "vk/UploadContext.hpp"
#include "vk/Validation.hpp"
#include "vk/VulkanContext.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include <glm/gtc/constants.hpp>

namespace {

constexpr VkExtent2D extent{.width = 64, .height = 64};
constexpr VkFormat color_format = VK_FORMAT_R8G8B8A8_UNORM;
constexpr VkFormat depth_format = VK_FORMAT_D32_SFLOAT;
constexpr std::size_t pixel_bytes = 4;
constexpr std::size_t image_bytes = extent.width * extent.height * pixel_bytes;
constexpr std::string_view clear_pass_name = "Offscreen clear";
constexpr std::string_view triangle_pass_name = "Offscreen triangle";
constexpr std::string_view copy_pass_name = "Offscreen copy";
constexpr std::string_view host_pass_name = "Offscreen readback";

struct DepthDraw {
    glm::mat4 projection;
    glm::vec4 color_distance;
    glm::vec4 placement;
};

static_assert(sizeof(DepthDraw) == 96);
constexpr VkPushConstantRange depth_draw_range{
    .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
    .offset = 0,
    .size = sizeof(DepthDraw),
};

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

void draw_depth_triangles(VkCommandBuffer command_buffer,
                          const lg::vk::GraphicsPipeline& pipeline)
{
    const auto viewport = lg::render::world_viewport(extent);
    const VkRect2D scissor{.offset = VkOffset2D{}, .extent = extent};
    vkCmdBindPipeline(
        command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.handle());
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);

    const lg::Camera camera{
        .vertical_fov_radians = glm::half_pi<float>(),
        .near_plane = 0.1F,
        .far_plane = 16.0F,
    };
    const auto projection = lg::camera_projection_matrix(camera, 1.0F);
    constexpr glm::vec4 near_green{0.0F, 1.0F, 0.0F, 1.0F};
    constexpr glm::vec4 far_red{1.0F, 0.0F, 0.0F, 4.0F};
    constexpr glm::vec4 left{-0.47F, 0.25F, 0.0F, 0.0F};
    constexpr glm::vec4 right{0.47F, 0.25F, 0.0F, 0.0F};
    constexpr glm::vec4 back_facing{0.0F, -0.5F, 1.0F, 0.0F};
    const std::array draws{
        DepthDraw{projection, near_green, left},
        DepthDraw{projection, far_red, left},
        DepthDraw{projection, far_red, right},
        DepthDraw{projection, near_green, right},
        DepthDraw{projection, near_green, back_facing},
    };
    for (const auto& draw : draws) {
        vkCmdPushConstants(command_buffer,
                           pipeline.layout(),
                           depth_draw_range.stageFlags,
                           depth_draw_range.offset,
                           depth_draw_range.size,
                           &draw);
        vkCmdDraw(command_buffer, 3, 1, 0, 0);
    }
}

void record_offscreen_triangle(VkCommandBuffer command_buffer,
                               const lg::vk::GraphicsPipeline& pipeline,
                               const lg::vk::Image& color,
                               const lg::vk::Image& depth,
                               const lg::vk::Buffer& readback)
{
    using lg::render::AccessKind;

    lg::render::RenderGraph graph{};
    const auto image = graph.add_image("Validation color",
                                       color.handle(),
                                       VK_IMAGE_ASPECT_COLOR_BIT,
                                       VK_IMAGE_LAYOUT_UNDEFINED);
    const auto depth_image = graph.add_image("Validation depth",
                                             depth.handle(),
                                             VK_IMAGE_ASPECT_DEPTH_BIT,
                                             VK_IMAGE_LAYOUT_UNDEFINED);
    const auto buffer = graph.add_buffer(
        "Validation readback", readback.handle(), readback.size());
    const auto clear_pass = graph.add_pass(clear_pass_name);
    graph.use_image(clear_pass, image, AccessKind::color_attachment_write);
    const auto triangle_pass = graph.add_pass(triangle_pass_name);
    graph.use_image(
        triangle_pass, image, AccessKind::color_attachment_read_write);
    graph.use_image(
        triangle_pass, depth_image, AccessKind::depth_attachment_write);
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
                depth.view(),
                extent,
                black,
                VK_ATTACHMENT_LOAD_OP_LOAD);
    draw_depth_triangles(command_buffer, pipeline);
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
    const lg::vk::Image depth{
        allocator,
        lg::vk::ImageCreateInfo{
            .extent = extent,
            .format = depth_format,
            .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            .aspect = VK_IMAGE_ASPECT_DEPTH_BIT,
            .debug_name = "Validation depth",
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
    const auto vk_device = device.logical_device();
    const std::filesystem::path shader_dir{LG_SHADER_DIR};
    const lg::vk::ShaderModule vertex_shader{
        vk_device, shader_dir / "raster/validation_depth.vert.spv"};
    const lg::vk::ShaderModule fragment_shader{
        vk_device, shader_dir / "raster/triangle.frag.spv"};
    const lg::vk::ShaderInterfaceSpec shader_spec{
        .name = "Validation depth",
        .push_constants = {{.stages = depth_draw_range.stageFlags,
                            .size = depth_draw_range.size,
                            .name = "DepthDraw"}},
    };
    const lg::vk::GraphicsPipeline pipeline{
        vk_device,
        lg::vk::GraphicsPipelineCreateInfo{
            .color_format = color_format,
            .depth_format = depth_format,
            .render_state = {.cull_mode = VK_CULL_MODE_BACK_BIT,
                             .depth_test_enabled = true,
                             .depth_write_enabled = true},
            .vertex_shader = &vertex_shader,
            .fragment_shader = &fragment_shader,
            .push_constant_ranges = std::span{&depth_draw_range, 1},
            .shader_interface = &shader_spec,
            .debug_name = "Validation depth",
        }};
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
        record_offscreen_triangle(
            command_buffer, pipeline, color, depth, readback);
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
    const auto pixel = [&pixels](std::size_t x, std::size_t y) {
        const auto index = (y * extent.width + x) * pixel_bytes;
        return std::array{pixels.at(index),
                          pixels.at(index + 1),
                          pixels.at(index + 2),
                          pixels.at(index + 3)};
    };
    constexpr std::array<std::uint8_t, 4> black{0, 0, 0, 255};
    constexpr std::array<std::uint8_t, 4> green{0, 255, 0, 255};
    if (pixel(17, 24) != green || pixel(47, 24) != green) {
        throw std::runtime_error(
            "Offscreen reversed-Z draw order or viewport did not match.");
    }
    if (pixel(32, 48) != black || pixel(0, 0) != black) {
        throw std::runtime_error(
            "Offscreen back-face culling or clear color did not match.");
    }
    lg::log().info("Offscreen triangle readback passed with reversed-Z and "
                   "back-face culling");
}

void verify_staging_ring(const lg::vk::Device& device,
                         const lg::vk::Allocator& allocator)
{
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device.physical_device(), &properties);
    const auto alignment =
        std::max({VkDeviceSize{16},
                  properties.limits.nonCoherentAtomSize,
                  properties.limits.optimalBufferCopyOffsetAlignment});
    const auto capacity = 4 * alignment;
    const std::array sizes{
        alignment, 2 * alignment, 2 * alignment, 5 * alignment};
    const lg::vk::Buffer readback{
        allocator,
        lg::vk::BufferCreateInfo{
            .size = 10 * alignment,
            .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST,
            .allocation_flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT |
                                VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .debug_name = "Upload validation readback",
        },
    };
    lg::vk::UploadContext uploads{allocator, device, capacity};
    std::array<VkBuffer, sizes.size()> sources{};
    std::array<VkDeviceSize, sizes.size()> source_offsets{};
    std::vector<std::byte> expected(static_cast<std::size_t>(readback.size()));
    VkDeviceSize destination_offset = 0;
    std::uint64_t serial = 0;
    for (std::size_t index = 0; index < sizes.size(); ++index) {
        const auto size = sizes.at(index);
        auto data = std::span{expected}.subspan(
            static_cast<std::size_t>(destination_offset),
            static_cast<std::size_t>(size));
        std::ranges::fill(data, static_cast<std::byte>(0xA1 + index));
        serial = uploads.submit(
            data,
            [&](VkCommandBuffer command, VkBuffer source, VkDeviceSize offset) {
                sources.at(index) = source;
                source_offsets.at(index) = offset;
                const VkBufferCopy copy{.srcOffset = offset,
                                        .dstOffset = destination_offset,
                                        .size = size};
                vkCmdCopyBuffer(command, source, readback.handle(), 1, &copy);
                const VkBufferMemoryBarrier2 host_barrier{
                    .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
                    .pNext = nullptr,
                    .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                    .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                    .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
                    .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT,
                    .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                    .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                    .buffer = readback.handle(),
                    .offset = destination_offset,
                    .size = size,
                };
                const VkDependencyInfo dependency{
                    .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                    .pNext = nullptr,
                    .dependencyFlags = 0,
                    .memoryBarrierCount = 0,
                    .pMemoryBarriers = nullptr,
                    .bufferMemoryBarrierCount = 1,
                    .pBufferMemoryBarriers = &host_barrier,
                    .imageMemoryBarrierCount = 0,
                    .pImageMemoryBarriers = nullptr,
                };
                vkCmdPipelineBarrier2(command, &dependency);
            });
        destination_offset += size;
    }
    uploads.wait_for(serial);
    if (source_offsets !=
            std::array{
                VkDeviceSize{0}, alignment, VkDeviceSize{0}, VkDeviceSize{0}} ||
        sources[0] != sources[1] || sources[0] != sources[2] ||
        sources[0] == sources[3]) {
        throw std::runtime_error(
            "Upload ring did not wrap or spill as expected.");
    }
    std::vector<std::byte> actual(expected.size());
    readback.read(actual);
    if (actual != expected) {
        throw std::runtime_error("Staging upload readback did not match.");
    }
    lg::log().info(
        "Staging upload readback passed with offset, wrap, and overflow");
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
        verify_staging_ring(device, allocator);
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
