#include "passes/SsrPass.hpp"

namespace lg::passes {

render::SsrTraceConfig
SsrPass::clamp_trace(render::SsrTraceConfig config) const noexcept
{
    return render::clamp_ssr_trace_config(config);
}

render::AdvancedRasterPassDesc SsrPass::ray_march_pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::ssr_ray_march);
}

render::AdvancedRasterPassDesc SsrPass::resolve_pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::ssr_resolve);
}

} // namespace lg::passes
