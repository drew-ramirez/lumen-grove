#include "passes/ParticlePass.hpp"

namespace lg::passes {

render::ParticleStats
ParticlePass::update(std::span<render::Particle> particles,
                     float delta_seconds) const noexcept
{
    return render::update_particles(particles, delta_seconds);
}

render::AdvancedRasterPassDesc ParticlePass::pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::particle_billboard);
}

} // namespace lg::passes
