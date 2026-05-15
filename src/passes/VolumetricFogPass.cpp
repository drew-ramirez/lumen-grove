#include "passes/VolumetricFogPass.hpp"

namespace lg::passes {

render::FogConfig
VolumetricFogPass::clamp_config(render::FogConfig config) const noexcept
{
    return render::clamp_fog_config(config);
}

render::AdvancedRasterPassDesc
VolumetricFogPass::integrate_pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::fog_integrate);
}

render::AdvancedRasterPassDesc
VolumetricFogPass::composite_pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::fog_composite);
}

} // namespace lg::passes
