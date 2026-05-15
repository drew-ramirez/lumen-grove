#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class VelocityPass {
  public:
    [[nodiscard]] render::VelocityHistoryDesc
    history_desc(VkExtent2D extent) const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc pass_desc() const noexcept;
};

} // namespace lg::passes
