#include "passes/DepthPrepass.hpp"

namespace lg::passes {

render::DepthPrepassContract DepthPrepass::contract(
    const render::AdvancedRasterSettings& settings) const noexcept
{
    return render::make_depth_prepass_contract(settings);
}

} // namespace lg::passes
