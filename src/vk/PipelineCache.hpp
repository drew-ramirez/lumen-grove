#pragma once

#include "render/Handle.hpp"
#include "render/RenderState.hpp"
#include "vk/Pipeline.hpp"

#include <cstddef>
#include <memory>
#include <vector>

namespace lg::vk {

struct PipelineView {
    render::PipelineHandle handle{};
    const GraphicsPipeline* pipeline{nullptr};
};

class PipelineCache {
  public:
    [[nodiscard]] render::PipelineHandle
    intern(const render::RenderStateDesc& desc);
    [[nodiscard]] PipelineView
    get_or_create(VkDevice device,
                  const GraphicsPipelineCreateInfo& create_info);

    [[nodiscard]] std::size_t size() const noexcept
    {
        return entries_.size();
    }

  private:
    struct Entry {
        render::RenderStateDesc desc{};
        render::PipelineHandle handle{};
        std::unique_ptr<GraphicsPipeline> pipeline{};
    };

    [[nodiscard]] Entry* find(const render::RenderStateDesc& desc) noexcept;

    std::vector<Entry> entries_{};
};

} // namespace lg::vk
