#pragma once

#include "render/RenderState.hpp"
#include "vk/ShaderInterface.hpp"

#include <volk.h>

#include <filesystem>
#include <span>
#include <string_view>

namespace lg::vk {

struct GraphicsPipelineCreateInfo {
    VkFormat color_format{VK_FORMAT_UNDEFINED};
    VkFormat depth_format{VK_FORMAT_UNDEFINED};
    render::RenderStateDesc render_state{};
    VkShaderModule vertex_shader{VK_NULL_HANDLE};
    VkShaderModule fragment_shader{VK_NULL_HANDLE};
    std::span<const VkVertexInputBindingDescription> vertex_bindings{};
    std::span<const VkVertexInputAttributeDescription> vertex_attributes{};
    std::span<const VkDescriptorSetLayout> descriptor_set_layouts{};
    std::span<const VkPushConstantRange> push_constant_ranges{};
    const ShaderInterfaceSpec* shader_interface{nullptr};
    std::span<const std::filesystem::path> shader_sources{};
    std::filesystem::path shader_include_root{};
    std::string_view debug_name{"Graphics"};
    bool depth_test_enabled{false};
};

class GraphicsPipeline {
  public:
    GraphicsPipeline() = default;
    GraphicsPipeline(VkDevice device,
                     VkFormat color_format,
                     VkShaderModule vertex_shader,
                     VkShaderModule fragment_shader);
    GraphicsPipeline(VkDevice device,
                     const GraphicsPipelineCreateInfo& create_info);
    ~GraphicsPipeline();

    GraphicsPipeline(const GraphicsPipeline&) = delete;
    GraphicsPipeline& operator=(const GraphicsPipeline&) = delete;
    GraphicsPipeline(GraphicsPipeline&& other) noexcept;
    GraphicsPipeline& operator=(GraphicsPipeline&& other) noexcept;

    [[nodiscard]] VkPipeline handle() const noexcept
    {
        return pipeline_;
    }
    [[nodiscard]] VkPipelineLayout layout() const noexcept
    {
        return layout_;
    }

  private:
    void destroy() noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    VkPipelineLayout layout_{VK_NULL_HANDLE};
    VkPipeline pipeline_{VK_NULL_HANDLE};
};

} // namespace lg::vk
