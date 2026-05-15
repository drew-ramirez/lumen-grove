#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class ForwardPlusPass {
  public:
    [[nodiscard]] render::TileGridDesc
    tile_grid(render::ForwardPlusConfig config) const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc
    cull_pass_desc() const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc
    shade_pass_desc() const noexcept;
};

} // namespace lg::passes
