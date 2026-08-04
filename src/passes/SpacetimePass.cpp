#include "passes/SpacetimePass.hpp"

#include "assets/ImageLoader.hpp"
#include "spacetime/AccretionDisk.hpp"

#include "vk/Buffer.hpp"
#include "vk/Commands.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace lg::passes {
namespace {

struct HalfRgba {
    std::uint16_t r{0U};
    std::uint16_t g{0U};
    std::uint16_t b{0U};
    std::uint16_t a{0U};
};

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

std::filesystem::path shader_path(const char* relative_path)
{
    return std::filesystem::path{LG_SHADER_DIR} / relative_path;
}

std::filesystem::path shader_source_path(const char* relative_path)
{
    return std::filesystem::path{LG_SOURCE_DIR} / "shaders" / relative_path;
}

std::filesystem::path spacetime_data_path(const char* filename)
{
    return std::filesystem::path{LG_SOURCE_DIR} / "data" / "spacetime" /
           filename;
}
std::filesystem::path spacetime_asset_path(const char* filename)
{
    return std::filesystem::path{LG_SOURCE_DIR} / "assets" / "source" / "nasa" /
           filename;
}

[[nodiscard]] std::uint16_t float_to_half(float value) noexcept
{
    const auto bits = std::bit_cast<std::uint32_t>(value);
    const std::uint32_t sign = (bits >> 16U) & 0x8000U;
    std::uint32_t mantissa = bits & 0x007FFFFFU;
    const std::int32_t exponent =
        static_cast<std::int32_t>((bits >> 23U) & 0xFFU);

    if (exponent == 0xFF) {
        return static_cast<std::uint16_t>(sign |
                                          (mantissa == 0U ? 0x7C00U : 0x7E00U));
    }

    const std::int32_t half_exponent = exponent - 127 + 15;
    if (half_exponent >= 31) {
        return static_cast<std::uint16_t>(sign | 0x7BFFU);
    }
    if (half_exponent <= 0) {
        if (half_exponent < -10) {
            return static_cast<std::uint16_t>(sign);
        }
        mantissa |= 0x00800000U;
        const std::uint32_t shift =
            static_cast<std::uint32_t>(14 - half_exponent);
        std::uint32_t half_mantissa = mantissa >> shift;
        if (((mantissa >> (shift - 1U)) & 1U) != 0U) {
            ++half_mantissa;
        }
        return static_cast<std::uint16_t>(sign | half_mantissa);
    }

    std::uint32_t half = sign |
                         (static_cast<std::uint32_t>(half_exponent) << 10U) |
                         (mantissa >> 13U);
    if ((mantissa & 0x00001000U) != 0U) {
        ++half;
    }
    return static_cast<std::uint16_t>(half);
}

[[nodiscard]] HalfRgba rgba16f(float r, float g, float b, float a) noexcept
{
    return HalfRgba{.r = float_to_half(r),
                    .g = float_to_half(g),
                    .b = float_to_half(b),
                    .a = float_to_half(a)};
}

void submit_and_wait(const vk::Device& device, VkCommandBuffer command_buffer)
{
    check_vk(vkEndCommandBuffer(command_buffer),
             "Failed to end spacetime asset upload command buffer.");
    const VkCommandBufferSubmitInfo command_buffer_info{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .pNext = nullptr,
        .commandBuffer = command_buffer,
        .deviceMask = 0,
    };
    const VkSubmitInfo2 submit_info{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .pNext = nullptr,
        .flags = 0,
        .waitSemaphoreInfoCount = 0,
        .pWaitSemaphoreInfos = nullptr,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &command_buffer_info,
        .signalSemaphoreInfoCount = 0,
        .pSignalSemaphoreInfos = nullptr,
    };
    check_vk(vkQueueSubmit2(
                 device.graphics_queue(), 1, &submit_info, VK_NULL_HANDLE),
             "Failed to submit spacetime asset upload command buffer.");
    check_vk(vkQueueWaitIdle(device.graphics_queue()),
             "Failed to wait for spacetime asset upload completion.");
}

[[nodiscard]] std::uint32_t mip_count_for_extent(VkExtent2D extent)
{
    const auto longest_side = std::max(extent.width, extent.height);
    return static_cast<std::uint32_t>(std::floor(std::log2(longest_side))) + 1U;
}

[[nodiscard]] bool supports_linear_mip_blit(VkPhysicalDevice physical_device,
                                            VkFormat format)
{
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(physical_device, format, &properties);
    constexpr VkFormatFeatureFlags required =
        VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT |
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    return (properties.optimalTilingFeatures & required) == required;
}

[[nodiscard]] VkSampler
make_sampler(VkDevice device, bool mipped, std::string_view debug_name)
{
    const VkSamplerCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = mipped ? VK_SAMPLER_MIPMAP_MODE_LINEAR
                             : VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .mipLodBias = 0.0F,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0F,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .minLod = 0.0F,
        .maxLod = mipped ? 16.0F : 0.0F,
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };

