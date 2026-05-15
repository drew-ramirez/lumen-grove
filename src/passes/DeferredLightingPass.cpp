#include "passes/DeferredLightingPass.hpp"

namespace lg::passes {

render::AdvancedRasterPassDesc DeferredLightingPass::pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::deferred_lighting);
}

} // namespace lg::passes
