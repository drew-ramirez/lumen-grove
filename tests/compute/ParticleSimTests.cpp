#include "compute/ParticleSim.hpp"

#include <catch2/catch_test_macros.hpp>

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
