#include "render/Texture.hpp"

#include "core/Logger.hpp"
#include "vk/Buffer.hpp"
#include "vk/Commands.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace lg::render {
namespace {

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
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
    constexpr VkFormatFeatureFlags required_features =
        VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT |
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    return (properties.optimalTilingFeatures & required_features) ==
           required_features;
}

[[nodiscard]] bool supports_sampled_image(VkPhysicalDevice physical_device,
                                          VkFormat format)
{
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(physical_device, format, &properties);
    return (properties.optimalTilingFeatures &
            VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0U;
}

[[nodiscard]] bool bc_format_can_use_srgb(assets::DdsFormat format) noexcept
{
    switch (format) {
    case assets::DdsFormat::bc1_rgba:
    case assets::DdsFormat::bc2_rgba:
    case assets::DdsFormat::bc3_rgba:
    case assets::DdsFormat::bc7_rgba:
        return true;
    case assets::DdsFormat::bc4_unorm:
    case assets::DdsFormat::bc4_snorm:
    case assets::DdsFormat::bc5_unorm:
    case assets::DdsFormat::bc5_snorm:
    case assets::DdsFormat::bc6h_ufloat:
    case assets::DdsFormat::bc6h_sfloat:
        return false;
    }
    return false;
}

[[nodiscard]] VkFormat dds_texture_format(assets::DdsFormat format,
                                          TextureColorSpace color_space)
{
    const bool srgb = color_space == TextureColorSpace::srgb &&
                      bc_format_can_use_srgb(format);
    switch (format) {
    case assets::DdsFormat::bc1_rgba:
        return srgb ? VK_FORMAT_BC1_RGBA_SRGB_BLOCK
                    : VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
    case assets::DdsFormat::bc2_rgba:
        return srgb ? VK_FORMAT_BC2_SRGB_BLOCK : VK_FORMAT_BC2_UNORM_BLOCK;
    case assets::DdsFormat::bc3_rgba:
        return srgb ? VK_FORMAT_BC3_SRGB_BLOCK : VK_FORMAT_BC3_UNORM_BLOCK;
    case assets::DdsFormat::bc4_unorm:
        return VK_FORMAT_BC4_UNORM_BLOCK;
    case assets::DdsFormat::bc4_snorm:
        return VK_FORMAT_BC4_SNORM_BLOCK;
    case assets::DdsFormat::bc5_unorm:
        return VK_FORMAT_BC5_UNORM_BLOCK;
    case assets::DdsFormat::bc5_snorm:
        return VK_FORMAT_BC5_SNORM_BLOCK;
    case assets::DdsFormat::bc6h_ufloat:
        return VK_FORMAT_BC6H_UFLOAT_BLOCK;
    case assets::DdsFormat::bc6h_sfloat:
        return VK_FORMAT_BC6H_SFLOAT_BLOCK;
    case assets::DdsFormat::bc7_rgba:
        return srgb ? VK_FORMAT_BC7_SRGB_BLOCK : VK_FORMAT_BC7_UNORM_BLOCK;
    }
    return VK_FORMAT_UNDEFINED;
}

void submit_and_wait(const vk::Device& device, VkCommandBuffer command_buffer)
{
    check_vk(vkEndCommandBuffer(command_buffer),
             "Failed to end texture upload command buffer.");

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
             "Failed to submit texture upload command buffer.");
    check_vk(vkQueueWaitIdle(device.graphics_queue()),
             "Failed to wait for texture upload completion.");
}

void transition_mip(VkCommandBuffer command_buffer,
                    VkImage image,
                    std::uint32_t mip_level,
                    VkImageLayout old_layout,
                    VkImageLayout new_layout,
                    VkPipelineStageFlags2 src_stage,
                    VkAccessFlags2 src_access,
                    VkPipelineStageFlags2 dst_stage,
                    VkAccessFlags2 dst_access)
{
    vk::transition_color_image(command_buffer,
                               image,
                               old_layout,
                               new_layout,
                               src_stage,
                               src_access,
                               dst_stage,
                               dst_access,
                               mip_level,
                               1);
}

