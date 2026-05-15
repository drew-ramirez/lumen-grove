#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class VolumetricFogPass {
  public:
    [[nodiscard]] render::FogConfig
    clamp_config(render::FogConfig config) const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc
    integrate_pass_desc() const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc
    composite_pass_desc() const noexcept;
};

} // namespace lg::passes
