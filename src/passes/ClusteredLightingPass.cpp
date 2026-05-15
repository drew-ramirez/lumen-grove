#include "passes/ClusteredLightingPass.hpp"

namespace lg::passes {

render::ClusterGridDesc ClusteredLightingPass::cluster_grid(
    render::ClusterGridConfig config) const noexcept
{
    return render::make_cluster_grid_desc(config);
}

float ClusteredLightingPass::slice_depth(
    const render::ClusterGridConfig& config,
    std::uint32_t slice_index) const noexcept
{
    return render::cluster_slice_depth(config, slice_index);
}

render::AdvancedRasterPassDesc
ClusteredLightingPass::build_pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::cluster_build);
}

render::AdvancedRasterPassDesc
ClusteredLightingPass::cull_pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::cluster_light_cull);
}

render::AdvancedRasterPassDesc
ClusteredLightingPass::shade_pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::clustered_shade);
}

} // namespace lg::passes
