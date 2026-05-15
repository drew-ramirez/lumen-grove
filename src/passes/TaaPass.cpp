#include "passes/TaaPass.hpp"

namespace lg::passes {

render::AdvancedRasterPassDesc TaaPass::pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::taa_resolve);
}

} // namespace lg::passes
