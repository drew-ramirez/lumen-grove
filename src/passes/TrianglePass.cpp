#include "passes/TrianglePass.hpp"

#include "vk/Device.hpp"

#include <filesystem>

namespace lg::passes {
namespace {

std::filesystem::path shader_path(const char* relative_path)
{
    return std::filesystem::path{LG_SHADER_DIR} / relative_path;
}

} // namespace

TrianglePass::TrianglePass(const vk::Device& device,
                           VkFormat color_format,
                           VkFormat depth_format)
    : device_{&device}, vertex_shader_{device.logical_device(),
                                       shader_path("raster/triangle.vert.spv")},
      fragment_shader_{device.logical_device(),
                       shader_path("raster/triangle.frag.spv")},
      pipeline_{device.logical_device(),
                vk::GraphicsPipelineCreateInfo{
                    .color_format = color_format,
                    .depth_format = depth_format,
                    .vertex_shader = vertex_shader_.handle(),
                    .fragment_shader = fragment_shader_.handle(),
                    .vertex_bindings = {},
                    .vertex_attributes = {},
                    .descriptor_set_layouts = {},
                    .push_constant_ranges = {},
                    .debug_name = "Triangle",
                    .depth_test_enabled = false,
                }}
{
}

void TrianglePass::recreate(VkFormat color_format, VkFormat depth_format)
{
    pipeline_ =
        vk::GraphicsPipeline{device_->logical_device(),
                             vk::GraphicsPipelineCreateInfo{
                                 .color_format = color_format,
                                 .depth_format = depth_format,
                                 .vertex_shader = vertex_shader_.handle(),
                                 .fragment_shader = fragment_shader_.handle(),
                                 .vertex_bindings = {},
                                 .vertex_attributes = {},
                                 .descriptor_set_layouts = {},
                                 .push_constant_ranges = {},
                                 .debug_name = "Triangle",
                                 .depth_test_enabled = false,
                             }};
}

void TrianglePass::record(VkCommandBuffer command_buffer,
                          VkExtent2D extent) const
{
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

    vkCmdBindPipeline(
        command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_.handle());
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);
    vkCmdDraw(command_buffer, 3, 1, 0, 0);
}

} // namespace lg::passes
