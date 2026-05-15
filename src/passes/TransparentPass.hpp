#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class TransparentPass {
  public:
    [[nodiscard]] render::MaterialAlphaDesc
    material_desc(render::AlphaBucket bucket,
                  float alpha_cutoff) const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc pass_desc() const noexcept;
};

} // namespace lg::passes
