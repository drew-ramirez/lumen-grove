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
                                       std::string_view debug_name)
{
    const VkSamplerCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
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

Texture::Texture(const vk::Allocator& allocator,
                 const vk::Device& device,
                 const assets::ImageData& image,
                 std::string_view debug_name,
                 TextureColorSpace color_space)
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

    sampler_ = create_sampler(device_, mip_levels, debug_name);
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

} // namespace lg::render
