#pragma once

#include "vk/Memory.hpp"

#include <volk.h>

#include <cstdint>
#include <string_view>

namespace lg::vk {

struct ImageCreateInfo {
    VkExtent2D extent{};
    VkFormat format{VK_FORMAT_UNDEFINED};
    VkImageUsageFlags usage{0};
    VkImageAspectFlags aspect{0};
    std::uint32_t mip_levels{1};
    std::uint32_t array_layers{1};
    VkImageCreateFlags flags{0};
    VkImageViewType view_type{VK_IMAGE_VIEW_TYPE_2D};
    VmaMemoryUsage memory_usage{VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    std::string_view debug_name{};
};

class Image {
  public:
    Image() = default;
    Image(const Allocator& allocator, const ImageCreateInfo& create_info);
    ~Image();

    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;
    Image(Image&& other) noexcept;
    Image& operator=(Image&& other) noexcept;

    [[nodiscard]] VkImage handle() const noexcept
    {
        return image_;
    }
    [[nodiscard]] VkImageView view() const noexcept
    {
        return view_;
    }
    [[nodiscard]] VkFormat format() const noexcept
    {
        return format_;
    }
    [[nodiscard]] VkExtent2D extent() const noexcept
    {
        return extent_;
    }
    [[nodiscard]] std::uint32_t mip_levels() const noexcept
    {
        return mip_levels_;
    }
    void mark_uploaded(UploadContext& uploads, std::uint64_t serial) noexcept;

  private:
    void destroy() noexcept;

    VmaAllocator allocator_{VK_NULL_HANDLE};
    VkDevice device_{VK_NULL_HANDLE};
    VkImage image_{VK_NULL_HANDLE};
    VkImageView view_{VK_NULL_HANDLE};
    VmaAllocation allocation_{VK_NULL_HANDLE};
    VkExtent2D extent_{};
    VkFormat format_{VK_FORMAT_UNDEFINED};
    std::uint32_t mip_levels_{1};
    UploadContext* uploads_{nullptr};
    std::uint64_t upload_serial_{0};
};

void transition_image_layout(VkCommandBuffer command_buffer,
                             VkImage image,
                             VkImageAspectFlags aspect,
                             VkImageLayout old_layout,
                             VkImageLayout new_layout,
                             VkPipelineStageFlags2 src_stage,
                             VkAccessFlags2 src_access,
                             VkPipelineStageFlags2 dst_stage,
                             VkAccessFlags2 dst_access,
                             std::uint32_t base_mip_level = 0,
                             std::uint32_t mip_levels = 1,
                             std::uint32_t base_array_layer = 0,
                             std::uint32_t array_layers = 1);

void transition_color_image(VkCommandBuffer command_buffer,
                            VkImage image,
                            VkImageLayout old_layout,
                            VkImageLayout new_layout,
                            VkPipelineStageFlags2 src_stage,
                            VkAccessFlags2 src_access,
                            VkPipelineStageFlags2 dst_stage,
                            VkAccessFlags2 dst_access,
                            std::uint32_t base_mip_level = 0,
                            std::uint32_t mip_levels = 1,
                            std::uint32_t base_array_layer = 0,
                            std::uint32_t array_layers = 1);

void copy_buffer_to_image(VkCommandBuffer command_buffer,
                          VkBuffer source,
                          VkImage destination,
                          VkExtent2D extent,
                          VkDeviceSize source_offset = 0);

} // namespace lg::vk
