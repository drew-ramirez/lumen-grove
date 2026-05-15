#include "passes/ForwardPlusPass.hpp"

namespace lg::passes {

render::TileGridDesc
ForwardPlusPass::tile_grid(render::ForwardPlusConfig config) const noexcept
{
    return render::make_tile_grid_desc(config);
}

render::AdvancedRasterPassDesc ForwardPlusPass::cull_pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::forward_plus_cull);
}

render::AdvancedRasterPassDesc ForwardPlusPass::shade_pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::forward_plus_shade);
}

} // namespace lg::passes
