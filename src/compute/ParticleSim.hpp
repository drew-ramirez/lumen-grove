#pragma once

#include "compute/Dispatch.hpp"
#include "compute/StorageBuffer.hpp"

#include <cstdint>

#include <glm/vec3.hpp>

namespace lg::compute {

struct ParticleSimSettings {
    std::uint32_t particle_count{65536U};
    float lifetime_seconds{6.0F};
    float spawn_radius{1.5F};
    float initial_speed{2.0F};
    glm::vec3 gravity{0.0F, -0.35F, 0.0F};
    std::uint32_t seed{1U};
    bool preview_enabled{false};
};

struct ParticleUpdateStats {
    std::uint32_t active_count{0U};
    std::uint32_t expired_count{0U};
    std::uint32_t invalid_value_count{0U};
};

struct ParticleRenderStats {
    std::uint32_t particle_count{0U};
    std::uint32_t billboard_vertex_count{0U};
    DispatchGroups update_groups{};
    bool render_enabled{false};
};

struct ParticleCollisionSettings {
    glm::vec3 bounds_min{-4.0F};
    glm::vec3 bounds_max{4.0F};
    float particle_radius{0.08F};
    float repulsion_strength{0.8F};
};

struct ParticleCollisionStats {
    std::uint32_t boundary_hit_count{0U};
    std::uint32_t overlap_count{0U};
    std::uint32_t overflow_cell_count{0U};
};

[[nodiscard]] ParticleSimSettings
clamp_particle_sim_settings(ParticleSimSettings settings) noexcept;
[[nodiscard]] GpuParticle
make_reset_particle(std::uint32_t index,
                    const ParticleSimSettings& settings) noexcept;
[[nodiscard]] ParticleUpdateStats
update_particle_reference(GpuParticle& particle,
                          float dt,
                          const ParticleSimSettings& settings) noexcept;
[[nodiscard]] StorageBufferDesc
make_particle_storage_desc(const ParticleSimSettings& settings) noexcept;
[[nodiscard]] ParticleRenderStats
make_particle_render_stats(const ParticleSimSettings& settings,
                           bool render_enabled) noexcept;
[[nodiscard]] ParticleCollisionSettings
clamp_particle_collision_settings(ParticleCollisionSettings settings) noexcept;
[[nodiscard]] ParticleCollisionStats resolve_particle_collision_reference(
    GpuParticle& particle,
    const GpuParticle& neighbor,
    const ParticleCollisionSettings& settings) noexcept;

} // namespace lg::compute
