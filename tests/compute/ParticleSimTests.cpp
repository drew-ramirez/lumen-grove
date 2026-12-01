#include "compute/ParticleSim.hpp"
#include "vk/ShaderInterface.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>

TEST_CASE("Particle settings clamp debug-safe counts",
          "[compute][particle-sim]")
{
    const auto settings = lg::compute::clamp_particle_sim_settings(
        lg::compute::ParticleSimSettings{
            .particle_count = 0U,
            .lifetime_seconds = 0.0F,
            .spawn_radius = 99.0F,
            .initial_speed = 99.0F,
            .seed = 0U,
        });

    REQUIRE(settings.particle_count == 1U);
    REQUIRE(settings.lifetime_seconds == 0.25F);
    REQUIRE(settings.spawn_radius == 32.0F);
    REQUIRE(settings.initial_speed == 64.0F);
    REQUIRE(settings.seed == 1U);
}

TEST_CASE("Particle reset is deterministic for a seed",
          "[compute][particle-sim]")
{
    const lg::compute::ParticleSimSettings settings{.seed = 42U};

    const auto first = lg::compute::make_reset_particle(12U, settings);
    const auto second = lg::compute::make_reset_particle(12U, settings);

    REQUIRE(first.position_lifetime == second.position_lifetime);
    REQUIRE(first.velocity_size == second.velocity_size);
    REQUIRE(first.color == second.color);
}

TEST_CASE("Particle storage desc covers all particles",
          "[compute][particle-sim]")
{
    const auto desc = lg::compute::make_particle_storage_desc(
        lg::compute::ParticleSimSettings{.particle_count = 4096U});

    REQUIRE(desc.element_count == 4096U);
    REQUIRE(desc.element_size == sizeof(lg::compute::GpuParticle));
    REQUIRE(desc.byte_size == sizeof(lg::compute::GpuParticle) *
                                  static_cast<VkDeviceSize>(4096U));
}

TEST_CASE("Particle reference update tracks active and expired particles",
          "[compute][particle-sim][particle-update]")
{
    auto particle = lg::compute::make_reset_particle(
        0U, lg::compute::ParticleSimSettings{.lifetime_seconds = 1.0F});

    const auto active = lg::compute::update_particle_reference(
        particle,
        0.5F,
        lg::compute::ParticleSimSettings{.lifetime_seconds = 1.0F});
    REQUIRE(active.active_count == 1U);
    REQUIRE(active.expired_count == 0U);

    const auto expired = lg::compute::update_particle_reference(
        particle,
        2.0F,
        lg::compute::ParticleSimSettings{.lifetime_seconds = 1.0F});
    REQUIRE(expired.active_count == 0U);
    REQUIRE(expired.expired_count == 1U);
}

TEST_CASE("Particle update shader matches storage buffer interface",
          "[compute][particle-sim][particle-update][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SHADER_DIR};
    const std::array modules{shader_root / "compute/particle_update.comp.spv"};
    const auto diagnostics = lg::vk::validate_shader_modules(
        lg::vk::make_particle_update_shader_spec(), modules);

    REQUIRE(diagnostics.empty());
}

TEST_CASE("Particle render stats track billboard draw and update groups",
          "[compute][particle-sim][particle-render]")
{
    const auto stats = lg::compute::make_particle_render_stats(
        lg::compute::ParticleSimSettings{.particle_count = 129U}, true);

    REQUIRE(stats.particle_count == 129U);
    REQUIRE(stats.billboard_vertex_count == 129U * 6U);
    REQUIRE(stats.update_groups.x == 3U);
    REQUIRE(stats.update_groups.y == 1U);
    REQUIRE(stats.update_groups.z == 1U);
    REQUIRE(stats.render_enabled);
}

TEST_CASE("Particle billboard shader matches storage buffer interface",
          "[compute][particle-sim][particle-render][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SHADER_DIR};
    const std::array modules{shader_root / "raster/particle_billboard.vert.spv",
                             shader_root /
                                 "raster/particle_billboard.frag.spv"};
    const auto diagnostics = lg::vk::validate_shader_modules(
        lg::vk::make_particle_billboard_shader_spec(), modules);

    REQUIRE(diagnostics.empty());
}

TEST_CASE("Particle collision reference clamps bounds and resolves overlap",
          "[compute][particle-sim][particle-collision]")
{
    lg::compute::GpuParticle particle{
        .position_lifetime = {2.0F, 0.0F, 0.0F, 1.0F},
        .velocity_size = {0.0F, 0.0F, 0.0F, 0.08F},
        .color = {1.0F, 1.0F, 1.0F, 1.0F},
    };
    const lg::compute::GpuParticle neighbor{
        .position_lifetime = {0.95F, 0.0F, 0.0F, 1.0F},
        .velocity_size = {0.0F, 0.0F, 0.0F, 0.08F},
        .color = {1.0F, 1.0F, 1.0F, 1.0F},
    };
    const lg::compute::ParticleCollisionSettings settings{
        .bounds_min = {-1.0F, -1.0F, -1.0F},
        .bounds_max = {1.0F, 1.0F, 1.0F},
        .particle_radius = 0.08F,
        .repulsion_strength = 1.0F,
    };

    const auto stats = lg::compute::resolve_particle_collision_reference(
        particle, neighbor, settings);

    REQUIRE(stats.boundary_hit_count == 1U);
    REQUIRE(stats.overlap_count == 1U);
    REQUIRE(particle.position_lifetime.x > 1.0F);
    REQUIRE(particle.velocity_size.x > 0.0F);
}

TEST_CASE("Particle collision shader matches spatial hash interfaces",
          "[compute][particle-sim][particle-collision][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SHADER_DIR};
    const std::array modules{shader_root /
                             "compute/particle_collision.comp.spv"};
    const auto diagnostics = lg::vk::validate_shader_modules(
        lg::vk::make_particle_collision_shader_spec(), modules);

    REQUIRE(diagnostics.empty());
}
