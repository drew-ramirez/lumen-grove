#include "render/RenderFeatures.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Advanced raster settings default to stable forward rendering",
          "[render][features]")
{
    const lg::render::AdvancedRasterSettings settings{};

    REQUIRE_FALSE(settings.depth_prepass.enabled);
    REQUIRE(settings.lighting_path == lg::render::RasterLightingPath::forward);
    REQUIRE_FALSE(settings.ssao.enabled);
    REQUIRE_FALSE(settings.cascaded_shadow_maps.enabled);
    REQUIRE_FALSE(settings.screen_space_reflections.enabled);
    REQUIRE_FALSE(settings.volumetric_fog.enabled);
    REQUIRE_FALSE(settings.cpu_billboard_particles.enabled);
    REQUIRE_FALSE(settings.temporal_aa.enabled);
    REQUIRE_FALSE(settings.transparent_materials.enabled);
    REQUIRE_FALSE(settings.allow_experimental_features);
    REQUIRE(settings.debug_view == lg::render::AdvancedRasterDebugView::none);
}

TEST_CASE("Advanced raster settings clamp effect ranges and debug modes",
          "[render][features]")
{
    lg::render::AdvancedRasterSettings settings{};
    settings.allow_experimental_features = true;
    settings.lighting_path = lg::render::RasterLightingPath::clustered;
    settings.debug_view = static_cast<lg::render::AdvancedRasterDebugView>(99);
    settings.ssao.radius = -4.0F;
    settings.ssao.bias = -0.25F;
    settings.ssao.intensity = 12.0F;
    settings.volumetric_fog.density = -1.0F;
    settings.volumetric_fog.height_falloff = 42.0F;
    settings.volumetric_fog.step_count = 999;
    settings.cpu_billboard_particles.max_particles = 2'000'000U;
    settings.temporal_aa.feedback = 2.0F;
    settings.transparent_materials.alpha_cutoff = -0.5F;

    const auto clamped = lg::render::clamp_advanced_raster_settings(settings);

    REQUIRE(clamped.debug_view == lg::render::AdvancedRasterDebugView::none);
    REQUIRE(clamped.ssao.radius == lg::render::min_ssao_radius);
    REQUIRE(clamped.ssao.bias == lg::render::min_ssao_bias);
    REQUIRE(clamped.ssao.intensity == lg::render::max_ssao_intensity);
    REQUIRE(clamped.volumetric_fog.density ==
            lg::render::min_volumetric_fog_density);
    REQUIRE(clamped.volumetric_fog.height_falloff ==
            lg::render::max_volumetric_fog_height_falloff);
    REQUIRE(clamped.volumetric_fog.step_count ==
            lg::render::max_volumetric_fog_steps);
    REQUIRE(clamped.cpu_billboard_particles.max_particles ==
            lg::render::max_cpu_billboard_particles);
    REQUIRE(clamped.temporal_aa.feedback == lg::render::max_taa_feedback);
    REQUIRE(clamped.transparent_materials.alpha_cutoff ==
            lg::render::min_alpha_cutoff);
}

TEST_CASE("Experimental raster paths are disabled without explicit opt-in",
          "[render][features]")
{
    lg::render::AdvancedRasterSettings settings{};
    settings.lighting_path = lg::render::RasterLightingPath::forward_plus;
    settings.ssao.enabled = true;
    settings.cascaded_shadow_maps.enabled = true;
    settings.screen_space_reflections.enabled = true;
    settings.volumetric_fog.enabled = true;
    settings.cpu_billboard_particles.enabled = true;
    settings.temporal_aa.enabled = true;
    settings.transparent_materials.enabled = true;

    const auto clamped = lg::render::clamp_advanced_raster_settings(settings);

    REQUIRE(clamped.lighting_path == lg::render::RasterLightingPath::forward);
    REQUIRE_FALSE(clamped.ssao.enabled);
    REQUIRE_FALSE(clamped.cascaded_shadow_maps.enabled);
    REQUIRE_FALSE(clamped.screen_space_reflections.enabled);
    REQUIRE_FALSE(clamped.volumetric_fog.enabled);
    REQUIRE_FALSE(clamped.cpu_billboard_particles.enabled);
    REQUIRE_FALSE(clamped.temporal_aa.enabled);
    REQUIRE_FALSE(clamped.transparent_materials.enabled);
}

TEST_CASE("Experimental opt-in preserves requested advanced raster paths",
          "[render][features]")
{
    lg::render::AdvancedRasterSettings settings{};
    settings.allow_experimental_features = true;
    settings.lighting_path = lg::render::RasterLightingPath::deferred;
    settings.depth_prepass.enabled = true;
    settings.depth_prepass.reuse_depth = true;
    settings.ssao.enabled = true;
    settings.cascaded_shadow_maps.enabled = true;
    settings.screen_space_reflections.enabled = true;
    settings.volumetric_fog.enabled = true;
    settings.cpu_billboard_particles.enabled = true;
    settings.temporal_aa.enabled = true;
    settings.transparent_materials.enabled = true;

    const auto clamped = lg::render::clamp_advanced_raster_settings(settings);

    REQUIRE(clamped.lighting_path == lg::render::RasterLightingPath::deferred);
    REQUIRE(clamped.depth_prepass.enabled);
    REQUIRE(clamped.depth_prepass.reuse_depth);
    REQUIRE(clamped.ssao.enabled);
    REQUIRE(clamped.cascaded_shadow_maps.enabled);
    REQUIRE(clamped.screen_space_reflections.enabled);
    REQUIRE(clamped.volumetric_fog.enabled);
    REQUIRE(clamped.cpu_billboard_particles.enabled);
    REQUIRE(clamped.temporal_aa.enabled);
    REQUIRE(clamped.transparent_materials.enabled);
}
