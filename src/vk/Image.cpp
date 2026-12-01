#include "vk/Image.hpp"

#include "vk/DebugUtils.hpp"
#include "vk/UploadContext.hpp"

#include <stdexcept>
#include <string>
#include <utility>

namespace lg::vk {

Image::Image(const Allocator& allocator, const ImageCreateInfo& create_info)
    : allocator_{allocator.handle()}, device_{allocator.device()},
      extent_{create_info.extent}, format_{create_info.format},
      mip_levels_{create_info.mip_levels}
{
    if (allocator_ == VK_NULL_HANDLE || device_ == VK_NULL_HANDLE) {
        throw std::runtime_error(
            "Cannot create an image without an allocator.");
    }
    if (create_info.extent.width == 0 || create_info.extent.height == 0) {
        throw std::runtime_error("Cannot create a zero-sized Vulkan image.");
    }
    if (create_info.mip_levels == 0) {
        throw std::runtime_error(
            "Cannot create an image with zero mip levels.");
    }
    if (create_info.array_layers == 0) {
        throw std::runtime_error(
            "Cannot create an image with zero array layers.");
    }

    const VkImageCreateInfo image_info{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = nullptr,
        .flags = create_info.flags,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = create_info.format,
        .extent =
            VkExtent3D{
                .width = create_info.extent.width,
                .height = create_info.extent.height,
                .depth = 1,
            },
        .mipLevels = create_info.mip_levels,
        .arrayLayers = create_info.array_layers,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = create_info.usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = nullptr,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    VmaAllocationCreateInfo allocation_info{};
    allocation_info.usage = create_info.memory_usage;

    if (vmaCreateImage(allocator_,
                       &image_info,
                       &allocation_info,
                       &image_,
                       &allocation_,
                       nullptr) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create Vulkan image.");
    }

    const VkImageViewCreateInfo view_info{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .image = image_,
        .viewType = create_info.view_type,
        .format = create_info.format,
        .components =
            VkComponentMapping{
                .r = VK_COMPONENT_SWIZZLE_IDENTITY,
                .g = VK_COMPONENT_SWIZZLE_IDENTITY,
                .b = VK_COMPONENT_SWIZZLE_IDENTITY,
                .a = VK_COMPONENT_SWIZZLE_IDENTITY,
            },
        .subresourceRange =
            VkImageSubresourceRange{
                .aspectMask = create_info.aspect,
                .baseMipLevel = 0,
                .levelCount = create_info.mip_levels,
                .baseArrayLayer = 0,
                .layerCount = create_info.array_layers,
            },
    };
    if (vkCreateImageView(device_, &view_info, nullptr, &view_) != VK_SUCCESS) {
        vmaDestroyImage(allocator_, image_, allocation_);
        image_ = VK_NULL_HANDLE;
        allocation_ = VK_NULL_HANDLE;
        throw std::runtime_error("Failed to create Vulkan image view.");
    }

    if (!create_info.debug_name.empty()) {
        const std::string name{create_info.debug_name};
        set_object_name(
            device_, VK_OBJECT_TYPE_IMAGE, object_handle(image_), name);
        set_object_name(device_,
                        VK_OBJECT_TYPE_IMAGE_VIEW,
                        object_handle(view_),
                        name + " View");
        vmaSetAllocationName(allocator_, allocation_, name.c_str());
    }
}

Image::~Image()
{
    destroy();
}

Image::Image(Image&& other) noexcept
    : allocator_{std::exchange(other.allocator_, VK_NULL_HANDLE)},
      device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      image_{std::exchange(other.image_, VK_NULL_HANDLE)},
      view_{std::exchange(other.view_, VK_NULL_HANDLE)},
      allocation_{std::exchange(other.allocation_, VK_NULL_HANDLE)},
      extent_{std::exchange(other.extent_, VkExtent2D{})},
      format_{std::exchange(other.format_, VK_FORMAT_UNDEFINED)},
      mip_levels_{std::exchange(other.mip_levels_, 1U)},
      uploads_{std::exchange(other.uploads_, nullptr)},
      upload_serial_{std::exchange(other.upload_serial_, 0)}
{
}

Image& Image::operator=(Image&& other) noexcept
{
    if (this != &other) {
        destroy();
        allocator_ = std::exchange(other.allocator_, VK_NULL_HANDLE);
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        image_ = std::exchange(other.image_, VK_NULL_HANDLE);
        view_ = std::exchange(other.view_, VK_NULL_HANDLE);
        allocation_ = std::exchange(other.allocation_, VK_NULL_HANDLE);
        extent_ = std::exchange(other.extent_, VkExtent2D{});
        format_ = std::exchange(other.format_, VK_FORMAT_UNDEFINED);
        mip_levels_ = std::exchange(other.mip_levels_, 1U);
        uploads_ = std::exchange(other.uploads_, nullptr);
        upload_serial_ = std::exchange(other.upload_serial_, 0);
    }
    return *this;
}

void Image::mark_uploaded(UploadContext& uploads, std::uint64_t serial) noexcept
{
    uploads_ = &uploads;
    upload_serial_ = serial;
}

void Image::destroy() noexcept
{
    if (uploads_ != nullptr) {
        uploads_->wait_for(upload_serial_);
        uploads_ = nullptr;
        upload_serial_ = 0;
    }
    if (view_ != VK_NULL_HANDLE) {
        vkDestroyImageView(device_, view_, nullptr);
        view_ = VK_NULL_HANDLE;
    }
    if (image_ != VK_NULL_HANDLE) {
        vmaDestroyImage(allocator_, image_, allocation_);
        image_ = VK_NULL_HANDLE;
        allocation_ = VK_NULL_HANDLE;
    }
}

void transition_image_layout(VkCommandBuffer command_buffer,
                             VkImage image,
                             VkImageAspectFlags aspect,
                             VkImageLayout old_layout,
                             VkImageLayout new_layout,
                             VkPipelineStageFlags2 src_stage,
                             VkAccessFlags2 src_access,
                             VkPipelineStageFlags2 dst_stage,
                             VkAccessFlags2 dst_access,
                             std::uint32_t base_mip_level,
                             std::uint32_t mip_levels,
                             std::uint32_t base_array_layer,
                             std::uint32_t array_layers)
{
    const VkImageMemoryBarrier2 barrier{
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .pNext = nullptr,
        .srcStageMask = src_stage,
        .srcAccessMask = src_access,
        .dstStageMask = dst_stage,
        .dstAccessMask = dst_access,
        .oldLayout = old_layout,
        .newLayout = new_layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange =
            VkImageSubresourceRange{
                .aspectMask = aspect,
                .baseMipLevel = base_mip_level,
                .levelCount = mip_levels,
                .baseArrayLayer = base_array_layer,
                .layerCount = array_layers,
            },
    };
    const VkDependencyInfo dependency_info{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .pNext = nullptr,
        .dependencyFlags = 0,
        .memoryBarrierCount = 0,
        .pMemoryBarriers = nullptr,
        .bufferMemoryBarrierCount = 0,
        .pBufferMemoryBarriers = nullptr,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier,
    };
    vkCmdPipelineBarrier2(command_buffer, &dependency_info);
}

void transition_color_image(VkCommandBuffer command_buffer,
                            VkImage image,
                            VkImageLayout old_layout,
                            VkImageLayout new_layout,
                            VkPipelineStageFlags2 src_stage,
                            VkAccessFlags2 src_access,
                            VkPipelineStageFlags2 dst_stage,
                            VkAccessFlags2 dst_access,
                            std::uint32_t base_mip_level,
                            std::uint32_t mip_levels,
                            std::uint32_t base_array_layer,
                            std::uint32_t array_layers)
{
    transition_image_layout(command_buffer,
                            image,
                            VK_IMAGE_ASPECT_COLOR_BIT,
                            old_layout,
                            new_layout,
                            src_stage,
                            src_access,
                            dst_stage,
                            dst_access,
                            base_mip_level,
                            mip_levels,
                            base_array_layer,
                            array_layers);
}

void copy_buffer_to_image(VkCommandBuffer command_buffer,
                          VkBuffer source,
                          VkImage destination,
                          VkExtent2D extent,
                          VkDeviceSize source_offset)
{
    const VkBufferImageCopy copy_region{
        .bufferOffset = source_offset,
        .bufferRowLength = 0,
        .bufferImageHeight = 0,
        .imageSubresource =
            VkImageSubresourceLayers{
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel = 0,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
        .imageOffset = VkOffset3D{.x = 0, .y = 0, .z = 0},
        .imageExtent = VkExtent3D{.width = extent.width,
                                  .height = extent.height,
                                  .depth = 1},
    };
    vkCmdCopyBufferToImage(command_buffer,
                           source,
                           destination,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                           1,
                           &copy_region);
}

} // namespace lg::vk
