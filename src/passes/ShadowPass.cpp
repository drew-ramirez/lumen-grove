#include "passes/ShadowPass.hpp"

#include "render/DescriptorModel.hpp"
#include "render/Mesh.hpp"
#include "render/RenderState.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"
#include "vk/Image.hpp"

#include <glm/mat4x4.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

namespace lg::passes {
namespace {

struct ShadowPushConstants {
    glm::mat4 light_view_projection{1.0F};
    glm::mat4 model{1.0F};
};

std::filesystem::path shader_path(const char* relative_path)
{
    return std::filesystem::path{LG_SHADER_DIR} / relative_path;
}

[[nodiscard]] VkSampler create_shadow_sampler(VkDevice device)
{
    const VkSamplerCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .magFilter = VK_FILTER_NEAREST,
        .minFilter = VK_FILTER_NEAREST,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
        .mipLodBias = 0.0F,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0F,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .minLod = 0.0F,
        .maxLod = 1.0F,
        .borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };

    VkSampler sampler = VK_NULL_HANDLE;
    if (vkCreateSampler(device, &create_info, nullptr, &sampler) !=
        VK_SUCCESS) {
        throw std::runtime_error("Failed to create shadow sampler.");
    }
    vk::set_object_name(device,
                        VK_OBJECT_TYPE_SAMPLER,
                        vk::object_handle(sampler),
                        "Directional Shadow Sampler");
    return sampler;
}

} // namespace

void ShadowPass::record(VkCommandBuffer command_buffer,
                        std::span<const render::DrawPacket> draws,
                        const render::ShadowGpuData& shadow_data,
                        const MaterialResolver& material_resolver) const
{
    const VkRenderingAttachmentInfo depth_attachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .pNext = nullptr,
        .imageView = depth_image_.view(),
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .resolveMode = VK_RESOLVE_MODE_NONE,
        .resolveImageView = VK_NULL_HANDLE,
        .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue =
            VkClearValue{
                .depthStencil = {.depth = render::reversed_depth_clear_value,
                                 .stencil = 0}},
    };
    const VkRenderingInfo rendering_info{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .pNext = nullptr,
        .flags = 0,
        .renderArea = VkRect2D{.offset = VkOffset2D{}, .extent = extent_},
        .layerCount = 1,
        .viewMask = 0,
        .colorAttachmentCount = 0,
        .pColorAttachments = nullptr,
        .pDepthAttachment = &depth_attachment,
        .pStencilAttachment = nullptr,
    };

    vkCmdBeginRendering(command_buffer, &rendering_info);
    if (shadow_data.parameters.x < 0.5F) {
        vkCmdEndRendering(command_buffer);
        return;
    }
    const auto viewport = render::world_viewport(extent_);
    const VkRect2D scissor{.offset = VkOffset2D{}, .extent = extent_};
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);

    VkPipeline bound_pipeline = VK_NULL_HANDLE;
    VkDescriptorSet bound_material = VK_NULL_HANDLE;
    for (const auto& draw : draws) {
        if (draw.mesh == nullptr || draw.mesh->index_count() == 0) {
            continue;
        }

        const auto material = material_resolver
                                  ? material_resolver(draw.material_handle)
                                  : ShadowMaterial{};
        if (material.alpha_mode == render::MaterialAlphaMode::blend) {
            continue;
        }
        const bool masked =
            material.alpha_mode == render::MaterialAlphaMode::mask;
        const auto& pipeline = masked ? masked_pipeline_ : pipeline_;
        if (masked && (pipeline.handle() == VK_NULL_HANDLE ||
                       material.descriptor_set == VK_NULL_HANDLE)) {
            throw std::logic_error(
                "Masked shadow material was not initialized.");
        }
        if (pipeline.handle() != bound_pipeline) {
            vkCmdBindPipeline(command_buffer,
                              VK_PIPELINE_BIND_POINT_GRAPHICS,
                              pipeline.handle());
            bound_pipeline = pipeline.handle();
        }
        if (masked && material.descriptor_set != bound_material) {
            vkCmdBindDescriptorSets(command_buffer,
                                    VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    pipeline.layout(),
                                    render::descriptor_sets::material,
                                    1,
                                    &material.descriptor_set,
                                    0,
                                    nullptr);
            bound_material = material.descriptor_set;
        }

        const std::array<VkBuffer, 1> vertex_buffers{
            draw.mesh->vertex_buffer()};
        const std::array<VkDeviceSize, 1> offsets{0};
        vkCmdBindVertexBuffers(
            command_buffer, 0, 1, vertex_buffers.data(), offsets.data());
        vkCmdBindIndexBuffer(
            command_buffer, draw.mesh->index_buffer(), 0, VK_INDEX_TYPE_UINT32);

        const ShadowPushConstants push_constants{
            .light_view_projection = shadow_data.light_view_projection,
            .model = draw.model,
        };
        vkCmdPushConstants(command_buffer,
                           pipeline.layout(),
                           VK_SHADER_STAGE_VERTEX_BIT,
                           0,
                           sizeof(ShadowPushConstants),
                           &push_constants);
        vkCmdDrawIndexed(command_buffer, draw.mesh->index_count(), 1, 0, 0, 0);
    }
    vkCmdEndRendering(command_buffer);
}

