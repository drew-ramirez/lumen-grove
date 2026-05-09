#pragma once

#include <vk_mem_alloc.h>
#include <volk.h>

namespace lg::vk {

class Device;
class VulkanContext;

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
    VkDevice device_{VK_NULL_HANDLE};
    VmaAllocator allocator_{VK_NULL_HANDLE};
};

} // namespace lg::vk
