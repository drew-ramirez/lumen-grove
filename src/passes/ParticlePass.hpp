#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class ParticlePass {
  public:
    [[nodiscard]] render::ParticleStats
    update(std::span<render::Particle> particles,
           float delta_seconds) const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc pass_desc() const noexcept;
};

} // namespace lg::passes