void generate_mipmaps(VkCommandBuffer command_buffer,
                      VkImage image,
                      VkExtent2D extent,
                      std::uint32_t mip_levels)
{
    auto mip_width = static_cast<std::int32_t>(extent.width);
    auto mip_height = static_cast<std::int32_t>(extent.height);

    for (std::uint32_t level = 1; level < mip_levels; ++level) {
        transition_mip(command_buffer,
                       image,
                       level - 1U,
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                       VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                       VK_ACCESS_2_TRANSFER_WRITE_BIT,
                       VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                       VK_ACCESS_2_TRANSFER_READ_BIT);

        const auto next_width = std::max(mip_width / 2, 1);
        const auto next_height = std::max(mip_height / 2, 1);
        const VkImageBlit blit{
            .srcSubresource =
                VkImageSubresourceLayers{
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = level - 1U,
                    .baseArrayLayer = 0,
                    .layerCount = 1,
                },
            .srcOffsets =
                {
                    VkOffset3D{.x = 0, .y = 0, .z = 0},
                    VkOffset3D{.x = mip_width, .y = mip_height, .z = 1},
                },
            .dstSubresource =
                VkImageSubresourceLayers{
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = level,
                    .baseArrayLayer = 0,
                    .layerCount = 1,
                },
            .dstOffsets =
                {
                    VkOffset3D{.x = 0, .y = 0, .z = 0},
                    VkOffset3D{.x = next_width, .y = next_height, .z = 1},
                },
        };
        vkCmdBlitImage(command_buffer,
                       image,
                       VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       image,
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                       1,
                       &blit,
                       VK_FILTER_LINEAR);

        transition_mip(command_buffer,
                       image,
                       level - 1U,
                       VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                       VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                       VK_ACCESS_2_TRANSFER_READ_BIT,
                       VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                       VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);

        mip_width = next_width;
        mip_height = next_height;
    }

    transition_mip(command_buffer,
                   image,
                   mip_levels - 1U,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                   VK_ACCESS_2_TRANSFER_WRITE_BIT,
                   VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                   VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

[[nodiscard]] VkSampler create_sampler(VkDevice device,
                                       std::uint32_t mip_levels,
                                       std::string_view debug_name,
                                       TextureSamplerDesc sampler_desc)
{
    const VkSamplerCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = sampler_address_mode(sampler_desc.wrap_u),
        .addressModeV = sampler_address_mode(sampler_desc.wrap_v),
        .addressModeW = sampler_address_mode(sampler_desc.wrap_w),
        .mipLodBias = 0.0F,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0F,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .minLod = 0.0F,
        .maxLod = static_cast<float>(mip_levels),
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };

    VkSampler sampler = VK_NULL_HANDLE;
    check_vk(vkCreateSampler(device, &create_info, nullptr, &sampler),
             "Failed to create texture sampler.");
    if (!debug_name.empty()) {
        vk::set_object_name(device,
                            VK_OBJECT_TYPE_SAMPLER,
                            vk::object_handle(sampler),
                            std::string{debug_name} + " Sampler");
    }
    return sampler;
}

void copy_buffer_to_cubemap(VkCommandBuffer command_buffer,
                            VkBuffer source,
                            VkImage destination,
                            VkExtent2D extent,
                            VkDeviceSize face_bytes)
{
    std::array<VkBufferImageCopy, assets::cubemap_face_count> regions{};
    for (std::size_t face = 0; face < regions.size(); ++face) {
        regions[face] = VkBufferImageCopy{
            .bufferOffset = face_bytes * face,
            .bufferRowLength = 0,
            .bufferImageHeight = 0,
            .imageSubresource =
                VkImageSubresourceLayers{
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = 0,
                    .baseArrayLayer = static_cast<std::uint32_t>(face),
                    .layerCount = 1,
                },
            .imageOffset = VkOffset3D{.x = 0, .y = 0, .z = 0},
            .imageExtent = VkExtent3D{.width = extent.width,
                                      .height = extent.height,
                                      .depth = 1},
        };
    }

    vkCmdCopyBufferToImage(command_buffer,
                           source,
                           destination,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                           static_cast<std::uint32_t>(regions.size()),
                           regions.data());
}

void copy_buffer_to_dds_mips(VkCommandBuffer command_buffer,
                             VkBuffer source,
                             VkImage destination,
                             const assets::DdsImageData& image)
{
    std::vector<VkBufferImageCopy> regions{};
    regions.reserve(image.mips.size());
    for (std::uint32_t level = 0; level < image.mips.size(); ++level) {
        const auto& mip = image.mips[level];
        regions.push_back(VkBufferImageCopy{
            .bufferOffset = static_cast<VkDeviceSize>(mip.offset),
            .bufferRowLength = 0,
            .bufferImageHeight = 0,
            .imageSubresource =
                VkImageSubresourceLayers{
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = level,
                    .baseArrayLayer = 0,
                    .layerCount = 1,
                },
            .imageOffset = VkOffset3D{.x = 0, .y = 0, .z = 0},
            .imageExtent = VkExtent3D{.width = mip.width,
                                      .height = mip.height,
                                      .depth = 1},
        });
    }

    vkCmdCopyBufferToImage(command_buffer,
                           source,
                           destination,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                           static_cast<std::uint32_t>(regions.size()),
                           regions.data());
}

void generate_cubemap_mipmaps(VkCommandBuffer command_buffer,
                              VkImage image,
                              VkExtent2D extent,
                              std::uint32_t mip_levels)
{
    auto mip_width = static_cast<std::int32_t>(extent.width);
    auto mip_height = static_cast<std::int32_t>(extent.height);

    for (std::uint32_t level = 1; level < mip_levels; ++level) {
        vk::transition_color_image(command_buffer,
                                   image,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                   VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_READ_BIT,
                                   level - 1U,
                                   1,
                                   0,
                                   assets::cubemap_face_count);

        const auto next_width = std::max(mip_width / 2, 1);
        const auto next_height = std::max(mip_height / 2, 1);
        for (std::uint32_t face = 0; face < assets::cubemap_face_count;
             ++face) {
            const VkImageBlit blit{
                .srcSubresource =
                    VkImageSubresourceLayers{
                        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                        .mipLevel = level - 1U,
                        .baseArrayLayer = face,
                        .layerCount = 1,
                    },
                .srcOffsets =
                    {
                        VkOffset3D{.x = 0, .y = 0, .z = 0},
                        VkOffset3D{.x = mip_width, .y = mip_height, .z = 1},
                    },
                .dstSubresource =
                    VkImageSubresourceLayers{
                        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                        .mipLevel = level,
                        .baseArrayLayer = face,
                        .layerCount = 1,
                    },
                .dstOffsets =
                    {
                        VkOffset3D{.x = 0, .y = 0, .z = 0},
                        VkOffset3D{.x = next_width, .y = next_height, .z = 1},
                    },
            };
            vkCmdBlitImage(command_buffer,
                           image,
                           VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           image,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                           1,
                           &blit,
                           VK_FILTER_LINEAR);
        }

        vk::transition_color_image(command_buffer,
                                   image,
                                   VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_READ_BIT,
                                   VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                                   VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                                   level - 1U,
                                   1,
                                   0,
                                   assets::cubemap_face_count);

        mip_width = next_width;
        mip_height = next_height;
    }

    vk::transition_color_image(command_buffer,
                               image,
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                               VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                               VK_ACCESS_2_TRANSFER_WRITE_BIT,
                               VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                               VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                               mip_levels - 1U,
                               1,
                               0,
                               assets::cubemap_face_count);
}

} // namespace

