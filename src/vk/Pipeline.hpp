#pragma once

#include "render/RenderState.hpp"
#include "vk/ShaderInterface.hpp"

#include <volk.h>

#include <span>
#include <string_view>

namespace lg::vk {

class ShaderModule;

struct GraphicsPipelineCreateInfo {
    VkFormat color_format{VK_FORMAT_UNDEFINED};
    VkFormat depth_format{VK_FORMAT_UNDEFINED};
    render::RenderStateDesc render_state{};
    const ShaderModule* vertex_shader{nullptr};
    const ShaderModule* fragment_shader{nullptr};
    std::span<const VkVertexInputBindingDescription> vertex_bindings{};
    std::span<const VkVertexInputAttributeDescription> vertex_attributes{};
    std::span<const VkDescriptorSetLayout> descriptor_set_layouts{};
    std::span<const VkPushConstantRange> push_constant_ranges{};
    const ShaderInterfaceSpec* shader_interface{nullptr};
    std::string_view debug_name{"Graphics"};
    bool depth_test_enabled{false};
};

class GraphicsPipeline {
  public:
    GraphicsPipeline() = default;
    GraphicsPipeline(VkDevice device,
                     const GraphicsPipelineCreateInfo& create_info,
                     VkPipelineCache pipeline_cache = VK_NULL_HANDLE);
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
