#pragma once

#include "assets/AssetManager.hpp"
#include "render/Materials.hpp"
#include "render/Mesh.hpp"
#include "render/Texture.hpp"
#include "vk/Descriptor.hpp"
#include "vk/Pipeline.hpp"
#include "vk/PipelineCache.hpp"
#include "vk/ShaderModule.hpp"

#include <volk.h>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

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
    void initialize(const vk::Device& device,
                    const vk::Allocator& allocator,
                    vk::PipelineCache& pipeline_cache,
                    assets::AssetManager& assets,
                    const assets::MaterialViewerAssets& asset_handles,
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

    [[nodiscard]] const render::Mesh& cube_mesh() const noexcept;
    [[nodiscard]] const render::Mesh& sphere_mesh() const noexcept;
    [[nodiscard]] const render::Mesh& obj_mesh() const noexcept;
    [[nodiscard]] const render::Mesh& gltf_mesh() const noexcept;
    [[nodiscard]] std::uint32_t texture_mip_levels() const noexcept;
    [[nodiscard]] VkFormat normal_texture_format() const noexcept;
    [[nodiscard]] render::MaterialGpuData& material_data() noexcept;

  private:
    struct MaterialDescriptorResource {
        render::MaterialHandle material{};
        vk::Buffer buffer{};
        VkDescriptorSet descriptor_set{VK_NULL_HANDLE};
    };

    void create_layouts();
    void create_pipeline(VkFormat color_format, VkFormat depth_format);
    [[nodiscard]] VkDescriptorSet
    descriptor_set_for(render::MaterialHandle material) const;

    const vk::Device* device_{nullptr};
    const vk::Allocator* allocator_{nullptr};
    vk::PipelineCache* pipeline_cache_{nullptr};
    assets::AssetManager* assets_{nullptr};
    assets::MaterialViewerAssets asset_handles_{};
    vk::ShaderModule vertex_shader_{};
    vk::ShaderModule fragment_shader_{};
    // Material descriptor sets reference AssetManager-owned textures and
    // MeshPass-owned UBOs; rebuild this cache after adding scene materials.
    std::vector<MaterialDescriptorResource> material_descriptors_{};
    vk::DescriptorSetLayout global_layout_{};
    vk::DescriptorSetLayout material_layout_{};
    vk::DescriptorSetLayout object_layout_{};
    vk::PipelineView pipeline_{};
    vk::DescriptorPool descriptor_pool_{};
};

} // namespace lg::passes
