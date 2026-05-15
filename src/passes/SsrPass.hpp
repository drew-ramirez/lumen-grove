#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class SsrPass {
  public:
    [[nodiscard]] render::SsrTraceConfig
    clamp_trace(render::SsrTraceConfig config) const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc
    ray_march_pass_desc() const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc
    resolve_pass_desc() const noexcept;
};

} // namespace lg::passes
