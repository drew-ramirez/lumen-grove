#include "passes/CascadedShadowPass.hpp"

namespace lg::passes {

render::CascadeSplits
CascadedShadowPass::splits(render::CascadeSplitConfig config) const noexcept
{
    return render::make_cascade_splits(config);
}

render::AdvancedRasterPassDesc CascadedShadowPass::pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::cascaded_shadow_depth);
}

} // namespace lg::passes
