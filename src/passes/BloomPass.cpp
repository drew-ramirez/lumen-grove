#include "passes/BloomPass.hpp"

#include "render/DescriptorModel.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"

#include <array>
#include <filesystem>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace lg::passes {
namespace {

struct BloomPushConstants {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
    float w{0.0F};
};

std::filesystem::path shader_path(const char* relative_path)
{
    return std::filesystem::path{LG_SHADER_DIR} / relative_path;
}

std::filesystem::path shader_source_path(const char* relative_path)
{
    return std::filesystem::path{LG_SOURCE_DIR} / "shaders" / relative_path;
}

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

} // namespace

BloomPass::BloomPass(const vk::Device& device,
                     const vk::Allocator& allocator,
                     VkExtent2D source_extent,
                     VkFormat color_format)
    : device_{device.logical_device()}, allocator_{&allocator},
      vertex_shader_{device_, shader_path("post/fullscreen.vert.spv")},
      extract_shader_{device_, shader_path("post/bright_extract.frag.spv")},
      blur_shader_{device_, shader_path("post/blur.frag.spv")}
{
    create_sampler();
    create_layout();

    const std::array pool_sizes{
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount = 3,
        },
    };
    descriptor_pool_ =
        vk::DescriptorPool{device_, pool_sizes, 3, "Bloom Descriptor Pool"};
    const std::array layouts{
        descriptor_layout_.handle(),
        descriptor_layout_.handle(),
        descriptor_layout_.handle(),
    };
    const auto sets = descriptor_pool_.allocate(layouts);
    extract_descriptor_set_ = sets[0];
    blur_x_descriptor_set_ = sets[1];
    blur_y_descriptor_set_ = sets[2];

    create_resources(source_extent, color_format);
    create_pipelines(color_format);
}

BloomPass::~BloomPass()
{
    destroy_sampler();
}

