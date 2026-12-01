#pragma once

#include "compute/ComputeImage.hpp"
#include "compute/ComputePipeline.hpp"
#include "vk/Descriptor.hpp"
#include "vk/Image.hpp"

#include <volk.h>

namespace lg::vk {
class Allocator;
class Device;
} // namespace lg::vk

namespace lg::passes {

class ComputeImagePass {
  public:
    ComputeImagePass() = default;
    ComputeImagePass(const vk::Device& device,
                     const vk::Allocator& allocator,
                     VkExtent2D extent,
                     VkPipelineCache pipeline_cache = VK_NULL_HANDLE);
    ~ComputeImagePass();

    ComputeImagePass(const ComputeImagePass&) = delete;
    ComputeImagePass& operator=(const ComputeImagePass&) = delete;
    ComputeImagePass(ComputeImagePass&& other) noexcept;
    ComputeImagePass& operator=(ComputeImagePass&& other) noexcept;

    void recreate(VkExtent2D extent);
    void record(VkCommandBuffer command_buffer,
                double elapsed_seconds,
                const compute::ComputeImageSettings& settings) const;

    [[nodiscard]] VkImage image() const noexcept
    {
        return output_image_.handle();
    }
    [[nodiscard]] VkImageView image_view() const noexcept
    {
        return output_image_.view();
    }
    [[nodiscard]] VkSampler sampler() const noexcept
    {
        return sampler_;
    }
    [[nodiscard]] VkImageLayout descriptor_layout() const noexcept
    {
        return VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    [[nodiscard]] const compute::ComputeImageStats& stats() const noexcept
    {
        return stats_;
    }

  private:
    void create_sampler();
    void destroy_sampler() noexcept;
    void create_resources(VkExtent2D extent);
    void create_pipeline(VkPipelineCache pipeline_cache);
    void create_descriptor_set();
    void update_descriptor_set();

    VkDevice device_{VK_NULL_HANDLE};
    VkPhysicalDevice physical_device_{VK_NULL_HANDLE};
    const vk::Allocator* allocator_{nullptr};
    VkFormat format_{VK_FORMAT_R16G16B16A16_SFLOAT};
    compute::ComputeImageStats stats_{};
    vk::Image output_image_{};
    VkSampler sampler_{VK_NULL_HANDLE};
    compute::ComputePipeline pipeline_{};
    vk::DescriptorPool descriptor_pool_{};
    VkDescriptorSet descriptor_set_{VK_NULL_HANDLE};
};

} // namespace lg::passes
