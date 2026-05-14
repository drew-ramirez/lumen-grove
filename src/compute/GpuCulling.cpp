#include "compute/GpuCulling.hpp"

namespace lg::compute {

bool supports_gpu_culling(const GpuCullingSupport& support)
{
    return support.compute_shader && support.storage_buffer &&
           support.indirect_draw && support.synchronization2;
}

GpuCullingSelection select_gpu_culling_mode(const GpuCullingSupport& support,
                                            bool requested)
{
    if (!requested) {
        return GpuCullingSelection{
            .mode = GpuCullingMode::direct_draw,
            .reason = "GPU culling was not requested.",
        };
    }
    if (supports_gpu_culling(support)) {
        return GpuCullingSelection{
            .mode = GpuCullingMode::gpu_culling_indirect,
            .reason = "GPU culling and indirect drawing are supported.",
        };
    }
    return GpuCullingSelection{
        .mode = GpuCullingMode::direct_draw,
        .reason =
            "GPU culling fallback: compute, storage buffers, indirect draw, "
            "and synchronization2 are all required.",
    };
}

} // namespace lg::compute
