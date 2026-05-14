#include "passes/TrianglePass.hpp"

#include "vk/Device.hpp"

#include <array>
#include <filesystem>
#include <utility>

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

} // namespace

TrianglePass::TrianglePass(const vk::Device& device,
                           vk::PipelineCache& pipeline_cache,
                           VkFormat color_format,
                           VkFormat depth_format)
    : device_{&device}, vertex_shader_{device.logical_device(),
                                       shader_path("raster/triangle.vert.spv")},
      fragment_shader_{device.logical_device(),
                       shader_path("raster/triangle.frag.spv")}
{
    pipeline_cache_ = &pipeline_cache;
    recreate(color_format, depth_format);
}

void TrianglePass::recreate(VkFormat color_format, VkFormat depth_format)
{
    const std::array shader_sources{
        shader_source_path("raster/triangle.vert"),
        shader_source_path("raster/triangle.frag"),
    };
    const auto shader_spec = vk::make_triangle_shader_spec();
    auto render_state =
        render::make_render_state_desc(render::MaterialVariant::opaque,
                                       color_format,
                                       depth_format,
                                       "raster/triangle.vert",
                                       "raster/triangle.frag");
    render_state.depth_test_enabled = false;
    render_state.depth_write_enabled = false;
    pipeline_ = pipeline_cache_->get_or_create(
        device_->logical_device(),
        vk::GraphicsPipelineCreateInfo{
            .color_format = color_format,
            .depth_format = depth_format,
            .render_state = std::move(render_state),
            .vertex_shader = vertex_shader_.handle(),
            .fragment_shader = fragment_shader_.handle(),
            .vertex_bindings = {},
            .vertex_attributes = {},
            .descriptor_set_layouts = {},
            .push_constant_ranges = {},
            .shader_interface = &shader_spec,
            .shader_sources = shader_sources,
            .shader_include_root =
                std::filesystem::path{LG_SOURCE_DIR} / "shaders",
            .debug_name = "Triangle",
            .depth_test_enabled = false,
        });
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

    vkCmdBindPipeline(command_buffer,
                      VK_PIPELINE_BIND_POINT_GRAPHICS,
                      pipeline_.pipeline->handle());
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);
    vkCmdDraw(command_buffer, 3, 1, 0, 0);
}

} // namespace lg::passes