ShadowPass::ShadowPass(const vk::Device& device,
                       const vk::Allocator& allocator,
                       VkFormat depth_format,
                       std::uint32_t resolution,
                       VkPipelineCache native_cache)
    : device_{device.logical_device()},
      extent_{VkExtent2D{
          .width = render::clamp_shadow_resolution(resolution),
          .height = render::clamp_shadow_resolution(resolution),
      }},
      depth_image_{
          allocator,
          vk::ImageCreateInfo{
              .extent = extent_,
              .format = depth_format,
              .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                       VK_IMAGE_USAGE_SAMPLED_BIT,
              .aspect = VK_IMAGE_ASPECT_DEPTH_BIT,
              .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
              .debug_name = "Directional Shadow Map",
          },
      },
      vertex_shader_{device_, shader_path("raster/shadow_depth.vert.spv")}
{
    const auto binding = render::vertex_binding_description();
    const VkVertexInputAttributeDescription position_attribute{
        .location = 0,
        .binding = 0,
        .format = VK_FORMAT_R32G32B32_SFLOAT,
        .offset = offsetof(render::Vertex, position),
    };
    const VkPushConstantRange push_constants{
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .offset = 0,
        .size = sizeof(ShadowPushConstants),
    };
    const auto shader_spec = vk::make_shadow_shader_spec();

    pipeline_ = vk::GraphicsPipeline{
        device_,
        vk::GraphicsPipelineCreateInfo{
            .color_format = VK_FORMAT_UNDEFINED,
            .depth_format = depth_format,
            .vertex_shader = &vertex_shader_,
            .vertex_bindings = std::span{&binding, 1},
            .vertex_attributes = std::span{&position_attribute, 1},
            .descriptor_set_layouts = {},
            .push_constant_ranges = std::span{&push_constants, 1},
            .shader_interface = &shader_spec,
            .debug_name = "Directional Shadow",
            .depth_test_enabled = true,
        },
        native_cache};
    sampler_ = create_shadow_sampler(device_);
}

void ShadowPass::initialize_masked(VkDescriptorSetLayout material_layout,
                                   VkPipelineCache native_cache)
{
    if (masked_pipeline_.handle() != VK_NULL_HANDLE) {
        return;
    }
    if (material_layout == VK_NULL_HANDLE) {
        throw std::invalid_argument(
            "Masked shadows require a material layout.");
    }

    const vk::ShaderModule vertex{device_,
                                  shader_path("raster/shadow_mask.vert.spv")};
    const vk::ShaderModule fragment{device_,
                                    shader_path("raster/shadow_mask.frag.spv")};
    empty_layout_ =
        vk::DescriptorSetLayout{device_, {}, "Shadow Empty Set Layout"};
    const std::array layouts{empty_layout_.handle(), material_layout};
    const auto binding = render::vertex_binding_description();
    const std::array attributes{
        VkVertexInputAttributeDescription{
            .location = 0,
            .binding = 0,
            .format = VK_FORMAT_R32G32B32_SFLOAT,
            .offset = offsetof(render::Vertex, position),
        },
        VkVertexInputAttributeDescription{
            .location = 3,
            .binding = 0,
            .format = VK_FORMAT_R32G32_SFLOAT,
            .offset = offsetof(render::Vertex, uv),
        },
    };
    const VkPushConstantRange push_constants{
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .offset = 0,
        .size = sizeof(ShadowPushConstants),
    };
    auto shader_spec = vk::make_shadow_shader_spec();
    shader_spec.name = "masked shadow depth";
    shader_spec.vertex_inputs.push_back({3, VK_FORMAT_R32G32_SFLOAT, "inUv"});
    shader_spec.descriptors = {
        {render::descriptor_sets::material,
         render::descriptor_bindings::material_data,
         VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
         VK_SHADER_STAGE_FRAGMENT_BIT,
         "materialData"},
        {render::descriptor_sets::material,
         render::descriptor_bindings::base_color_texture,
         VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
         VK_SHADER_STAGE_FRAGMENT_BIT,
         "baseColorTexture"},
    };
    masked_pipeline_ = vk::GraphicsPipeline{
        device_,
        vk::GraphicsPipelineCreateInfo{
            .depth_format = depth_image_.format(),
            .vertex_shader = &vertex,
            .fragment_shader = &fragment,
            .vertex_bindings = std::span{&binding, 1},
            .vertex_attributes = attributes,
            .descriptor_set_layouts = layouts,
            .push_constant_ranges = std::span{&push_constants, 1},
            .shader_interface = &shader_spec,
            .debug_name = "Directional Masked Shadow",
            .depth_test_enabled = true,
        },
        native_cache};
}

ShadowPass::~ShadowPass()
{
    destroy_sampler();
}

ShadowPass::ShadowPass(ShadowPass&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      extent_{std::exchange(other.extent_, VkExtent2D{})},
      depth_image_{std::move(other.depth_image_)},
      sampler_{std::exchange(other.sampler_, VK_NULL_HANDLE)},
      vertex_shader_{std::move(other.vertex_shader_)},
      pipeline_{std::move(other.pipeline_)},
      empty_layout_{std::move(other.empty_layout_)},
      masked_pipeline_{std::move(other.masked_pipeline_)}
{
}

ShadowPass& ShadowPass::operator=(ShadowPass&& other) noexcept
{
    if (this != &other) {
        destroy_sampler();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        extent_ = std::exchange(other.extent_, VkExtent2D{});
        depth_image_ = std::move(other.depth_image_);
        sampler_ = std::exchange(other.sampler_, VK_NULL_HANDLE);
        vertex_shader_ = std::move(other.vertex_shader_);
        pipeline_ = std::move(other.pipeline_);
        masked_pipeline_ = std::move(other.masked_pipeline_);
        empty_layout_ = std::move(other.empty_layout_);
    }
    return *this;
}

void ShadowPass::destroy_sampler() noexcept
{
    if (sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, sampler_, nullptr);
        sampler_ = VK_NULL_HANDLE;
    }
}

} // namespace lg::passes
