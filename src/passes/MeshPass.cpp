#include "passes/MeshPass.hpp"

#include "core/Logger.hpp"
#include "render/Camera.hpp"
#include "render/DescriptorModel.hpp"
#include "render/DrawPacket.hpp"
#include "render/Lighting.hpp"
#include "render/ShadowConfig.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"
#include "vk/FrameContext.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <utility>
#include <vector>

namespace lg::passes {
namespace {

std::filesystem::path shader_path(const char* relative_path)
{
    return std::filesystem::path{LG_SHADER_DIR} / relative_path;
}

std::filesystem::path shader_source_path(const char* relative_path)
{
    return std::filesystem::path{LG_SOURCE_DIR} / "shaders" / relative_path;
}

[[nodiscard]] std::span<const std::byte>
material_bytes(const render::MaterialGpuData& material)
{
    return std::as_bytes(std::span{&material, 1});
}

} // namespace

void MeshPass::initialize(const vk::Device& device,
                          const vk::Allocator& allocator,
                          vk::PipelineCache& pipeline_cache,
                          assets::AssetManager& assets,
                          const assets::MaterialViewerAssets& asset_handles,
                          VkFormat color_format,
                          VkFormat depth_format)
{
    device_ = &device;
    allocator_ = &allocator;
    pipeline_cache_ = &pipeline_cache;
    assets_ = &assets;
    asset_handles_ = asset_handles;
    vertex_shader_ = vk::ShaderModule{device.logical_device(),
                                      shader_path("raster/textured.vert.spv")};
    fragment_shader_ = vk::ShaderModule{
        device.logical_device(), shader_path("raster/textured.frag.spv")};
    create_layouts();
    create_pipeline(color_format, depth_format);
    log().info("Mesh pass initialized with {} texture mip level(s)",
               texture_mip_levels());
}

void MeshPass::recreate(VkFormat color_format, VkFormat depth_format)
{
    create_pipeline(color_format, depth_format);
}

const render::Mesh& MeshPass::cube_mesh() const noexcept
{
    return *assets_->mesh(asset_handles_.meshes.cube);
}

const render::Mesh& MeshPass::sphere_mesh() const noexcept
{
    return *assets_->mesh(asset_handles_.meshes.sphere);
}

const render::Mesh& MeshPass::obj_mesh() const noexcept
{
    return *assets_->mesh(asset_handles_.meshes.obj_model);
}

const render::Mesh& MeshPass::gltf_mesh() const noexcept
{
    return *assets_->mesh(asset_handles_.meshes.gltf_model);
}

std::uint32_t MeshPass::texture_mip_levels() const noexcept
{
    const auto* texture = assets_->texture(asset_handles_.base_color_texture);
    return texture == nullptr ? 0U : texture->mip_levels();
}

VkFormat MeshPass::normal_texture_format() const noexcept
{
    const auto* texture = assets_->texture(asset_handles_.normal_texture);
    return texture == nullptr ? VK_FORMAT_UNDEFINED : texture->format();
}

render::MaterialGpuData& MeshPass::material_data() noexcept
{
    return *assets_->material(asset_handles_.material);
}

void MeshPass::upload_material_data()
{
    for (auto& descriptor : material_descriptors_) {
        const auto* material = assets_->material(descriptor.material);
        if (material != nullptr) {
            descriptor.buffer.write(material_bytes(*material));
        }
    }
}

void MeshPass::create_descriptors(std::span<vk::FrameContext> frames,
                                  VkSampler shadow_sampler,
                                  VkImageView shadow_image_view,
                                  VkImageLayout shadow_image_layout,
                                  VkSampler environment_sampler,
                                  VkImageView environment_image_view,
                                  VkImageLayout environment_image_layout)
{
    auto material_handles = assets_->live_material_handles();
    if (material_handles.empty() && asset_handles_.material.is_valid()) {
        material_handles.push_back(asset_handles_.material);
    }
    const auto material_count =
        static_cast<std::uint32_t>(material_handles.size());
    const std::array pool_sizes{
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount =
                static_cast<std::uint32_t>(frames.size() * 3U) + material_count,
        },
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount =
                static_cast<std::uint32_t>(frames.size()) + material_count * 8U,
        },
    };
    descriptor_pool_ = vk::DescriptorPool{
        device_->logical_device(),
        pool_sizes,
        static_cast<std::uint32_t>(frames.size()) + material_count,
        "Mesh Descriptor Pool"};

    std::vector<VkDescriptorSetLayout> material_layouts(
        material_handles.size(), material_layout_.handle());
    const auto material_sets = descriptor_pool_.allocate(material_layouts);
    material_descriptors_.clear();
    material_descriptors_.reserve(material_handles.size());

    const auto* brdf_lut_texture =
        assets_->texture(asset_handles_.brdf_lut_texture);
    if (brdf_lut_texture == nullptr || allocator_ == nullptr) {
        throw std::runtime_error(
            "Mesh shared material textures are not loaded.");
    }
    const auto texture_or = [this](render::TextureHandle handle,
                                   render::TextureHandle fallback) {
        const auto* texture = assets_->texture(handle);
        return texture == nullptr ? assets_->texture(fallback) : texture;
    };
    for (std::size_t index = 0; index < material_handles.size(); ++index) {
        const auto material_handle = material_handles[index];
        const auto* material = assets_->material_desc(material_handle);
        if (material == nullptr) {
            throw std::runtime_error("Mesh material handle is not loaded.");
        }

        auto& descriptor = material_descriptors_.emplace_back();
        descriptor.material = material_handle;
        descriptor.descriptor_set = material_sets[index];
        descriptor.buffer = vk::Buffer{
            *allocator_,
            vk::BufferCreateInfo{
                .size = sizeof(render::MaterialGpuData),
                .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                .memory_usage = VMA_MEMORY_USAGE_AUTO,
                .allocation_flags =
                    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                    VMA_ALLOCATION_CREATE_MAPPED_BIT,
                .debug_name = "Material Uniform Buffer",
            },
        };
        descriptor.buffer.write(material_bytes(material->gpu_data));

        const auto* base_color_texture = texture_or(
            material->textures.base_color, asset_handles_.base_color_texture);
        const auto* metallic_roughness_texture =
            texture_or(material->textures.metallic_roughness,
                       asset_handles_.metallic_roughness_texture);
        const auto* normal_texture = texture_or(material->textures.normal,
                                                asset_handles_.normal_texture);
        const auto* occlusion_texture = texture_or(
            material->textures.occlusion, asset_handles_.occlusion_texture);
        const auto* emissive_texture = texture_or(
            material->textures.emissive, asset_handles_.emissive_texture);
        if (base_color_texture == nullptr || normal_texture == nullptr ||
            metallic_roughness_texture == nullptr ||
            occlusion_texture == nullptr || emissive_texture == nullptr) {
            throw std::runtime_error("Mesh material textures are not loaded.");
        }

        vk::write_uniform_buffer_descriptor(
            device_->logical_device(),
            descriptor.descriptor_set,
            render::descriptor_bindings::material_data,
            descriptor.buffer.handle(),
            sizeof(render::MaterialGpuData));
        vk::write_combined_image_sampler_descriptor(
            device_->logical_device(),
            descriptor.descriptor_set,
            render::descriptor_bindings::base_color_texture,
            base_color_texture->sampler(),
            base_color_texture->image_view(),
            base_color_texture->descriptor_layout());
        vk::write_combined_image_sampler_descriptor(
            device_->logical_device(),
            descriptor.descriptor_set,
            render::descriptor_bindings::normal_texture,
            normal_texture->sampler(),
            normal_texture->image_view(),
            normal_texture->descriptor_layout());
        vk::write_combined_image_sampler_descriptor(
            device_->logical_device(),
            descriptor.descriptor_set,
            render::descriptor_bindings::irradiance_map,
            environment_sampler,
            environment_image_view,
            environment_image_layout);
        vk::write_combined_image_sampler_descriptor(
            device_->logical_device(),
            descriptor.descriptor_set,
            render::descriptor_bindings::prefiltered_environment,
            environment_sampler,
            environment_image_view,
            environment_image_layout);
        vk::write_combined_image_sampler_descriptor(
            device_->logical_device(),
            descriptor.descriptor_set,
            render::descriptor_bindings::brdf_lut,
            brdf_lut_texture->sampler(),
            brdf_lut_texture->image_view(),
            brdf_lut_texture->descriptor_layout());
        vk::write_combined_image_sampler_descriptor(
            device_->logical_device(),
            descriptor.descriptor_set,
            render::descriptor_bindings::metallic_roughness_texture,
            metallic_roughness_texture->sampler(),
            metallic_roughness_texture->image_view(),
            metallic_roughness_texture->descriptor_layout());
        vk::write_combined_image_sampler_descriptor(
            device_->logical_device(),
            descriptor.descriptor_set,
            render::descriptor_bindings::occlusion_texture,
            occlusion_texture->sampler(),
            occlusion_texture->image_view(),
            occlusion_texture->descriptor_layout());
        vk::write_combined_image_sampler_descriptor(
            device_->logical_device(),
            descriptor.descriptor_set,
            render::descriptor_bindings::emissive_texture,
            emissive_texture->sampler(),
            emissive_texture->image_view(),
            emissive_texture->descriptor_layout());
    }

    std::vector<VkDescriptorSetLayout> global_layouts(frames.size(),
                                                      global_layout_.handle());
    const auto global_sets = descriptor_pool_.allocate(global_layouts);
    for (std::size_t index = 0; index < frames.size(); ++index) {
        frames[index].global_descriptor_set = global_sets[index];
        vk::write_uniform_buffer_descriptor(
            device_->logical_device(),
            frames[index].global_descriptor_set,
            render::descriptor_bindings::camera,
            frames[index].camera_buffer.handle(),
            sizeof(CameraGpuData));
        vk::write_uniform_buffer_descriptor(
            device_->logical_device(),
            frames[index].global_descriptor_set,
            render::descriptor_bindings::lighting,
            frames[index].lighting_buffer.handle(),
            sizeof(render::LightingGpuData));
        vk::write_uniform_buffer_descriptor(
            device_->logical_device(),
            frames[index].global_descriptor_set,
            render::descriptor_bindings::shadow_data,
            frames[index].shadow_buffer.handle(),
            sizeof(render::ShadowGpuData));
        vk::write_combined_image_sampler_descriptor(
            device_->logical_device(),
            frames[index].global_descriptor_set,
            render::descriptor_bindings::shadow_map,
            shadow_sampler,
            shadow_image_view,
            shadow_image_layout);
    }
}

