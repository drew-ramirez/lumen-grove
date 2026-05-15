#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class ClusteredLightingPass {
  public:
    [[nodiscard]] render::ClusterGridDesc
    cluster_grid(render::ClusterGridConfig config) const noexcept;
    [[nodiscard]] float slice_depth(const render::ClusterGridConfig& config,
                                    std::uint32_t slice_index) const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc
    build_pass_desc() const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc
    cull_pass_desc() const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc
    shade_pass_desc() const noexcept;
};

} // namespace lg::passes
