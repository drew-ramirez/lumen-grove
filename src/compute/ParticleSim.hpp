#pragma once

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
};

[[nodiscard]] ParticleSimSettings
clamp_particle_sim_settings(ParticleSimSettings settings) noexcept;
[[nodiscard]] GpuParticle
make_reset_particle(std::uint32_t index,
                    const ParticleSimSettings& settings) noexcept;
[[nodiscard]] StorageBufferDesc
make_particle_storage_desc(const ParticleSimSettings& settings) noexcept;

} // namespace lg::compute
