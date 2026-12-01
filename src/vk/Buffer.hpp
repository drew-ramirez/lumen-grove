#pragma once

#include "vk/Memory.hpp"

#include <volk.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace lg::vk {

class Device;

struct BufferCreateInfo {
    VkDeviceSize size{0};
    VkBufferUsageFlags usage{0};
    VmaMemoryUsage memory_usage{VMA_MEMORY_USAGE_AUTO};
    VmaAllocationCreateFlags allocation_flags{0};
    std::string_view debug_name{};
};

class Buffer {
  public:
    Buffer() = default;
    Buffer(const Allocator& allocator, const BufferCreateInfo& create_info);
    ~Buffer();

    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;
    Buffer(Buffer&& other) noexcept;
    Buffer& operator=(Buffer&& other) noexcept;

    [[nodiscard]] VkBuffer handle() const noexcept
    {
        return buffer_;
    }
    [[nodiscard]] VkDeviceSize size() const noexcept
    {
        return size_;
    }
    [[nodiscard]] void* mapped_data() const noexcept
    {
        return mapped_;
    }

    void write(std::span<const std::byte> data, VkDeviceSize offset = 0);
    void read(std::span<std::byte> data, VkDeviceSize offset = 0) const;
    void mark_uploaded(UploadContext& uploads, std::uint64_t serial) noexcept;

  private:
    void destroy() noexcept;

    VmaAllocator allocator_{VK_NULL_HANDLE};
    VkDevice device_{VK_NULL_HANDLE};
    VkBuffer buffer_{VK_NULL_HANDLE};
    VmaAllocation allocation_{VK_NULL_HANDLE};
    VkDeviceSize size_{0};
    void* mapped_{nullptr};
    UploadContext* uploads_{nullptr};
    std::uint64_t upload_serial_{0};
};

[[nodiscard]] Buffer
create_gpu_buffer_from_data(const Allocator& allocator,
                            const Device& device,
                            std::span<const std::byte> data,
                            VkBufferUsageFlags usage,
                            std::string_view debug_name);

void copy_buffer(VkCommandBuffer command_buffer,
                 VkBuffer source,
                 VkBuffer destination,
                 VkDeviceSize size,
                 VkDeviceSize source_offset = 0);

} // namespace lg::vk
