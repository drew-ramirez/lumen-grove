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
class EnvironmentLighting;
} // namespace lg::render

namespace lg::passes {

class MeshPass {
  private:
    struct MaterialDescriptorResource {
        render::MaterialHandle material{};
        vk::Buffer buffer{};
        VkDescriptorSet descriptor_set{VK_NULL_HANDLE};
    };

  public:
    class Descriptors {
      public:
        Descriptors() = default;

      private:
        friend class MeshPass;

        std::vector<MaterialDescriptorResource> materials_{};
        std::vector<VkDescriptorSet> globals_{};
        vk::DescriptorPool pool_{};
    };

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
    [[nodiscard]] Descriptors
    prepare_descriptors(std::span<const vk::FrameContext> frames,
                        std::span<const render::MaterialHandle> scene_materials,
                        VkSampler shadow_sampler,
                        VkImageView shadow_image_view,
                        VkImageLayout shadow_image_layout,
                        const render::EnvironmentLighting& environment) const;
    Descriptors replace_descriptors(std::span<vk::FrameContext> frames,
                                    Descriptors descriptors) noexcept;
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
    [[nodiscard]] VkDescriptorSetLayout
    material_descriptor_layout() const noexcept
    {
        return material_layout_.handle();
    }
    [[nodiscard]] VkDescriptorSet
    descriptor_set_for(render::MaterialHandle material) const;

  private:
    void create_layouts();
    void create_pipeline(VkFormat color_format, VkFormat depth_format);

    const vk::Device* device_{nullptr};
    const vk::Allocator* allocator_{nullptr};
    vk::PipelineCache* pipeline_cache_{nullptr};
    assets::AssetManager* assets_{nullptr};
    assets::MaterialViewerAssets asset_handles_{};
    vk::ShaderModule vertex_shader_{};
    vk::ShaderModule fragment_shader_{};
    vk::DescriptorSetLayout global_layout_{};
    vk::DescriptorSetLayout material_layout_{};
    vk::DescriptorSetLayout object_layout_{};
    vk::PipelineView pipeline_{};
    Descriptors descriptors_{};
};

} // namespace lg::passes
