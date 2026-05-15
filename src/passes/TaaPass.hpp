#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class TaaPass {
  public:
    [[nodiscard]] render::AdvancedRasterPassDesc pass_desc() const noexcept;
};

} // namespace lg::passes