VkFormat texture_format_for_color_space(TextureColorSpace color_space) noexcept
{
    switch (color_space) {
    case TextureColorSpace::srgb:
        return VK_FORMAT_R8G8B8A8_SRGB;
    case TextureColorSpace::linear:
        return VK_FORMAT_R8G8B8A8_UNORM;
    }
    return VK_FORMAT_R8G8B8A8_SRGB;
}

VkSamplerAddressMode sampler_address_mode(TextureWrapMode wrap_mode) noexcept
{
    switch (wrap_mode) {
    case TextureWrapMode::repeat:
        return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    case TextureWrapMode::clamp_to_edge:
        return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    case TextureWrapMode::mirrored_repeat:
        return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    }
    return VK_SAMPLER_ADDRESS_MODE_REPEAT;
}

Texture::Texture(const vk::Allocator& allocator,
                 const vk::Device& device,
                 const assets::ImageData& image,
                 std::string_view debug_name,
                 TextureColorSpace color_space,
                 TextureSamplerDesc sampler)
    : device_{device.logical_device()},
      format_{texture_format_for_color_space(color_space)}
{
    if (image.width <= 0 || image.height <= 0 || image.pixels.empty()) {
        throw std::runtime_error(
            "Cannot create a texture from empty image data.");
    }

    const VkExtent2D extent{
        .width = static_cast<std::uint32_t>(image.width),
        .height = static_cast<std::uint32_t>(image.height),
    };
    const bool can_generate_mips =
        supports_linear_mip_blit(device.physical_device(), format_);
    const std::uint32_t mip_levels =
        can_generate_mips ? mip_count_for_extent(extent) : 1U;
    const VkImageUsageFlags usage =
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
        (mip_levels > 1U ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0U);

    vk::Buffer staging{
        allocator,
        vk::BufferCreateInfo{
            .size = image.pixels.size(),
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO,
            .allocation_flags =
                VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .debug_name = "Texture Staging Upload Buffer",
        },
    };
    staging.write(std::as_bytes(std::span{image.pixels}));

    image_ = vk::Image{
        allocator,
        vk::ImageCreateInfo{
            .extent = extent,
            .format = format_,
            .usage = usage,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .mip_levels = mip_levels,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = debug_name,
        },
    };

    const VkCommandPool command_pool =
        vk::create_command_pool(device_, device.queue_families().graphics);
    try {
        const VkCommandBuffer command_buffer =
            vk::allocate_primary_command_buffer(device_, command_pool);
        const VkCommandBufferBeginInfo begin_info{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .pNext = nullptr,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
            .pInheritanceInfo = nullptr,
        };
        check_vk(vkBeginCommandBuffer(command_buffer, &begin_info),
                 "Failed to begin texture upload command buffer.");

        vk::transition_color_image(command_buffer,
                                   image_.handle(),
                                   VK_IMAGE_LAYOUT_UNDEFINED,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                   VK_PIPELINE_STAGE_2_NONE,
                                   VK_ACCESS_2_NONE,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                   0,
                                   mip_levels);
        vk::copy_buffer_to_image(
            command_buffer, staging.handle(), image_.handle(), extent);

        if (mip_levels > 1U) {
            generate_mipmaps(
                command_buffer, image_.handle(), extent, mip_levels);
        } else {
            vk::transition_color_image(command_buffer,
                                       image_.handle(),
                                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                       VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                       VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                       VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                       VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                                       VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        }

        submit_and_wait(device, command_buffer);
    } catch (...) {
        vkDestroyCommandPool(device_, command_pool, nullptr);
        throw;
    }
    vkDestroyCommandPool(device_, command_pool, nullptr);

    sampler_ = create_sampler(device_, mip_levels, debug_name, sampler);
    if (mip_levels == 1U && !can_generate_mips) {
        log().warn("Texture '{}' uses one mip level because linear blit is "
                   "unsupported.",
                   debug_name);
    }
}

Texture::~Texture()
{
    destroy_sampler();
}

Texture::Texture(Texture&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      image_{std::move(other.image_)},
      sampler_{std::exchange(other.sampler_, VK_NULL_HANDLE)},
      format_{std::exchange(other.format_, VK_FORMAT_UNDEFINED)}
{
}

Texture& Texture::operator=(Texture&& other) noexcept
{
    if (this != &other) {
        destroy_sampler();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        image_ = std::move(other.image_);
        sampler_ = std::exchange(other.sampler_, VK_NULL_HANDLE);
        format_ = std::exchange(other.format_, VK_FORMAT_UNDEFINED);
    }
    return *this;
}

void Texture::destroy_sampler() noexcept
{
    if (sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, sampler_, nullptr);
        sampler_ = VK_NULL_HANDLE;
    }
}

Texture::Texture(const vk::Allocator& allocator,
                 const vk::Device& device,
                 const assets::DdsImageData& image,
                 std::string_view debug_name,
                 TextureColorSpace color_space,
                 TextureSamplerDesc sampler)
    : device_{device.logical_device()},
      format_{dds_texture_format(image.format, color_space)}
{
    if (image.width == 0U || image.height == 0U || image.pixels.empty() ||
        image.mips.empty()) {
        throw std::runtime_error(
            "Cannot create a texture from empty DDS data.");
    }
    if (!supports_sampled_image(device.physical_device(), format_)) {
        throw std::runtime_error(
            "The selected GPU does not support the DDS texture format.");
    }

    vk::Buffer staging{
        allocator,
        vk::BufferCreateInfo{
            .size = image.pixels.size(),
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO,
            .allocation_flags =
                VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .debug_name = "DDS Texture Staging Upload Buffer",
        },
    };
    staging.write(std::as_bytes(std::span{image.pixels}));

    image_ = vk::Image{
        allocator,
        vk::ImageCreateInfo{
            .extent = VkExtent2D{.width = image.width, .height = image.height},
            .format = format_,
            .usage =
                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .mip_levels = static_cast<std::uint32_t>(image.mips.size()),
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = debug_name,
        },
    };

    const VkCommandPool command_pool =
        vk::create_command_pool(device_, device.queue_families().graphics);
    try {
        const VkCommandBuffer command_buffer =
            vk::allocate_primary_command_buffer(device_, command_pool);
        const VkCommandBufferBeginInfo begin_info{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .pNext = nullptr,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
            .pInheritanceInfo = nullptr,
        };
        check_vk(vkBeginCommandBuffer(command_buffer, &begin_info),
                 "Failed to begin DDS texture upload command buffer.");

        // DDS assets already contain their mip chain; upload every compressed
        // mip level exactly as stored and transition the full chain for
        // fragment sampling.
        vk::transition_color_image(command_buffer,
                                   image_.handle(),
                                   VK_IMAGE_LAYOUT_UNDEFINED,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                   VK_PIPELINE_STAGE_2_NONE,
                                   VK_ACCESS_2_NONE,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                   0,
                                   image_.mip_levels());
        copy_buffer_to_dds_mips(
            command_buffer, staging.handle(), image_.handle(), image);
        vk::transition_color_image(command_buffer,
                                   image_.handle(),
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                   VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                                   VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                                   0,
                                   image_.mip_levels());

        submit_and_wait(device, command_buffer);
    } catch (...) {
        vkDestroyCommandPool(device_, command_pool, nullptr);
        throw;
    }
    vkDestroyCommandPool(device_, command_pool, nullptr);

    sampler_ =
        create_sampler(device_, image_.mip_levels(), debug_name, sampler);
}

CubemapTexture::CubemapTexture(const vk::Allocator& allocator,
                               const vk::Device& device,
                               const assets::CubemapImageData& cubemap,
                               std::string_view debug_name,
                               TextureColorSpace color_space)
    : device_{device.logical_device()},
      format_{texture_format_for_color_space(color_space)}
{
    if (cubemap.size <= 0) {
        throw std::runtime_error("Cannot create a cubemap from empty data.");
    }

    const VkExtent2D extent{
        .width = static_cast<std::uint32_t>(cubemap.size),
        .height = static_cast<std::uint32_t>(cubemap.size),
    };
    const bool can_generate_mips =
        supports_linear_mip_blit(device.physical_device(), format_);
    const std::uint32_t mip_levels =
        can_generate_mips ? mip_count_for_extent(extent) : 1U;
    const VkImageUsageFlags usage =
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
        (mip_levels > 1U ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0U);

    const auto face_bytes = cubemap.faces.front().pixels.size();
    std::vector<std::byte> pixels(face_bytes * assets::cubemap_face_count);
    for (std::size_t face = 0; face < assets::cubemap_face_count; ++face) {
        if (cubemap.faces[face].pixels.size() != face_bytes) {
            throw std::runtime_error(
                "Cubemap faces must have equal byte size.");
        }
        std::copy(cubemap.faces[face].pixels.begin(),
                  cubemap.faces[face].pixels.end(),
                  pixels.begin() +
                      static_cast<std::ptrdiff_t>(face * face_bytes));
    }

    vk::Buffer staging{
        allocator,
        vk::BufferCreateInfo{
            .size = pixels.size(),
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO,
            .allocation_flags =
                VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .debug_name = "Cubemap Staging Upload Buffer",
        },
    };
    staging.write(std::as_bytes(std::span{pixels}));

    image_ = vk::Image{
        allocator,
        vk::ImageCreateInfo{
            .extent = extent,
            .format = format_,
            .usage = usage,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .mip_levels = mip_levels,
            .array_layers = assets::cubemap_face_count,
            .flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT,
            .view_type = VK_IMAGE_VIEW_TYPE_CUBE,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = debug_name,
        },
    };

    const VkCommandPool command_pool =
        vk::create_command_pool(device_, device.queue_families().graphics);
    try {
        const VkCommandBuffer command_buffer =
            vk::allocate_primary_command_buffer(device_, command_pool);
        const VkCommandBufferBeginInfo begin_info{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .pNext = nullptr,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
            .pInheritanceInfo = nullptr,
        };
        check_vk(vkBeginCommandBuffer(command_buffer, &begin_info),
                 "Failed to begin cubemap upload command buffer.");

        vk::transition_color_image(command_buffer,
                                   image_.handle(),
                                   VK_IMAGE_LAYOUT_UNDEFINED,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                   VK_PIPELINE_STAGE_2_NONE,
                                   VK_ACCESS_2_NONE,
                                   VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                   VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                   0,
                                   mip_levels,
                                   0,
                                   assets::cubemap_face_count);
        copy_buffer_to_cubemap(command_buffer,
                               staging.handle(),
                               image_.handle(),
                               extent,
                               static_cast<VkDeviceSize>(face_bytes));

        if (mip_levels > 1U) {
            generate_cubemap_mipmaps(
                command_buffer, image_.handle(), extent, mip_levels);
        } else {
            vk::transition_color_image(command_buffer,
                                       image_.handle(),
                                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                       VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                       VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                       VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                       VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                                       VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                                       0,
                                       1,
                                       0,
                                       assets::cubemap_face_count);
        }

        submit_and_wait(device, command_buffer);
    } catch (...) {
        vkDestroyCommandPool(device_, command_pool, nullptr);
        throw;
    }
    vkDestroyCommandPool(device_, command_pool, nullptr);

    sampler_ = create_sampler(device_,
                              mip_levels,
                              debug_name,
                              TextureSamplerDesc{
                                  .wrap_u = TextureWrapMode::clamp_to_edge,
                                  .wrap_v = TextureWrapMode::clamp_to_edge,
                                  .wrap_w = TextureWrapMode::clamp_to_edge,
                              });
    if (mip_levels == 1U && !can_generate_mips) {
        log().warn("Cubemap '{}' uses one mip level because linear blit is "
                   "unsupported.",
                   debug_name);
    }
}

CubemapTexture::~CubemapTexture()
{
    destroy_sampler();
}

CubemapTexture::CubemapTexture(CubemapTexture&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      image_{std::move(other.image_)},
      sampler_{std::exchange(other.sampler_, VK_NULL_HANDLE)},
      format_{std::exchange(other.format_, VK_FORMAT_UNDEFINED)}
{
}

CubemapTexture& CubemapTexture::operator=(CubemapTexture&& other) noexcept
{
    if (this != &other) {
        destroy_sampler();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        image_ = std::move(other.image_);
        sampler_ = std::exchange(other.sampler_, VK_NULL_HANDLE);
        format_ = std::exchange(other.format_, VK_FORMAT_UNDEFINED);
    }
    return *this;
}

void CubemapTexture::destroy_sampler() noexcept
{
    if (sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, sampler_, nullptr);
        sampler_ = VK_NULL_HANDLE;
    }
}

} // namespace lg::render
