#include "passes/SkyboxPass.hpp"

#include "assets/AssetPaths.hpp"
#include "assets/ImageLoader.hpp"
#include "render/Camera.hpp"
#include "render/DescriptorModel.hpp"
#include "vk/Device.hpp"
#include "vk/FrameContext.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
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

std::array<std::filesystem::path, assets::cubemap_face_count>
debug_environment_faces()
{
    return {
        assets::asset_path("textures/environment/debug_px.ppm"),
        assets::asset_path("textures/environment/debug_nx.ppm"),
        assets::asset_path("textures/environment/debug_py.ppm"),
        assets::asset_path("textures/environment/debug_ny.ppm"),
        assets::asset_path("textures/environment/debug_pz.ppm"),
        assets::asset_path("textures/environment/debug_nz.ppm"),
    };
}

} // namespace

SkyboxPass::SkyboxPass(const vk::Device& device,
                       const vk::Allocator& allocator,
                       VkFormat color_format)
    : device_{&device}, vertex_shader_{device.logical_device(),
                                       shader_path("raster/skybox.vert.spv")},
      fragment_shader_{device.logical_device(),
                       shader_path("raster/skybox.frag.spv")},
      environment_{allocator,
                   device,
                   assets::load_rgba8_cubemap(debug_environment_faces()),
                   "Debug Environment Cubemap",
                   render::TextureColorSpace::linear}
{
    create_layouts();
    create_pipeline(color_format);
}

void SkyboxPass::recreate(VkFormat color_format)
{
    create_pipeline(color_format);
}

void SkyboxPass::create_descriptors(std::span<vk::FrameContext> frames)
{
    const std::array pool_sizes{
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = static_cast<std::uint32_t>(frames.size()),
        },
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount = 1,
        },
    };
    descriptor_pool_ =
        vk::DescriptorPool{device_->logical_device(),
                           pool_sizes,
                           static_cast<std::uint32_t>(frames.size() + 1U),
                           "Skybox Descriptor Pool"};

    const std::array environment_layouts{environment_layout_.handle()};
    environment_descriptor_set_ =
        descriptor_pool_.allocate(environment_layouts).front();
    vk::write_combined_image_sampler_descriptor(
        device_->logical_device(),
        environment_descriptor_set_,
        render::post_descriptor_bindings::source_color,
        environment_.sampler(),
        environment_.image_view(),
        environment_.descriptor_layout());

    std::vector<VkDescriptorSetLayout> camera_layouts(frames.size(),
                                                      camera_layout_.handle());
    const auto camera_sets = descriptor_pool_.allocate(camera_layouts);
    for (std::size_t index = 0; index < frames.size(); ++index) {
        frames[index].skybox_descriptor_set = camera_sets[index];
        vk::write_uniform_buffer_descriptor(
            device_->logical_device(),
            frames[index].skybox_descriptor_set,
            render::descriptor_bindings::camera,
            frames[index].camera_buffer.handle(),
            sizeof(CameraGpuData));
    }
}

void SkyboxPass::record(VkCommandBuffer command_buffer,
                        VkImageView target_view,
                        VkExtent2D extent,
                        const vk::FrameContext& frame,
                        bool enabled) const
{
    if (!enabled) {
        return;
    }
    if (frame.skybox_descriptor_set == VK_NULL_HANDLE ||
        environment_descriptor_set_ == VK_NULL_HANDLE) {
        throw std::runtime_error("Skybox descriptors were not created.");
    }

    const VkRenderingAttachmentInfo color_attachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .pNext = nullptr,
        .imageView = target_view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .resolveMode = VK_RESOLVE_MODE_NONE,
        .resolveImageView = VK_NULL_HANDLE,
        .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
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
    const std::array descriptor_sets{
        frame.skybox_descriptor_set,
        environment_descriptor_set_,
    };
    vkCmdBindDescriptorSets(command_buffer,
                            VK_PIPELINE_BIND_POINT_GRAPHICS,
                            pipeline_.layout(),
                            0,
                            static_cast<std::uint32_t>(descriptor_sets.size()),
                            descriptor_sets.data(),
                            0,
                            nullptr);
    vkCmdDraw(command_buffer, 3, 1, 0, 0);
    vkCmdEndRendering(command_buffer);
}

void SkyboxPass::create_layouts()
{
    const VkDescriptorSetLayoutBinding camera_binding{
        .binding = render::descriptor_bindings::camera,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    camera_layout_ =
        vk::DescriptorSetLayout{device_->logical_device(),
                                std::span{&camera_binding, 1},
                                "Skybox Camera Descriptor Set Layout"};

    const VkDescriptorSetLayoutBinding environment_binding{
        .binding = render::post_descriptor_bindings::source_color,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };
    environment_layout_ =
        vk::DescriptorSetLayout{device_->logical_device(),
                                std::span{&environment_binding, 1},
                                "Skybox Environment Descriptor Set Layout"};
}

void SkyboxPass::create_pipeline(VkFormat color_format)
{
    const std::array descriptor_layouts{
        camera_layout_.handle(),
        environment_layout_.handle(),
    };
    const std::array shader_sources{
        shader_source_path("raster/skybox.vert"),
        shader_source_path("raster/skybox.frag"),
    };
    const auto shader_spec = vk::make_skybox_shader_spec();
    pipeline_ = vk::GraphicsPipeline{
        device_->logical_device(),
        vk::GraphicsPipelineCreateInfo{
            .color_format = color_format,
            .depth_format = VK_FORMAT_UNDEFINED,
            .vertex_shader = vertex_shader_.handle(),
            .fragment_shader = fragment_shader_.handle(),
            .vertex_bindings = {},
            .vertex_attributes = {},
            .descriptor_set_layouts = descriptor_layouts,
            .push_constant_ranges = {},
            .shader_interface = &shader_spec,
            .shader_sources = shader_sources,
            .shader_include_root =
                std::filesystem::path{LG_SOURCE_DIR} / "shaders",
            .debug_name = "Skybox",
            .depth_test_enabled = false,
        }};
}

} // namespace lg::passes
