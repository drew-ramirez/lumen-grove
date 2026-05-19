#include "vk/Descriptor.hpp"

#include "vk/DebugUtils.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

namespace lg::vk {

DescriptorSetLayout::DescriptorSetLayout(
    VkDevice device,
    std::span<const VkDescriptorSetLayoutBinding> bindings,
    std::string_view debug_name)
    : device_{device}
{
    const VkDescriptorSetLayoutCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .bindingCount = static_cast<std::uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    };
    if (vkCreateDescriptorSetLayout(device_, &create_info, nullptr, &layout_) !=
        VK_SUCCESS) {
        throw std::runtime_error("Failed to create descriptor set layout.");
    }

    if (!debug_name.empty()) {
        set_object_name(device_,
                        VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT,
                        object_handle(layout_),
                        debug_name);
    }
}

DescriptorSetLayout::~DescriptorSetLayout()
{
    destroy();
}

DescriptorSetLayout::DescriptorSetLayout(DescriptorSetLayout&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      layout_{std::exchange(other.layout_, VK_NULL_HANDLE)}
{
}

DescriptorSetLayout&
DescriptorSetLayout::operator=(DescriptorSetLayout&& other) noexcept
{
    if (this != &other) {
        destroy();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        layout_ = std::exchange(other.layout_, VK_NULL_HANDLE);
    }
    return *this;
}

void DescriptorSetLayout::destroy() noexcept
{
    if (layout_ != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(device_, layout_, nullptr);
        layout_ = VK_NULL_HANDLE;
    }
}

DescriptorPool::DescriptorPool(VkDevice device,
                               std::span<const VkDescriptorPoolSize> pool_sizes,
                               std::uint32_t max_sets,
                               std::string_view debug_name)
    : device_{device}
{
    const VkDescriptorPoolCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .maxSets = max_sets,
        .poolSizeCount = static_cast<std::uint32_t>(pool_sizes.size()),
        .pPoolSizes = pool_sizes.data(),
    };
    if (vkCreateDescriptorPool(device_, &create_info, nullptr, &pool_) !=
        VK_SUCCESS) {
        throw std::runtime_error("Failed to create descriptor pool.");
    }

    if (!debug_name.empty()) {
        set_object_name(device_,
                        VK_OBJECT_TYPE_DESCRIPTOR_POOL,
                        object_handle(pool_),
                        debug_name);
    }
}

DescriptorPool::~DescriptorPool()
{
    destroy();
}

DescriptorPool::DescriptorPool(DescriptorPool&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      pool_{std::exchange(other.pool_, VK_NULL_HANDLE)}
{
}

DescriptorPool& DescriptorPool::operator=(DescriptorPool&& other) noexcept
{
    if (this != &other) {
        destroy();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        pool_ = std::exchange(other.pool_, VK_NULL_HANDLE);
    }
    return *this;
}

std::vector<VkDescriptorSet>
DescriptorPool::allocate(std::span<const VkDescriptorSetLayout> layouts) const
{
    std::vector<VkDescriptorSet> descriptor_sets(layouts.size(),
                                                 VK_NULL_HANDLE);
    const VkDescriptorSetAllocateInfo allocate_info{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .pNext = nullptr,
        .descriptorPool = pool_,
        .descriptorSetCount = static_cast<std::uint32_t>(layouts.size()),
        .pSetLayouts = layouts.data(),
    };
    if (vkAllocateDescriptorSets(
            device_, &allocate_info, descriptor_sets.data()) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate descriptor sets.");
    }
    return descriptor_sets;
}

void DescriptorPool::destroy() noexcept
{
    if (pool_ != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(device_, pool_, nullptr);
        pool_ = VK_NULL_HANDLE;
    }
}

void write_uniform_buffer_descriptor(VkDevice device,
                                     VkDescriptorSet descriptor_set,
                                     std::uint32_t binding,
                                     VkBuffer buffer,
                                     VkDeviceSize size)
{
    const VkDescriptorBufferInfo buffer_info{
        .buffer = buffer,
        .offset = 0,
        .range = size,
    };
    const VkWriteDescriptorSet write{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = nullptr,
        .dstSet = descriptor_set,
        .dstBinding = binding,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .pImageInfo = nullptr,
        .pBufferInfo = &buffer_info,
        .pTexelBufferView = nullptr,
    };
    vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
}

void write_combined_image_sampler_descriptor(VkDevice device,
                                             VkDescriptorSet descriptor_set,
                                             std::uint32_t binding,
                                             VkSampler sampler,
                                             VkImageView image_view,
                                             VkImageLayout image_layout)
{
    const VkDescriptorImageInfo image_info{
        .sampler = sampler,
        .imageView = image_view,
        .imageLayout = image_layout,
    };
    const VkWriteDescriptorSet write{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = nullptr,
        .dstSet = descriptor_set,
        .dstBinding = binding,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .pImageInfo = &image_info,
        .pBufferInfo = nullptr,
        .pTexelBufferView = nullptr,
    };
    vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
}

void write_storage_image_descriptor(VkDevice device,
                                    VkDescriptorSet descriptor_set,
                                    std::uint32_t binding,
                                    VkImageView image_view,
                                    VkImageLayout image_layout)
{
    const VkDescriptorImageInfo image_info{
        .sampler = VK_NULL_HANDLE,
        .imageView = image_view,
        .imageLayout = image_layout,
    };
    const VkWriteDescriptorSet write{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = nullptr,
        .dstSet = descriptor_set,
        .dstBinding = binding,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
        .pImageInfo = &image_info,
        .pBufferInfo = nullptr,
        .pTexelBufferView = nullptr,
    };
    vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
}

void write_storage_buffer_descriptor(VkDevice device,
                                     VkDescriptorSet descriptor_set,
                                     std::uint32_t binding,
                                     VkBuffer buffer,
                                     VkDeviceSize size)
{
    const VkDescriptorBufferInfo buffer_info{
        .buffer = buffer,
        .offset = 0,
        .range = size,
    };
    const VkWriteDescriptorSet write{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = nullptr,
        .dstSet = descriptor_set,
        .dstBinding = binding,
        .dstArrayElement = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .pImageInfo = nullptr,
        .pBufferInfo = &buffer_info,
        .pTexelBufferView = nullptr,
    };
    vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
}

} // namespace lg::vk
