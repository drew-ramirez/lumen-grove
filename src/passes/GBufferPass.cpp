#include "passes/GBufferPass.hpp"

namespace lg::passes {

render::DeferredRendererContract
GBufferPass::contract(render::GBufferDesc desc) const noexcept
{
    return render::make_deferred_renderer_contract(desc);
}

} // namespace lg::passes
