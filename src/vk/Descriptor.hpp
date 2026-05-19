#pragma once

#include <volk.h>

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace lg::vk {

class DescriptorSetLayout {
  public:
    DescriptorSetLayout() = default;
    DescriptorSetLayout(VkDevice device,
                        std::span<const VkDescriptorSetLayoutBinding> bindings,
                        std::string_view debug_name);
    ~DescriptorSetLayout();

    DescriptorSetLayout(const DescriptorSetLayout&) = delete;
    DescriptorSetLayout& operator=(const DescriptorSetLayout&) = delete;
    DescriptorSetLayout(DescriptorSetLayout&& other) noexcept;
    DescriptorSetLayout& operator=(DescriptorSetLayout&& other) noexcept;

    [[nodiscard]] VkDescriptorSetLayout handle() const noexcept
    {
        return layout_;
    }

  private:
    void destroy() noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    VkDescriptorSetLayout layout_{VK_NULL_HANDLE};
};

class DescriptorPool {
  public:
    DescriptorPool() = default;
    DescriptorPool(VkDevice device,
                   std::span<const VkDescriptorPoolSize> pool_sizes,
                   std::uint32_t max_sets,
                   std::string_view debug_name);
    ~DescriptorPool();

    DescriptorPool(const DescriptorPool&) = delete;
    DescriptorPool& operator=(const DescriptorPool&) = delete;
    DescriptorPool(DescriptorPool&& other) noexcept;
    DescriptorPool& operator=(DescriptorPool&& other) noexcept;

    [[nodiscard]] VkDescriptorPool handle() const noexcept
    {
        return pool_;
    }

    [[nodiscard]] std::vector<VkDescriptorSet>
    allocate(std::span<const VkDescriptorSetLayout> layouts) const;

  private:
    void destroy() noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    VkDescriptorPool pool_{VK_NULL_HANDLE};
};

void write_uniform_buffer_descriptor(VkDevice device,
                                     VkDescriptorSet descriptor_set,
                                     std::uint32_t binding,
                                     VkBuffer buffer,
                                     VkDeviceSize size);

void write_combined_image_sampler_descriptor(VkDevice device,
                                             VkDescriptorSet descriptor_set,
                                             std::uint32_t binding,
                                             VkSampler sampler,
                                             VkImageView image_view,
                                             VkImageLayout image_layout);

void write_storage_image_descriptor(VkDevice device,
                                    VkDescriptorSet descriptor_set,
                                    std::uint32_t binding,
                                    VkImageView image_view,
                                    VkImageLayout image_layout);

void write_storage_buffer_descriptor(VkDevice device,
                                     VkDescriptorSet descriptor_set,
                                     std::uint32_t binding,
                                     VkBuffer buffer,
                                     VkDeviceSize size);

} // namespace lg::vk
