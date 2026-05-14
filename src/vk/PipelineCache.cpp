#include "vk/PipelineCache.hpp"

#include <algorithm>

namespace lg::vk {

render::PipelineHandle
PipelineCache::intern(const render::RenderStateDesc& desc)
{
    if (auto* entry = find(desc); entry != nullptr) {
        return entry->handle;
    }

    const auto handle = render::PipelineHandle{
        static_cast<std::uint32_t>(entries_.size()),
        1U,
    };
    entries_.push_back(Entry{
        .desc = desc,
        .handle = handle,
        .pipeline = nullptr,
    });
    return handle;
}

PipelineView
PipelineCache::get_or_create(VkDevice device,
                             const GraphicsPipelineCreateInfo& create_info)
{
    const auto handle = intern(create_info.render_state);
    auto& entry = entries_.at(handle.index());
    if (entry.pipeline == nullptr) {
        entry.pipeline =
            std::make_unique<GraphicsPipeline>(device, create_info);
    }
    return PipelineView{
        .handle = handle,
        .pipeline = entry.pipeline.get(),
    };
}

PipelineCache::Entry*
PipelineCache::find(const render::RenderStateDesc& desc) noexcept
{
    const auto found =
        std::find_if(entries_.begin(),
                     entries_.end(),
                     [&desc](const auto& entry) { return entry.desc == desc; });
    return found == entries_.end() ? nullptr : &*found;
}

} // namespace lg::vk
