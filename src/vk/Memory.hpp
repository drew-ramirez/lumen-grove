#pragma once

#include <vk_mem_alloc.h>
#include <volk.h>

namespace lg::vk {

class Device;
class VulkanContext;
struct ValidationReport;

class Allocator {
  public:
    Allocator() = default;
    Allocator(const VulkanContext& context, const Device& device);
    ~Allocator();

    Allocator(const Allocator&) = delete;
    Allocator& operator=(const Allocator&) = delete;
    Allocator(Allocator&&) = delete;
    Allocator& operator=(Allocator&&) = delete;

    [[nodiscard]] VmaAllocator handle() const noexcept
    {
        return allocator_;
    }
    [[nodiscard]] VkDevice device() const noexcept
    {
        return device_;
    }

  private:
    void report_live_allocations() const noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    VmaAllocator allocator_{VK_NULL_HANDLE};
    bool check_memory_leaks_{false};
    ValidationReport* report_{nullptr};
};

} // namespace lg::vk
