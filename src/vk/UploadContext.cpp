#include "vk/UploadContext.hpp"

#include "vk/Commands.hpp"
#include "vk/Device.hpp"

#include <algorithm>
#include <exception>
#include <limits>
#include <stdexcept>

namespace lg::vk {
namespace {

constexpr std::size_t max_pending_uploads = 64;

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

[[nodiscard]] VkDeviceSize staging_alignment(VkPhysicalDevice device)
{
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(device, &properties);
    // BC textures need up to 16-byte block alignment. Reserving entire
    // noncoherent atoms keeps each flushed range separate from GPU reads.
    return std::max({VkDeviceSize{16},
                     properties.limits.nonCoherentAtomSize,
                     properties.limits.optimalBufferCopyOffsetAlignment});
}

[[nodiscard]] VkDeviceSize align_up(VkDeviceSize size, VkDeviceSize alignment)
{
    if (size == 0 ||
        size > std::numeric_limits<VkDeviceSize>::max() - (alignment - 1U)) {
        throw std::invalid_argument("Invalid Vulkan upload buffer size.");
    }
    return (size + (alignment - 1U)) / alignment * alignment;
}

[[nodiscard]] BufferCreateInfo staging_info(VkDeviceSize size, bool overflow)
{
    return BufferCreateInfo{
        .size = size,
        .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        .memory_usage = VMA_MEMORY_USAGE_AUTO,
        .allocation_flags =
            VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
            VMA_ALLOCATION_CREATE_MAPPED_BIT |
            (overflow ? VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT : 0U),
        .debug_name = overflow ? "Upload Overflow Buffer" : "Upload Ring",
    };
}

void ensure_device_stopped(VkDevice device) noexcept
{
    const auto result = vkDeviceWaitIdle(device);
    if (result != VK_SUCCESS && result != VK_ERROR_DEVICE_LOST) {
        std::terminate();
    }
}

} // namespace

UploadContext::UploadContext(const Allocator& allocator,
                             const Device& device,
                             VkDeviceSize capacity)
    : allocator_{allocator}, device_{device.logical_device()},
      queue_{device.graphics_queue()},
      alignment_{staging_alignment(device.physical_device())},
      capacity_{align_up(capacity, alignment_)}
{
    command_pool_ =
        create_command_pool(device_, device.queue_families().graphics);
}

UploadContext::~UploadContext()
{
    if (!pending_.empty()) {
        wait_for(pending_.back().serial);
    }
    vkDestroyCommandPool(device_, command_pool_, nullptr);
}

std::uint64_t UploadContext::submit(std::span<const std::byte> data,
                                    const RecordCopy& record_copy)
{
    if (data.empty()) {
        throw std::invalid_argument("Cannot submit an empty Vulkan upload.");
    }

    collect();
    if (pending_.size() == max_pending_uploads) {
        wait_for(pending_.front().serial);
    }

    VkDeviceSize source_offset = 0;
    VkDeviceSize reserved = 0;
    VkDeviceSize next_head = ring_head_;
    const bool overflow = data.size_bytes() > capacity_;
    if (overflow) {
        // Bound oversized staging memory while allowing the ring to keep
        // serving smaller transfers.
        wait_for(overflow_serial_);
    } else {
        if (staging_.handle() == VK_NULL_HANDLE) {
            staging_ = Buffer{allocator_, staging_info(capacity_, false)};
        }
        const auto size = align_up(data.size_bytes(), alignment_);
        for (;;) {
            const auto remaining = capacity_ - ring_head_;
            const bool wraps = size > remaining;
            source_offset = wraps ? 0 : ring_head_;
            const auto padding = wraps && ring_used_ != 0 ? remaining : 0;
            const auto available = capacity_ - ring_used_;
            if (padding <= available && size <= available - padding) {
                reserved = size + padding;
                next_head = (source_offset + size) % capacity_;
                break;
            }
            wait_for(pending_.front().serial);
        }
    }

    auto& upload = pending_.emplace_back();
    try {
        Buffer* source = &staging_;
        if (overflow) {
            upload.overflow =
                Buffer{allocator_, staging_info(data.size_bytes(), true)};
            source = &upload.overflow;
        }
        source->write(data, source_offset);
        upload.command =
            allocate_primary_command_buffer(device_, command_pool_);
        const VkCommandBufferBeginInfo begin_info{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .pNext = nullptr,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
            .pInheritanceInfo = nullptr,
        };
        check_vk(vkBeginCommandBuffer(upload.command, &begin_info),
                 "Failed to begin upload command buffer.");
        record_copy(upload.command, source->handle(), source_offset);
        check_vk(vkEndCommandBuffer(upload.command),
                 "Failed to end upload command buffer.");

        const VkFenceCreateInfo fence_info{
            .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
        };
        check_vk(vkCreateFence(device_, &fence_info, nullptr, &upload.fence),
                 "Failed to create upload fence.");
        const VkCommandBufferSubmitInfo command_info{
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .pNext = nullptr,
            .commandBuffer = upload.command,
            .deviceMask = 0,
        };
        const VkSubmitInfo2 submit_info{
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
            .pNext = nullptr,
            .flags = 0,
            .waitSemaphoreInfoCount = 0,
            .pWaitSemaphoreInfos = nullptr,
            .commandBufferInfoCount = 1,
            .pCommandBufferInfos = &command_info,
            .signalSemaphoreInfoCount = 0,
            .pSignalSemaphoreInfos = nullptr,
        };
        const auto result =
            vkQueueSubmit2(queue_, 1, &submit_info, upload.fence);
        if (result == VK_ERROR_DEVICE_LOST) {
            ensure_device_stopped(device_);
        }
        check_vk(result, "Failed to submit upload command buffer.");
    } catch (...) {
        release_commands(upload);
        pending_.pop_back();
        throw;
    }

    upload.serial = next_serial_++;
    upload.ring_bytes = reserved;
    ring_used_ += reserved;
    ring_head_ = next_head;
    if (overflow) {
        overflow_serial_ = upload.serial;
    }
    return upload.serial;
}

void UploadContext::collect()
{
    while (!pending_.empty()) {
        const auto result = vkGetFenceStatus(device_, pending_.front().fence);
        if (result == VK_NOT_READY) {
            return;
        }
        check_vk(result, "Failed to check upload fence.");
        retire_front();
    }
}

void UploadContext::wait_for(std::uint64_t serial) noexcept
{
    while (!pending_.empty() && pending_.front().serial <= serial) {
        const auto result =
            vkWaitForFences(device_,
                            1,
                            &pending_.front().fence,
                            VK_TRUE,
                            std::numeric_limits<std::uint64_t>::max());
        if (result != VK_SUCCESS && result != VK_ERROR_DEVICE_LOST) {
            ensure_device_stopped(device_);
        }
        retire_front();
    }
}

void UploadContext::retire_front() noexcept
{
    const auto& upload = pending_.front();
    if (upload.serial == overflow_serial_) {
        overflow_serial_ = 0;
    }
    ring_used_ -= upload.ring_bytes;
    release_commands(upload);
    pending_.pop_front();
}

void UploadContext::release_commands(const PendingUpload& upload) noexcept
{
    if (upload.command != VK_NULL_HANDLE) {
        vkFreeCommandBuffers(device_, command_pool_, 1, &upload.command);
    }
    if (upload.fence != VK_NULL_HANDLE) {
        vkDestroyFence(device_, upload.fence, nullptr);
    }
}

} // namespace lg::vk
