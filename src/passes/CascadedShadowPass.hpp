#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class CascadedShadowPass {
  public:
    [[nodiscard]] render::CascadeSplits
    splits(render::CascadeSplitConfig config) const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc pass_desc() const noexcept;
};

} // namespace lg::passes
