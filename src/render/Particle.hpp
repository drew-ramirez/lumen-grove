#pragma once

#include "render/AdvancedRasterPipeline.hpp"

#include <span>
#include <vector>

namespace lg::render {

class CpuParticleEmitter {
  public:
    void set_particles(std::span<const Particle> particles);
    [[nodiscard]] ParticleStats update(float delta_seconds) noexcept;
    [[nodiscard]] std::span<const Particle> particles() const noexcept;

  private:
    std::vector<Particle> particles_{};
};

} // namespace lg::render
