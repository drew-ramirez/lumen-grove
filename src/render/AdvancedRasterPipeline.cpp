#include "render/AdvancedRasterPipeline.hpp"

#include "render/RenderTargets.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include <glm/geometric.hpp>

namespace lg::render {
namespace {

[[nodiscard]] constexpr std::uint32_t ceil_div(std::uint32_t value,
                                               std::uint32_t divisor) noexcept
{
    return (value + divisor - 1U) / divisor;
}

[[nodiscard]] float next_unit(std::uint32_t& state) noexcept
{
    state = state * 1'664'525U + 1'013'904'223U;
    return static_cast<float>((state >> 8U) & 0x00FF'FFFFU) /
           static_cast<float>(0x00FF'FFFFU);
}

[[nodiscard]] AdvancedRasterSettings experimental_settings() noexcept
{
    AdvancedRasterSettings settings{};
    settings.allow_experimental_features = true;
    return settings;
}

} // namespace

AdvancedRasterPassDesc
advanced_raster_pass_desc(AdvancedRasterPassKind kind) noexcept
{
    switch (kind) {
    case AdvancedRasterPassKind::depth_prepass:
        return {.kind = kind,
                .name = "Depth Prepass",
                .vertex_shader = "raster/depth_only.vert",
                .writes_depth = true};
    case AdvancedRasterPassKind::gbuffer_geometry:
        return {.kind = kind,
                .name = "Deferred G-buffer Geometry",
                .vertex_shader = "deferred/gbuffer.vert",
                .fragment_shader = "deferred/gbuffer.frag",
                .writes_color = true,
                .writes_depth = true};
    case AdvancedRasterPassKind::deferred_lighting:
        return {.kind = kind,
                .name = "Deferred Lighting",
                .vertex_shader = "post/fullscreen.vert",
                .fragment_shader = "deferred/lighting.frag",
                .writes_color = true,
                .reads_depth = true};
    case AdvancedRasterPassKind::ssao_raw:
        return {.kind = kind,
                .name = "SSAO Raw",
                .vertex_shader = "post/fullscreen.vert",
                .fragment_shader = "post/ssao.frag",
                .writes_color = true,
                .reads_depth = true};
    case AdvancedRasterPassKind::ssao_blur:
        return {.kind = kind,
                .name = "SSAO Bilateral Blur",
                .vertex_shader = "post/fullscreen.vert",
                .fragment_shader = "post/bilateral_blur.frag",
                .writes_color = true,
                .reads_depth = true};
    case AdvancedRasterPassKind::forward_plus_cull:
        return {.kind = kind,
                .name = "Forward+ Light Cull",
                .compute_shader = "compute/light_cull.comp",
                .reads_depth = true,
                .uses_compute = true};
    case AdvancedRasterPassKind::forward_plus_shade:
        return {.kind = kind,
                .name = "Forward+ Shade",
                .vertex_shader = "raster/forward_plus.vert",
                .fragment_shader = "raster/forward_plus.frag",
                .writes_color = true,
                .reads_depth = true};
    case AdvancedRasterPassKind::cluster_build:
        return {.kind = kind,
                .name = "Cluster Bounds Build",
                .compute_shader = "compute/cluster_build.comp",
                .uses_compute = true};
    case AdvancedRasterPassKind::cluster_light_cull:
        return {.kind = kind,
                .name = "Cluster Light Cull",
                .compute_shader = "compute/cluster_light_cull.comp",
                .reads_depth = true,
                .uses_compute = true};
    case AdvancedRasterPassKind::clustered_shade:
        return {.kind = kind,
                .name = "Clustered Shade",
                .vertex_shader = "raster/clustered_pbr.vert",
                .fragment_shader = "raster/clustered_pbr.frag",
                .writes_color = true,
                .reads_depth = true};
    case AdvancedRasterPassKind::cascaded_shadow_depth:
        return {.kind = kind,
                .name = "Cascaded Shadow Depth",
                .vertex_shader = "raster/csm_depth.vert",
                .writes_depth = true};
    case AdvancedRasterPassKind::ssr_ray_march:
        return {.kind = kind,
                .name = "SSR Ray March",
                .vertex_shader = "post/fullscreen.vert",
                .fragment_shader = "post/ssr.frag",
                .writes_color = true,
                .reads_depth = true};
    case AdvancedRasterPassKind::ssr_resolve:
        return {.kind = kind,
                .name = "SSR Resolve",
                .vertex_shader = "post/fullscreen.vert",
                .fragment_shader = "post/resolve_reflections.frag",
                .writes_color = true};
    case AdvancedRasterPassKind::fog_integrate:
        return {.kind = kind,
                .name = "Depth/Height Fog Integrate",
                .vertex_shader = "post/fullscreen.vert",
                .fragment_shader = "volumetric/fog_integrate.frag",
                .writes_color = true,
                .reads_depth = true};
    case AdvancedRasterPassKind::fog_composite:
        return {.kind = kind,
                .name = "Fog Composite",
                .vertex_shader = "post/fullscreen.vert",
                .fragment_shader = "volumetric/fog_composite.frag",
                .writes_color = true};
    case AdvancedRasterPassKind::particle_billboard:
        return {.kind = kind,
                .name = "CPU Billboard Particles",
                .vertex_shader = "raster/particle_billboard.vert",
                .fragment_shader = "raster/particle_billboard.frag",
                .writes_color = true,
                .reads_depth = true};
    case AdvancedRasterPassKind::velocity:
        return {.kind = kind,
                .name = "Velocity Buffer",
                .vertex_shader = "raster/textured.vert",
                .fragment_shader = "post/velocity.frag",
                .writes_color = true,
                .reads_depth = true};
    case AdvancedRasterPassKind::taa_resolve:
        return {.kind = kind,
                .name = "TAA Resolve",
                .vertex_shader = "post/fullscreen.vert",
                .fragment_shader = "post/taa.frag",
                .writes_color = true};
    case AdvancedRasterPassKind::transparent_blend:
        return {.kind = kind,
                .name = "Transparent Blend",
                .vertex_shader = "raster/transparent_pbr.vert",
                .fragment_shader = "raster/transparent_pbr.frag",
                .writes_color = true,
                .reads_depth = true};
    }
    return {};
}

DepthPrepassContract
make_depth_prepass_contract(const AdvancedRasterSettings& settings) noexcept
{
    const auto prepass =
        advanced_raster_pass_desc(AdvancedRasterPassKind::depth_prepass);
    if (!settings.depth_prepass.enabled) {
        return {.prepass = prepass};
    }
    return {.prepass = prepass,
            .opaque_depth_mode = settings.depth_prepass.reuse_depth
                                     ? DepthReuseMode::reuse_read_only
                                     : DepthReuseMode::write_depth,
            .opaque_compare = settings.depth_prepass.reuse_depth
                                  ? VK_COMPARE_OP_LESS_OR_EQUAL
                                  : VK_COMPARE_OP_LESS};
}

std::array<GBufferAttachmentDesc, 5>
make_gbuffer_attachments(GBufferDesc desc) noexcept
{
    constexpr VkImageUsageFlags color_usage =
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    return {
        GBufferAttachmentDesc{
            "gbuffer_normal", desc.normal_format, color_usage},
        GBufferAttachmentDesc{
            "gbuffer_base_color", desc.base_color_format, color_usage},
        GBufferAttachmentDesc{
            "gbuffer_material", desc.material_format, color_usage},
        GBufferAttachmentDesc{
            "gbuffer_emissive", desc.emissive_format, color_usage},
        GBufferAttachmentDesc{"gbuffer_depth",
                              desc.depth_format,
                              VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                                  VK_IMAGE_USAGE_SAMPLED_BIT},
    };
}

DeferredRendererContract
make_deferred_renderer_contract(GBufferDesc desc) noexcept
{
    return DeferredRendererContract{
        .attachments = make_gbuffer_attachments(desc),
        .geometry_pass =
            advanced_raster_pass_desc(AdvancedRasterPassKind::gbuffer_geometry),
        .lighting_pass = advanced_raster_pass_desc(
            AdvancedRasterPassKind::deferred_lighting),
    };
}

SsaoKernel make_deterministic_ssao_kernel(std::uint32_t sample_count,
                                          std::uint32_t noise_side,
                                          std::uint32_t seed)
{
    sample_count = std::clamp(sample_count, 1U, 128U);
    noise_side = std::clamp(noise_side, 1U, 16U);
    std::uint32_t state = seed == 0U ? 1U : seed;
    SsaoKernel kernel{};
    kernel.samples.reserve(sample_count);
    for (std::uint32_t index = 0; index < sample_count; ++index) {
        const float x = next_unit(state) * 2.0F - 1.0F;
        const float y = next_unit(state) * 2.0F - 1.0F;
        const float z = next_unit(state);
        const auto direction = glm::normalize(glm::vec3{x, y, z});
        const float t = static_cast<float>(index) /
                        static_cast<float>(std::max(sample_count - 1U, 1U));
        const float scale = 0.1F + 0.9F * t * t;
        kernel.samples.push_back(
            SsaoSample{.direction = direction * scale, .weight = scale});
    }
    kernel.noise.reserve(noise_side * noise_side);
    for (std::uint32_t index = 0; index < noise_side * noise_side; ++index) {
        const float x = next_unit(state) * 2.0F - 1.0F;
        const float y = next_unit(state) * 2.0F - 1.0F;
        kernel.noise.push_back(
            SsaoNoiseSample{.direction = glm::normalize(glm::vec2{x, y})});
    }
    return kernel;
}

TileGridDesc make_tile_grid_desc(ForwardPlusConfig config) noexcept
{
    config.extent.width = std::max(config.extent.width, 1U);
    config.extent.height = std::max(config.extent.height, 1U);
    config.tile_size = std::max(config.tile_size, 1U);
    config.max_lights_per_tile = std::max(config.max_lights_per_tile, 1U);
    const auto columns = ceil_div(config.extent.width, config.tile_size);
    const auto rows = ceil_div(config.extent.height, config.tile_size);
    return TileGridDesc{
        .columns = columns,
        .rows = rows,
        .tile_count = columns * rows,
        .max_light_indices = columns * rows * config.max_lights_per_tile,
    };
}

bool tile_light_header_overflowed(const TileLightHeader& header) noexcept
{
    return header.overflow != 0U;
}

ClusterGridDesc make_cluster_grid_desc(ClusterGridConfig config) noexcept
{
    const auto tiles = make_tile_grid_desc(ForwardPlusConfig{
        .extent = config.extent,
        .tile_size = config.tile_size,
        .max_lights_per_tile = config.max_lights_per_cluster,
    });
    const auto slices = std::max(config.z_slices, 1U);
    return ClusterGridDesc{
        .columns = tiles.columns,
        .rows = tiles.rows,
        .slices = slices,
        .cluster_count = tiles.tile_count * slices,
        .max_light_indices = tiles.tile_count * slices *
                             std::max(config.max_lights_per_cluster, 1U),
    };
}

float cluster_slice_depth(const ClusterGridConfig& config,
                          std::uint32_t slice_index) noexcept
{
    const float near_plane = std::max(config.near_plane, 0.001F);
    const float far_plane = std::max(config.far_plane, near_plane + 0.001F);
    const auto slices = std::max(config.z_slices, 1U);
    const float t = static_cast<float>(std::min(slice_index, slices)) /
                    static_cast<float>(slices);
    return near_plane * std::pow(far_plane / near_plane, t);
}

CascadeSplits make_cascade_splits(CascadeSplitConfig config) noexcept
{
    const float near_plane = std::max(config.near_plane, 0.001F);
    const float far_plane = std::max(config.far_plane, near_plane + 0.001F);
    const auto count = std::clamp(config.cascade_count, 1U, 4U);
    const float lambda = std::clamp(config.lambda, 0.0F, 1.0F);
    CascadeSplits splits{.count = count};
    for (std::uint32_t index = 0; index < count; ++index) {
        const float t =
            static_cast<float>(index + 1U) / static_cast<float>(count);
        const float logarithmic =
            near_plane * std::pow(far_plane / near_plane, t);
        const float linear = near_plane + (far_plane - near_plane) * t;
        splits.distances[index] =
            lambda * logarithmic + (1.0F - lambda) * linear;
    }
    return splits;
}

SsrTraceConfig clamp_ssr_trace_config(SsrTraceConfig config) noexcept
{
    config.max_steps = std::clamp(config.max_steps, 1U, 256U);
    config.thickness = std::clamp(config.thickness, 0.001F, 1.0F);
    config.max_distance = std::clamp(config.max_distance, 0.1F, 500.0F);
    return config;
}

FogConfig clamp_fog_config(FogConfig config) noexcept
{
    config.density = std::clamp(
        config.density, min_volumetric_fog_density, max_volumetric_fog_density);
    config.height_falloff = std::clamp(config.height_falloff,
                                       min_volumetric_fog_height_falloff,
                                       max_volumetric_fog_height_falloff);
    config.step_count = std::clamp(
        config.step_count, min_volumetric_fog_steps, max_volumetric_fog_steps);
    return config;
}

ParticleStats update_particles(std::span<Particle> particles,
                               float delta_seconds) noexcept
{
    ParticleStats stats{};
    const float dt = std::max(delta_seconds, 0.0F);
    for (auto& particle : particles) {
        particle.age_seconds += dt;
        if (particle.age_seconds >= particle.lifetime_seconds) {
            ++stats.expired_count;
            continue;
        }
        particle.position += particle.velocity * dt;
        ++stats.alive_count;
        if (particle.blend_mode == ParticleBlendMode::additive) {
            ++stats.additive_count;
        } else {
            ++stats.alpha_count;
        }
    }
    return stats;
}

VelocityHistoryDesc make_velocity_history_desc(VkExtent2D extent) noexcept
{
    return VelocityHistoryDesc{.extent = clamp_render_extent(extent)};
}

MaterialAlphaDesc make_material_alpha_desc(AlphaBucket bucket,
                                           float alpha_cutoff) noexcept
{
    alpha_cutoff = std::clamp(alpha_cutoff, min_alpha_cutoff, max_alpha_cutoff);
    switch (bucket) {
    case AlphaBucket::opaque:
        return {.bucket = bucket, .alpha_cutoff = alpha_cutoff};
    case AlphaBucket::alpha_mask:
        return {.bucket = bucket,
                .alpha_cutoff = alpha_cutoff,
                .writes_depth = true,
                .blended = false};
    case AlphaBucket::transparent:
        return {.bucket = bucket,
                .alpha_cutoff = alpha_cutoff,
                .writes_depth = false,
                .blended = true};
    }
    return {};
}

std::array<QualityPreset, 4> make_quality_presets() noexcept
{
    auto low = AdvancedRasterSettings{};
    low.allow_experimental_features = false;
    low.depth_prepass.enabled = false;
    low.ssao.enabled = false;

    auto medium = AdvancedRasterSettings{};
    medium.depth_prepass.enabled = true;
    medium.depth_prepass.reuse_depth = true;

    auto high = experimental_settings();
    high.depth_prepass.enabled = true;
    high.depth_prepass.reuse_depth = true;
    high.ssao.enabled = true;
    high.volumetric_fog.enabled = true;
    high.transparent_materials.enabled = true;

    auto experimental = high;
    experimental.lighting_path = RasterLightingPath::forward_plus;
    experimental.cascaded_shadow_maps.enabled = true;
    experimental.screen_space_reflections.enabled = true;
    experimental.temporal_aa.enabled = true;
    experimental.cpu_billboard_particles.enabled = true;

    return {QualityPreset{QualityPresetName::low,
                          clamp_advanced_raster_settings(low)},
            QualityPreset{QualityPresetName::medium,
                          clamp_advanced_raster_settings(medium)},
            QualityPreset{QualityPresetName::high,
                          clamp_advanced_raster_settings(high)},
            QualityPreset{QualityPresetName::experimental,
                          clamp_advanced_raster_settings(experimental)}};
}

} // namespace lg::render
