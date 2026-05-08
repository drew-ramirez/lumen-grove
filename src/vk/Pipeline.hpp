#pragma once

#include <volk.h>

namespace lg::vk {

class GraphicsPipeline {
  public:
    GraphicsPipeline() = default;
    GraphicsPipeline(VkDevice device,
                     VkFormat color_format,
                     VkShaderModule vertex_shader,
                     VkShaderModule fragment_shader);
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
