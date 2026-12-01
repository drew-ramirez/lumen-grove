#include "app/Application.hpp"
#include "assets/AssetManager.hpp"
#include "assets/AssetPaths.hpp"
#include "assets/GltfLoader.hpp"
#include "core/Logger.hpp"
#include "passes/ClearPass.hpp"
#include "passes/PathTracePass.hpp"
#include "passes/ToneMapPass.hpp"
#include "platform/Window.hpp"
#include "render/Camera.hpp"
#include "render/RenderGraph.hpp"
#include "render/RenderState.hpp"
#include "render/Renderer.hpp"
#include "render/Texture.hpp"
#include "vk/Buffer.hpp"
#include "vk/Commands.hpp"
#include "vk/DeletionQueue.hpp"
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
#include <optional>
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

template <typename Record>
void submit_offscreen(const lg::vk::Device& device, Record record)
{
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
        record(command_buffer);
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
}

void copy_offscreen_color(VkCommandBuffer command_buffer,
                          const lg::vk::Image& color,
                          const lg::vk::Buffer& readback)
{
    const auto size = color.extent();
    const VkBufferImageCopy region{
        .bufferOffset = 0,
        .bufferRowLength = 0,
        .bufferImageHeight = 0,
        .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                             .mipLevel = 0,
                             .baseArrayLayer = 0,
                             .layerCount = 1},
        .imageOffset = {},
        .imageExtent = {.width = size.width, .height = size.height, .depth = 1},
    };
    vkCmdCopyImageToBuffer(command_buffer,
                           color.handle(),
                           VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           readback.handle(),
                           1,
                           &region);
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
    copy_offscreen_color(command_buffer, color, readback);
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
    const lg::vk::ShaderModule vertex_shader{
        vk_device, lg::assets::shader_path("raster/validation_depth.vert.spv")};
    const lg::vk::ShaderModule fragment_shader{
        vk_device, lg::assets::shader_path("raster/triangle.frag.spv")};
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
    submit_offscreen(device, [&](VkCommandBuffer command_buffer) {
        record_offscreen_triangle(
            command_buffer, pipeline, color, depth, readback);
    });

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

