#include "render/Particle.hpp"

namespace lg::render {

void CpuParticleEmitter::set_particles(std::span<const Particle> particles)
{
    particles_.assign(particles.begin(), particles.end());
}

ParticleStats CpuParticleEmitter::update(float delta_seconds) noexcept
{
    return update_particles(particles_, delta_seconds);
}

std::span<const Particle> CpuParticleEmitter::particles() const noexcept
{
    return particles_;
}

} // namespace lg::render