void MeshPass::record(VkCommandBuffer command_buffer,
                      VkExtent2D extent,
                      const vk::FrameContext& frame,
                      std::span<const render::DrawPacket> draws) const
{
    if (material_descriptors_.empty() ||
        frame.global_descriptor_set == VK_NULL_HANDLE) {
        throw std::runtime_error("Mesh descriptors were not created.");
    }

    const VkViewport viewport{
        .x = 0.0F,
        .y = 0.0F,
        .width = static_cast<float>(extent.width),
        .height = static_cast<float>(extent.height),
        .minDepth = 0.0F,
        .maxDepth = 1.0F,
    };
    const VkRect2D scissor{
        .offset = VkOffset2D{.x = 0, .y = 0},
        .extent = extent,
    };

    vkCmdBindPipeline(command_buffer,
                      VK_PIPELINE_BIND_POINT_GRAPHICS,
                      pipeline_.pipeline->handle());
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);

    vkCmdBindDescriptorSets(command_buffer,
                            VK_PIPELINE_BIND_POINT_GRAPHICS,
                            pipeline_.pipeline->layout(),
                            0,
                            1,
                            &frame.global_descriptor_set,
                            0,
                            nullptr);

    VkDescriptorSet bound_material_set = VK_NULL_HANDLE;
    for (const auto& draw : draws) {
        if (draw.mesh == nullptr || draw.mesh->index_count() == 0) {
            continue;
        }

        const auto material_set = descriptor_set_for(draw.material_handle);
        if (material_set != bound_material_set) {
            vkCmdBindDescriptorSets(command_buffer,
                                    VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    pipeline_.pipeline->layout(),
                                    render::descriptor_sets::material,
                                    1,
                                    &material_set,
                                    0,
                                    nullptr);
            bound_material_set = material_set;
        }

        const std::array<VkBuffer, 1> vertex_buffers{
            draw.mesh->vertex_buffer(),
        };
        const std::array<VkDeviceSize, 1> offsets{0};
        vkCmdBindVertexBuffers(
            command_buffer,
            0,
            static_cast<std::uint32_t>(vertex_buffers.size()),
            vertex_buffers.data(),
            offsets.data());
        vkCmdBindIndexBuffer(
            command_buffer, draw.mesh->index_buffer(), 0, VK_INDEX_TYPE_UINT32);

        vkCmdPushConstants(command_buffer,
                           pipeline_.pipeline->layout(),
                           VK_SHADER_STAGE_VERTEX_BIT,
                           0,
                           sizeof(glm::mat4),
                           &draw.model);
        vkCmdDrawIndexed(command_buffer, draw.mesh->index_count(), 1, 0, 0, 0);
    }
}

