#include "vk/Buffer.hpp"

#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"
#include "vk/UploadContext.hpp"

#include <cstring>
#include <stdexcept>
#include <string>
#include <utility>

namespace lg::vk {
namespace {

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

[[nodiscard]] VkPipelineStageFlags2
dst_stage_for_usage(VkBufferUsageFlags usage)
{
    VkPipelineStageFlags2 stage{0};
    if ((usage & VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) != 0U) {
        stage |= VK_PIPELINE_STAGE_2_VERTEX_ATTRIBUTE_INPUT_BIT;
    }
    if ((usage & VK_BUFFER_USAGE_INDEX_BUFFER_BIT) != 0U) {
        stage |= VK_PIPELINE_STAGE_2_INDEX_INPUT_BIT;
    }
    if ((usage & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) != 0U) {
        stage |= VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
                 VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    }
    return stage == 0 ? VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT : stage;
}

[[nodiscard]] VkAccessFlags2 dst_access_for_usage(VkBufferUsageFlags usage)
{
    VkAccessFlags2 access{0};
    if ((usage & VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) != 0U) {
        access |= VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT;
    }
    if ((usage & VK_BUFFER_USAGE_INDEX_BUFFER_BIT) != 0U) {
        access |= VK_ACCESS_2_INDEX_READ_BIT;
    }
    if ((usage & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) != 0U) {
        access |= VK_ACCESS_2_UNIFORM_READ_BIT;
    }
    return access == 0 ? VK_ACCESS_2_MEMORY_READ_BIT : access;
}

} // namespace

Buffer::Buffer(const Allocator& allocator, const BufferCreateInfo& create_info)
    : allocator_{allocator.handle()}, device_{allocator.device()},
      size_{create_info.size}
{
    if (allocator_ == VK_NULL_HANDLE || device_ == VK_NULL_HANDLE) {
        throw std::runtime_error(
            "Cannot create a buffer without an allocator.");
    }
    if (create_info.size == 0) {
        throw std::runtime_error("Cannot create a zero-sized Vulkan buffer.");
    }

    const VkBufferCreateInfo buffer_info{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .size = create_info.size,
        .usage = create_info.usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = nullptr,
    };
    VmaAllocationCreateInfo allocation_info{};
    allocation_info.flags = create_info.allocation_flags;
    allocation_info.usage = create_info.memory_usage;

    VmaAllocationInfo result_info{};
    if (vmaCreateBuffer(allocator_,
                        &buffer_info,
                        &allocation_info,
                        &buffer_,
                        &allocation_,
                        &result_info) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create Vulkan buffer.");
    }
    mapped_ = result_info.pMappedData;

    if (!create_info.debug_name.empty()) {
        const std::string name{create_info.debug_name};
        set_object_name(
            device_, VK_OBJECT_TYPE_BUFFER, object_handle(buffer_), name);
        vmaSetAllocationName(allocator_, allocation_, name.c_str());
    }
}

Buffer::~Buffer()
{
    destroy();
}

Buffer::Buffer(Buffer&& other) noexcept
    : allocator_{std::exchange(other.allocator_, VK_NULL_HANDLE)},
      device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      buffer_{std::exchange(other.buffer_, VK_NULL_HANDLE)},
      allocation_{std::exchange(other.allocation_, VK_NULL_HANDLE)},
      size_{std::exchange(other.size_, 0)},
      mapped_{std::exchange(other.mapped_, nullptr)},
      uploads_{std::exchange(other.uploads_, nullptr)},
      upload_serial_{std::exchange(other.upload_serial_, 0)}
{
}

Buffer& Buffer::operator=(Buffer&& other) noexcept
{
    if (this != &other) {
        destroy();
        allocator_ = std::exchange(other.allocator_, VK_NULL_HANDLE);
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        buffer_ = std::exchange(other.buffer_, VK_NULL_HANDLE);
        allocation_ = std::exchange(other.allocation_, VK_NULL_HANDLE);
        size_ = std::exchange(other.size_, 0);
        mapped_ = std::exchange(other.mapped_, nullptr);
        uploads_ = std::exchange(other.uploads_, nullptr);
        upload_serial_ = std::exchange(other.upload_serial_, 0);
    }
    return *this;
}

void Buffer::write(std::span<const std::byte> data, VkDeviceSize offset)
{
    if (mapped_ == nullptr) {
        throw std::runtime_error("Cannot write to an unmapped Vulkan buffer.");
    }
    if (offset > size_ || data.size_bytes() > size_ - offset) {
        throw std::runtime_error("Vulkan buffer write exceeds buffer size.");
    }

    auto* destination =
        static_cast<std::byte*>(mapped_) + static_cast<std::size_t>(offset);
    std::memcpy(destination, data.data(), data.size_bytes());
    check_vk(
        vmaFlushAllocation(allocator_, allocation_, offset, data.size_bytes()),
        "Failed to flush mapped Vulkan buffer allocation.");
}

void Buffer::read(std::span<std::byte> data, VkDeviceSize offset) const
{
    if (mapped_ == nullptr) {
        throw std::runtime_error("Cannot read from an unmapped Vulkan buffer.");
    }
    if (offset > size_ || data.size_bytes() > size_ - offset) {
        throw std::runtime_error("Vulkan buffer read exceeds buffer size.");
    }
    if (data.empty()) {
        return;
    }

    check_vk(vmaInvalidateAllocation(
                 allocator_, allocation_, offset, data.size_bytes()),
             "Failed to invalidate mapped Vulkan buffer allocation.");
    const auto* source = static_cast<const std::byte*>(mapped_) +
                         static_cast<std::size_t>(offset);
    std::memcpy(data.data(), source, data.size_bytes());
}

void Buffer::mark_uploaded(UploadContext& uploads,
                           std::uint64_t serial) noexcept
{
    uploads_ = &uploads;
    upload_serial_ = serial;
}

void Buffer::destroy() noexcept
{
    if (uploads_ != nullptr) {
        uploads_->wait_for(upload_serial_);
        uploads_ = nullptr;
        upload_serial_ = 0;
    }
    if (buffer_ != VK_NULL_HANDLE) {
        vmaDestroyBuffer(allocator_, buffer_, allocation_);
        buffer_ = VK_NULL_HANDLE;
        allocation_ = VK_NULL_HANDLE;
        mapped_ = nullptr;
        size_ = 0;
    }
}

Buffer create_gpu_buffer_from_data(const Allocator& allocator,
                                   const Device& device,
                                   std::span<const std::byte> data,
                                   VkBufferUsageFlags usage,
                                   std::string_view debug_name)
{
    if (data.empty()) {
        throw std::runtime_error("Cannot upload an empty GPU buffer.");
    }

    if (allocator.device() != device.logical_device()) {
        throw std::invalid_argument(
            "GPU upload allocator belongs to another device.");
    }

    Buffer destination{
        allocator,
        BufferCreateInfo{
            .size = data.size_bytes(),
            .usage = usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .allocation_flags = 0,
            .debug_name = debug_name,
        },
    };

    auto& uploads = allocator.uploads();
    const auto serial = uploads.submit(
        data,
        [&](VkCommandBuffer command_buffer,
            VkBuffer source,
            VkDeviceSize source_offset) {
            copy_buffer(command_buffer,
                        source,
                        destination.handle(),
                        data.size_bytes(),
                        source_offset);
            const VkBufferMemoryBarrier2 buffer_barrier{
                .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
                .pNext = nullptr,
                .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                .dstStageMask = dst_stage_for_usage(usage),
                .dstAccessMask = dst_access_for_usage(usage),
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .buffer = destination.handle(),
                .offset = 0,
                .size = destination.size(),
            };
            const VkDependencyInfo dependency_info{
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                .pNext = nullptr,
                .dependencyFlags = 0,
                .memoryBarrierCount = 0,
                .pMemoryBarriers = nullptr,
                .bufferMemoryBarrierCount = 1,
                .pBufferMemoryBarriers = &buffer_barrier,
                .imageMemoryBarrierCount = 0,
                .pImageMemoryBarriers = nullptr,
            };
            vkCmdPipelineBarrier2(command_buffer, &dependency_info);
        });
    destination.mark_uploaded(uploads, serial);
    return destination;
}

void copy_buffer(VkCommandBuffer command_buffer,
                 VkBuffer source,
                 VkBuffer destination,
                 VkDeviceSize size,
                 VkDeviceSize source_offset)
{
    const VkBufferCopy copy_region{
        .srcOffset = source_offset,
        .dstOffset = 0,
        .size = size,
    };
    vkCmdCopyBuffer(command_buffer, source, destination, 1, &copy_region);
}

} // namespace lg::vk
