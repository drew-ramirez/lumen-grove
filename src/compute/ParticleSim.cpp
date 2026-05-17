#include "compute/ParticleSim.hpp"

#include <algorithm>
#include <cmath>

namespace lg::compute {
namespace {

[[nodiscard]] float random01(std::uint32_t value) noexcept
{
    value ^= value >> 16U;
    value *= 0x7feb352dU;
    value ^= value >> 15U;
    value *= 0x846ca68bU;
    value ^= value >> 16U;
    return static_cast<float>(value & 0x00ffffffU) /
           static_cast<float>(0x01000000U);
}

} // namespace

ParticleSimSettings
clamp_particle_sim_settings(ParticleSimSettings settings) noexcept
{
    settings.particle_count = std::clamp(settings.particle_count, 1U, 262144U);
    settings.lifetime_seconds =
        std::clamp(settings.lifetime_seconds, 0.25F, 60.0F);
    settings.spawn_radius = std::clamp(settings.spawn_radius, 0.0F, 32.0F);
    settings.initial_speed = std::clamp(settings.initial_speed, 0.0F, 64.0F);
    settings.seed = std::max(settings.seed, 1U);
    return settings;
}

GpuParticle make_reset_particle(std::uint32_t index,
                                const ParticleSimSettings& settings) noexcept
{
    const auto clamped = clamp_particle_sim_settings(settings);
    const float angle = random01(index * 13U + clamped.seed) * 6.28318530718F;
    const float radius =
        std::sqrt(random01(index * 17U + clamped.seed)) * clamped.spawn_radius;
    const float speed_jitter = 0.5F + random01(index * 23U + clamped.seed);
    const glm::vec3 position{std::cos(angle) * radius,
                             random01(index * 19U + clamped.seed) *
                                 clamped.spawn_radius,
                             std::sin(angle) * radius};
    const glm::vec3 velocity{
        std::cos(angle) * clamped.initial_speed * speed_jitter,
        clamped.initial_speed,
        std::sin(angle) * clamped.initial_speed * speed_jitter};

    return GpuParticle{
        .position_lifetime = {position.x,
                              position.y,
                              position.z,
                              clamped.lifetime_seconds},
        .velocity_size = {velocity.x, velocity.y, velocity.z, 0.035F},
        .color = {1.0F,
                  0.45F + 0.5F * random01(index * 29U + clamped.seed),
                  0.15F,
                  1.0F},
    };
}

StorageBufferDesc
make_particle_storage_desc(const ParticleSimSettings& settings) noexcept
{
    const auto clamped = clamp_particle_sim_settings(settings);
    return make_storage_buffer_desc(sizeof(GpuParticle),
                                    clamped.particle_count);
}

ParticleRenderStats
make_particle_render_stats(const ParticleSimSettings& settings,
                           bool render_enabled) noexcept
{
    const auto clamped = clamp_particle_sim_settings(settings);
    return ParticleRenderStats{
        .particle_count = clamped.particle_count,
        .billboard_vertex_count = clamped.particle_count * 6U,
        .update_groups =
            make_dispatch_groups(DispatchExtent{.x = clamped.particle_count},
                                 WorkgroupSize{.x = 64U, .y = 1U, .z = 1U}),
        .render_enabled = render_enabled,
    };
}

ParticleUpdateStats
update_particle_reference(GpuParticle& particle,
                          float dt,
                          const ParticleSimSettings& settings) noexcept
{
    const auto clamped = clamp_particle_sim_settings(settings);
    ParticleUpdateStats stats{};
    const auto finite = [](float value) { return std::isfinite(value); };
    if (!finite(particle.position_lifetime.x) ||
        !finite(particle.position_lifetime.y) ||
        !finite(particle.position_lifetime.z) ||
        !finite(particle.velocity_size.x) ||
        !finite(particle.velocity_size.y) ||
        !finite(particle.velocity_size.z)) {
        ++stats.invalid_value_count;
        particle = make_reset_particle(0U, clamped);
        return stats;
    }

    particle.velocity_size.x += clamped.gravity.x * dt;
    particle.velocity_size.y += clamped.gravity.y * dt;
    particle.velocity_size.z += clamped.gravity.z * dt;
    particle.position_lifetime.x += particle.velocity_size.x * dt;
    particle.position_lifetime.y += particle.velocity_size.y * dt;
    particle.position_lifetime.z += particle.velocity_size.z * dt;
    particle.position_lifetime.w -= std::max(dt, 0.0F);

    if (particle.position_lifetime.w <= 0.0F) {
        ++stats.expired_count;
    } else {
        ++stats.active_count;
    }
    return stats;
}

} // namespace lg::compute
