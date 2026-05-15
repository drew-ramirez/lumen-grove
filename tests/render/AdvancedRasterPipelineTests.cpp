#include "passes/CascadedShadowPass.hpp"
#include "passes/ClusteredLightingPass.hpp"
#include "passes/DepthPrepass.hpp"
#include "passes/ForwardPlusPass.hpp"
#include "passes/GBufferPass.hpp"
#include "passes/ParticlePass.hpp"
#include "passes/SsaoPass.hpp"
#include "passes/SsrPass.hpp"
#include "passes/TransparentPass.hpp"
#include "passes/VelocityPass.hpp"
#include "passes/VolumetricFogPass.hpp"
#include "render/AdvancedRasterPipeline.hpp"
#include "render/Particle.hpp"
#include "render/Transparency.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>

TEST_CASE("Depth prepass contract preserves explicit depth reuse state",
          "[render][advanced-raster]")
{
    lg::render::AdvancedRasterSettings settings{};
    settings.depth_prepass.enabled = true;
    settings.depth_prepass.reuse_depth = true;

    const lg::passes::DepthPrepass pass{};
    const auto contract = pass.contract(settings);

    REQUIRE(contract.prepass.writes_depth);
    REQUIRE(contract.opaque_depth_mode ==
            lg::render::DepthReuseMode::reuse_read_only);
    REQUIRE(contract.opaque_compare == VK_COMPARE_OP_LESS_OR_EQUAL);
}

TEST_CASE("G-buffer contract uses readable attachment formats",
          "[render][advanced-raster]")
{
    const lg::passes::GBufferPass pass{};
    const auto contract = pass.contract(lg::render::GBufferDesc{
        .depth_format = VK_FORMAT_D32_SFLOAT,
    });

    REQUIRE(contract.attachments[0].name == "gbuffer_normal");
    REQUIRE(contract.attachments[0].format == VK_FORMAT_R16G16B16A16_SFLOAT);
    REQUIRE((contract.attachments[0].usage &
             VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) != 0U);
    REQUIRE(contract.attachments[4].format == VK_FORMAT_D32_SFLOAT);
    REQUIRE((contract.attachments[4].usage & VK_IMAGE_USAGE_SAMPLED_BIT) != 0U);
    REQUIRE(contract.geometry_pass.writes_color);
    REQUIRE(contract.lighting_pass.reads_depth);
}

TEST_CASE("SSAO kernel and noise are deterministic",
          "[render][advanced-raster]")
{
    const lg::passes::SsaoPass pass{};
    const auto first = pass.kernel(8, 4, 1337);
    const auto second = pass.kernel(8, 4, 1337);

    REQUIRE(first.samples.size() == 8);
    REQUIRE(first.noise.size() == 16);
    REQUIRE(first.samples[3].direction.x ==
            Catch::Approx(second.samples[3].direction.x));
    REQUIRE(first.noise[5].direction.y ==
            Catch::Approx(second.noise[5].direction.y));
    REQUIRE(pass.blur_pass_desc().fragment_shader ==
            "post/bilateral_blur.frag");
}

TEST_CASE("Forward plus tile grid sizes light-list storage",
          "[render][advanced-raster]")
{
    const lg::passes::ForwardPlusPass pass{};
    const auto grid = pass.tile_grid(lg::render::ForwardPlusConfig{
        .extent = VkExtent2D{1920U, 1080U},
        .tile_size = 16U,
        .max_lights_per_tile = 64U,
    });

    REQUIRE(grid.columns == 120);
    REQUIRE(grid.rows == 68);
    REQUIRE(grid.tile_count == 8160);
    REQUIRE(grid.max_light_indices == 8160U * 64U);
    REQUIRE(lg::render::tile_light_header_overflowed(
        lg::render::TileLightHeader{.overflow = 1U}));
    REQUIRE(pass.cull_pass_desc().uses_compute);
}

TEST_CASE("Clustered lighting computes stable logarithmic z slices",
          "[render][advanced-raster]")
{
    const lg::passes::ClusteredLightingPass pass{};
    const lg::render::ClusterGridConfig config{
        .extent = VkExtent2D{1280U, 720U},
        .tile_size = 16U,
        .z_slices = 24U,
        .near_plane = 0.1F,
        .far_plane = 100.0F,
    };
    const auto grid = pass.cluster_grid(config);

    REQUIRE(grid.columns == 80);
    REQUIRE(grid.rows == 45);
    REQUIRE(grid.slices == 24);
    REQUIRE(grid.cluster_count == 80U * 45U * 24U);
    REQUIRE(pass.slice_depth(config, 0) == Catch::Approx(0.1F));
    REQUIRE(pass.slice_depth(config, 12) > pass.slice_depth(config, 4));
}

