#pragma once

#include "compute/ComputePipeline.hpp"
#include "compute/ParticleSim.hpp"
#include "compute/SimulationControls.hpp"
#include "render/AdvancedRasterPipeline.hpp"
#include "vk/Buffer.hpp"
#include "vk/Descriptor.hpp"
#include "vk/PipelineCache.hpp"
#include "vk/ShaderModule.hpp"

#include <volk.h>

#include <optional>
#include <span>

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
                 VkFormat color_format);

    ParticlePass(const ParticlePass&) = delete;
    ParticlePass& operator=(const ParticlePass&) = delete;
    ParticlePass(ParticlePass&&) = delete;
    ParticlePass& operator=(ParticlePass&&) = delete;

    [[nodiscard]] render::ParticleStats
    update(std::span<render::Particle> particles,
           float delta_seconds) const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc pass_desc() const noexcept;
    void recreate(VkFormat color_format);
    void prepare(const compute::ParticleSimSettings& settings,
                 const compute::SimulationStep& step);
    void record_update(VkCommandBuffer command_buffer,
                       const compute::ParticleSimSettings& settings,
                       const compute::SimulationStep& step);
    void record_render(VkCommandBuffer command_buffer,
                       VkImageView target_view,
                       VkExtent2D extent,
                       const compute::ParticleSimSettings& settings) const;

    [[nodiscard]] VkBuffer particle_buffer() const noexcept
    {
        return particle_buffer_.handle();
    }
    [[nodiscard]] VkDeviceSize particle_buffer_size() const noexcept
    {
        return particle_buffer_.size();
    }
    [[nodiscard]] const compute::ParticleRenderStats& stats() const noexcept
    {
        return stats_;
    }

  private:
    void create_pipelines(VkFormat color_format);
    void create_descriptor_set();
    void create_particle_buffer(const compute::ParticleSimSettings& settings);
    void reset_particles(const compute::ParticleSimSettings& settings);
    void emit_host_to_compute_barrier(VkCommandBuffer command_buffer) const;

    VkDevice device_{VK_NULL_HANDLE};
    const vk::Allocator* allocator_{nullptr};
    vk::PipelineCache* pipeline_cache_{nullptr};
    compute::ComputePipeline update_pipeline_{};
    vk::PipelineView render_pipeline_{};
    vk::ShaderModule vertex_shader_{};
    vk::ShaderModule fragment_shader_{};
    vk::DescriptorPool descriptor_pool_{};
    VkDescriptorSet descriptor_set_{VK_NULL_HANDLE};
    vk::Buffer particle_buffer_{};
    std::optional<compute::ParticleSimSettings> current_settings_{};
    compute::ParticleRenderStats stats_{};
};

} // namespace lg::passes