    VkSampler sampler = VK_NULL_HANDLE;
    check_vk(vkCreateSampler(device, &create_info, nullptr, &sampler),
             "Failed to create spacetime sampler.");
    vk::set_object_name(device,
                        VK_OBJECT_TYPE_SAMPLER,
                        vk::object_handle(sampler),
                        std::string{debug_name});
    return sampler;
}
[[nodiscard]] vk::Image upload_2d_rgba16f(const vk::Device& device,
                                          const vk::Allocator& allocator,
                                          VkExtent2D extent,
                                          std::span<const HalfRgba> pixels,
                                          std::string_view debug_name)
{
    if (pixels.size() !=
        static_cast<std::size_t>(extent.width) * extent.height) {
        throw std::runtime_error("Spacetime LUT upload pixel count mismatch.");
    }

    vk::Buffer staging{
        allocator,
        vk::BufferCreateInfo{
            .size = pixels.size_bytes(),
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO,
            .allocation_flags =
                VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .debug_name = "Spacetime LUT Staging Buffer",
        },
    };
    staging.write(std::as_bytes(pixels));

    vk::Image image{
        allocator,
        vk::ImageCreateInfo{
            .extent = extent,
            .format = VK_FORMAT_R16G16B16A16_SFLOAT,
            .usage =
                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .mip_levels = 1U,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = debug_name,
        },
    };

    const VkCommandPool command_pool = vk::create_command_pool(
        device.logical_device(), device.queue_families().graphics);
    try {
        const VkCommandBuffer command_buffer =
            vk::allocate_primary_command_buffer(device.logical_device(),
                                                command_pool);
        const VkCommandBufferBeginInfo begin_info{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .pNext = nullptr,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
            .pInheritanceInfo = nullptr,
        };
        check_vk(vkBeginCommandBuffer(command_buffer, &begin_info),
                 "Failed to begin spacetime LUT upload command buffer.");
        vk::transition_color_image(command_buffer,
                                   image.handle(),
                                   VK_IMAGE_LAYOUT_UNDEFINED,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                   VK_PIPELINE_STAGE_2_NONE,
                                   VK_ACCESS_2_NONE,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_WRITE_BIT);
        vk::copy_buffer_to_image(
            command_buffer, staging.handle(), image.handle(), extent);
        vk::transition_color_image(command_buffer,
                                   image.handle(),
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                   VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                                   VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        submit_and_wait(device, command_buffer);
    } catch (...) {
        vkDestroyCommandPool(device.logical_device(), command_pool, nullptr);
        throw;
    }
    vkDestroyCommandPool(device.logical_device(), command_pool, nullptr);
    return image;
}

void generate_2d_mips(VkCommandBuffer command_buffer,
                      VkImage image,
                      VkExtent2D extent,
                      std::uint32_t mip_levels)
{
    auto mip_width = static_cast<std::int32_t>(extent.width);
    auto mip_height = static_cast<std::int32_t>(extent.height);

    for (std::uint32_t level = 1U; level < mip_levels; ++level) {
        vk::transition_color_image(command_buffer,
                                   image,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                   VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_READ_BIT,
                                   level - 1U,
                                   1U);

        const auto next_width = std::max(mip_width / 2, 1);
        const auto next_height = std::max(mip_height / 2, 1);
        const VkImageBlit blit{
            .srcSubresource =
                VkImageSubresourceLayers{
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = level - 1U,
                    .baseArrayLayer = 0U,
                    .layerCount = 1U,
                },
            .srcOffsets = {VkOffset3D{.x = 0, .y = 0, .z = 0},
                           VkOffset3D{.x = mip_width, .y = mip_height, .z = 1}},
            .dstSubresource =
                VkImageSubresourceLayers{
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = level,
                    .baseArrayLayer = 0U,
                    .layerCount = 1U,
                },
            .dstOffsets = {VkOffset3D{.x = 0, .y = 0, .z = 0},
                           VkOffset3D{
                               .x = next_width, .y = next_height, .z = 1}},
        };
        vkCmdBlitImage(command_buffer,
                       image,
                       VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       image,
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                       1U,
                       &blit,
                       VK_FILTER_LINEAR);

        vk::transition_color_image(command_buffer,
                                   image,
                                   VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_READ_BIT,
                                   VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                                   VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                                   level - 1U,
                                   1U);
        mip_width = next_width;
        mip_height = next_height;
    }

    vk::transition_color_image(command_buffer,
                               image,
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                               VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                               VK_ACCESS_2_TRANSFER_WRITE_BIT,
                               VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                               VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                               mip_levels - 1U,
                               1U);
}

[[nodiscard]] vk::Image
upload_2d_rgba8_texture(const vk::Device& device,
                        const vk::Allocator& allocator,
                        const assets::ImageData& image_data,
                        std::string_view debug_name,
                        bool srgb = true)
{
    if (image_data.width <= 0 || image_data.height <= 0 ||
        image_data.channels != 4 || image_data.pixels.empty()) {
        throw std::runtime_error(
            "Spacetime sky map must be a non-empty RGBA8 image.");
    }

    const VkExtent2D extent{
        .width = static_cast<std::uint32_t>(image_data.width),
        .height = static_cast<std::uint32_t>(image_data.height),
    };
    const std::span<const std::byte> pixel_bytes{image_data.pixels.data(),
                                                 image_data.pixels.size()};
    const VkFormat format =
        srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
    const bool can_generate_mips =
        supports_linear_mip_blit(device.physical_device(), format);
    const std::uint32_t mip_levels =
        can_generate_mips ? mip_count_for_extent(extent) : 1U;
    const VkImageUsageFlags usage =
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
        (mip_levels > 1U ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0U);

    vk::Buffer staging{
        allocator,
        vk::BufferCreateInfo{
            .size = pixel_bytes.size_bytes(),
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO,
            .allocation_flags =
                VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .debug_name = "Spacetime NASA Sky Map Staging Buffer",
        },
    };
    staging.write(pixel_bytes);

    vk::Image image{
        allocator,
        vk::ImageCreateInfo{
            .extent = extent,
            .format = format,
            .usage = usage,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .mip_levels = mip_levels,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = debug_name,
        },
    };

    const VkCommandPool command_pool = vk::create_command_pool(
        device.logical_device(), device.queue_families().graphics);
    try {
        const VkCommandBuffer command_buffer =
            vk::allocate_primary_command_buffer(device.logical_device(),
                                                command_pool);
        const VkCommandBufferBeginInfo begin_info{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .pNext = nullptr,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
            .pInheritanceInfo = nullptr,
        };
        check_vk(vkBeginCommandBuffer(command_buffer, &begin_info),
                 "Failed to begin spacetime sky upload command buffer.");
        vk::transition_color_image(command_buffer,
                                   image.handle(),
                                   VK_IMAGE_LAYOUT_UNDEFINED,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                   VK_PIPELINE_STAGE_2_NONE,
                                   VK_ACCESS_2_NONE,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                   0U,
                                   mip_levels);
        vk::copy_buffer_to_image(
            command_buffer, staging.handle(), image.handle(), extent);
        if (mip_levels > 1U) {
            generate_2d_mips(
                command_buffer, image.handle(), extent, mip_levels);
        } else {
            vk::transition_color_image(command_buffer,
                                       image.handle(),
                                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                       VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                       VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                       VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                       VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                                       VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        }
        submit_and_wait(device, command_buffer);
    } catch (...) {
        vkDestroyCommandPool(device.logical_device(), command_pool, nullptr);
        throw;
    }
    vkDestroyCommandPool(device.logical_device(), command_pool, nullptr);
    return image;
}
[[nodiscard]] std::vector<HalfRgba>

make_lens_pixels(const spacetime::GeodesicLut& lut)
{
    std::vector<HalfRgba> pixels{};
    pixels.reserve(lut.entries.size());
    for (const auto& entry : lut.entries) {
        pixels.push_back(rgba16f(entry.capture,
                                 entry.unresolved,
                                 entry.deflection_radians,
                                 entry.closest_approach));
    }
    return pixels;
}

[[nodiscard]] std::vector<HalfRgba>
make_disk_pixels(const spacetime::GeodesicLut& lut)
{
    std::vector<HalfRgba> pixels{};
    pixels.reserve(lut.entries.size());
    for (const auto& entry : lut.entries) {
        pixels.push_back(rgba16f(entry.escape_radial_component,
                                 entry.escape_tangent_component,
                                 entry.step_count,
                                 entry.invariant_error));
    }
    return pixels;
}

[[nodiscard]] assets::ImageData make_disk_noise_atlas()
{
    constexpr int tile_size = 64;
    constexpr int tiles_per_axis = 4;
    constexpr int slice_count = tiles_per_axis * tiles_per_axis;
    constexpr int atlas_size = tile_size * tiles_per_axis;
    assets::ImageData atlas{
        .width = atlas_size,
        .height = atlas_size,
        .source_channels = 4,
        .channels = 4,
        .pixels = std::vector<std::byte>(atlas_size * atlas_size * 4),
    };

    for (int y = 0; y < atlas_size; ++y) {
        for (int x = 0; x < atlas_size; ++x) {
            const int tile_x = x / tile_size;
            const int tile_y = y / tile_size;
            const int slice = tile_y * tiles_per_axis + tile_x;
            const float u = static_cast<float>(x % tile_size) / tile_size;
            const float v = static_cast<float>(y % tile_size) / tile_size;
            const float w = static_cast<float>(slice) / slice_count;
            const double noise = spacetime::periodic_accretion_disk_noise(
                {static_cast<double>(u),
                 static_cast<double>(v),
                 static_cast<double>(w)});
            const auto value = static_cast<std::uint8_t>(noise * 255.0);
            const auto index =
                static_cast<std::size_t>((y * atlas_size + x) * 4);
            atlas.pixels[index + 0U] = static_cast<std::byte>(value);
            atlas.pixels[index + 1U] = static_cast<std::byte>(value);
            atlas.pixels[index + 2U] = static_cast<std::byte>(value);
            atlas.pixels[index + 3U] = static_cast<std::byte>(255U);
        }
    }
    return atlas;
}

} // namespace

SpacetimePass::SpacetimePass(const vk::Device& device,
                             const vk::Allocator& allocator,
                             std::size_t frame_count)
    : device_{device.logical_device()}
{
    if (frame_count == 0U) {
        throw std::invalid_argument(
            "SpacetimePass requires at least one frame resource.");
    }
    create_samplers();
    load_static_assets(device, allocator);

    const VkDescriptorSetLayoutBinding output_binding{
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding source_binding{
        .binding = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding geodesic_binding{
        .binding = 2,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding disk_binding{
        .binding = 3,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding sky_binding{
        .binding = 4,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding frame_binding{
        .binding = 5,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding noise_binding{
        .binding = 6,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkPushConstantRange push_constants{
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .offset = 0,
        .size = sizeof(SpacetimePushConstants),
    };
    const auto shader_spec = vk::make_spacetime_black_hole_shader_spec();
    const std::array descriptor_bindings{output_binding,
                                         source_binding,
                                         geodesic_binding,
                                         disk_binding,
                                         sky_binding,
                                         frame_binding,
                                         noise_binding};
    pipeline_ = compute::ComputePipeline{compute::ComputePipelineCreateInfo{
        .device = device_,
        .shader_path = shader_path("spacetime/showcase.comp.spv"),
        .shader_source_path = shader_source_path("spacetime/showcase.comp"),
        .shader_include_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders",
        .descriptor_bindings = descriptor_bindings,
        .push_constant_ranges = std::span{&push_constants, 1},
        .shader_interface = &shader_spec,
        .debug_name = "Spacetime Visualizations",
    }};
    const std::array pool_sizes{
        VkDescriptorPoolSize{.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                             .descriptorCount =
                                 static_cast<std::uint32_t>(frame_count)},
        VkDescriptorPoolSize{.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                             .descriptorCount =
                                 static_cast<std::uint32_t>(frame_count * 5U)},
        VkDescriptorPoolSize{.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                             .descriptorCount =
                                 static_cast<std::uint32_t>(frame_count)},
    };
    descriptor_pool_ =
        vk::DescriptorPool{device_,
                           pool_sizes,
                           static_cast<std::uint32_t>(frame_count),
                           "Spacetime Descriptor Pool"};
    const std::vector<VkDescriptorSetLayout> layouts(
        frame_count, pipeline_.descriptor_set_layout());
    descriptor_sets_ = descriptor_pool_.allocate(layouts);
    frame_buffers_.reserve(frame_count);
    for (std::size_t index = 0; index < frame_count; ++index) {
        const auto name = "Spacetime Frame Uniform " + std::to_string(index);
        frame_buffers_.emplace_back(
            allocator,
            vk::BufferCreateInfo{
                .size = sizeof(SpacetimeFrameGpuData),
                .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                .memory_usage = VMA_MEMORY_USAGE_AUTO,
                .allocation_flags =
                    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                    VMA_ALLOCATION_CREATE_MAPPED_BIT,
                .debug_name = name,
            });
        vk::write_uniform_buffer_descriptor(device_,
                                            descriptor_sets_[index],
                                            5,
                                            frame_buffers_[index].handle(),
                                            sizeof(SpacetimeFrameGpuData));
    }
    write_static_descriptors();
}

SpacetimePass::~SpacetimePass()
{
    destroy_samplers();
}

SpacetimePass::SpacetimePass(SpacetimePass&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      scene_sampler_{std::exchange(other.scene_sampler_, VK_NULL_HANDLE)},
      lut_sampler_{std::exchange(other.lut_sampler_, VK_NULL_HANDLE)},
      sky_sampler_{std::exchange(other.sky_sampler_, VK_NULL_HANDLE)},
      geodesic_lut_image_{std::move(other.geodesic_lut_image_)},
      geodesic_diagnostics_image_{std::move(other.geodesic_diagnostics_image_)},
      starfield_map_image_{std::move(other.starfield_map_image_)},
      disk_noise_atlas_image_{std::move(other.disk_noise_atlas_image_)},
      lut_metadata_{other.lut_metadata_}, pipeline_{std::move(other.pipeline_)},
      descriptor_pool_{std::move(other.descriptor_pool_)},
      frame_buffers_{std::move(other.frame_buffers_)},
      descriptor_sets_{std::move(other.descriptor_sets_)}
{
}

SpacetimePass& SpacetimePass::operator=(SpacetimePass&& other) noexcept
{
    if (this != &other) {
        destroy_samplers();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        scene_sampler_ = std::exchange(other.scene_sampler_, VK_NULL_HANDLE);
        lut_sampler_ = std::exchange(other.lut_sampler_, VK_NULL_HANDLE);
        sky_sampler_ = std::exchange(other.sky_sampler_, VK_NULL_HANDLE);
        geodesic_lut_image_ = std::move(other.geodesic_lut_image_);
        geodesic_diagnostics_image_ =
            std::move(other.geodesic_diagnostics_image_);
        starfield_map_image_ = std::move(other.starfield_map_image_);
        disk_noise_atlas_image_ = std::move(other.disk_noise_atlas_image_);
        lut_metadata_ = other.lut_metadata_;
        pipeline_ = std::move(other.pipeline_);
        descriptor_pool_ = std::move(other.descriptor_pool_);
        frame_buffers_ = std::move(other.frame_buffers_);
        descriptor_sets_ = std::move(other.descriptor_sets_);
    }
    return *this;
}

void SpacetimePass::set_output(VkImageView output_view)
{
    for (const auto descriptor_set : descriptor_sets_) {
        vk::write_storage_image_descriptor(
            device_, descriptor_set, 0, output_view, VK_IMAGE_LAYOUT_GENERAL);
    }
}

void SpacetimePass::set_scene_source(VkImageView scene_view,
                                     VkImageLayout scene_layout)
{
    for (const auto descriptor_set : descriptor_sets_) {
        vk::write_combined_image_sampler_descriptor(device_,
                                                    descriptor_set,
                                                    1,
                                                    scene_sampler_,
                                                    scene_view,
                                                    scene_layout);
    }
}

void SpacetimePass::create_samplers()
{
    scene_sampler_ =
        make_sampler(device_, false, "Spacetime Scene Source Sampler");
    lut_sampler_ =
        make_sampler(device_, false, "Spacetime Geodesic LUT Sampler");
    sky_sampler_ =
        make_sampler(device_, true, "Spacetime NASA Star Map Sampler");
}

void SpacetimePass::destroy_samplers() noexcept
{
    if (scene_sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, scene_sampler_, nullptr);
        scene_sampler_ = VK_NULL_HANDLE;
    }
    if (lut_sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, lut_sampler_, nullptr);
        lut_sampler_ = VK_NULL_HANDLE;
    }
    if (sky_sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, sky_sampler_, nullptr);
        sky_sampler_ = VK_NULL_HANDLE;
    }
}

void SpacetimePass::load_static_assets(const vk::Device& device,
                                       const vk::Allocator& allocator)
{
    const auto lut = spacetime::read_geodesic_lut(
        spacetime_data_path("showcase_geodesic_lut.txt"));
    const auto sky = assets::load_rgba8_image(
        spacetime_asset_path("TychoSkymapII.t5_08192x04096.jpg"));

    lut_metadata_ = lut.metadata;
    const VkExtent2D lut_extent{.width = lut.metadata.impact_samples,
                                .height = lut.metadata.distance_samples};
    const auto lens_pixels = make_lens_pixels(lut);
    const auto disk_pixels = make_disk_pixels(lut);
    geodesic_lut_image_ = upload_2d_rgba16f(
        device, allocator, lut_extent, lens_pixels, "Spacetime Geodesic LUT");
    geodesic_diagnostics_image_ =
        upload_2d_rgba16f(device,
                          allocator,
                          lut_extent,
                          disk_pixels,
                          "Spacetime Geodesic Diagnostics LUT");
    starfield_map_image_ = upload_2d_rgba8_texture(

        device, allocator, sky, "Spacetime NASA Tycho Star Map");
    disk_noise_atlas_image_ =
        upload_2d_rgba8_texture(device,
                                allocator,
                                make_disk_noise_atlas(),
                                "Spacetime Periodic Disk Noise Atlas",
                                false);
}

void SpacetimePass::write_static_descriptors()
{
    for (const auto descriptor_set : descriptor_sets_) {
        vk::write_combined_image_sampler_descriptor(
            device_,
            descriptor_set,
            2,
            lut_sampler_,
            geodesic_lut_image_.view(),
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        vk::write_combined_image_sampler_descriptor(
            device_,
            descriptor_set,
            3,
            lut_sampler_,
            geodesic_diagnostics_image_.view(),
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        vk::write_combined_image_sampler_descriptor(
            device_,
            descriptor_set,
            4,
            sky_sampler_,
            starfield_map_image_.view(),
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        vk::write_combined_image_sampler_descriptor(
            device_,
            descriptor_set,
            6,
            lut_sampler_,
            disk_noise_atlas_image_.view(),
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
}
