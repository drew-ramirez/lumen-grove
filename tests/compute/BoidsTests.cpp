#include "compute/Boids.hpp"
#include "vk/ShaderInterface.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <type_traits>

TEST_CASE("Boid settings clamp debug-safe ranges", "[compute][boids]")
{
    const auto settings =
        lg::compute::clamp_boid_settings(lg::compute::BoidSettings{
            .boid_count = 0U,
            .neighbor_radius = 0.0F,
            .separation_radius = 99.0F,
            .max_speed = 0.0F,
            .alignment_weight = 99.0F,
        });

    REQUIRE(settings.boid_count == 1U);
    REQUIRE(settings.neighbor_radius == Catch::Approx(0.01F));
    REQUIRE(settings.separation_radius == Catch::Approx(0.01F));
    REQUIRE(settings.max_speed == Catch::Approx(0.01F));
    REQUIRE(settings.alignment_weight == Catch::Approx(8.0F));
}

TEST_CASE("Boid GPU agent layout is std430-friendly", "[compute][boids]")
{
    STATIC_REQUIRE(std::is_standard_layout_v<lg::compute::BoidAgent>);
    STATIC_REQUIRE(sizeof(lg::compute::BoidAgent) == 32);
    STATIC_REQUIRE(offsetof(lg::compute::BoidAgent, position) == 0);
    STATIC_REQUIRE(offsetof(lg::compute::BoidAgent, velocity) == 16);

    const auto desc = lg::compute::make_boid_storage_desc(
        lg::compute::BoidSettings{.boid_count = 512U});
    REQUIRE(desc.element_size == sizeof(lg::compute::BoidAgent));
    REQUIRE(desc.element_count == 512U);
}

TEST_CASE("Boid reference update counts neighbors and separation",
          "[compute][boids][boids-reference]")
{
    const std::array boids{
        lg::compute::BoidAgent{
            .position = {0.0F, 0.0F, 0.0F, 1.0F},
            .velocity = {1.0F, 0.0F, 0.0F, 0.0F},
        },
        lg::compute::BoidAgent{
            .position = {0.1F, 0.0F, 0.0F, 1.0F},
            .velocity = {1.0F, 0.0F, 0.0F, 0.0F},
        },
        lg::compute::BoidAgent{
            .position = {3.0F, 0.0F, 0.0F, 1.0F},
            .velocity = {0.0F, 1.0F, 0.0F, 0.0F},
        },
    };

    const auto result =
        lg::compute::update_boid_reference(boids,
                                           0U,
                                           lg::compute::BoidSettings{
                                               .neighbor_radius = 1.0F,
                                               .separation_radius = 0.25F,
                                               .max_speed = 2.0F,
                                               .max_force = 4.0F,
                                               .alignment_weight = 0.0F,
                                               .cohesion_weight = 0.0F,
                                               .separation_weight = 1.0F,
                                           },
                                           0.5F);

    REQUIRE(result.stats.neighbor_count == 1U);
    REQUIRE(result.stats.separation_count == 1U);
    REQUIRE(result.agent.velocity.x < 1.0F);
}

TEST_CASE("Boid reference update clamps speed and bounds",
          "[compute][boids][boids-reference]")
{
    const std::array boids{
        lg::compute::BoidAgent{
            .position = {0.9F, 0.0F, 0.0F, 1.0F},
            .velocity = {10.0F, 0.0F, 0.0F, 0.0F},
        },
    };

    const auto result = lg::compute::update_boid_reference(
        boids,
        0U,
        lg::compute::BoidSettings{
            .max_speed = 1.0F,
            .bounds_min = {-1.0F, -1.0F, -1.0F},
            .bounds_max = {1.0F, 1.0F, 1.0F},
        },
        1.0F);

    REQUIRE(result.stats.speed_clamped);
    REQUIRE(result.agent.position.x == Catch::Approx(1.0F));
    REQUIRE(result.agent.velocity.x == Catch::Approx(1.0F));
}

TEST_CASE("Boids update shader matches spatial hash interfaces",
          "[compute][boids][boids-compute][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array sources{shader_root / "compute/boids_update.comp"};
    const auto diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_boids_update_shader_spec(), sources, shader_root);

    REQUIRE(diagnostics.empty());
}

TEST_CASE("Boid render stats describe billboard workload",
          "[compute][boids][boids-render]")
{
    const auto stats = lg::compute::make_boid_render_stats(
        lg::compute::BoidSettings{.boid_count = 256U},
        lg::compute::BoidRenderSettings{.size_scale = 0.02F,
                                        .world_scale = 9.0F});

    REQUIRE(stats.boid_count == 256U);
    REQUIRE(stats.billboard_vertex_count == 1536U);
    REQUIRE(stats.world_scale == Catch::Approx(9.0F));
    REQUIRE(stats.size_scale == Catch::Approx(0.02F));
    REQUIRE(stats.render_enabled);
}

TEST_CASE("Boid billboard shader matches render interface",
          "[compute][boids][boids-render][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array sources{shader_root / "raster/boid_billboard.vert",
                             shader_root / "raster/boid_billboard.frag"};
    const auto diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_boid_billboard_shader_spec(), sources, shader_root);

    REQUIRE(diagnostics.empty());
}
