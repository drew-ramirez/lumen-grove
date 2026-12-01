#pragma once

#include "vk/Buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <span>

namespace lg::vk {

class UploadContext {
  public:
    using RecordCopy =
        std::function<void(VkCommandBuffer, VkBuffer, VkDeviceSize)>;

    UploadContext(const Allocator& allocator,
                  const Device& device,
                  VkDeviceSize capacity = 32ULL * 1024 * 1024);
    ~UploadContext();

    UploadContext(const UploadContext&) = delete;
    UploadContext& operator=(const UploadContext&) = delete;

    // The callback records commands immediately. Submission and collection
    // belong to the thread that owns the graphics queue.
    [[nodiscard]] std::uint64_t submit(std::span<const std::byte> data,
                                       const RecordCopy& record_copy);
    void collect();
    void wait_for(std::uint64_t serial) noexcept;

  private:
    struct PendingUpload {
        std::uint64_t serial{0};
        VkCommandBuffer command{VK_NULL_HANDLE};
        VkFence fence{VK_NULL_HANDLE};
        VkDeviceSize ring_bytes{0};
        Buffer overflow{};
    };

    void retire_front() noexcept;
    void release_commands(const PendingUpload& upload) noexcept;

    const Allocator& allocator_;
    VkDevice device_{VK_NULL_HANDLE};
    VkQueue queue_{VK_NULL_HANDLE};
    VkDeviceSize alignment_{1};
    VkDeviceSize capacity_{0};
    Buffer staging_{};
    VkCommandPool command_pool_{VK_NULL_HANDLE};
    std::deque<PendingUpload> pending_{};
    VkDeviceSize ring_head_{0};
    VkDeviceSize ring_used_{0};
    std::uint64_t next_serial_{1};
    std::uint64_t overflow_serial_{0};
};

} // namespace lg::vk
