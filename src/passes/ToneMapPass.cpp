#include "passes/ToneMapPass.hpp"

#include "render/DescriptorModel.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <utility>

namespace lg::passes {
namespace {

struct ToneMapPushConstants {
    float exposure{1.0F};
    float bloom_intensity{0.0F};
    int debug_mode{0};
    std::uint32_t encode_srgb{1U};
};

static_assert(sizeof(ToneMapPushConstants) == 16);

[[nodiscard]] bool attachment_encodes_srgb(VkFormat format) noexcept
{
    switch (format) {
    case VK_FORMAT_R8_SRGB:
    case VK_FORMAT_R8G8_SRGB:
    case VK_FORMAT_R8G8B8_SRGB:
    case VK_FORMAT_B8G8R8_SRGB:
    case VK_FORMAT_R8G8B8A8_SRGB:
    case VK_FORMAT_B8G8R8A8_SRGB:
    case VK_FORMAT_A8B8G8R8_SRGB_PACK32:
        return true;
    default:
        return false;
    }
}

std::filesystem::path shader_path(const char* relative_path)
{
    return std::filesystem::path{LG_SHADER_DIR} / relative_path;
}

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

} // namespace

ToneMapPass::ToneMapPass(const vk::Device& device,
                         VkFormat color_format,
                         VkPipelineCache pipeline_cache)
    : device_{device.logical_device()},
      vertex_shader_{device_, shader_path("post/fullscreen.vert.spv")},
      fragment_shader_{device_, shader_path("post/tonemap.frag.spv")}
{
    create_sampler();
    create_layout();

    const std::array pool_sizes{
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount = 2,
        },
    };
    descriptor_pool_ =
        vk::DescriptorPool{device_, pool_sizes, 1, "Tone Map Descriptor Pool"};
    const std::array layouts{descriptor_layout_.handle()};
    descriptor_set_ = descriptor_pool_.allocate(layouts).front();

    create_pipeline(color_format, pipeline_cache);
}

ToneMapPass::~ToneMapPass()
{
    destroy_sampler();
}

ToneMapPass::ToneMapPass(ToneMapPass&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      sampler_{std::exchange(other.sampler_, VK_NULL_HANDLE)},
      vertex_shader_{std::move(other.vertex_shader_)},
      fragment_shader_{std::move(other.fragment_shader_)},
      descriptor_layout_{std::move(other.descriptor_layout_)},
      descriptor_pool_{std::move(other.descriptor_pool_)},
      descriptor_set_{std::exchange(other.descriptor_set_, VK_NULL_HANDLE)},
      pipeline_{std::move(other.pipeline_)}, encode_srgb_{other.encode_srgb_}
{
}

ToneMapPass& ToneMapPass::operator=(ToneMapPass&& other) noexcept
{
    if (this != &other) {
        destroy_sampler();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        sampler_ = std::exchange(other.sampler_, VK_NULL_HANDLE);
        vertex_shader_ = std::move(other.vertex_shader_);
        fragment_shader_ = std::move(other.fragment_shader_);
        descriptor_layout_ = std::move(other.descriptor_layout_);
        descriptor_pool_ = std::move(other.descriptor_pool_);
        descriptor_set_ = std::exchange(other.descriptor_set_, VK_NULL_HANDLE);
        pipeline_ = std::move(other.pipeline_);
        encode_srgb_ = other.encode_srgb_;
    }
    return *this;
}

void ToneMapPass::recreate(VkFormat color_format,
                           VkPipelineCache pipeline_cache)
{
    create_pipeline(color_format, pipeline_cache);
}

void ToneMapPass::set_input_images(VkImageView scene_view,
                                   VkImageLayout scene_layout,
                                   VkImageView bloom_view,
                                   VkImageLayout bloom_layout)
{
    if (descriptor_set_ == VK_NULL_HANDLE) {
        throw std::runtime_error("Tone map descriptor set was not allocated.");
    }
    vk::write_combined_image_sampler_descriptor(
        device_,
        descriptor_set_,
        render::post_descriptor_bindings::scene_color,
        sampler_,
        scene_view,
        scene_layout);
    vk::write_combined_image_sampler_descriptor(
        device_,
        descriptor_set_,
        render::post_descriptor_bindings::bloom_color,
        sampler_,
        bloom_view,
        bloom_layout);
}

void ToneMapPass::record(VkCommandBuffer command_buffer,
                         VkImageView target_view,
                         VkExtent2D extent,
                         render::ToneMapSettings settings,
                         float bloom_intensity) const
{
    if (descriptor_set_ == VK_NULL_HANDLE) {
        throw std::runtime_error("Tone map descriptors were not created.");
    }

    const auto clamped = render::clamp_tone_map_settings(settings);
    const ToneMapPushConstants push_constants{
        .exposure = clamped.exposure,
        .bloom_intensity = std::max(bloom_intensity, 0.0F),
        .debug_mode = clamped.debug_mode,
        .encode_srgb = static_cast<std::uint32_t>(encode_srgb_),
    };

    const VkRenderingAttachmentInfo color_attachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .pNext = nullptr,
        .imageView = target_view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .resolveMode = VK_RESOLVE_MODE_NONE,
        .resolveImageView = VK_NULL_HANDLE,
        .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = VkClearValue{},
    };
    const VkRenderingInfo rendering_info{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .pNext = nullptr,
        .flags = 0,
        .renderArea = VkRect2D{.offset = VkOffset2D{}, .extent = extent},
        .layerCount = 1,
        .viewMask = 0,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color_attachment,
        .pDepthAttachment = nullptr,
        .pStencilAttachment = nullptr,
    };

    vkCmdBeginRendering(command_buffer, &rendering_info);

    const VkViewport viewport{
        .x = 0.0F,
        .y = 0.0F,
        .width = static_cast<float>(extent.width),
        .height = static_cast<float>(extent.height),
        .minDepth = 0.0F,
        .maxDepth = 1.0F,
    };
    const VkRect2D scissor{.offset = VkOffset2D{}, .extent = extent};
    vkCmdBindPipeline(
        command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_.handle());
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);
    vkCmdBindDescriptorSets(command_buffer,
                            VK_PIPELINE_BIND_POINT_GRAPHICS,
                            pipeline_.layout(),
                            0,
                            1,
                            &descriptor_set_,
                            0,
                            nullptr);
    vkCmdPushConstants(command_buffer,
                       pipeline_.layout(),
                       VK_SHADER_STAGE_FRAGMENT_BIT,
                       0,
                       sizeof(ToneMapPushConstants),
                       &push_constants);
    vkCmdDraw(command_buffer, 3, 1, 0, 0);
    vkCmdEndRendering(command_buffer);
}

