#pragma once

#include "render/RenderTargets.hpp"
#include "vk/Descriptor.hpp"
#include "vk/Pipeline.hpp"
#include "vk/ShaderModule.hpp"

#include <volk.h>

namespace lg::vk {
class Device;
}

namespace lg::passes {

class ToneMapPass {
  public:
    ToneMapPass() = default;
    ToneMapPass(const vk::Device& device,
                VkFormat color_format,
                VkPipelineCache pipeline_cache = VK_NULL_HANDLE);
    ~ToneMapPass();

    ToneMapPass(const ToneMapPass&) = delete;
    ToneMapPass& operator=(const ToneMapPass&) = delete;
    ToneMapPass(ToneMapPass&& other) noexcept;
    ToneMapPass& operator=(ToneMapPass&& other) noexcept;

    void recreate(VkFormat color_format,
                  VkPipelineCache pipeline_cache = VK_NULL_HANDLE);
    void set_input_images(VkImageView scene_view,
                          VkImageLayout scene_layout,
                          VkImageView bloom_view,
                          VkImageLayout bloom_layout);
    void record(VkCommandBuffer command_buffer,
                VkImageView target_view,
                VkExtent2D extent,
                render::ToneMapSettings settings,
                float bloom_intensity) const;

  private:
    void create_layout();
    void create_pipeline(VkFormat color_format, VkPipelineCache pipeline_cache);
    void create_sampler();
    void destroy_sampler() noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    VkSampler sampler_{VK_NULL_HANDLE};
    vk::ShaderModule vertex_shader_{};
    vk::ShaderModule fragment_shader_{};
    vk::DescriptorSetLayout descriptor_layout_{};
    vk::DescriptorPool descriptor_pool_{};
    VkDescriptorSet descriptor_set_{VK_NULL_HANDLE};
    vk::GraphicsPipeline pipeline_{};
    bool encode_srgb_{true};
};

} // namespace lg::passes
