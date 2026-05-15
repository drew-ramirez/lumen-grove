#include "passes/TransparentPass.hpp"

namespace lg::passes {

render::MaterialAlphaDesc
TransparentPass::material_desc(render::AlphaBucket bucket,
                               float alpha_cutoff) const noexcept
{
    return render::make_material_alpha_desc(bucket, alpha_cutoff);
}

render::AdvancedRasterPassDesc TransparentPass::pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::transparent_blend);
}

} // namespace lg::passes
