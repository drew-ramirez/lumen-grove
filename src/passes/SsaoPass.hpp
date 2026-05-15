#pragma once

#include "render/AdvancedRasterPipeline.hpp"

namespace lg::passes {

class SsaoPass {
  public:
    [[nodiscard]] render::SsaoKernel kernel(std::uint32_t sample_count,
                                            std::uint32_t noise_side,
                                            std::uint32_t seed) const;
    [[nodiscard]] render::AdvancedRasterPassDesc raw_pass_desc() const noexcept;
    [[nodiscard]] render::AdvancedRasterPassDesc
    blur_pass_desc() const noexcept;
};

} // namespace lg::passes