void verify_tone_map(const lg::vk::Device& device,
                     const lg::vk::Allocator& allocator)
{
    using lg::render::AccessKind;
    struct Sample {
        std::array<float, 4> hdr;
        std::array<int, pixel_bytes> expected;
        float bloom{0.0F};
        lg::render::ToneMapSettings settings{};
    };
    constexpr VkExtent2D sample_extent{.width = 1, .height = 1};
    constexpr std::string_view tone_map_name = "Offscreen tone map";
    constexpr auto read_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    constexpr std::array samples{
        Sample{.hdr = {0.02F, 0.02F, 0.02F, 1.0F}, .expected = {8, 8, 8, 255}},
        Sample{.hdr = {4.0F, 1.0F, 0.25F, 1.0F},
               .expected = {253, 182, 158, 255}},
        Sample{.hdr = {0.22F, 0.22F, 0.22F, 1.0F},
               .expected = {147, 147, 147, 255},
               .bloom = 0.5F},
        Sample{.hdr = {0.22F, 0.22F, 0.22F, 1.0F},
               .expected = {75, 75, 75, 255},
               .bloom = 0.5F,
               .settings = {.debug_mode = static_cast<int>(
                                lg::render::ToneMapDebugMode::bloom)}},
    };
    const lg::vk::Image input{
        allocator,
        lg::vk::ImageCreateInfo{
            .extent = sample_extent,
            .format = lg::render::hdr_scene_color_format,
            .usage = lg::render::hdr_scene_color_usage,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .debug_name = "Validation tone map HDR input",
        },
    };
    const lg::vk::Buffer readback{
        allocator,
        lg::vk::BufferCreateInfo{
            .size = pixel_bytes,
            .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST,
            .allocation_flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT |
                                VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .debug_name = "Validation tone map readback",
        },
    };
    lg::passes::ToneMapPass tone_map{device, color_format};
    tone_map.set_input_images(
        input.view(), read_layout, input.view(), read_layout);
    for (const auto format : {color_format, VK_FORMAT_R8G8B8A8_SRGB}) {
        if (format != color_format) {
            tone_map.recreate(format);
        }
        const lg::vk::Image target{
            allocator,
            lg::vk::ImageCreateInfo{
                .extent = sample_extent,
                .format = format,
                .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                         VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
                .debug_name = "Validation tone map output",
            },
        };
        lg::render::RenderGraph graph{};
        const auto hdr = graph.add_image("Validation HDR",
                                         input.handle(),
                                         VK_IMAGE_ASPECT_COLOR_BIT,
                                         VK_IMAGE_LAYOUT_UNDEFINED);
        const auto output = graph.add_image("Validation tone map output",
                                            target.handle(),
                                            VK_IMAGE_ASPECT_COLOR_BIT,
                                            VK_IMAGE_LAYOUT_UNDEFINED);
        const auto buffer = graph.add_buffer(
            "Validation tone map readback", readback.handle(), readback.size());
        const auto clear_pass = graph.add_pass(clear_pass_name);
        graph.use_image(clear_pass, hdr, AccessKind::color_attachment_write);
        const auto tone_map_pass = graph.add_pass(tone_map_name);
        graph.use_image(tone_map_pass, hdr, AccessKind::sampled_read);
        graph.use_image(
            tone_map_pass, output, AccessKind::color_attachment_write);
        const auto copy_pass = graph.add_pass(copy_pass_name);
        graph.use_image(copy_pass, output, AccessKind::transfer_image_read);
        graph.use_buffer(copy_pass, buffer, AccessKind::transfer_buffer_write);
        const auto host_pass = graph.add_pass(host_pass_name);
        graph.use_buffer(host_pass, buffer, AccessKind::host_buffer_read);
        const auto compiled = graph.compile();
        for (const auto& sample : samples) {
            submit_offscreen(device, [&](VkCommandBuffer command_buffer) {
                const lg::passes::ClearPass clear{};
                compiled.emit_barriers_for_pass(command_buffer,
                                                clear_pass_name);
                clear.begin(command_buffer,
                            input.view(),
                            VK_NULL_HANDLE,
                            sample_extent,
                            sample.hdr);
                clear.end(command_buffer);
                compiled.emit_barriers_for_pass(command_buffer, tone_map_name);
                tone_map.record(command_buffer,
                                target.view(),
                                sample_extent,
                                sample.settings,
                                sample.bloom);
                compiled.emit_barriers_for_pass(command_buffer, copy_pass_name);
                copy_offscreen_color(command_buffer, target, readback);
                compiled.emit_barriers_for_pass(command_buffer, host_pass_name);
            });

            std::array<std::uint8_t, pixel_bytes> pixel{};
            readback.read(std::as_writable_bytes(std::span{pixel}));
            // Half-float input quantization and attachment rounding can each
            // affect the stored color by a fraction of one output byte.
            for (std::size_t channel = 0; channel < pixel.size(); ++channel) {
                if (std::abs(pixel[channel] - sample.expected[channel]) > 1) {
                    throw std::runtime_error(
                        "PBR Neutral sRGB readback did not match.");
                }
            }
        }
    }
    lg::log().info("Offscreen PBR Neutral readback passed for UNORM and sRGB");
}

void verify_texture_samplers(const lg::vk::Device& device,
                             const lg::vk::Allocator& allocator)
{
    using lg::render::Texture;
    const lg::assets::ImageData pixel{
        .width = 1,
        .height = 1,
        .pixels = std::vector<std::byte>(4, std::byte{255}),
    };
    const lg::assets::ImageData quad{
        .width = 2,
        .height = 2,
        .pixels = std::vector<std::byte>(16, std::byte{255}),
    };
    auto first = Texture{allocator, device, pixel, "Sampler validation pixel"};
    const auto second =
        Texture{allocator, device, quad, "Sampler validation quad"};
    if (first.image_view() == second.image_view() ||
        first.sampler() != second.sampler()) {
        throw std::runtime_error("Equivalent texture sampling state did not "
                                 "reuse a Vulkan sampler.");
    }

    const lg::render::TextureSamplerDesc nearest{
        .min_filter = lg::render::TextureFilter::nearest,
        .mip_filter = lg::render::TextureMipFilter::disabled,
    };
    const auto view = first.with_sampler(nearest);
    const auto matching_view = first.with_sampler(nearest);
    const auto first_image = first.image_view();
    if (view.image_view() != first_image || view.sampler() == first.sampler() ||
        view.sampler() != matching_view.sampler()) {
        throw std::runtime_error("Texture sampler variants did not share the "
                                 "image and matching sampler.");
    }

    first = Texture{};
    const auto retained_view = view.with_sampler({});
    if (retained_view.image_view() != first_image ||
        retained_view.sampler() != second.sampler()) {
        throw std::runtime_error("A texture sampler variant lost its image "
                                 "when the original texture was released.");
    }
    lg::log().info("Texture sampler reuse and image lifetime checks passed");
}

