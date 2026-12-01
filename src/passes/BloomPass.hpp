#pragma once

#include "render/RenderTargets.hpp"
#include "vk/Descriptor.hpp"
#include "vk/Image.hpp"
#include "vk/Pipeline.hpp"
#include "vk/ShaderModule.hpp"

#include <volk.h>

namespace lg::vk {
class Allocator;
class Device;
} // namespace lg::vk

namespace lg::passes {

class BloomPass {
  public:
    BloomPass() = default;
    BloomPass(const vk::Device& device,
              const vk::Allocator& allocator,
              VkExtent2D source_extent,
              VkFormat color_format,
              VkPipelineCache pipeline_cache = VK_NULL_HANDLE);
    ~BloomPass();

    BloomPass(const BloomPass&) = delete;
    BloomPass& operator=(const BloomPass&) = delete;
    BloomPass(BloomPass&& other) noexcept;
    BloomPass& operator=(BloomPass&& other) noexcept;

    void recreate(VkExtent2D source_extent,
                  VkFormat color_format,
                  VkPipelineCache pipeline_cache = VK_NULL_HANDLE);
    void set_scene_input(VkImageView scene_view, VkImageLayout scene_layout);
    void record(VkCommandBuffer command_buffer,
                render::BloomSettings settings) const;
    void record_extract(VkCommandBuffer command_buffer,
                        render::BloomSettings settings) const;
    void record_horizontal_blur(VkCommandBuffer command_buffer,
                                render::BloomSettings settings) const;
    void record_vertical_blur(VkCommandBuffer command_buffer,
                              render::BloomSettings settings) const;

    [[nodiscard]] VkImageView bloom_view() const noexcept
    {
        return extract_image_.view();
    }
    [[nodiscard]] VkSampler sampler() const noexcept
    {
        return sampler_;
    }
    [[nodiscard]] VkImageLayout descriptor_layout() const noexcept
    {
        return VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    [[nodiscard]] VkExtent2D extent() const noexcept
    {
        return extent_;
    }
    [[nodiscard]] VkImage extract_image() const noexcept
    {
        return extract_image_.handle();
    }
    [[nodiscard]] VkImage blur_image() const noexcept
    {
        return blur_image_.handle();
    }

  private:
    void create_sampler();
    void destroy_sampler() noexcept;
    void create_layout();
    void create_pipelines(VkFormat color_format,
                          VkPipelineCache pipeline_cache);
    void create_resources(VkExtent2D source_extent, VkFormat color_format);
    void update_internal_descriptors();
    void record_blur(VkCommandBuffer command_buffer,
                     VkImageView target_view,
                     VkDescriptorSet source_set,
                     VkExtent2D extent,
                     float step_x,
                     float step_y,
                     float radius,
                     bool use_extract_pipeline = false) const;

    VkDevice device_{VK_NULL_HANDLE};
    const vk::Allocator* allocator_{nullptr};
    VkSampler sampler_{VK_NULL_HANDLE};
    VkExtent2D extent_{};
    vk::Image extract_image_{};
    vk::Image blur_image_{};
    vk::ShaderModule vertex_shader_{};
    vk::ShaderModule extract_shader_{};
    vk::ShaderModule blur_shader_{};
    vk::DescriptorSetLayout descriptor_layout_{};
    vk::DescriptorPool descriptor_pool_{};
    VkDescriptorSet extract_descriptor_set_{VK_NULL_HANDLE};
    VkDescriptorSet blur_x_descriptor_set_{VK_NULL_HANDLE};
    VkDescriptorSet blur_y_descriptor_set_{VK_NULL_HANDLE};
    vk::GraphicsPipeline extract_pipeline_{};
    vk::GraphicsPipeline blur_pipeline_{};
};

} // namespace lg::passes
