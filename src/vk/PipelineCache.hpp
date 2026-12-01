#pragma once

#include "render/Handle.hpp"
#include "render/RenderState.hpp"
#include "vk/Pipeline.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <unordered_map>

namespace lg::vk {

class Device;

[[nodiscard]] std::filesystem::path default_pipeline_cache_path();
[[nodiscard]] bool is_compatible_pipeline_cache(
    std::span<const std::uint8_t> bytes,
    const VkPhysicalDeviceProperties& properties) noexcept;

struct PipelineView {
    render::PipelineHandle handle{};
    const GraphicsPipeline* pipeline{nullptr};
};

class PipelineCache {
  public:
    PipelineCache() = default;
    explicit PipelineCache(const Device& device,
                           std::filesystem::path cache_path = {});
    ~PipelineCache();

    PipelineCache(const PipelineCache&) = delete;
    PipelineCache& operator=(const PipelineCache&) = delete;
    PipelineCache(PipelineCache&&) = delete;
    PipelineCache& operator=(PipelineCache&&) = delete;

    [[nodiscard]] VkPipelineCache handle() const noexcept
    {
        return cache_;
    }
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
        render::PipelineHandle handle{};
        std::unique_ptr<GraphicsPipeline> pipeline{};
    };

    [[nodiscard]] Entry& intern_entry(const render::RenderStateDesc& desc);
    void save() const;

    VkDevice device_{VK_NULL_HANDLE};
    VkPipelineCache cache_{VK_NULL_HANDLE};
    VkPhysicalDeviceProperties properties_{};
    std::filesystem::path cache_path_{};
    std::unordered_map<render::RenderStateDesc,
                       Entry,
                       render::RenderStateDescHash>
        entries_{};
};

} // namespace lg::vk