TEST_CASE("Cascade splits are monotonic and end at the far plane",
          "[render][advanced-raster]")
{
    const lg::passes::CascadedShadowPass pass{};
    const auto splits = pass.splits(lg::render::CascadeSplitConfig{
        .near_plane = 0.1F,
        .far_plane = 100.0F,
        .cascade_count = 4U,
        .lambda = 0.5F,
    });

    REQUIRE(splits.count == 4);
    REQUIRE(splits.distances[0] > 0.1F);
    REQUIRE(splits.distances[1] > splits.distances[0]);
    REQUIRE(splits.distances[3] == Catch::Approx(100.0F));
    REQUIRE(pass.pass_desc().vertex_shader == "raster/csm_depth.vert");
}

TEST_CASE("SSR and fog configs clamp to bounded debug-friendly ranges",
          "[render][advanced-raster]")
{
    const lg::passes::SsrPass ssr{};
    const auto ssr_config = ssr.clamp_trace(lg::render::SsrTraceConfig{
        .max_steps = 999U,
        .thickness = 0.0F,
        .max_distance = 1000.0F,
    });

    REQUIRE(ssr_config.max_steps == 256);
    REQUIRE(ssr_config.thickness == Catch::Approx(0.001F));
    REQUIRE(ssr_config.max_distance == Catch::Approx(500.0F));
    REQUIRE(ssr.resolve_pass_desc().fragment_shader ==
            "post/resolve_reflections.frag");

    const lg::passes::VolumetricFogPass fog{};
    const auto fog_config = fog.clamp_config(lg::render::FogConfig{
        .density = -1.0F,
        .height_falloff = 20.0F,
        .step_count = 999U,
    });
    REQUIRE(fog_config.density ==
            Catch::Approx(lg::render::min_volumetric_fog_density));
    REQUIRE(fog_config.height_falloff ==
            Catch::Approx(lg::render::max_volumetric_fog_height_falloff));
    REQUIRE(fog_config.step_count == lg::render::max_volumetric_fog_steps);
}

TEST_CASE("CPU particle model updates alive counts and blend stats",
          "[render][advanced-raster]")
{
    std::array particles{
        lg::render::Particle{
            .velocity = glm::vec3{1.0F, 0.0F, 0.0F},
            .lifetime_seconds = 2.0F,
            .blend_mode = lg::render::ParticleBlendMode::additive,
        },
        lg::render::Particle{
            .age_seconds = 1.0F,
            .lifetime_seconds = 1.0F,
        },
    };

    const lg::passes::ParticlePass pass{};
    const auto stats = pass.update(particles, 0.5F);

    REQUIRE(stats.alive_count == 1);
    REQUIRE(stats.expired_count == 1);
    REQUIRE(stats.additive_count == 1);
    REQUIRE(particles[0].position.x == Catch::Approx(0.5F));
}

TEST_CASE("Velocity history and TAA groundwork own stable image contracts",
          "[render][advanced-raster]")
{
    const lg::passes::VelocityPass pass{};
    const auto history = pass.history_desc(VkExtent2D{0U, 720U});

    REQUIRE(history.extent.width == 1);
    REQUIRE(history.extent.height == 720);
    REQUIRE(history.velocity_format == VK_FORMAT_R16G16_SFLOAT);
    REQUIRE(history.history_format == VK_FORMAT_R16G16B16A16_SFLOAT);
    REQUIRE(pass.pass_desc().fragment_shader == "post/velocity.frag");
}

TEST_CASE("Transparency buckets map to depth and blending state",
          "[render][advanced-raster]")
{
    const lg::passes::TransparentPass pass{};
    const auto masked =
        pass.material_desc(lg::render::AlphaBucket::alpha_mask, 0.25F);
    const auto blended =
        pass.material_desc(lg::render::AlphaBucket::transparent, 0.5F);

    REQUIRE(masked.writes_depth);
    REQUIRE_FALSE(masked.blended);
    REQUIRE_FALSE(blended.writes_depth);
    REQUIRE(blended.blended);

    const std::array items{
        lg::render::TransparentSortItem{.draw_index = 1U,
                                        .camera_distance = 2.0F},
        lg::render::TransparentSortItem{.draw_index = 2U,
                                        .camera_distance = 5.0F},
    };
    const auto sorted = lg::render::sort_transparent_back_to_front(items);
    REQUIRE(sorted.front().draw_index == 2U);
}

TEST_CASE("Quality presets keep experimental effects opt-in",
          "[render][advanced-raster]")
{
    const auto presets = lg::render::make_quality_presets();

    REQUIRE(presets[0].name == lg::render::QualityPresetName::low);
    REQUIRE_FALSE(presets[0].settings.allow_experimental_features);
    REQUIRE(presets[1].settings.depth_prepass.enabled);
    REQUIRE(presets[2].settings.ssao.enabled);
    REQUIRE(presets[3].settings.lighting_path ==
            lg::render::RasterLightingPath::forward_plus);
    REQUIRE(presets[3].settings.temporal_aa.enabled);
}
