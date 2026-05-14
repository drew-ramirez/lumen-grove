#include "passes/ShadowPass.hpp"

#include "render/Mesh.hpp"
#include "vk/Commands.hpp"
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

std::filesystem::path shader_source_path(const char* relative_path)
{
    return std::filesystem::path{LG_SOURCE_DIR} / "shaders" / relative_path;
}

[[nodiscard]] VkSampler create_shadow_sampler(VkDevice device)
{
    const VkSamplerCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
        .mipLodBias = 0.0F,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0F,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_LESS,
        .minLod = 0.0F,
        .maxLod = 1.0F,
        .borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE,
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
                        const render::ShadowGpuData& shadow_data) const
{
    vk::transition_image_layout(command_buffer,
                                depth_image_.handle(),
                                VK_IMAGE_ASPECT_DEPTH_BIT,
                                VK_IMAGE_LAYOUT_UNDEFINED,
                                VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                                VK_PIPELINE_STAGE_2_NONE,
                                VK_ACCESS_2_NONE,
                                VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                                    VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                                VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);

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
            VkClearValue{.depthStencil = {.depth = 1.0F, .stencil = 0}},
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
    const VkViewport viewport{
        .x = 0.0F,
        .y = 0.0F,
        .width = static_cast<float>(extent_.width),
        .height = static_cast<float>(extent_.height),
        .minDepth = 0.0F,
        .maxDepth = 1.0F,
    };
    const VkRect2D scissor{.offset = VkOffset2D{}, .extent = extent_};
    vkCmdBindPipeline(
        command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_.handle());
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);

    for (const auto& draw : draws) {
        if (draw.mesh == nullptr || draw.mesh->index_count() == 0) {
            continue;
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
                           pipeline_.layout(),
                           VK_SHADER_STAGE_VERTEX_BIT,
                           0,
                           sizeof(ShadowPushConstants),
                           &push_constants);
        vkCmdDrawIndexed(command_buffer, draw.mesh->index_count(), 1, 0, 0, 0);
    }
    vkCmdEndRendering(command_buffer);

    vk::transition_image_layout(command_buffer,
                                depth_image_.handle(),
                                VK_IMAGE_ASPECT_DEPTH_BIT,
                                VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                                descriptor_layout(),
                                VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                                    VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                                VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                                VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                                VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

ShadowPass::ShadowPass(const vk::Device& device,
                       const vk::Allocator& allocator,
                       VkFormat depth_format,
                       std::uint32_t resolution)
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
      sampler_{create_shadow_sampler(device_)},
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
    const std::array shader_sources{
        shader_source_path("raster/shadow_depth.vert"),
    };
    const auto shader_spec = vk::make_shadow_shader_spec();

    pipeline_ = vk::GraphicsPipeline{
        device_,
        vk::GraphicsPipelineCreateInfo{
            .color_format = VK_FORMAT_UNDEFINED,
            .depth_format = depth_format,
            .vertex_shader = vertex_shader_.handle(),
            .fragment_shader = VK_NULL_HANDLE,
            .vertex_bindings = std::span{&binding, 1},
            .vertex_attributes = std::span{&position_attribute, 1},
            .descriptor_set_layouts = {},
            .push_constant_ranges = std::span{&push_constants, 1},
            .shader_interface = &shader_spec,
            .shader_sources = shader_sources,
            .shader_include_root =
                std::filesystem::path{LG_SOURCE_DIR} / "shaders",
            .debug_name = "Directional Shadow",
            .depth_test_enabled = true,
        }};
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
      pipeline_{std::move(other.pipeline_)}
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