BloomPass::BloomPass(BloomPass&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      allocator_{std::exchange(other.allocator_, nullptr)},
      sampler_{std::exchange(other.sampler_, VK_NULL_HANDLE)},
      extent_{std::exchange(other.extent_, VkExtent2D{})},
      extract_image_{std::move(other.extract_image_)},
      blur_image_{std::move(other.blur_image_)},
      vertex_shader_{std::move(other.vertex_shader_)},
      extract_shader_{std::move(other.extract_shader_)},
      blur_shader_{std::move(other.blur_shader_)},
      descriptor_layout_{std::move(other.descriptor_layout_)},
      descriptor_pool_{std::move(other.descriptor_pool_)},
      extract_descriptor_set_{
          std::exchange(other.extract_descriptor_set_, VK_NULL_HANDLE)},
      blur_x_descriptor_set_{
          std::exchange(other.blur_x_descriptor_set_, VK_NULL_HANDLE)},
      blur_y_descriptor_set_{
          std::exchange(other.blur_y_descriptor_set_, VK_NULL_HANDLE)},
      extract_pipeline_{std::move(other.extract_pipeline_)},
      blur_pipeline_{std::move(other.blur_pipeline_)}
{
}

BloomPass& BloomPass::operator=(BloomPass&& other) noexcept
{
    if (this != &other) {
        destroy_sampler();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        allocator_ = std::exchange(other.allocator_, nullptr);
        sampler_ = std::exchange(other.sampler_, VK_NULL_HANDLE);
        extent_ = std::exchange(other.extent_, VkExtent2D{});
        extract_image_ = std::move(other.extract_image_);
        blur_image_ = std::move(other.blur_image_);
        vertex_shader_ = std::move(other.vertex_shader_);
        extract_shader_ = std::move(other.extract_shader_);
        blur_shader_ = std::move(other.blur_shader_);
        descriptor_layout_ = std::move(other.descriptor_layout_);
        descriptor_pool_ = std::move(other.descriptor_pool_);
        extract_descriptor_set_ =
            std::exchange(other.extract_descriptor_set_, VK_NULL_HANDLE);
        blur_x_descriptor_set_ =
            std::exchange(other.blur_x_descriptor_set_, VK_NULL_HANDLE);
        blur_y_descriptor_set_ =
            std::exchange(other.blur_y_descriptor_set_, VK_NULL_HANDLE);
        extract_pipeline_ = std::move(other.extract_pipeline_);
        blur_pipeline_ = std::move(other.blur_pipeline_);
    }
    return *this;
}

void BloomPass::recreate(VkExtent2D source_extent, VkFormat color_format)
{
    create_resources(source_extent, color_format);
    create_pipelines(color_format);
}

void BloomPass::set_scene_input(VkImageView scene_view,
                                VkImageLayout scene_layout)
{
    vk::write_combined_image_sampler_descriptor(
        device_,
        extract_descriptor_set_,
        render::post_descriptor_bindings::source_color,
        sampler_,
        scene_view,
        scene_layout);
}

void BloomPass::record(VkCommandBuffer command_buffer,
                       render::BloomSettings settings) const
{
    const auto clamped = render::clamp_bloom_settings(settings);

    vk::transition_color_image(command_buffer,
                               extract_image_.handle(),
                               VK_IMAGE_LAYOUT_UNDEFINED,
                               VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                               VK_PIPELINE_STAGE_2_NONE,
                               VK_ACCESS_2_NONE,
                               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                               VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    record_extract(command_buffer, clamped);

    vk::transition_color_image(command_buffer,
                               extract_image_.handle(),
                               VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                               VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                               VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                               VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);

    vk::transition_color_image(command_buffer,
                               blur_image_.handle(),
                               VK_IMAGE_LAYOUT_UNDEFINED,
                               VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                               VK_PIPELINE_STAGE_2_NONE,
                               VK_ACCESS_2_NONE,
                               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                               VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    record_blur(command_buffer,
                blur_image_.view(),
                blur_x_descriptor_set_,
                extent_,
                1.0F / static_cast<float>(extent_.width),
                0.0F,
                clamped.radius);

    vk::transition_color_image(command_buffer,
                               blur_image_.handle(),
                               VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                               VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                               VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                               VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    vk::transition_color_image(command_buffer,
                               extract_image_.handle(),
                               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                               VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                               VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                               VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                               VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    record_blur(command_buffer,
                extract_image_.view(),
                blur_y_descriptor_set_,
                extent_,
                0.0F,
                1.0F / static_cast<float>(extent_.height),
                clamped.radius);

    vk::transition_color_image(command_buffer,
                               extract_image_.handle(),
                               VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                               VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                               VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                               VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                               VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

void BloomPass::create_sampler()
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
             "Failed to create bloom sampler.");
    vk::set_object_name(device_,
                        VK_OBJECT_TYPE_SAMPLER,
                        vk::object_handle(sampler_),
                        "Bloom Sampler");
}

void BloomPass::destroy_sampler() noexcept
{
    if (sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, sampler_, nullptr);
        sampler_ = VK_NULL_HANDLE;
    }
}

void BloomPass::create_layout()
{
    const VkDescriptorSetLayoutBinding source_binding{
        .binding = render::post_descriptor_bindings::source_color,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    const std::array bindings{source_binding};
    descriptor_layout_ = vk::DescriptorSetLayout{
        device_, bindings, "Bloom Source Descriptor Set Layout"};
}

void BloomPass::create_pipelines(VkFormat color_format)
{
    const std::array descriptor_layouts{descriptor_layout_.handle()};
    const VkPushConstantRange push_constants{
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .offset = 0,
        .size = sizeof(BloomPushConstants),
    };
    const std::array extract_sources{
        shader_source_path("post/fullscreen.vert"),
        shader_source_path("post/bright_extract.frag"),
    };
    const std::array blur_sources{
        shader_source_path("post/fullscreen.vert"),
        shader_source_path("post/blur.frag"),
    };
    const auto extract_spec = vk::make_bloom_extract_shader_spec();
    const auto blur_spec = vk::make_bloom_blur_shader_spec();
    const vk::GraphicsPipelineCreateInfo base_info{
        .color_format = color_format,
        .depth_format = VK_FORMAT_UNDEFINED,
        .vertex_shader = vertex_shader_.handle(),
        .fragment_shader = extract_shader_.handle(),
        .vertex_bindings = {},
        .vertex_attributes = {},
        .descriptor_set_layouts = descriptor_layouts,
        .push_constant_ranges = std::span{&push_constants, 1},
        .shader_interface = &extract_spec,
        .shader_sources = extract_sources,
        .shader_include_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders",
        .debug_name = "Bloom Extract",
        .depth_test_enabled = false,
    };
    extract_pipeline_ = vk::GraphicsPipeline{device_, base_info};

    auto blur_info = base_info;
    blur_info.fragment_shader = blur_shader_.handle();
    blur_info.shader_interface = &blur_spec;
    blur_info.shader_sources = blur_sources;
    blur_info.debug_name = "Bloom Blur";
    blur_pipeline_ = vk::GraphicsPipeline{device_, blur_info};
}

void BloomPass::create_resources(VkExtent2D source_extent,
                                 VkFormat color_format)
{
    if (allocator_ == nullptr) {
        throw std::runtime_error("Bloom pass has no allocator.");
    }

    extent_ = render::bloom_downsample_extent(source_extent);
    const auto create_image = [this, color_format](std::string_view name) {
        return vk::Image{
            *allocator_,
            vk::ImageCreateInfo{
                .extent = extent_,
                .format = color_format,
                .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                         VK_IMAGE_USAGE_SAMPLED_BIT,
                .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
                .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
                .debug_name = name,
            },
        };
    };

    extract_image_ = create_image("Bloom Extract");
    blur_image_ = create_image("Bloom Blur Ping");
    update_internal_descriptors();
}

void BloomPass::update_internal_descriptors()
{
    vk::write_combined_image_sampler_descriptor(
        device_,
        blur_x_descriptor_set_,
        render::post_descriptor_bindings::source_color,
        sampler_,
        extract_image_.view(),
        descriptor_layout());
    vk::write_combined_image_sampler_descriptor(
        device_,
        blur_y_descriptor_set_,
        render::post_descriptor_bindings::source_color,
        sampler_,
        blur_image_.view(),
        descriptor_layout());
}

void BloomPass::record_extract(VkCommandBuffer command_buffer,
                               render::BloomSettings settings) const
{
    const BloomPushConstants push_constants{
        .x = settings.threshold,
        .y = settings.enabled ? 1.0F : 0.0F,
        .z = 0.0F,
        .w = 0.0F,
    };
    record_blur(command_buffer,
                extract_image_.view(),
                extract_descriptor_set_,
                extent_,
                push_constants.x,
                push_constants.y,
                push_constants.z,
                true);
}

void BloomPass::record_blur(VkCommandBuffer command_buffer,
                            VkImageView target_view,
                            VkDescriptorSet source_set,
                            VkExtent2D extent,
                            float step_x,
                            float step_y,
                            float radius,
                            bool use_extract_pipeline) const
{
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
    const BloomPushConstants push_constants{
        .x = step_x,
        .y = step_y,
        .z = radius,
        .w = 0.0F,
    };
    const auto pipeline = use_extract_pipeline ? extract_pipeline_.handle()
                                               : blur_pipeline_.handle();
    const auto pipeline_layout = use_extract_pipeline
                                     ? extract_pipeline_.layout()
                                     : blur_pipeline_.layout();

    vkCmdBindPipeline(
        command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);
    vkCmdBindDescriptorSets(command_buffer,
                            VK_PIPELINE_BIND_POINT_GRAPHICS,
                            pipeline_layout,
                            0,
                            1,
                            &source_set,
                            0,
                            nullptr);
    vkCmdPushConstants(command_buffer,
                       pipeline_layout,
                       VK_SHADER_STAGE_FRAGMENT_BIT,
                       0,
                       sizeof(BloomPushConstants),
                       &push_constants);
    vkCmdDraw(command_buffer, 3, 1, 0, 0);
    vkCmdEndRendering(command_buffer);
}

} // namespace lg::passes
