#include "passes/SsaoPass.hpp"

namespace lg::passes {

render::SsaoKernel SsaoPass::kernel(std::uint32_t sample_count,
                                    std::uint32_t noise_side,
                                    std::uint32_t seed) const
{
    return render::make_deterministic_ssao_kernel(
        sample_count, noise_side, seed);
}

render::AdvancedRasterPassDesc SsaoPass::raw_pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::ssao_raw);
}

render::AdvancedRasterPassDesc SsaoPass::blur_pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::ssao_blur);
}

} // namespace lg::passes
