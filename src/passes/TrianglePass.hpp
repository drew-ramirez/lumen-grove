#pragma once

#include "vk/Pipeline.hpp"
#include "vk/PipelineCache.hpp"
#include "vk/ShaderModule.hpp"

#include <volk.h>

namespace lg::vk {
class Device;
}

namespace lg::passes {

class TrianglePass {
  public:
    TrianglePass() = default;
    TrianglePass(const vk::Device& device,
                 vk::PipelineCache& pipeline_cache,
                 VkFormat color_format,
                 VkFormat depth_format);

    TrianglePass(const TrianglePass&) = delete;
    TrianglePass& operator=(const TrianglePass&) = delete;
    TrianglePass(TrianglePass&&) = delete;
    TrianglePass& operator=(TrianglePass&&) = delete;

    void recreate(VkFormat color_format, VkFormat depth_format);
    void record(VkCommandBuffer command_buffer, VkExtent2D extent) const;

  private:
    const vk::Device* device_{nullptr};
    vk::PipelineCache* pipeline_cache_{nullptr};
    vk::ShaderModule vertex_shader_{};
    vk::ShaderModule fragment_shader_{};
    vk::PipelineView pipeline_{};
};

} // namespace lg::passes
