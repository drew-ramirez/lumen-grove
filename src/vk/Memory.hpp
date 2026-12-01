#pragma once

#include <vk_mem_alloc.h>
#include <volk.h>

#include <memory>

namespace lg::vk {

class Device;
class UploadContext;
class VulkanContext;
struct ValidationReport;

class Allocator {
  public:
    Allocator();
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
    [[nodiscard]] bool has_memory_budget_extension() const noexcept
    {
        return memory_budget_extension_;
    }
    [[nodiscard]] UploadContext& uploads() const noexcept;

  private:
    void report_live_allocations() const noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    VmaAllocator allocator_{VK_NULL_HANDLE};
    bool memory_budget_extension_{false};
    bool check_memory_leaks_{false};
    ValidationReport* report_{nullptr};
    std::unique_ptr<UploadContext> uploads_{};
};

} // namespace lg::vk
