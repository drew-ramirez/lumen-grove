#pragma once

#include "compute/ComputeImage.hpp"
#include "compute/ComputePipeline.hpp"
#include "raytracing/PathTracer.hpp"
#include "vk/Descriptor.hpp"
#include "vk/Image.hpp"

#include <volk.h>

namespace lg::vk {
class Allocator;
class Device;
} // namespace lg::vk

namespace lg::passes {

class PathTracePass {
  public:
    PathTracePass() = default;
    PathTracePass(const vk::Device& device,
                  const vk::Allocator& allocator,
                  VkExtent2D extent,
                  VkPipelineCache pipeline_cache = VK_NULL_HANDLE);
    ~PathTracePass();

    PathTracePass(const PathTracePass&) = delete;
    PathTracePass& operator=(const PathTracePass&) = delete;
    PathTracePass(PathTracePass&& other) noexcept;
    PathTracePass& operator=(PathTracePass&& other) noexcept;

    void recreate(VkExtent2D extent);
    void record(VkCommandBuffer command_buffer,
                const rt::PathTraceSettings& settings) const;

    [[nodiscard]] VkImage raw_image() const noexcept
    {
        return raw_radiance_.handle();
    }
    [[nodiscard]] VkImage denoised_image() const noexcept
    {
        return denoised_radiance_.handle();
    }
    [[nodiscard]] VkImageView raw_view() const noexcept
    {
        return raw_radiance_.view();
    }
    [[nodiscard]] VkImageView denoised_view() const noexcept
    {
        return denoised_radiance_.view();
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
    void create_pipelines(VkPipelineCache pipeline_cache);
    void create_descriptor_sets();
    void update_descriptor_sets();

    VkDevice device_{VK_NULL_HANDLE};
    VkPhysicalDevice physical_device_{VK_NULL_HANDLE};
    const vk::Allocator* allocator_{nullptr};
    VkFormat format_{VK_FORMAT_R16G16B16A16_SFLOAT};
    compute::ComputeImageStats stats_{};
    vk::Image raw_radiance_{};
    vk::Image denoised_radiance_{};
    VkSampler sampler_{VK_NULL_HANDLE};
    compute::ComputePipeline path_trace_pipeline_{};
    compute::ComputePipeline denoise_pipeline_{};
    vk::DescriptorPool descriptor_pool_{};
    VkDescriptorSet path_trace_set_{VK_NULL_HANDLE};
    VkDescriptorSet denoise_set_{VK_NULL_HANDLE};
};

} // namespace lg::passes
