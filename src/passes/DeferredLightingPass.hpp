#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class DeferredLightingPass {
  public:
    [[nodiscard]] render::AdvancedRasterPassDesc pass_desc() const noexcept;
};

} // namespace lg::passes
