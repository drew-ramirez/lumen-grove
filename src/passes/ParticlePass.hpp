#pragma once

#include "compute/ComputePipeline.hpp"
#include "compute/ParticleSim.hpp"
#include "compute/SimulationControls.hpp"
#include "vk/Buffer.hpp"
#include "vk/DeletionQueue.hpp"
#include "vk/Descriptor.hpp"
#include "vk/PipelineCache.hpp"
#include "vk/ShaderModule.hpp"

#include <volk.h>

#include <memory>

namespace lg::vk {
class Allocator;
class Device;
} // namespace lg::vk

namespace lg::passes {

class ParticlePass {
  public:
    ParticlePass() = default;
    ParticlePass(const vk::Device& device,
                 const vk::Allocator& allocator,
                 vk::PipelineCache& pipeline_cache,
                 VkFormat color_format,
                 VkFormat depth_format);

    ParticlePass(const ParticlePass&) = delete;
    ParticlePass& operator=(const ParticlePass&) = delete;
    ParticlePass(ParticlePass&&) = delete;
    ParticlePass& operator=(ParticlePass&&) = delete;

    void prepare(const compute::ParticleSimSettings& settings,
                 const compute::SimulationStep& step,
                 vk::DeferredDeletionQueue& deletions,
                 std::uint64_t last_submission);
    void record_update(VkCommandBuffer command_buffer,
                       const compute::ParticleSimSettings& settings,
                       const compute::SimulationStep& step);
    void record_render(VkCommandBuffer command_buffer,
                       VkExtent2D extent,
                       const compute::ParticleSimSettings& settings) const;

    [[nodiscard]] VkBuffer particle_buffer() const noexcept
    {
        return storage_ ? storage_->buffer.handle() : VK_NULL_HANDLE;
    }
    [[nodiscard]] VkDeviceSize particle_buffer_size() const noexcept
    {
        return storage_ ? storage_->buffer.size() : 0;
    }
    [[nodiscard]] const compute::ParticleRenderStats& stats() const noexcept
    {
        return stats_;
    }

  private:
    struct Storage {
        vk::Buffer buffer{};
        vk::DescriptorPool descriptors{};
        VkDescriptorSet set{VK_NULL_HANDLE};
    };

    void create_pipelines(VkFormat color_format, VkFormat depth_format);
    [[nodiscard]] std::shared_ptr<Storage>
    create_storage(const compute::ParticleSimSettings& settings) const;
    void emit_host_to_compute_barrier(VkCommandBuffer command_buffer) const;

    VkDevice device_{VK_NULL_HANDLE};
    const vk::Allocator* allocator_{nullptr};
    vk::PipelineCache* pipeline_cache_{nullptr};
    compute::ComputePipeline update_pipeline_{};
    vk::PipelineView render_pipeline_{};
    vk::ShaderModule vertex_shader_{};
    vk::ShaderModule fragment_shader_{};
    std::shared_ptr<Storage> storage_{};
    compute::ParticleSimSettings current_settings_{};
    compute::ParticleRenderStats stats_{};
};

} // namespace lg::passes