void verify_path_trace_preview(const lg::vk::Device& device,
                               const lg::vk::Allocator& allocator)
{
    const lg::passes::PathTracePass preview{device, allocator, extent};
    submit_offscreen(device, [&](VkCommandBuffer command_buffer) {
        using lg::render::AccessKind;
        constexpr std::string_view pass_name = "Path trace preview";
        lg::render::RenderGraph graph;
        const auto pass = graph.add_pass(pass_name);
        for (const auto image :
             {preview.raw_image(), preview.denoised_image()}) {
            const auto target = graph.add_image("Path trace preview image",
                                                image,
                                                VK_IMAGE_ASPECT_COLOR_BIT,
                                                VK_IMAGE_LAYOUT_UNDEFINED);
            graph.use_image(pass, target, AccessKind::storage_image_write);
        }
        graph.compile().emit_barriers_for_pass(command_buffer, pass_name);
        preview.record(command_buffer, {.enabled = true});
    });
    lg::log().info("Path tracing and denoise dispatch passed");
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

void verify_asset_bundles(const lg::vk::Device& device,
                          const lg::vk::Allocator& allocator)
{
    lg::assets::AssetManager assets{device, allocator};
    lg::vk::DeferredDeletionQueue deletions;
    const auto path =
        lg::assets::asset_path("models/gltf/boombox/BoomBox.gltf");
    const auto initial = assets.load_gltf_scene_assets(path);
    const auto* material = assets.material_desc(initial.materials.front());
    if (material == nullptr ||
        material->textures.metallic_roughness != material->textures.occlusion) {
        throw std::runtime_error(
            "glTF data image was uploaded more than once.");
    }

    auto imported = lg::assets::load_gltf_scene(path);
    imported.embedded_images.emplace_back();
    auto& base_color = imported.textures.at(
        imported.materials.front().base_color_texture.value());
    base_color.source_path.clear();
    base_color.embedded_image = 0;
    const auto live_before_failure = assets.live_asset_count();
    bool rejected = false;
    try {
        (void)assets.upload_gltf_scene_assets(imported, path);
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    if (!rejected || assets.live_asset_count() != live_before_failure ||
        !assets.is_alive(initial.bundle) || !assets.is_alive(initial.scene)) {
        throw std::runtime_error(
            "Failed glTF import left published resources.");
    }

    const auto replacement = assets.load_gltf_scene_assets(
        lg::assets::asset_path("models/gltf/material_triangle.gltf"));
    const auto allocation_count = [&] {
        VmaTotalStatistics statistics{};
        vmaCalculateStatistics(allocator.handle(), &statistics);
        return statistics.total.statistics.allocationCount;
    };
    const auto live_before_unload = allocation_count();
    constexpr std::uint64_t last_submission = 7;
    if (!assets.unload_bundle(initial.bundle, deletions, last_submission) ||
        assets.is_alive(initial.bundle) || assets.is_alive(initial.scene) ||
        assets.is_alive(initial.primitive_meshes.front()) ||
        assets.is_alive(initial.textures.front()) ||
        !assets.is_alive(replacement.scene)) {
        throw std::runtime_error(
            "Unloading the asset bundle left stale handles.");
    }
    deletions.collect(last_submission - 1);
    if (deletions.empty() || allocation_count() != live_before_unload) {
        throw std::runtime_error("Bundle GPU resources retired too early.");
    }
    deletions.collect(last_submission);
    if (!deletions.empty() || allocation_count() >= live_before_unload ||
        !assets.is_alive(replacement.bundle)) {
        throw std::runtime_error("Bundle GPU resources did not retire.");
    }
    lg::log().info("Asset bundle rollback, image reuse, and retirement passed");
}

void verify_scene_switch(const lg::ApplicationConfig& config,
                         lg::vk::ValidationReport& report,
                         std::uint32_t frames)
{
    if (frames < 3) {
        throw std::invalid_argument(
            "Scene switch validation needs three frames.");
    }
    lg::initialize_logger();
    lg::Window window{
        lg::WindowConfig{.width = config.width,
                         .height = config.height,
                         .title = "Lumen Grove Scene Validation"}};
    lg::Renderer renderer{
        window,
        lg::RendererConfig{
            .enable_validation = config.validation_enabled,
            .validation_options = config.validation_options,
            .validation_report = &report,
            .shadow_resolution = config.shadow_resolution,
            .gltf_scene_path =
                config.scene_path
                    ? std::nullopt
                    : std::optional{config.gltf_scene_path.value_or(
                          lg::assets::asset_path(
                              "models/gltf/boombox/BoomBox.gltf"))},
            .scene_path = config.scene_path,
            .spacetime_mode = config.spacetime_mode,
        }};

    constexpr double frame_time = 1.0 / 60.0;
    double simulation_time = 0.0;
    const auto draw_until = [&](std::uint32_t target) {
        for (std::uint64_t attempt = 0;
             report.rendered_frames < target &&
             attempt < static_cast<std::uint64_t>(target) + 16;
             ++attempt) {
            window.poll_events();
            renderer.fixed_update(frame_time, window.input().latch_tick());
            simulation_time += frame_time;
            if (renderer.draw_frame(frame_time, simulation_time, 1.0)) {
                ++report.rendered_frames;
            }
        }
        if (report.rendered_frames != target) {
            throw std::runtime_error(
                "Scene switch validation stopped rendering.");
        }
    };

    const auto phase = frames / 3;
    draw_until(phase);
    const auto replacement =
        lg::assets::asset_path("models/gltf/material_triangle.gltf");
    renderer.load_gltf_scene(replacement);
    draw_until(2 * phase);
    bool rejected = false;
    try {
        if (config.scene_path) {
            renderer.load_scene(*config.scene_path / "missing.lgscene.json");
        } else {
            renderer.load_gltf_scene(replacement / "missing.gltf");
        }
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    if (!rejected) {
        throw std::runtime_error("Invalid scene replacement was accepted.");
    }
    draw_until(frames);
    const auto& stats = renderer.stats();
    if (std::ranges::any_of(stats.gpu_pass_timings, [](const auto& pass) {
            return pass.name == "GPU Particle Update";
        })) {
        throw std::runtime_error(
            "The particle preview ran during scene loading.");
    }
    if (lg::spacetime::is_spacetime_enabled(config.spacetime_mode) &&
        stats.gpu_timestamps_supported &&
        std::ranges::none_of(stats.gpu_pass_timings, [](const auto& pass) {
            return pass.name == "Spacetime Pass";
        })) {
        throw std::runtime_error(
            "Spacetime frame profiling did not measure the pass.");
    }
    if (stats.gpu_memory.heap_count == 0 ||
        (stats.gpu_timestamps_supported &&
         (stats.gpu_pass_timings.empty() || stats.gpu_frame_time_ms <= 0.0))) {
        throw std::runtime_error(
            "GPU frame profiling did not produce results.");
    }
    lg::log().info("GPU profiling measured {:.3f} ms across {} passes with {} "
                   "memory heaps",
                   stats.gpu_frame_time_ms,
                   stats.gpu_pass_timings.size(),
                   stats.gpu_memory.heap_count);
    lg::log().info("Runtime scene switch and rejected replacement passed");
}

int run(int argc, char** argv)
{
    const std::string_view mode = argc > 1 ? argv[1] : "";
    if (mode == "--help") {
        std::cout
            << "lumen_validation [--offscreen | --windowed | --scene-switch] "
               "[--sync-validation] [--gpu-assisted-validation]\n"
            << "Windowed options: --frames N, --playable-room, "
               "--gltf PATH or --scene PATH, "
               "--shadow-resolution N, --spacetime MODE\n";
        return EXIT_SUCCESS;
    }
    const bool scene_switch = mode == "--scene-switch";
    const bool windowed = mode == "--windowed" || scene_switch;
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
        if (scene_switch) {
            verify_scene_switch(config, report, frames);
        } else {
            const auto status = lg::Application{config}.run(&report);
            if (status != EXIT_SUCCESS) {
                return status;
            }
        }
        if (report.rendered_frames != frames) {
            throw std::runtime_error(
                "Windowed validation ended before all frames rendered.");
        }
    } else {
        if (config.max_frames || config.gltf_scene_path || config.scene_path ||
            lg::spacetime::is_spacetime_enabled(config.spacetime_mode)) {
            throw std::invalid_argument("--frames, --gltf, --scene, and "
                                        "--spacetime require --windowed.");
        }
        lg::initialize_logger();
        const lg::vk::VulkanContext context{
            true, config.validation_options, &report};
        const lg::vk::Device device{context};
        const lg::vk::Allocator allocator{context, device};
        draw_and_read_back(device, allocator);
        verify_tone_map(device, allocator);
        verify_staging_ring(device, allocator);
        verify_asset_bundles(device, allocator);
        verify_texture_samplers(device, allocator);
        verify_path_trace_preview(device, allocator);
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
