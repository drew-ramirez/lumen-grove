#pragma once

#include <algorithm>
#include <cstdint>

namespace lg::render {

enum class RasterLightingPath : int {
    forward = 0,
    deferred = 1,
    forward_plus = 2,
    clustered = 3,
};

enum class AdvancedRasterDebugView : int {
    none = 0,
    depth = 1,
    gbuffer_normal = 2,
    gbuffer_base_color = 3,
    gbuffer_material = 4,
    gbuffer_emissive = 5,
    ssao_raw = 6,
    ssao_blurred = 7,
    tile_light_counts = 8,
    cluster_occupancy = 9,
    cascades = 10,
    ssr_hit_mask = 11,
    fog = 12,
    particles = 13,
    velocity = 14,
};

inline constexpr int raster_lighting_path_count = 4;
inline constexpr int advanced_raster_debug_view_count = 15;

inline constexpr float min_ssao_radius = 0.05F;
inline constexpr float max_ssao_radius = 5.0F;
inline constexpr float min_ssao_bias = 0.0F;
inline constexpr float max_ssao_bias = 0.2F;
inline constexpr float min_ssao_intensity = 0.0F;
inline constexpr float max_ssao_intensity = 4.0F;

inline constexpr float min_volumetric_fog_density = 0.0F;
inline constexpr float max_volumetric_fog_density = 1.0F;
inline constexpr float min_volumetric_fog_height_falloff = 0.01F;
inline constexpr float max_volumetric_fog_height_falloff = 8.0F;
inline constexpr std::uint32_t min_volumetric_fog_steps = 4;
inline constexpr std::uint32_t max_volumetric_fog_steps = 128;

inline constexpr std::uint32_t min_cpu_billboard_particles = 0;
inline constexpr std::uint32_t max_cpu_billboard_particles = 262'144;

inline constexpr float min_taa_feedback = 0.0F;
inline constexpr float max_taa_feedback = 0.98F;

inline constexpr float min_alpha_cutoff = 0.0F;
inline constexpr float max_alpha_cutoff = 1.0F;

struct DepthPrepassSettings {
    bool enabled{false};
    bool reuse_depth{false};
    bool debug_depth{false};
};

struct SsaoSettings {
    bool enabled{false};
    float radius{0.5F};
    float bias{0.025F};
    float intensity{1.0F};
};

struct CascadedShadowMapSettings {
    bool enabled{false};
    std::uint32_t cascade_count{4};
    float split_lambda{0.6F};
};

struct ScreenSpaceReflectionSettings {
    bool enabled{false};
    std::uint32_t max_steps{64};
    float thickness{0.1F};
};

struct VolumetricFogSettings {
    bool enabled{false};
    float density{0.02F};
    float height_falloff{0.15F};
    std::uint32_t step_count{32};
};

struct CpuBillboardParticleSettings {
    bool enabled{false};
    std::uint32_t max_particles{4096};
};

struct TemporalAaSettings {
    bool enabled{false};
    float feedback{0.9F};
};

struct TransparentMaterialSettings {
    bool enabled{false};
    float alpha_cutoff{0.5F};
    bool sorted_blending{true};
};

struct AdvancedRasterSettings {
    DepthPrepassSettings depth_prepass{};
    RasterLightingPath lighting_path{RasterLightingPath::forward};
    SsaoSettings ssao{};
    CascadedShadowMapSettings cascaded_shadow_maps{};
    ScreenSpaceReflectionSettings screen_space_reflections{};
    VolumetricFogSettings volumetric_fog{};
    CpuBillboardParticleSettings cpu_billboard_particles{};
    TemporalAaSettings temporal_aa{};
    TransparentMaterialSettings transparent_materials{};
    bool allow_experimental_features{false};
    AdvancedRasterDebugView debug_view{AdvancedRasterDebugView::none};
};

[[nodiscard]] constexpr bool
is_valid_raster_lighting_path(RasterLightingPath path) noexcept
{
    switch (path) {
    case RasterLightingPath::forward:
    case RasterLightingPath::deferred:
    case RasterLightingPath::forward_plus:
    case RasterLightingPath::clustered:
        return true;
    }
    return false;
}

[[nodiscard]] constexpr bool
is_experimental_raster_lighting_path(RasterLightingPath path) noexcept
{
    return path != RasterLightingPath::forward;
}

[[nodiscard]] constexpr bool
is_valid_advanced_raster_debug_view(AdvancedRasterDebugView view) noexcept
{
    switch (view) {
    case AdvancedRasterDebugView::none:
    case AdvancedRasterDebugView::depth:
    case AdvancedRasterDebugView::gbuffer_normal:
    case AdvancedRasterDebugView::gbuffer_base_color:
    case AdvancedRasterDebugView::gbuffer_material:
    case AdvancedRasterDebugView::gbuffer_emissive:
    case AdvancedRasterDebugView::ssao_raw:
    case AdvancedRasterDebugView::ssao_blurred:
    case AdvancedRasterDebugView::tile_light_counts:
    case AdvancedRasterDebugView::cluster_occupancy:
    case AdvancedRasterDebugView::cascades:
    case AdvancedRasterDebugView::ssr_hit_mask:
    case AdvancedRasterDebugView::fog:
    case AdvancedRasterDebugView::particles:
    case AdvancedRasterDebugView::velocity:
        return true;
    }
    return false;
}

[[nodiscard]] constexpr AdvancedRasterSettings
clamp_advanced_raster_settings(AdvancedRasterSettings settings) noexcept
{
    if (!is_valid_raster_lighting_path(settings.lighting_path)) {
        settings.lighting_path = RasterLightingPath::forward;
    }

    if (!is_valid_advanced_raster_debug_view(settings.debug_view)) {
        settings.debug_view = AdvancedRasterDebugView::none;
    }

    settings.ssao.radius =
        std::clamp(settings.ssao.radius, min_ssao_radius, max_ssao_radius);
    settings.ssao.bias =
        std::clamp(settings.ssao.bias, min_ssao_bias, max_ssao_bias);
    settings.ssao.intensity = std::clamp(
        settings.ssao.intensity, min_ssao_intensity, max_ssao_intensity);

    settings.cascaded_shadow_maps.cascade_count =
        std::clamp(settings.cascaded_shadow_maps.cascade_count, 1U, 4U);
    settings.cascaded_shadow_maps.split_lambda =
        std::clamp(settings.cascaded_shadow_maps.split_lambda, 0.0F, 1.0F);

    settings.screen_space_reflections.max_steps =
        std::clamp(settings.screen_space_reflections.max_steps, 1U, 256U);
    settings.screen_space_reflections.thickness =
        std::clamp(settings.screen_space_reflections.thickness, 0.001F, 1.0F);

    settings.volumetric_fog.density =
        std::clamp(settings.volumetric_fog.density,
                   min_volumetric_fog_density,
                   max_volumetric_fog_density);
    settings.volumetric_fog.height_falloff =
        std::clamp(settings.volumetric_fog.height_falloff,
                   min_volumetric_fog_height_falloff,
                   max_volumetric_fog_height_falloff);
    settings.volumetric_fog.step_count =
        std::clamp(settings.volumetric_fog.step_count,
                   min_volumetric_fog_steps,
                   max_volumetric_fog_steps);

    settings.cpu_billboard_particles.max_particles =
        std::clamp(settings.cpu_billboard_particles.max_particles,
                   min_cpu_billboard_particles,
                   max_cpu_billboard_particles);

    settings.temporal_aa.feedback = std::clamp(
        settings.temporal_aa.feedback, min_taa_feedback, max_taa_feedback);
    settings.transparent_materials.alpha_cutoff =
        std::clamp(settings.transparent_materials.alpha_cutoff,
                   min_alpha_cutoff,
                   max_alpha_cutoff);

    if (!settings.allow_experimental_features) {
        if (is_experimental_raster_lighting_path(settings.lighting_path)) {
            settings.lighting_path = RasterLightingPath::forward;
        }
        settings.ssao.enabled = false;
        settings.cascaded_shadow_maps.enabled = false;
        settings.screen_space_reflections.enabled = false;
        settings.volumetric_fog.enabled = false;
        settings.cpu_billboard_particles.enabled = false;
        settings.temporal_aa.enabled = false;
        settings.transparent_materials.enabled = false;
        if (settings.debug_view != AdvancedRasterDebugView::depth) {
            settings.debug_view = AdvancedRasterDebugView::none;
        }
    }

    return settings;
}

} // namespace lg::render
