#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class DepthPrepass {
  public:
    [[nodiscard]] render::DepthPrepassContract
    contract(const render::AdvancedRasterSettings& settings) const noexcept;
};

} // namespace lg::passes