void ToneMapPass::create_layout()
{
    const VkDescriptorSetLayoutBinding scene_binding{
        .binding = render::post_descriptor_bindings::scene_color,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkDescriptorSetLayoutBinding bloom_binding{
        .binding = render::post_descriptor_bindings::bloom_color,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const std::array bindings{scene_binding, bloom_binding};
    descriptor_layout_ = vk::DescriptorSetLayout{
        device_, bindings, "Tone Map Descriptor Set Layout"};
}

void ToneMapPass::create_pipeline(VkFormat color_format,
                                  VkPipelineCache pipeline_cache)
{
    const std::array descriptor_layouts{descriptor_layout_.handle()};
    const VkPushConstantRange push_constants{
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .offset = 0,
        .size = sizeof(ToneMapPushConstants),
    };
    const auto shader_spec = vk::make_tone_map_shader_spec();

    // Set 0 samples HDR scene color plus the bloom chain output. The push
    // constants are per-frame post-processing controls so descriptor sets only
    // need rewriting when render targets are recreated.
    pipeline_ = vk::GraphicsPipeline{
        device_,
        vk::GraphicsPipelineCreateInfo{
            .color_format = color_format,
            .depth_format = VK_FORMAT_UNDEFINED,
            .vertex_shader = &vertex_shader_,
            .fragment_shader = &fragment_shader_,
            .vertex_bindings = {},
            .vertex_attributes = {},
            .descriptor_set_layouts = descriptor_layouts,
            .push_constant_ranges = std::span{&push_constants, 1},
            .shader_interface = &shader_spec,
            .debug_name = "Tone Map",
            .depth_test_enabled = false,
        },
        pipeline_cache};
    encode_srgb_ = !attachment_encodes_srgb(color_format);
}

void ToneMapPass::create_sampler()
{
    const VkSamplerCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .mipLodBias = 0.0F,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0F,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .minLod = 0.0F,
        .maxLod = 1.0F,
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };

    check_vk(vkCreateSampler(device_, &create_info, nullptr, &sampler_),
             "Failed to create tone map sampler.");
    vk::set_object_name(device_,
                        VK_OBJECT_TYPE_SAMPLER,
                        vk::object_handle(sampler_),
                        "Tone Map Sampler");
}

void ToneMapPass::destroy_sampler() noexcept
{
    if (sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, sampler_, nullptr);
        sampler_ = VK_NULL_HANDLE;
    }
}

} // namespace lg::passes
