#pragma once

#include "render/Materials.hpp"
#include "render/Mesh.hpp"
#include "render/Texture.hpp"
#include "vk/Descriptor.hpp"
#include "vk/Pipeline.hpp"
#include "vk/ShaderModule.hpp"

#include <volk.h>

#include <array>
#include <cstdint>
#include <span>

namespace lg::vk {
class Allocator;
class Device;
struct FrameContext;
} // namespace lg::vk

namespace lg::render {
struct DrawPacket;
}

namespace lg::passes {

class MeshPass {
  public:
    MeshPass() = default;
    MeshPass(const vk::Device& device,
             const vk::Allocator& allocator,
             VkFormat color_format,
             VkFormat depth_format);

    MeshPass(const MeshPass&) = delete;
    MeshPass& operator=(const MeshPass&) = delete;
    MeshPass(MeshPass&&) = delete;
    MeshPass& operator=(MeshPass&&) = delete;

    void recreate(VkFormat color_format, VkFormat depth_format);
    void create_descriptors(std::span<vk::FrameContext> frames,
                            VkSampler shadow_sampler,
                            VkImageView shadow_image_view,
                            VkImageLayout shadow_image_layout,
                            VkSampler environment_sampler,
                            VkImageView environment_image_view,
                            VkImageLayout environment_image_layout);
    void upload_material_data();
    void record(VkCommandBuffer command_buffer,
                VkExtent2D extent,
                const vk::FrameContext& frame,
                std::span<const render::DrawPacket> draws) const;

    [[nodiscard]] const render::Mesh& cube_mesh() const noexcept
    {
        return cube_mesh_;
    }
    [[nodiscard]] const render::Mesh& sphere_mesh() const noexcept
    {
        return sphere_mesh_;
    }
    [[nodiscard]] const render::Mesh& obj_mesh() const noexcept
    {
        return obj_mesh_;
    }
    [[nodiscard]] const render::Mesh& gltf_mesh() const noexcept
    {
        return gltf_mesh_;
    }
    [[nodiscard]] std::uint32_t texture_mip_levels() const noexcept
    {
        return base_color_texture_.mip_levels();
    }
    [[nodiscard]] VkFormat normal_texture_format() const noexcept
    {
        return normal_texture_.format();
    }
    [[nodiscard]] render::MaterialGpuData& material_data() noexcept
    {
        return material_data_;
    }

  private:
    void create_layouts();
    void create_pipeline(VkFormat color_format, VkFormat depth_format);

    const vk::Device* device_{nullptr};
    vk::ShaderModule vertex_shader_{};
    vk::ShaderModule fragment_shader_{};
    render::Mesh cube_mesh_{};
    render::Mesh sphere_mesh_{};
    render::Mesh obj_mesh_{};
    render::Mesh gltf_mesh_{};
    render::Texture base_color_texture_{};
    render::Texture normal_texture_{};
    render::Texture brdf_lut_texture_{};
    render::MaterialGpuData material_data_{};
    vk::Buffer material_buffer_{};
    vk::DescriptorSetLayout global_layout_{};
    vk::DescriptorSetLayout material_layout_{};
    vk::DescriptorSetLayout object_layout_{};
    vk::GraphicsPipeline pipeline_{};
    vk::DescriptorPool descriptor_pool_{};
    VkDescriptorSet material_descriptor_set_{VK_NULL_HANDLE};
};

} // namespace lg::passes
