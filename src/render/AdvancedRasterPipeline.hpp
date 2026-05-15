#pragma once

#include "render/RenderFeatures.hpp"

#include <volk.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::render {

enum class AdvancedRasterPassKind {
    depth_prepass,
    gbuffer_geometry,
    deferred_lighting,
    ssao_raw,
    ssao_blur,
    forward_plus_cull,
    forward_plus_shade,
    cluster_build,
    cluster_light_cull,
    clustered_shade,
    cascaded_shadow_depth,
    ssr_ray_march,
    ssr_resolve,
    fog_integrate,
    fog_composite,
    particle_billboard,
    velocity,
    taa_resolve,
    transparent_blend,
};

struct AdvancedRasterPassDesc {
    AdvancedRasterPassKind kind{AdvancedRasterPassKind::depth_prepass};
    std::string_view name{};
    std::string_view vertex_shader{};
    std::string_view fragment_shader{};
    std::string_view compute_shader{};
    bool writes_color{false};
    bool writes_depth{false};
    bool reads_depth{false};
    bool uses_compute{false};
};

struct GBufferDesc {
    VkFormat normal_format{VK_FORMAT_R16G16B16A16_SFLOAT};
    VkFormat base_color_format{VK_FORMAT_R8G8B8A8_SRGB};
    VkFormat material_format{VK_FORMAT_R8G8B8A8_UNORM};
    VkFormat emissive_format{VK_FORMAT_R16G16B16A16_SFLOAT};
    VkFormat depth_format{VK_FORMAT_D32_SFLOAT};
};

struct GBufferAttachmentDesc {
    std::string_view name{};
    VkFormat format{VK_FORMAT_UNDEFINED};
    VkImageUsageFlags usage{0};
};

enum class DepthReuseMode {
    disabled,
    write_depth,
    reuse_read_only,
};

struct DepthPrepassContract {
    AdvancedRasterPassDesc prepass{};
    DepthReuseMode opaque_depth_mode{DepthReuseMode::disabled};
    VkCompareOp opaque_compare{VK_COMPARE_OP_LESS};
};

struct DeferredRendererContract {
    std::array<GBufferAttachmentDesc, 5> attachments{};
    AdvancedRasterPassDesc geometry_pass{};
    AdvancedRasterPassDesc lighting_pass{};
};

struct SsaoSample {
    glm::vec3 direction{};
    float weight{0.0F};
};

struct SsaoNoiseSample {
    glm::vec2 direction{};
};

struct SsaoKernel {
    std::vector<SsaoSample> samples{};
    std::vector<SsaoNoiseSample> noise{};
};

struct ForwardPlusConfig {
    VkExtent2D extent{1U, 1U};
    std::uint32_t tile_size{16U};
    std::uint32_t max_lights_per_tile{128U};
};

struct TileGridDesc {
    std::uint32_t columns{1U};
    std::uint32_t rows{1U};
    std::uint32_t tile_count{1U};
    std::uint32_t max_light_indices{128U};
};

struct TileLightHeader {
    std::uint32_t offset{0U};
    std::uint32_t count{0U};
    std::uint32_t overflow{0U};
    std::uint32_t pad{0U};
};

struct ClusterGridConfig {
    VkExtent2D extent{1U, 1U};
    std::uint32_t tile_size{16U};
    std::uint32_t z_slices{16U};
    float near_plane{0.1F};
    float far_plane{100.0F};
    std::uint32_t max_lights_per_cluster{128U};
};

struct ClusterGridDesc {
    std::uint32_t columns{1U};
    std::uint32_t rows{1U};
    std::uint32_t slices{1U};
    std::uint32_t cluster_count{1U};
    std::uint32_t max_light_indices{128U};
};

struct CascadeSplitConfig {
    float near_plane{0.1F};
    float far_plane{100.0F};
    std::uint32_t cascade_count{4U};
    float lambda{0.6F};
};

struct CascadeSplits {
    std::array<float, 4> distances{};
    std::uint32_t count{0U};
};

struct SsrTraceConfig {
    std::uint32_t max_steps{64U};
    float thickness{0.1F};
    float max_distance{50.0F};
};

struct FogConfig {
    float density{0.02F};
    float height_falloff{0.15F};
    std::uint32_t step_count{32U};
};

enum class ParticleBlendMode {
    alpha,
    additive,
};

struct Particle {
    glm::vec3 position{};
    glm::vec3 velocity{};
    glm::vec4 color{1.0F};
    float size{1.0F};
    float age_seconds{0.0F};
    float lifetime_seconds{1.0F};
    ParticleBlendMode blend_mode{ParticleBlendMode::alpha};
};

struct ParticleStats {
    std::uint32_t alive_count{0U};
    std::uint32_t expired_count{0U};
    std::uint32_t additive_count{0U};
    std::uint32_t alpha_count{0U};
};

struct VelocityHistoryDesc {
    VkExtent2D extent{1U, 1U};
    VkFormat velocity_format{VK_FORMAT_R16G16_SFLOAT};
    VkFormat history_format{VK_FORMAT_R16G16B16A16_SFLOAT};
};

enum class AlphaBucket {
    opaque,
    alpha_mask,
    transparent,
};

struct MaterialAlphaDesc {
    AlphaBucket bucket{AlphaBucket::opaque};
    float alpha_cutoff{0.5F};
    bool writes_depth{true};
    bool blended{false};
};

enum class QualityPresetName {
    low,
    medium,
    high,
    experimental,
};

struct QualityPreset {
    QualityPresetName name{QualityPresetName::medium};
    AdvancedRasterSettings settings{};
};

[[nodiscard]] AdvancedRasterPassDesc
advanced_raster_pass_desc(AdvancedRasterPassKind kind) noexcept;
[[nodiscard]] DepthPrepassContract
make_depth_prepass_contract(const AdvancedRasterSettings& settings) noexcept;
[[nodiscard]] std::array<GBufferAttachmentDesc, 5>
make_gbuffer_attachments(GBufferDesc desc) noexcept;
[[nodiscard]] DeferredRendererContract
make_deferred_renderer_contract(GBufferDesc desc) noexcept;
[[nodiscard]] SsaoKernel make_deterministic_ssao_kernel(
    std::uint32_t sample_count, std::uint32_t noise_side, std::uint32_t seed);
[[nodiscard]] TileGridDesc
make_tile_grid_desc(ForwardPlusConfig config) noexcept;
[[nodiscard]] bool
tile_light_header_overflowed(const TileLightHeader& header) noexcept;
[[nodiscard]] ClusterGridDesc
make_cluster_grid_desc(ClusterGridConfig config) noexcept;
[[nodiscard]] float cluster_slice_depth(const ClusterGridConfig& config,
                                        std::uint32_t slice_index) noexcept;
[[nodiscard]] CascadeSplits
make_cascade_splits(CascadeSplitConfig config) noexcept;
[[nodiscard]] SsrTraceConfig
clamp_ssr_trace_config(SsrTraceConfig config) noexcept;
[[nodiscard]] FogConfig clamp_fog_config(FogConfig config) noexcept;
[[nodiscard]] ParticleStats update_particles(std::span<Particle> particles,
                                             float delta_seconds) noexcept;
[[nodiscard]] VelocityHistoryDesc
make_velocity_history_desc(VkExtent2D extent) noexcept;
[[nodiscard]] MaterialAlphaDesc
make_material_alpha_desc(AlphaBucket bucket, float alpha_cutoff) noexcept;
[[nodiscard]] std::array<QualityPreset, 4> make_quality_presets() noexcept;

} // namespace lg::render
