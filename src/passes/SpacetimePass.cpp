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
