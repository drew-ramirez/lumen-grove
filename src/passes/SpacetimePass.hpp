#pragma once

#include "compute/ComputeImage.hpp"
#include "compute/ComputePipeline.hpp"
#include "spacetime/GeodesicLut.hpp"
#include "spacetime/NBody.hpp"
#include "spacetime/Spacetime.hpp"
#include "spacetime/TovSolver.hpp"
#include "vk/Buffer.hpp"
#include "vk/Descriptor.hpp"
#include "vk/Image.hpp"

#include <volk.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::vk {
class Allocator;
class Device;
} // namespace lg::vk

namespace lg::passes {

inline constexpr std::size_t max_spacetime_bodies{8U};
inline constexpr std::size_t max_spacetime_trail_points{96U};
inline constexpr std::size_t max_tov_profile_samples{32U};

struct alignas(16) SpacetimeFrameGpuData {
    glm::mat4 inverse_view_projection{1.0F};
    glm::vec4 camera_position{0.0F, 0.0F, 0.0F, 1.0F};
    glm::vec4 black_hole_position_radius{0.0F, 0.0F, 0.0F, 1.0F};
    glm::vec4 disk_axis_x{1.0F, 0.0F, 0.0F, 0.0F};
    glm::vec4 disk_axis_y{0.0F, 0.0F, 1.0F, 0.0F};
    glm::vec4 disk_normal_scale_height{0.0F, 1.0F, 0.0F, 0.25F};
    glm::vec4 disk_parameters{3.0F, 10.5F, 1.0F, 1.0F};
    glm::vec4 turbulence_time_exposure_bloom{0.75F, 0.0F, 1.0F, 0.32F};
    glm::uvec4 quality_mode_debug{512U, 0U, 0U, 0U};
    glm::vec4 delta_mass_lensing{0.006F, 0.025F, 1.0F, 1.0F};
    glm::vec4 observer_flags{0.0F, 0.0F, 1.0F, 0.0F};
    glm::vec4 display_parameters{1.85F, 0.72F, 1.0F, 1.0F};
    glm::vec4 inner_color{0.72F, 0.88F, 1.0F, 0.0F};
    glm::vec4 middle_color{0.58F, 0.76F, 1.0F, 0.0F};
    glm::vec4 outer_color{0.95F, 0.52F, 0.22F, 0.0F};
    glm::vec4 sky_tint{0.32F, 0.42F, 0.62F, 0.0F};
    glm::vec4 lut_ranges{0.0F, 32.0F, 12.0F, 64.0F};
    glm::vec4 mode_parameters{1.0F, 0.24F, 0.08F, 0.1F};
    glm::vec4 black_hole_transport{80.0F, 0.006F, 0.02F, 1.0e-4F};
    glm::vec4 localized_lens{0.5F, 0.5F, 0.055F, 0.34F};
    glm::vec4 localized_view{0.0F, 4.8F, 0.42F, 0.0F};
    glm::vec4 localized_disk_normal{0.0F, 0.84F, 0.54F, 0.0F};
    std::array<glm::vec4, max_spacetime_bodies> nbody_bodies{};
    std::array<glm::vec4, max_spacetime_trail_points> nbody_trails{};
    glm::uvec4 nbody_counts{0U};
    glm::vec4 neutron_parameters0{1.4F, 12.0F, 1.0F, 0.61F};
    glm::vec4 neutron_parameters1{0.21F, 0.7F, 1.2F, 0.0F};
    std::array<glm::vec4, max_tov_profile_samples> tov_profile{};
    glm::uvec4 tov_counts{0U};
};

struct SpacetimePushConstants {
    std::uint32_t width{1U};
    std::uint32_t height{1U};
    std::uint32_t frame_slot{0U};
    std::uint32_t flags{0U};
};

static_assert(sizeof(SpacetimeFrameGpuData) % 16U == 0U);
static_assert(sizeof(SpacetimePushConstants) == 16U);

class SpacetimePass {
  public:
    SpacetimePass() = default;
    SpacetimePass(const vk::Device& device,
                  const vk::Allocator& allocator,
                  std::size_t frame_count,
                  VkPipelineCache pipeline_cache = VK_NULL_HANDLE);
    ~SpacetimePass();

    SpacetimePass(const SpacetimePass&) = delete;
    SpacetimePass& operator=(const SpacetimePass&) = delete;
    SpacetimePass(SpacetimePass&& other) noexcept;
    SpacetimePass& operator=(SpacetimePass&& other) noexcept;

    void set_output(VkImageView output_view);
    void set_scene_source(
        VkImageView scene_view,
        VkImageLayout scene_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    void record(VkCommandBuffer command_buffer,
                VkExtent2D extent,
                std::size_t frame_index,
                std::uint32_t frame_number,
                double elapsed_seconds,
                const glm::mat4& inverse_view_projection,
                glm::vec3 camera_position,
                const spacetime::SpacetimeSettings& settings,
                const spacetime::SpacetimeBlackHolePreset& preset,
                const spacetime::SpacetimeLensProjection& lens,
                const spacetime::NBodyState& nbody_state,
                const spacetime::TovProfile& tov_profile);

  private:
    void create_samplers();
    void destroy_samplers() noexcept;
    void load_static_assets(const vk::Device& device,
                            const vk::Allocator& allocator);
    void write_static_descriptors();

    VkDevice device_{VK_NULL_HANDLE};
    VkSampler scene_sampler_{VK_NULL_HANDLE};
    VkSampler lut_sampler_{VK_NULL_HANDLE};
    VkSampler sky_sampler_{VK_NULL_HANDLE};
    vk::Image geodesic_lut_image_{};
    vk::Image geodesic_diagnostics_image_{};
    vk::Image starfield_map_image_{};
    vk::Image disk_noise_atlas_image_{};
    spacetime::GeodesicLutMetadata lut_metadata_{};
    compute::ComputePipeline pipeline_{};
    vk::DescriptorPool descriptor_pool_{};
    std::vector<vk::Buffer> frame_buffers_{};
    std::vector<VkDescriptorSet> descriptor_sets_{};
};

} // namespace lg::passes
