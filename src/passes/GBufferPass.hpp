#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class GBufferPass {
  public:
    [[nodiscard]] render::DeferredRendererContract
    contract(render::GBufferDesc desc) const noexcept;
};

} // namespace lg::passes