VkDescriptorSet
MeshPass::descriptor_set_for(render::MaterialHandle material) const
{
    const auto requested =
        material.is_valid() ? material : asset_handles_.material;
    for (const auto& descriptor : material_descriptors_) {
        if (descriptor.material == requested) {
            return descriptor.descriptor_set;
        }
    }
    if (!material_descriptors_.empty()) {
        return material_descriptors_.front().descriptor_set;
    }
    return VK_NULL_HANDLE;
}

void MeshPass::create_layouts()
{
    const VkDescriptorSetLayoutBinding camera_binding{
        .binding = render::descriptor_bindings::camera,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding lighting_binding{
        .binding = render::descriptor_bindings::lighting,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding shadow_data_binding{
        .binding = render::descriptor_bindings::shadow_data,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding shadow_map_binding{
        .binding = render::descriptor_bindings::shadow_map,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding material_binding{
        .binding = render::descriptor_bindings::material_data,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding texture_binding{
        .binding = render::descriptor_bindings::base_color_texture,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding normal_texture_binding{
        .binding = render::descriptor_bindings::normal_texture,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding irradiance_binding{
        .binding = render::descriptor_bindings::irradiance_map,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding prefiltered_environment_binding{
        .binding = render::descriptor_bindings::prefiltered_environment,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding brdf_lut_binding{
        .binding = render::descriptor_bindings::brdf_lut,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding metallic_roughness_binding{
        .binding = render::descriptor_bindings::metallic_roughness_texture,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding occlusion_binding{
        .binding = render::descriptor_bindings::occlusion_texture,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding emissive_binding{
        .binding = render::descriptor_bindings::emissive_texture,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const std::array global_bindings{
        camera_binding,
        lighting_binding,
        shadow_data_binding,
        shadow_map_binding,
    };
    global_layout_ =
        vk::DescriptorSetLayout{device_->logical_device(),
                                std::span{global_bindings},
                                "Global Frame Descriptor Set Layout"};
    const std::array material_bindings{
        material_binding,
        texture_binding,
        normal_texture_binding,
        irradiance_binding,
        prefiltered_environment_binding,
        brdf_lut_binding,
        metallic_roughness_binding,
        occlusion_binding,
        emissive_binding,
    };
    material_layout_ =
        vk::DescriptorSetLayout{device_->logical_device(),
                                std::span{material_bindings},
                                "Material Descriptor Set Layout"};
    object_layout_ =
        vk::DescriptorSetLayout{device_->logical_device(),
                                std::span<const VkDescriptorSetLayoutBinding>{},
                                "Reserved Object Descriptor Set Layout"};
}

void MeshPass::create_pipeline(VkFormat color_format, VkFormat depth_format)
{
    const auto binding = render::vertex_binding_description();
    const auto attributes = render::vertex_attribute_descriptions();
    const std::array descriptor_layouts{
        global_layout_.handle(),
        material_layout_.handle(),
        object_layout_.handle(),
    };
    const std::array shader_sources{
        shader_source_path("raster/textured.vert"),
        shader_source_path("raster/textured.frag"),
    };
    const auto shader_spec = vk::make_textured_mesh_shader_spec();
    const VkPushConstantRange model_push_constants{
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .offset = 0,
        .size = sizeof(glm::mat4),
    };
    auto render_state =
        render::make_render_state_desc(render::MaterialVariant::opaque,
                                       color_format,
                                       depth_format,
                                       "raster/textured.vert",
                                       "raster/textured.frag");
    render_state.descriptor_layouts = {
        vk::object_handle(global_layout_.handle()),
        vk::object_handle(material_layout_.handle()),
        vk::object_handle(object_layout_.handle()),
    };
    render_state.push_constant_ranges = {model_push_constants};

    // The pipeline layout mirrors the descriptor model: set 0 is per-frame
    // camera data, set 1 is material data, and set 2 is reserved for object or
    // storage data
    pipeline_ = pipeline_cache_->get_or_create(
        device_->logical_device(),
        vk::GraphicsPipelineCreateInfo{
            .color_format = color_format,
            .depth_format = depth_format,
            .render_state = std::move(render_state),
            .vertex_shader = vertex_shader_.handle(),
            .fragment_shader = fragment_shader_.handle(),
            .vertex_bindings = std::span{&binding, 1},
            .vertex_attributes = attributes,
            .descriptor_set_layouts = descriptor_layouts,
            .push_constant_ranges = std::span{&model_push_constants, 1},
            .shader_interface = &shader_spec,
            .shader_sources = shader_sources,
            .shader_include_root =
                std::filesystem::path{LG_SOURCE_DIR} / "shaders",
            .debug_name = "Mesh",
            .depth_test_enabled = true,
        });
}

} // namespace lg::passes
