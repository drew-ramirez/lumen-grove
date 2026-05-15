#include "passes/VelocityPass.hpp"

namespace lg::passes {

render::VelocityHistoryDesc
VelocityPass::history_desc(VkExtent2D extent) const noexcept
{
    return render::make_velocity_history_desc(extent);
}

render::AdvancedRasterPassDesc VelocityPass::pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::velocity);
}

} // namespace lg::passes
