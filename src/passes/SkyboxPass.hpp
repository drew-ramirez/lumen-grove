#pragma once

#include "render/EnvironmentLighting.hpp"
#include "render/Texture.hpp"
#include "vk/Descriptor.hpp"
#include "vk/Pipeline.hpp"
#include "vk/ShaderModule.hpp"

#include <volk.h>

#include <span>

namespace lg::vk {
class Allocator;
class Device;
struct FrameContext;
} // namespace lg::vk

namespace lg::passes {

class SkyboxPass {
  public:
    SkyboxPass() = default;
    SkyboxPass(const vk::Device& device,
               const vk::Allocator& allocator,
               VkFormat color_format,
               VkFormat depth_format,
               VkPipelineCache native_cache = VK_NULL_HANDLE);

    SkyboxPass(const SkyboxPass&) = delete;
    SkyboxPass& operator=(const SkyboxPass&) = delete;
    SkyboxPass(SkyboxPass&&) = delete;
    SkyboxPass& operator=(SkyboxPass&&) = delete;

    void recreate(VkFormat color_format, VkFormat depth_format);
    void create_descriptors(std::span<vk::FrameContext> frames);
    void record(VkCommandBuffer command_buffer,
                VkExtent2D extent,
                const vk::FrameContext& frame,
                bool enabled) const;

    [[nodiscard]] const render::EnvironmentLighting& lighting() const noexcept
    {
        return lighting_;
    }

  private:
    SkyboxPass(const vk::Device& device,
               const vk::Allocator& allocator,
               VkFormat color_format,
               VkFormat depth_format,
               VkPipelineCache native_cache,
               const assets::CubemapImageData& source);
    void create_layouts();
    void create_pipeline(VkFormat color_format, VkFormat depth_format);

    const vk::Device* device_{nullptr};
    VkPipelineCache native_cache_{VK_NULL_HANDLE};
    vk::ShaderModule vertex_shader_{};
    vk::ShaderModule fragment_shader_{};
    render::CubemapTexture environment_{};
    render::EnvironmentLighting lighting_{};
    vk::DescriptorSetLayout camera_layout_{};
    vk::DescriptorSetLayout environment_layout_{};
    vk::DescriptorPool descriptor_pool_{};
    VkDescriptorSet environment_descriptor_set_{VK_NULL_HANDLE};
    vk::GraphicsPipeline pipeline_{};
};

} // namespace lg::passes
