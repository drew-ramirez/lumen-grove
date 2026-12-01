#pragma once

#include "render/DrawPacket.hpp"
#include "render/Materials.hpp"
#include "render/ShadowConfig.hpp"
#include "vk/Descriptor.hpp"
#include "vk/Image.hpp"
#include "vk/Pipeline.hpp"
#include "vk/ShaderModule.hpp"

#include <volk.h>

#include <cstdint>
#include <functional>
#include <span>

namespace lg::vk {
class Allocator;
class Device;
} // namespace lg::vk

namespace lg::passes {

struct ShadowMaterial {
    render::MaterialAlphaMode alpha_mode{render::MaterialAlphaMode::opaque};
    VkDescriptorSet descriptor_set{VK_NULL_HANDLE};
};

class ShadowPass {
  public:
    using MaterialResolver =
        std::function<ShadowMaterial(render::MaterialHandle)>;

    ShadowPass() = default;
    ShadowPass(const vk::Device& device,
               const vk::Allocator& allocator,
               VkFormat depth_format,
               std::uint32_t resolution,
               VkPipelineCache native_cache = VK_NULL_HANDLE);
    ~ShadowPass();

    ShadowPass(const ShadowPass&) = delete;
    ShadowPass& operator=(const ShadowPass&) = delete;
    ShadowPass(ShadowPass&& other) noexcept;
    ShadowPass& operator=(ShadowPass&& other) noexcept;

    [[nodiscard]] VkImageView depth_view() const noexcept
    {
        return depth_image_.view();
    }
    [[nodiscard]] VkImage depth_image() const noexcept
    {
        return depth_image_.handle();
    }
    [[nodiscard]] VkSampler sampler() const noexcept
    {
        return sampler_;
    }
    [[nodiscard]] VkExtent2D extent() const noexcept
    {
        return extent_;
    }
    [[nodiscard]] std::uint32_t resolution() const noexcept
    {
        return extent_.width;
    }
    [[nodiscard]] VkImageLayout descriptor_layout() const noexcept
    {
        return VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    }
    void initialize_masked(VkDescriptorSetLayout material_layout,
                           VkPipelineCache native_cache = VK_NULL_HANDLE);
    void record(VkCommandBuffer command_buffer,
                std::span<const render::DrawPacket> draws,
                const render::ShadowGpuData& shadow_data,
                const MaterialResolver& material_resolver = {}) const;

  private:
    void destroy_sampler() noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    VkExtent2D extent_{};
    vk::Image depth_image_{};
    VkSampler sampler_{VK_NULL_HANDLE};
    vk::ShaderModule vertex_shader_{};
    vk::GraphicsPipeline pipeline_{};
    vk::DescriptorSetLayout empty_layout_{};
    vk::GraphicsPipeline masked_pipeline_{};
};

} // namespace lg::passes
